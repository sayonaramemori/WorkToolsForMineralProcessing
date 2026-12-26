#include "app/MainWindow.h"
#include "adapters/CanvasTopologyBuilder.h"
#include "core/UnitRegistry.h"
#include "document/FlowsheetDocument.h"
#include "editor/FlowsheetScene.h"
#include "graphics/items/FlotationUnitItem.h"
#include "graphics/items/ProductLineItem.h"
#include "calculation/FlowsheetCalculationService.h"
#include "persistence/ProjectSerializer.h"
#include <QAction>
#include <QApplication>
#include <QFile>
#include <QPainter>
#include <QStandardPaths>
#include <QTemporaryDir>
#include "flowio/ProcessJson.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <cmath>

using namespace afs;
#define CHECK(condition) do { if (!(condition)) qFatal("line %d: %s", __LINE__, #condition); } while (false)

// Render just the symbol. A detached line cannot pass this check by drawing
// its own endpoint over a gap between the port and the body.
static void checkSymbol(const UnitDefinition& definition, double width) {
    auto data = definition.create("unit", {});
    data.width = width;
    FlotationUnitItem item(data);
    CHECK(item.boundingRect().contains(item.shape().boundingRect()));
    QImage canvas(800, 600, QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::transparent);
    QPainter painter(&canvas);
    painter.translate(400, 300);
    item.paint(&painter, nullptr, nullptr);
    painter.end();
    const auto ink = [&](QPointF pos) {
        const QPoint center = pos.toPoint() + QPoint(400, 300);
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                if (canvas.pixelColor(center + QPoint(dx, dy)).alpha() > 0) return true;
        return false;
    };
    if (data.kind == UnitKind::Flotation || data.kind == UnitKind::ThreeProductFlotation) {
        CHECK(ink({0, 0}) && ink({0, 14}));
        for (int x = -int(width / 2) + 4; x < width / 2 - 4; ++x)
            CHECK(!ink({double(x), 7}));
    }
    if (data.kind == UnitKind::ThreeProductDemediumScreen) {
        // One deck, two individual hopper bottoms and separate discharge pipes.
        CHECK(ink({-60, -12}) && ink({60, 0}) && !ink({0, 10}));
        CHECK(ink({-30, 22}) && ink({30, 22}) && !ink({0, 22}));
        CHECK(ink({-30, 27}) && ink({30, 27}));
        CHECK(ink({-45, 34}) && !ink({-15, 34}) && ink({15, 34}));
        CHECK(ink({width / 2 - 12, -12}) && !ink({-width / 2 + 12, -12}));
        for (auto* product : item.products()) {
            const double x = product->sourceAnchorScenePosition().x();
            if (product->streamId() == "unit:left") CHECK(x == width / 2);
            if (product->streamId() == "unit:middle") CHECK(x == -width / 2);
            if (product->streamId() == "unit:right") CHECK(x == 0);
        }
    }
    // An open pool receives the feed through its open top.
    if (!isStoragePool(data.kind) || isCylindricalTank(data.kind))
        CHECK(ink(item.inputAnchorScenePosition()));
    for (auto* product : item.products())
        CHECK(ink(product->sourceAnchorScenePosition()));
    if (isDenseMediumCyclone(data.kind)) {
        const double sign = data.kind == UnitKind::MirroredDenseMediumCyclone ? -1 : 1;
        CHECK(ink({-48 * sign, 28}) && ink({35 * sign, -20}));
        CHECK(item.shape().contains({-40 * sign, 23}) && !item.shape().contains({0, 34}));
        CHECK(!item.shape().contains({40 * sign, 23}));
        CHECK(item.products().first()->streamId() == "unit:left");
        CHECK(item.products().last()->streamId() == "unit:right");
        CHECK(item.products().first()->sourceAnchorScenePosition() == QPointF(-width / 2, 46));
        CHECK(item.products().last()->sourceAnchorScenePosition() == QPointF(width / 2, 46));
    }
}

