#include "app/MainWindow.h"
#include "adapters/CanvasTopologyBuilder.h"
#include "core/UnitRegistry.h"
#include "document/FlowsheetDocument.h"
#include "editor/FlowsheetScene.h"
#include "graphics/items/FlotationUnitItem.h"
#include "calculation/FlowsheetCalculationService.h"
#include "persistence/ProjectSerializer.h"
#include <QAction>
#include <QApplication>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include "flowio/ProcessJson.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <cmath>

using namespace afs;
#define CHECK(condition) do { if (!(condition)) qFatal("line %d: %s", __LINE__, #condition); } while (false)

int main(int argc, char** argv) {
    QTemporaryDir sandbox;
    CHECK(sandbox.isValid());
    qputenv("XDG_CONFIG_HOME", sandbox.path().toUtf8());
    qputenv("XDG_DATA_HOME", sandbox.path().toUtf8());
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName("EquipmentTest-" + QDir(sandbox.path()).dirName());
    UnitRegistry registry;
    CHECK(registry.definitions().size() == 22);
    for (const auto& d : registry.definitions()) {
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
        CHECK(!error.isEmpty() && registry.definitions().size() == 22);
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
