#include "app/ProjectSession.h"
#include "graphics/items/FlotationUnitItem.h"
#include "graphics/items/ProductLineItem.h"
#include "persistence/ProjectSerializer.h"
#include <QApplication>
#include <QSignalSpy>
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

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    selectionAndEditing();
    clipboardAndHistory();
    qInfo("Canvas controller checks passed");
}