static void checkPreparationUnits(const UnitRegistry& registry) {
    FlowsheetScene scene, restored;
    FlowsheetDocument document, loaded;
    const auto* rolls = registry.find("high-pressure-grinding-rolls");
    const auto* tank = registry.find("agitation-tank");
    CHECK(rolls && tank && tank->kind != UnitKind::MixingTank);
    auto* mill = new FlotationUnitItem(rolls->create("mill", {}));
    auto* mixer = new FlotationUnitItem(tank->create("tank", {0, 420}));
    scene.addItem(mill);
    scene.addItem(mixer);
    for (auto* unit : {mill, mixer}) {
        CHECK(unit->products().size() == 1 && unit->adjustWidth(80));
        CHECK(unit->inputAnchorScenePosition() == unit->mapToScene({0, -90}));
        CHECK(unit->products().first()->sourceAnchorScenePosition() == unit->mapToScene({0, 90}));
    }
    const auto terminals = CanvasTopologyBuilder::build(scene).terminalProducts;
    CHECK(terminals.size() == 2);
    for (const auto& t : terminals)
        CHECK(t.displayName.endsWith(t.streamId == "mill:right" ? "辊磨产品" : "搅拌产品"));
    CHECK(scene.connectProductDirect(mill->products().first(), mixer->inputLine()));
    document.setDryMass("tank:right", 80);
    document.setGradePercent("tank:right", 5);
    const auto data = ProjectSerializer::serialize(scene, document);
    CHECK(ProjectSerializer::deserialize(restored, loaded, data));
    CHECK(ProjectSerializer::serialize(restored, loaded) == data);
    const auto snapshot = CanvasTopologyBuilder::build(restored);
    CHECK(snapshot.terminalProducts.size() == 1 && snapshot.terminalProducts.first().streamId == "tank:right");
    const auto result = FlowsheetCalculationService::calculate(snapshot, loaded);
    CHECK(result.complete && std::abs(result.values.value("mill:feed").dryMass - 80) < 1e-8);
    CHECK(std::abs(result.values.value("mill:feed").componentMass - 4) < 1e-8);
}

static void checkDemediumStreams(const UnitRegistry& registry) {
    for (bool three : {false, true}) {
        const auto* definition = registry.find(three ? "three-product-demedium-screen" : "demedium-screen");
        CHECK(definition);
        FlowsheetScene scene;
        scene.addItem(new FlotationUnitItem(definition->create("screen", {})));
        const auto products = CanvasTopologyBuilder::build(scene).terminalProducts;
        CHECK(products.size() == (three ? 3 : 2));
        CHECK(products.first().streamId == "screen:left");
        CHECK(products.first().displayName.endsWith(" - 脱介产品"));
        if (three) {
            CHECK(products[1].streamId == "screen:middle");
            CHECK(products[1].displayName.endsWith(" - 合格介质产品"));
        }
        CHECK(products.last().streamId == "screen:right");
        CHECK(products.last().displayName.endsWith(" - 稀介质产品"));
    }
}

