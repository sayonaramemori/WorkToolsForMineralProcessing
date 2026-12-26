#include "app/ProjectSession.h"
#include "graphics/items/FlotationUnitItem.h"
#include "graphics/items/ProductLineItem.h"
#include "graphics/items/MergeJunctionItem.h"
#include "graphics/items/FeedJunctionItem.h"
#include "persistence/ProjectSerializer.h"
#include <QApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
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

static void movementHistory() {
    ProjectSession session;
    auto& scene = session.scene;
    auto& history = session.project.history();
    session.project.create();
    CHECK(session.canvas.addEquipment("flotation", {500, 400}));
    CHECK(session.canvas.addEquipment("flotation", {1200, 800}));
    auto* a = findUnit(session, "1");
    auto* b = findUnit(session, "2");
    auto* c = findUnit(session, "3");
    auto* line = a->products().at(1);
    CHECK(scene.connectProduct(line, b->inputLine()));
    auto* merge = scene.mergeProducts(a->products().first(), b->products().at(1));
    CHECK(merge);
    auto* feed = scene.connectMergedProduct(merge, a->inputLine());
    CHECK(feed);
    const auto stream = merge->outputStreamId();
    line->setManualRouteY(230.25);
    merge->setManualMergeY(700.5);
    feed->setManualRouteX(stream, -360.25);
    feed->setManualRouteY(stream, -180.5);
    history.initialize();
    const auto snapshot = [&] { return ProjectSerializer::serialize(scene, session.document); };
    const auto before = snapshot();
    QCoreApplication::processEvents();
    QSignalSpy replacements(&scene, &FlowsheetScene::designAboutToBeReplaced);
    QSignalSpy updates(&session.calculations, &CalculationController::stateChanged);
    a->setSelected(true);
    a->moveBy(30.5, -8.25);
    b->moveBy(-2.25, 18.75);
    CHECK(history.hasPending() && b->pos() == QPointF(528.25, 410.5));
    CHECK(c->pos() == QPointF(1200, 800));
    CHECK(line->manualRouteY() == 230.25 && merge->manualMergeY() == 711.0);
    CHECK(feed->manualRouteXs().value(stream) == -332.0);
    CHECK(feed->manualRouteYs().value(stream) == -170.0);
    const auto after = snapshot();
    QSignalSpy geometry(&scene, &FlowsheetScene::geometryChanged);
    for (int i = 0; i < 3; ++i) {
        history.undo();
        CHECK(replacements.isEmpty() && history.isClean() && snapshot() == before);
        CHECK(a->isSelected() && history.stack()->count() == 1);
        history.redo();
        CHECK(replacements.isEmpty() && !history.hasPending() && snapshot() == after);
    }
    QCoreApplication::processEvents();
    CHECK(geometry.count() == 6 && updates.isEmpty());
    CHECK(session.canvas.renameUnit("unit/1", "粗选"));
    history.markClean();
    CHECK(session.canvas.addEquipment("flotation", {1500, 200}));
    history.undo();
    CHECK(history.isClean() && replacements.count() == 1);
    history.undo();
    CHECK(snapshot() == after);
    history.undo();
    CHECK(snapshot() == before && replacements.count() == 1);
    history.redo();
    CHECK(snapshot() == after);
    history.redo();
    CHECK(history.isClean() && findUnit(session, "1")->unit().displayName == "粗选");

    // A non-layout edit within the debounce window must stay in the snapshot.
    const auto saved = snapshot();
    findUnit(session, "1")->moveBy(30, 20);
    session.document.setDryMass("1:left", 15);
    const auto mixed = snapshot();
    history.undo();
    CHECK(history.isClean() && replacements.count() == 2 && snapshot() == saved);
    history.redo();
    CHECK(snapshot() == mixed);
}

