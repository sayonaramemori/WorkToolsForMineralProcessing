#include "app/MainWindow.h"
#include "adapters/CanvasTopologyBuilder.h"
#include "core/UnitRegistry.h"
#include "document/FlowsheetDocument.h"
#include "editor/FlowsheetScene.h"
#include "graphics/items/FlotationUnitItem.h"
#include "services/FlowsheetCalculationService.h"
#include "services/ProjectSerializer.h"
#include <QAction>
#include <QApplication>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QJsonDocument>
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
    for (int i = 1; i < argc; ++i)
        CHECK(ProjectSerializer::load(restored, loaded, QString::fromLocal8Bit(argv[i]), &error));
    qInfo("Equipment checks passed");
}