static void checkDenseCyclones(const UnitRegistry& registry) {
    for (bool mirrored : {false, true}) {
        const auto* definition = registry.find(mirrored ? "dense-medium-cyclone-mirrored"
                                                        : "dense-medium-cyclone");
        CHECK(definition);
        FlowsheetScene scene, restored;
        FlowsheetDocument doc, loaded;
        auto* item = new FlotationUnitItem(definition->create("d", {}));
        scene.addItem(item);
        CHECK(item->adjustWidth(-80));
        const auto snapshot = CanvasTopologyBuilder::build(scene);
        CHECK(snapshot.terminalProducts.size() == 2);
        CHECK(snapshot.terminalProducts[0].displayName.contains(mirrored ? "轻产品" : "重产品"));
        CHECK(snapshot.terminalProducts[1].displayName.contains(mirrored ? "重产品" : "轻产品"));
        auto* target = new FlotationUnitItem(registry.find("media-tank")->create("tank", {0, 400}));
        scene.addItem(target);
        CHECK(scene.connectProductDirect(item->products().at(mirrored ? 1 : 0), target->inputLine()));
        // A mixing tank directly above the cyclone can retain a bend below
        // the inlet. The path must stop at the inlet, without doubling back.
        auto* tank = new FlotationUnitItem(registry.find("mixing-tank")->create("mix", {-90, -164}));
        scene.addItem(tank);
        auto* outlet = tank->products().first();
        CHECK(scene.connectProductDirect(outlet, item->inputLine()));
        outlet->setManualRouteY(130);
        CHECK(outlet->path().elementCount() == 2);
        CHECK(outlet->mapToScene(outlet->path().currentPosition()) == item->inputAnchorScenePosition());
        CHECK(outlet->path().boundingRect().bottom() == 102);
        CHECK(!outlet->shape().contains({90, 125}));
        CHECK(scene.disconnectProduct(outlet));
        tank->setPos(-170, -164);
        CHECK(scene.connectProductDirect(outlet, item->inputLine()));
        outlet->setManualRouteY(60);
        CHECK(outlet->path().elementCount() == 4 && outlet->path().elementAt(1).y == 60);
        CHECK(scene.disconnectProduct(outlet));
        tank->setPos(-90, -164);
        CHECK(scene.connectProductDirect(outlet, item->inputLine()));
        outlet->setManualRouteY(130);
        const auto data = ProjectSerializer::serialize(scene, doc);
        CHECK(ProjectSerializer::deserialize(restored, loaded, data));
        CHECK(ProjectSerializer::serialize(restored, loaded) == data);
        const auto graph = restored.processGraph();
        CHECK(graph.units.first().kind == definition->kind);
        CHECK(graph.connections.first().sourceStreamId == (mirrored ? "d:right" : "d:left"));
    }
}