static void singleAxisMovement(bool withPrimary) {
    ProjectSession session;
    session.project.create();
    CHECK(session.canvas.addEquipment("flotation", {500, 400}));
    auto& scene = session.scene;
    auto& history = session.project.history();
    auto* a = findUnit(session, "1");
    auto* b = findUnit(session, "2");
    if (withPrimary) {
        CHECK(session.canvas.addEquipment("flotation", {800, -400}));
        CHECK(scene.connectProductDirect(findUnit(session, "3")->products().first(), a->inputLine()));
    }
    auto* source = b->products().first();
    auto* feed = scene.connectRecycle(source, a->inputLine());
    CHECK(feed);
    const auto id = source->streamId();
    feed->setManualRouteX(id, 0);
    const auto primaryId = feed->processStreamId();
    if (withPrimary) {
        CHECK(primaryId == "3:left");
        feed->setManualRouteX(primaryId, 520);
        for (const auto& stream : {primaryId, id}) {
            CHECK(session.canvas.selectStream(stream) == feed->sourceAnnotationAnchor(stream));
            CHECK(session.canvas.properties().activeBranch == stream);
        }
        scene.clearSelection();
    }
    history.initialize();
    QSignalSpy replacements(&scene, &FlowsheetScene::designAboutToBeReplaced);
    a->moveBy(-12, 0);
    a->moveBy(12, 0);
    history.commitPending();
    CHECK(history.isClean() && history.stack()->count() == 0);
    a->moveBy(-20, 0);
    history.undo();
    CHECK(replacements.isEmpty() && feed->manualRouteXs().contains(id));
    CHECK(feed->manualRouteXs().value(id) == 0 && !feed->manualRouteYs().contains(id));
    history.redo();
    CHECK(replacements.isEmpty() && feed->manualRouteXs().value(id) == -20);
    if (withPrimary) CHECK(feed->manualRouteXs().value(primaryId) == 500);
    const auto before = ProjectSerializer::serialize(scene, session.document);
    a->moveBy(10, 10);
    feed->setManualRouteX(id, std::nullopt);
    history.undo();
    CHECK(replacements.count() == 1 && ProjectSerializer::serialize(scene, session.document) == before);
}

static void localEditsWithResults() {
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
    history.commitPending();
    findUnit(session, "1")->moveBy(10.5, 4.25);
    for (int step = 0; step < 4; ++step) {
        if (step < 2) history.undo();
        else history.redo();
        CHECK(history.isClean() == (step == 1));
        CHECK(changes.isEmpty() && replacements.isEmpty());
        CHECK(doc.scenarios().size() == 2);
        for (const auto& scenario : doc.scenarios()) {
            CHECK(scenario.calculationResult && scenario.calculationResult->fullySolved);
            const auto feed = scenario.calculationResult->values.value("1:feed");
            CHECK(qFuzzyCompare(feed.dryMass, 20.0) && qFuzzyCompare(feed.componentMass, 0.4));
        }
    }
}

static void sizeAndMeasurementHistory() {
    ProjectSession session;
    session.project.create();
    auto& doc = session.document;
    auto& scene = session.scene;
    auto& history = session.project.history();
    CHECK(session.canvas.addEquipment("ball-mill", {100, 500}));
    auto* a = findUnit(session, "1");
    auto* b = findUnit(session, "2");
    CHECK(scene.connectProduct(a->products().last(), b->inputLine()));
    for (auto id : {"1:left", "2:right"}) {
        doc.setDryMass(id, 10);
        doc.setGradePercent(id, 2);
    }
    doc.setCalculationResult(session.calculations.calculate());
    CHECK(doc.addScenario("副本", true) == 1 && doc.setCurrentScenario(1));
    history.initialize();
    QSignalSpy replaced(&scene, &FlowsheetScene::designAboutToBeReplaced);
    const auto snapshot = [&] { return ProjectSerializer::serialize(scene, doc); };
    const auto initial = snapshot();
    CHECK(a->adjustWidth(20) && b->adjustWidth(12) && a->adjustInputLength(12));
    CHECK(a->products().first()->adjustTerminalLength(8));
    history.commitPending();
    const auto resized = snapshot();
    doc.setDryMass("2:right", 13);
    doc.setGradePercent("1:left", 4);
    doc.setDryMassStdDev("1:left", 1);
    doc.setGradeStdDev("1:left", "component-1", 0.5);
    doc.setDryMassSharePercent("1:feed", 20);
    const auto changed = snapshot();
    history.undo();
    CHECK(replaced.isEmpty() && snapshot() == resized);
    CHECK(doc.calculationResult() && qFuzzyCompare(doc.calculationResult()->values.value("1:feed").dryMass, 20.0));
    history.undo();
    CHECK(replaced.isEmpty() && history.isClean() && snapshot() == initial);
    history.redo();
    CHECK(snapshot() == resized);
    history.redo();
    CHECK(replaced.isEmpty() && snapshot() == changed && !doc.calculationResult());
    CHECK(doc.scenarios().first().calculationResult && doc.currentScenarioIndex() == 1);
    CHECK(session.canvas.addEquipment("flotation", {1200, 0}));
    history.undo();
    CHECK(replaced.count() == 1 && snapshot() == changed);
    history.undo();
    history.undo();
    CHECK(replaced.count() == 1 && history.isClean() && snapshot() == initial);
}

