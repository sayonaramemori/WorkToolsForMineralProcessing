#include "app/ProjectSession.h"
#include "graphics/items/FlotationUnitItem.h"
#include "graphics/items/ProductLineItem.h"
#include "persistence/ProjectSerializer.h"
#include <QApplication>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUndoStack>

using namespace afs;
#define CHECK(condition) do { if (!(condition)) qFatal("line %d: %s", __LINE__, #condition); } while (false)

static FlotationUnitItem* findUnit(ProjectSession& session, const QString& id) {
    for (auto* item : session.scene.items())
        if (auto* unit = dynamic_cast<FlotationUnitItem*>(item); unit && unit->unit().id == id)
            return unit;
    qFatal("Missing unit %s", qPrintable(id));
}

static void selectionAndEditing() {
    ProjectSession session;
    session.project.create();
    auto& canvas = session.canvas;
    auto& scene = session.scene;
    QSignalSpy changes(&scene, &FlowsheetScene::topologyChanged);
    CHECK(!canvas.addEquipment("missing", {}));
    CHECK(!canvas.addEquipment("binary-splitter", {}, 100));
    CHECK(changes.isEmpty());
    CHECK(canvas.addEquipment("binary-splitter", {0, 500}, 30));
    CHECK(changes.count() == 1);
    CHECK(findUnit(session, "2")->unit().leftSplitPercent == 30);

    int updates = 0;
    QObject::connect(&canvas, &CanvasController::tableSelectionChanged, &canvas,
                     [&](const QSet<QString>& units, const QStringList& streams) {
        ++updates;
        // A table echo must not start a second selection cycle.
        CHECK(!canvas.selectStream("1:left"));
        if (updates == 1) CHECK(units == QSet<QString>{"1"} && streams.isEmpty());
    });
    findUnit(session, "1")->setSelected(true);
    CHECK(updates == 1);
    CHECK(canvas.properties().objectKey == "unit/1");
    CHECK(!canvas.renameUnit("unit/2", "错误"));
    CHECK(canvas.renameUnit("unit/1", "初选"));
    CHECK(canvas.selectedUnits().firstName == "初选");
    CHECK(canvas.resizeSelection(20).resizedUnits == 1);
    const int before = updates;
    CHECK(canvas.selectStream("1:left"));
    CHECK(!canvas.selectStream("invalid"));
    CHECK(canvas.properties().streamId == "1:left");
    CHECK(updates == before);
    canvas.renameStream("product/1:left", "精矿");
    CHECK(session.document.productName("1:left") == "精矿");
    CHECK(canvas.locateIssue("2", "1:left"));
    CHECK(canvas.selectedUnits().ids == QStringList{"2"});
    CHECK(updates == before);
    scene.clearSelection();
    CHECK(updates == before + 1);
    CHECK(scene.connectProduct(findUnit(session, "1")->products().first(),
                               findUnit(session, "2")->inputLine()));
    findUnit(session, "1")->products().first()->setSelected(true);
    CHECK(canvas.disconnectSelection() == 1);
    CHECK(scene.processGraph().connections.isEmpty());
}

static void clipboardAndHistory() {
    ProjectSession session, other;
    session.project.create();
    other.project.create();
    auto& canvas = session.canvas;
    auto& clipboard = session.clipboard;
    auto& history = session.project.history();
    CHECK(canvas.addEquipment("flotation", {0, 500}));
    CHECK(canvas.addEquipment("ball-mill", {0, 1000}));
    QSignalSpy clearing(&session.scene, &FlowsheetScene::unitsAboutToBeRemoved);
    CHECK(canvas.removeUnits({"2"}));
    CHECK(clearing.count() == 1);
    findUnit(session, "1")->setSelected(true);
    const auto items = session.scene.items();
    CHECK(!canvas.removeUnits({"1", "missing"}));
    CHECK(clearing.count() == 1 && session.scene.items() == items);
    CHECK(canvas.selectedUnits().ids == QStringList{"1"});
    findUnit(session, "3")->setSelected(true);
    CHECK(clipboard.copySelection().units == 2);
    CHECK(other.clipboard.kind() == CanvasClipboard::Kind::Empty);
    flow_group::Snapshot snapshot;
    CHECK(clipboard.captureTemplate(snapshot).units == 2);
    history.commitPending();
    const int index = history.stack()->index();
    const auto before = ProjectSerializer::serialize(session.scene, session.document);
    CHECK(clipboard.pasteGroup().units == 2);
    CHECK(history.stack()->index() == index + 1);
    CHECK(session.scene.processGraph().units.size() == 4);
    CHECK(findUnit(session, "2")->unit().kind == UnitKind::Flotation);
    CHECK(findUnit(session, "4")->unit().kind == UnitKind::BallMill);
    history.undo();
    CHECK(ProjectSerializer::serialize(session.scene, session.document) == before);
    history.redo();
    CHECK(clipboard.insertTemplate(snapshot, {400, 0}).units == 2);
    CHECK(session.scene.processGraph().units.size() == 6);
    history.undo();
    CHECK(session.scene.processGraph().units.size() == 4);
    CHECK(clipboard.pasteReagent("missing") == CanvasClipboard::ReagentPaste::UnknownStream);
    CHECK(clipboard.pasteReagent("1:left") == CanvasClipboard::ReagentPaste::Empty);
    CHECK(canvas.selectStream("1:left") && clipboard.selectedTarget() == "1:left");
    CHECK(!clipboard.copySelection().units && clipboard.kind() == CanvasClipboard::Kind::Empty);
}

