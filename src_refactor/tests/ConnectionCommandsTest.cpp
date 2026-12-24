#include "document/FlowsheetDocument.h"
#include "editor/FlowsheetScene.h"
#include "graphics/items/FeedJunctionItem.h"
#include "graphics/items/FlotationUnitItem.h"
#include "graphics/items/ProductLineItem.h"
#include "clipboard/FlowGroupClipboard.h"
#include "clipboard/FlowGroupSnapshotOperations.h"
#include "templates/FlowTemplateStore.h"
#include "persistence/ProjectSerializer.h"
#include "history/ProjectUndoManager.h"
#include "app/SceneHistoryTarget.h"
#include <QApplication>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUndoStack>

using namespace afs;
#define CHECK(condition) do { if (!(condition)) qFatal("line %d: %s", __LINE__, #condition); } while (false)

static FlotationUnitItem* add(FlowsheetScene& scene, QString id, double y) {
    auto* item = new FlotationUnitItem({id, {100, y}});
    scene.addItem(item);
    return item;
}

static void projection() {
    FlowsheetScene scene, other;
    FlowsheetDocument doc;
    auto* a = add(scene, "A", 0);
    auto* b = add(scene, "B", 400);
    auto* c = add(scene, "C", 800);
    auto* d = add(scene, "D", 1200);
    auto* foreign = add(other, "A", 0);
    QSignalSpy changes(&scene, &FlowsheetScene::topologyChanged);
    CHECK(scene.connectProduct(a->products().first(), b->inputLine()));
    auto* feed = scene.connectRecycle(c->products().first(), b->inputLine());
    CHECK(feed && feed->processProduct() == a->products().first());
    feed->setManualRouteX("C:left", -100);
    CHECK(scene.connectRecycle(d->products().first(), b->inputLine()) == feed);
    CHECK(changes.size() == 3);
    const auto original = ProjectSerializer::serialize(scene, doc);
    CHECK(!scene.connectProduct(foreign->products().first(), b->inputLine()));
    CHECK(!scene.connectProduct(a->products().first(), c->inputLine(), true));
    CHECK(!scene.disconnectFeedSource(feed, "missing"));
    CHECK(!scene.removeUnits({"A", "missing"}));
    CHECK(!scene.mergeProducts(c->products().last(), d->products().last(), "A"));
    CHECK(changes.size() == 3 && ProjectSerializer::serialize(scene, doc) == original);
    CHECK(scene.removeUnits({"A", "D"}));
    CHECK(changes.size() == 4 && feed->hasExternalFeed() && !feed->processProduct());
    CHECK(feed->manualRouteXs().value("C:left") == -100);
    CHECK(scene.processGraph().feedJunctions.first().additionalStreams == QStringList{"C:left"});
    CHECK(scene.disconnectFeedSource(feed, "C:left"));
    CHECK(changes.size() == 5 && scene.processGraph().feedJunctions.isEmpty());
    CHECK(c->products().first()->isAvailable());
    scene.clear();
    CHECK(scene.processGraph().snapshot()->graph.nodeIds().isEmpty());
}

static void batches() {
    FlowsheetScene scene;
    FlowsheetDocument doc;
    auto* a = add(scene, "1", 0);
    auto* b = add(scene, "2", 400);
    auto* c = add(scene, "3", 800);
    CHECK(scene.connectProductDirect(a->products().first(), b->inputLine()));
    CHECK(scene.connectProductDirect(b->products().first(), c->inputLine()));
    for (auto* item : {a, b, c}) item->setSelected(true);
    FlowGroupClipboard clipboard;
    CHECK(clipboard.copy(scene, doc).connections == 2);
    flow_group::Snapshot snapshot;
    CHECK(flow_group::capture(scene, doc, snapshot).connections == 2);
    QTemporaryDir directory;
    FlowTemplateStore store(directory.path());
    const auto id = store.save("template", snapshot);
    const auto saved = store.load(id);
    CHECK(saved);
    SceneHistoryTarget historyTarget(scene, doc);
    ProjectUndoManager history(historyTarget, {}, {});
    QObject::connect(&scene, &FlowsheetScene::topologyChanged, &history, [&] { history.scheduleCheckpoint(); });
    history.initialize();
    QSignalSpy changes(&scene, &FlowsheetScene::topologyChanged);
    QSignalSpy geometry(&scene, &FlowsheetScene::geometryChanged);
    doc.setCalculationResult({});
    {
        FlowsheetScene::EditScope empty(scene);
    }
    CHECK(changes.isEmpty() && geometry.isEmpty());
    a->setPos(30, 50);
    CHECK(changes.isEmpty() && !geometry.isEmpty() && doc.calculationResult());
    history.initialize();
    const auto before = ProjectSerializer::serialize(scene, doc);
    int counter = 3;
    auto next = [&] { return QString::number(++counter); };
    {
        FlowsheetScene::EditScope outer(scene);
        CHECK(clipboard.paste(scene, doc, next).connections == 2);
        CHECK(changes.isEmpty());
    }
    CHECK(changes.size() == 1);
    history.commitPending();
    CHECK(history.stack()->count() == 1);
    history.undo();
    CHECK(ProjectSerializer::serialize(scene, doc) == before);
    changes.clear();
    CHECK(flow_group::paste(*saved, {800, 0}, scene, doc, next).connections == 2);
    CHECK(changes.size() == 1);
    history.commitPending();
    history.undo();
    CHECK(ProjectSerializer::serialize(scene, doc) == before);
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    projection();
    batches();
    qInfo("Connection projection and batch checks passed");
}
