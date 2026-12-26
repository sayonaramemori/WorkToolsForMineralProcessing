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
#include "graphics/items/MergeJunctionItem.h"
#include "editor/CanvasProperties.h"
#include <QGraphicsSceneMouseEvent>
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

static void dragHandle(FlowsheetScene& scene, FeedJunctionItem* feed, QPointF from, QPointF to) {
    CHECK(feed->shape().contains(feed->mapFromScene(from)));
    for (auto type : {QEvent::GraphicsSceneMousePress, QEvent::GraphicsSceneMouseMove,
                      QEvent::GraphicsSceneMouseRelease}) {
        QGraphicsSceneMouseEvent event(type);
        const auto point = type == QEvent::GraphicsSceneMousePress ? from : to;
        event.setScenePos(point);
        event.setPos(feed->mapFromScene(point));
        if (type != QEvent::GraphicsSceneMouseMove) event.setButton(Qt::LeftButton);
        if (type != QEvent::GraphicsSceneMouseRelease) event.setButtons(Qt::LeftButton);
        CHECK(scene.sendEvent(feed, &event));
    }
}

static void independentRoutes(bool merged) {
    FlowsheetScene scene;
    FlowsheetDocument doc;
    auto* a = add(scene, "1", 0);
    auto* b = add(scene, "2", 600);
    auto* c = add(scene, "3", 0);
    a->setPos(800, 0);
    c->setPos(450, 0);
    auto* line = a->products().first();
    QString main = line->streamId();
    if (merged) {
        auto* merge = scene.mergeProducts(line, c->products().last(), "M");
        CHECK(merge && scene.connectMergeDirect(merge, b->inputLine()));
        main = merge->outputStreamId();
    } else {
        CHECK(scene.connectProductDirect(line, b->inputLine()));
        line->setManualRouteY(120);
    }
    auto* feed = scene.connectRecycle(c->products().first(), b->inputLine());
    CHECK(feed && feed->processStreamId() == main);
    const auto other = c->products().first()->streamId();
    const auto junction = feed->junctionPosition();
    const auto initial = feed->routeCorner(main);
    CHECK(initial.y() == junction.y());
    CHECK(feed->streamAtScenePosition(feed->processAnnotationAnchor()) == main);
    CHECK(feed->streamAtScenePosition(junction).isEmpty());
    SceneHistoryTarget target(scene, doc);
    ProjectUndoManager history(target, {}, {});
    QObject::connect(&scene, &FlowsheetScene::geometryChanged, &history, [&] { history.scheduleCheckpoint(); });
    history.initialize();
    const auto snapshot = [&] { return ProjectSerializer::serialize(scene, doc); };
    const auto before = snapshot();
    CHECK(!before.contains("processRoute"));
    dragHandle(scene, feed, feed->processAnnotationAnchor(), {710, 300});
    CHECK(feed->selectedSourceStreamId() == main);
    CHECK(feed->manualRouteXs().value(main) == 710 && feed->manualRouteYs().isEmpty());
    dragHandle(scene, feed, (feed->routeCorner(main) + junction) / 2, {405, 470});
    CHECK(feed->routeCorner(main) == QPointF(710, 470));
    CHECK(feed->streamAtScenePosition({400, 470}) == main);
    CHECK(feed->streamAtScenePosition({400, junction.y()}).isEmpty());
    const auto state = CanvasProperties::describe(scene);
    CHECK(state.activeBranch == main && state.branches.size() == 2);
    dragHandle(scene, feed, feed->sourceAnnotationAnchor(other), {-70, 310});
    CHECK(feed->selectedSourceStreamId() == other);
    CHECK(CanvasProperties::apply(scene, state.objectKey, "feedY", 400));
    CHECK(feed->routeCorner(other) == QPointF(-70, 400));
    CHECK(feed->routeCorner(main) == QPointF(710, 470));
    CHECK(CanvasProperties::selectBranch(scene, state.objectKey, main));
    CHECK(CanvasProperties::resetRoutes(scene, state.objectKey));
    CHECK(feed->routeCorner(main) == initial && feed->routeCorner(other) == QPointF(-70, 400));
    CHECK(CanvasProperties::apply(scene, state.objectKey, "routeX", 710));
    CHECK(CanvasProperties::apply(scene, state.objectKey, "feedY", 470));
    history.commitPending();
    const auto after = snapshot();
    CHECK(after.contains("processRouteX") && after.contains("processRouteY"));
    scene.clearSelection();
    for (auto* unit : {a, b, c}) unit->setSelected(true);
    flow_group::Snapshot group;
    CHECK(flow_group::capture(scene, doc, group).feeds == 1);
    FlowsheetScene copy;
    FlowsheetDocument cloned;
    int counter = 0;
    CHECK(flow_group::paste(group, {100, 90}, copy, cloned,
                            [&] { return QString::number(++counter); }).feeds == 1);
    const auto copied = copy.processGraph().feedJunctions.first();
    for (auto* item : copy.items())
        if (auto* f = dynamic_cast<FeedJunctionItem*>(item)) {
            CHECK(f->routeCorner(copied.processStream) == QPointF(810, 560));
            CHECK(f->routeCorner(copied.additionalStreams.first()) == QPointF(30, 490));
        }
    history.undo();
    CHECK(snapshot() == before);
    history.redo();
    CHECK(snapshot() == after);
    auto damaged = after;
    damaged.replace("\"processRouteX\":710", "\"processRouteX\":false");
    CHECK(!ProjectSerializer::deserialize(scene, doc, damaged) && snapshot() == after);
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
    feed->setManualRouteY("A:left", 150);
    CHECK(feed->selectSourceStream("A:left"));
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
    CHECK(feed->selectedSourceStreamId().isEmpty() && feed->manualRouteYs().isEmpty());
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
    independentRoutes(false);
    independentRoutes(true);
    projection();
    batches();
    qInfo("Connection projection and batch checks passed");
}