static void checkHydrocyclone(const UnitRegistry& registry) {
    const auto* definition = registry.find("hydrocyclone");
    CHECK(definition && definition->kind == UnitKind::Hydrocyclone);
    FlowsheetScene scene;
    FlowsheetDocument document;
    auto* unit = new FlotationUnitItem(definition->create("hc", {0, 0}));
    scene.addItem(unit);
    const auto products = unit->products();
    CHECK(products.size() == 2);
    CHECK(unit->inputAnchorScenePosition() == QPointF(0, -72));
    CHECK(unit->boundingRect().contains(unit->shape().boundingRect()));
    CHECK(unit->shape().contains({0, 30}) && !unit->shape().contains({24, 30}));
    CHECK(unit->shape().contains({52, -60}) && unit->shape().contains({-90, -48}));
    QImage image(600, 660, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    scene.render(&painter, image.rect(), {-150, -160, 300, 330});
    painter.end();
    const auto ink = [&](int x, int y) { return image.pixelColor(300 + 2*x, 320 + 2*y).alpha() > 0; };
    CHECK(ink(-26, -12) && ink(26, -6) && ink(12, 30) && ink(0, 56));
    CHECK(ink(-90, -48) && ink(56, -30) && ink(90, 64));
    CHECK(!ink(24, 30) && !ink(0, 28));
    CHECK(unit->adjustWidth(-80));
    for (int i = 0; i < 2; ++i) {
        const QPointF anchor(i ? 80 : -80, 72);
        CHECK(products[i]->sourceAnchorScenePosition() == anchor);
        CHECK(products[i]->path().pointAtPercent(0) == anchor);
        CHECK(unit->shape().contains(anchor));
    }
    const auto snapshot = CanvasTopologyBuilder::build(scene);
    CHECK(snapshot.terminalProducts.size() == 2);
    CHECK(snapshot.terminalProducts[0].displayName.contains("溢流"));
    CHECK(snapshot.terminalProducts[1].displayName.contains("沉砂"));
    document.setDryMass("hc:left", 60);
    document.setGradePercent("hc:left", 2);
    document.setDryMass("hc:right", 40);
    document.setGradePercent("hc:right", 7);
    const auto result = FlowsheetCalculationService::calculate(snapshot, document);
    CHECK(result.complete && std::abs(result.values.value("hc:feed").dryMass - 100) < 1e-8);
    CHECK(std::abs(result.values.value("hc:feed").componentMass - 4) < 1e-8);
    auto* mill = new FlotationUnitItem(registry.find("ball-mill")->create("mill", {80, 280}));
    scene.addItem(mill);
    CHECK(scene.connectProductDirect(products[1], mill->inputLine()));
    const auto data = ProjectSerializer::serialize(scene, document);
    FlowsheetScene restored;
    FlowsheetDocument loaded;
    CHECK(ProjectSerializer::deserialize(restored, loaded, data));
    CHECK(ProjectSerializer::serialize(restored, loaded) == data);
    const auto connections = restored.processGraph().connections;
    CHECK(connections.size() == 1 && connections.first().sourceStreamId == "hc:right");
}

int main(int argc, char** argv) {
    QTemporaryDir sandbox;
    CHECK(sandbox.isValid());
    qputenv("XDG_CONFIG_HOME", sandbox.path().toUtf8());
    qputenv("XDG_DATA_HOME", sandbox.path().toUtf8());
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName("EquipmentTest-" + QDir(sandbox.path()).dirName());
    UnitRegistry registry;
    checkPreparationUnits(registry);
    checkDemediumStreams(registry);
    checkDenseCyclones(registry);
    checkHydrocyclone(registry);
    CHECK(registry.definitions().size() == 26);
    for (const auto& d : registry.definitions()) {
        for (double width : {160.0, d.width, 720.0}) checkSymbol(d, width);
        CHECK(!d.id.isEmpty() && !d.name.isEmpty());
        CHECK(unitKindKey(d.kind) == d.id && unitKindFromKey(d.id) == d.kind);
        FlotationUnitItem item(d.create("sample", {}));
        CHECK(item.products().size() == (isTerminalStoragePool(d.kind) ? 0 :
             isNonSeparatingUnit(d.kind) ? 1 : hasMiddleProduct(d.kind) ? 3 : 2));
    }
    QFile sample("examples/custom-screen.json");
    CHECK(sample.open(QIODevice::ReadOnly));
    const auto bytes = sample.readAll();
    QString error;
    for (const auto& field : {"outputs", "symbol", "balanceModel", "id", "defaultWidth"}) {
        auto invalid = QJsonDocument::fromJson(bytes).object();
        invalid[field] = field == QString("id") ? QJsonValue("flotation") : QJsonValue(4);
        CHECK(!registry.registerJson(QJsonDocument(invalid).toJson(), error));
        CHECK(!error.isEmpty() && registry.definitions().size() == 26);
    }
    CHECK(registry.registerJson(bytes, error));
    CHECK(!registry.registerJson(bytes, error));
    const auto* definition = registry.find("fine-screen");
    CHECK(definition && definition->kind == UnitKind::ThreeProductScreening);
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/equipment";
    CHECK(QDir().mkpath(dir));
    QFile config(dir + "/sample.json");
    CHECK(config.open(QIODevice::WriteOnly));
    CHECK(config.write(bytes) == bytes.size());
    config.close();
    MainWindow window;
    auto* action = window.findChild<QAction*>("add-fine-screen");
    CHECK(action);
    action->trigger();
    auto* active = window.findChild<FlowsheetScene*>();
    CHECK(active);
    bool added = false;
    for (auto* item : active->items()) {
        auto* unit = dynamic_cast<FlotationUnitItem*>(item);
        if (unit && unit->unit().definitionId == "fine-screen")
            added = unit->products().size() == 3 && unit->unit().width == 320;
    }
    CHECK(added && config.remove());
    for (const auto& id : {"high-pressure-grinding-rolls", "agitation-tank"}) {
        auto* insert = window.findChild<QAction*>("add-" + QString(id));
        CHECK(insert);
        insert->trigger();
        bool found = false;
        for (auto* item : active->items())
            if (auto* unit = dynamic_cast<FlotationUnitItem*>(item))
                found |= unit->unit().kind == registry.find(id)->kind;
        CHECK(found);
    }
    auto* cycloneAction = window.findChild<QAction*>("add-hydrocyclone");
    CHECK(cycloneAction);
    cycloneAction->trigger();
    bool foundCyclone = false;
    for (auto* item : active->items())
        if (auto* unit = dynamic_cast<FlotationUnitItem*>(item))
            foundCyclone |= unit->unit().kind == UnitKind::Hydrocyclone;
    CHECK(foundCyclone);
    auto* mirror = window.findChild<QAction*>("add-dense-medium-cyclone-mirrored");
    CHECK(mirror);
    mirror->trigger();
    bool foundMirror = false;
    for (auto* item : active->items())
        if (auto* unit = dynamic_cast<FlotationUnitItem*>(item))
            foundMirror |= unit->unit().kind == UnitKind::MirroredDenseMediumCyclone;
    CHECK(foundMirror);
    FlowsheetScene scene, restored;
    FlowsheetDocument document, loaded;
    scene.addItem(new FlotationUnitItem(definition->create("1", {40, 20})));
    const auto json = ProjectSerializer::serialize(scene, document);
    CHECK(ProjectSerializer::deserialize(restored, loaded, json, &error));
    CHECK(ProjectSerializer::serialize(restored, loaded) == json && json.contains("fine-screen"));
    const auto snapshot = CanvasTopologyBuilder::build(restored);
    CHECK(snapshot.terminalProducts.size() == 3);
    for (const auto& output : snapshot.terminalProducts) {
        loaded.setDryMass(output.streamId, 10);
        loaded.setGradePercent(output.streamId, 2);
    }
    const auto result = FlowsheetCalculationService::calculate(snapshot, loaded);
    CHECK(result.complete && std::abs(result.values.value("1:feed").dryMass - 30) < 1e-8);
    const auto before = ProjectSerializer::serialize(restored, loaded);
    auto damaged = QJsonDocument::fromJson(before).object();
    damaged["connections"] = QJsonArray{QJsonObject{{"source", "1:left"}, {"targetUnit", "missing"}}};
    CHECK(!ProjectSerializer::deserialize(restored, loaded, QJsonDocument(damaged).toJson(), &error));
    CHECK(ProjectSerializer::serialize(restored, loaded) == before);
    for (int i = 1; i < argc; ++i) {
        QFile file(QString::fromLocal8Bit(argv[i]));
        CHECK(file.open(QIODevice::ReadOnly));
        const auto bytes = file.readAll();
        ProcessDesign original;
        FlowsheetSnapshot expected;
        CHECK(ProcessJson::read(QJsonDocument::fromJson(bytes).object(), original, &error, &expected));
        CHECK(ProjectSerializer::deserialize(restored, loaded, bytes, &error));
        const auto actual = CanvasTopologyBuilder::build(restored);
        CHECK(expected.reportStreams == actual.reportStreams);
        CHECK(expected.graph.streamIds() == actual.graph.streamIds());
        for (const auto& id : expected.graph.streamIds()) {
            CHECK(expected.graph.stream(id)->source == actual.graph.stream(id)->source);
            CHECK(expected.graph.stream(id)->target == actual.graph.stream(id)->target);
        }
        const auto captured = CanvasTopologyBuilder::capture(restored);
        CHECK(original.layout.units.size() == captured.layout.units.size());
        for (const auto& unit : original.graph.units) {
            const auto a = original.layout.units.value(unit.id);
            const auto b = captured.layout.units.value(unit.id);
            CHECK(a.position == b.position && a.width == b.width && a.bodyHeight == b.bodyHeight);
            CHECK(a.terminalLengths == b.terminalLengths && a.inputLength == b.inputLength);
        }
        CHECK(original.layout.mergeYs == captured.layout.mergeYs);
        CHECK(original.layout.routes.size() == captured.layout.routes.size());
        for (auto it = original.layout.routes.cbegin(); it != original.layout.routes.cend(); ++it) {
            const auto route = captured.layout.routes.value(it.key());
            CHECK(it->x == route.x && it->y == route.y);
        }
    }
    qInfo("Equipment checks passed");
}