static void configuredProducts() {
    QFile file("examples/four-way-split.json");
    CHECK(file.open(QIODevice::ReadOnly));
    const auto bytes = file.readAll();
    ProjectSession session;
    auto& canvas = session.canvas;
    QString error;
    for (const auto& substitute : {"0", "11", "-10", "null"}) {
        auto invalid = bytes;
        invalid.replace("\"percent\": 10", QByteArray("\"percent\": ") + substitute);
        CHECK(!canvas.equipment().registerJson(invalid, error));
    }
    for (const auto& substitute : {"south", "feed", "output", "bad:id"}) {
        auto invalid = bytes;
        CHECK(!canvas.equipment().registerJson(invalid.replace("north", substitute), error));
    }
    auto config = QJsonDocument::fromJson(bytes).object();
    config["outputs"] = 3;
    CHECK(!canvas.equipment().registerJson(QJsonDocument(config).toJson(), error));
    config["outputs"] = 4;
    config["balanceModel"] = "separation";
    CHECK(!canvas.equipment().registerJson(QJsonDocument(config).toJson(), error));
    config["id"] = "four-screen";
    QJsonArray ports;
    for (const auto& item : config.value("ports").toArray()) {
        auto port = item.toObject();
        port.remove("percent");
        ports.append(port);
    }
    config["ports"] = ports;
    ProjectSession screen;
    CHECK(screen.canvas.equipment().registerJson(QJsonDocument(config).toJson(), error));
    CHECK(screen.canvas.addEquipment("four-screen", {}));
    for (auto* line : findUnit(screen, "1")->products()) {
        screen.document.setDryMass(line->streamId(), 10);
        screen.document.setGradePercent(line->streamId(), 2);
    }
    const auto separation = screen.calculations.calculate();
    CHECK(separation.complete && qAbs(separation.values.value("1:feed").dryMass - 40) < 1e-8);
    CHECK(qAbs(separation.flotationPerformance.value("1")
                   .forPort(topology::configuredPort(3)).massYieldPercent - 25) < 1e-8);
    CHECK(canvas.equipment().registerJson(bytes, error));
    CHECK(canvas.addEquipment("four-way-split", {}));
    CHECK(canvas.addEquipment("ball-mill", {80, 500}));
    auto* splitter = findUnit(session, "1");
    auto* mill = findUnit(session, "2");
    const auto outlets = splitter->products();
    CHECK(outlets.size() == 4);
    for (int i = 0; i < 4; ++i)
        CHECK(qAbs(outlets[i]->sourceAnchorScenePosition().x() - splitter->scenePos().x()
                   - (i * 160 - 240)) < 1e-8);
    CHECK(outlets[2]->streamId() == "1:east");
    outlets[1]->setTerminalLength(185);
    CHECK(session.scene.connectProductDirect(outlets[2], mill->inputLine()));
    auto& doc = session.document;
    doc.setDryMass("1:feed", 100);
    doc.setGradePercent("1:feed", 2);
    const auto result = session.calculations.calculate();
    CHECK(result.fullySolved && result.complete);
    for (int i = 0; i < 4; ++i) {
        const auto value = result.values.value(outlets[i]->streamId());
        CHECK(qAbs(value.dryMass - 10 * (i + 1)) < 1e-8);
        CHECK(qAbs(value.componentMass - 0.2 * (i + 1)) < 1e-8);
    }
    CHECK(qAbs(result.values.value("2:right").dryMass - 30) < 1e-8);
    doc.setCalculationResult(result);
    const auto saved = ProjectSerializer::serialize(session.scene, doc);
    ProjectSession restored;
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const auto path = dir.filePath("split.afs.json");
    CHECK(session.project.save(path, &error));
    CHECK(restored.project.open(path, &error));
    CHECK(restored.document.calculationResult() && restored.document.calculationResult()->fullySolved);
    CHECK(ProjectSerializer::serialize(restored.scene, restored.document) == saved);
    auto invalid = saved;
    invalid.replace("north", "south");
    CHECK(!ProjectSerializer::deserialize(restored.scene, restored.document, invalid, &error));
    CHECK(ProjectSerializer::serialize(restored.scene, restored.document) == saved);
    splitter->setSelected(true);
    mill->setSelected(true);
    CHECK(session.clipboard.copySelection().units == 2);
    CHECK(session.clipboard.pasteGroup().connections == 1);
    const auto copy = findUnit(session, "3")->products();
    CHECK(copy.size() == 4 && copy[2]->streamId() == "3:east");
    CHECK(copy[2]->targetUnit() == findUnit(session, "4"));
    CHECK(copy[1]->terminalLength() == 185);
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    configuredProducts();
    sizeAndMeasurementHistory();
    renameHistory();
    localEditsWithResults();
    movementHistory();
    singleAxisMovement(false);
    singleAxisMovement(true);
    selectionAndEditing();
    clipboardAndHistory();
    qInfo("Canvas controller checks passed");
}