static void renameHistory() {
    QTemporaryDir dir;
    ProjectSession session;
    auto& project = session.project;
    auto& history = project.history();
    auto& scene = session.scene;
    project.create();
    auto* unit = findUnit(session, "1");
    unit->setSelected(true);
    const auto rename = [&](const QString& name) { return session.canvas.renameUnit("unit/1", name); };
    const auto label = [&] { return session.table.snapshot().streams.first().displayName; };
    const auto original = label();
    QCoreApplication::processEvents();
    QSignalSpy invalidations(&session.calculations, &CalculationController::stateChanged);
    QSignalSpy replacements(&scene, &FlowsheetScene::designAboutToBeReplaced);
    CHECK(rename("试") && rename("  初选   A "));
    CHECK(!rename("初选 A") && label().contains("初选 A"));
    CHECK(history.hasPending());
    CHECK(project.save(dir.filePath("saved.json")));
    CHECK(history.stack()->count() == 1 && !project.isDirty());
    scene.clearSelection();
    history.undo();
    CHECK(replacements.isEmpty() && project.isDirty() && label() == original);
    CHECK(unit->unit().displayName.isEmpty());
    history.redo();
    CHECK(!project.isDirty() && label().contains("初选 A"));
    CHECK(replacements.isEmpty() && findUnit(session, "1") == unit && scene.selectedItems().isEmpty());
    QCoreApplication::processEvents();
    CHECK(invalidations.isEmpty());

    unit->setSelected(true);
    CHECK(rename("") && rename("初选 A"));
    history.commitPending();
    CHECK(!project.isDirty() && history.stack()->count() == 1);
    CHECK(session.canvas.addEquipment("flotation", {0, 500}));
    history.undo();
    CHECK(replacements.count() == 1 && !project.isDirty());
    history.undo();
    CHECK(label() == original && replacements.count() == 1);
    history.redo();
    CHECK(label().contains("初选 A") && !project.isDirty());
    history.redo();
    CHECK(scene.processGraph().units.size() == 2 && findUnit(session, "1")->unit().displayName == "初选 A");
    history.undo();
    findUnit(session, "1")->setSelected(true);
    const QString limit(79, 'a');
    CHECK(rename(limit + " b"));
    CHECK(findUnit(session, "1")->unit().displayName == limit);
    history.commitPending();
    CHECK(!history.stack()->canRedo());
    history.undo();
    history.redo();
    CHECK(findUnit(session, "1")->unit().displayName == limit);
    history.undo();
    CHECK(!project.isDirty());

    // An edit made directly on the item has no checkpoint notification.
    unit = findUnit(session, "1");
    CHECK(rename("混合编辑"));
    CHECK(unit->setDisplayName("外部直接修改"));
    const auto count = replacements.count();
    history.undo();
    CHECK(replacements.count() == count + 1 && !project.isDirty());
    history.redo();
    CHECK(findUnit(session, "1")->unit().displayName == "外部直接修改");

    // A measurement and a rename within one debounce window must both survive.
    findUnit(session, "1")->setSelected(true);
    CHECK(rename("新名称"));
    session.document.setDryMass("1:left", 25);
    history.undo();
    CHECK(!session.document.measurement("1:left").dryMass);
    CHECK(findUnit(session, "1")->unit().displayName == "外部直接修改");
    history.redo();
    CHECK(session.document.measurement("1:left").dryMass == 25);
    CHECK(findUnit(session, "1")->unit().displayName == "新名称");
    findUnit(session, "1")->setSelected(true);
    session.document.setDryMass("1:left", 30);
    CHECK(rename("单独改名"));
    history.undo();
    CHECK(session.document.measurement("1:left").dryMass == 30);
    CHECK(findUnit(session, "1")->unit().displayName == "新名称");
    history.undo();
    CHECK(session.document.measurement("1:left").dryMass == 25);
}

static void renameWithResults() {
    ProjectSession session;
    session.project.create();
    auto& doc = session.document;
    for (const auto& stream : {"1:left", "1:right"}) {
        doc.setDryMass(stream, 10);
        doc.setGradePercent(stream, 2);
    }
    doc.setCalculationResult(session.calculations.calculate());
    CHECK(doc.addScenario("副本", true) == 1);
    auto& history = session.project.history();
    history.markClean();
    QSignalSpy changes(&doc, &FlowsheetDocument::calculationChanged);
    QSignalSpy replacements(&session.scene, &FlowsheetScene::designAboutToBeReplaced);
    findUnit(session, "1")->setSelected(true);
    CHECK(session.canvas.renameUnit("unit/1", "粗选"));
    for (int step = 0; step < 2; ++step) {
        if (step == 0) history.undo();
        else history.redo();
        CHECK(history.isClean() == (step == 0));
        CHECK(changes.isEmpty() && replacements.isEmpty());
        CHECK(doc.scenarios().size() == 2);
        for (const auto& scenario : doc.scenarios()) {
            CHECK(scenario.calculationResult && scenario.calculationResult->fullySolved);
            const auto feed = scenario.calculationResult->values.value("1:feed");
            CHECK(qFuzzyCompare(feed.dryMass, 20.0) && qFuzzyCompare(feed.componentMass, 0.4));
        }
    }
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    renameHistory();
    renameWithResults();
    selectionAndEditing();
    clipboardAndHistory();
    qInfo("Canvas controller checks passed");
}
