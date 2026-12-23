#include "annotations/AnnotationItem.h"
#include "annotations/AnnotationManager.h"
#include "annotations/ResultMetrics.h"
#include "app/CalculationController.h"
#include "app/MainWindow.h"
#include "app/ProjectController.h"
#include "document/FlowsheetDocument.h"
#include "editor/FlowsheetScene.h"
#include "persistence/ProjectSerializer.h"
#include "ui/ResultMetricMenu.h"
#include <QAction>
#include <QApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>

using namespace afs;
#define CHECK(condition) do { if (!(condition)) qFatal("line %d: %s", __LINE__, #condition); } while (false)

static AnnotationItem* leftCard(FlowsheetScene& scene) {
    for (auto* item : scene.items()) {
        auto* card = dynamic_cast<AnnotationItem*>(item);
        if (card && card->record().id == "result:1:left") return card;
    }
    qFatal("Missing left product card");
}

static void checkLegacy(FlowsheetScene& scene, FlowsheetDocument& document,
                        ProjectController& project, const QTemporaryDir& dir) {
    auto root = QJsonDocument::fromJson(ProjectSerializer::serialize(scene, document)).object();
    auto style = root["annotationTextStyle"].toObject();
    for (const auto& definition : resultMetrics) style.remove(definition.key);
    for (const auto* field : {"metricLabelMode", "showProductName", "resultAnnotationsVisible",
                              "massUnit", "showUnitNames"}) style.remove(field);
    root["annotationTextStyle"] = style;
    root["version"] = 23;
    auto scenarios = root["scenarios"].toArray();
    auto first = scenarios.first().toObject();
    first.remove("notes");
    scenarios[0] = first;
    root["scenarios"] = scenarios;
    QFile file(dir.filePath("legacy.json"));
    const auto write = [&] {
        CHECK(file.open(QIODevice::WriteOnly));
        const auto bytes = QJsonDocument(root).toJson();
        CHECK(file.write(bytes) == bytes.size());
        file.close();
    };
    write();
    CHECK(project.open(file.fileName()));
    CHECK(document.annotationTextSettings() == AnnotationTextSettings{});
    CHECK(leftCard(scene)->text().startsWith("质量  30.00 g"));
    const auto before = ProjectSerializer::serialize(scene, document);
    for (const auto& definition : resultMetrics) {
        auto invalid = style;
        invalid.insert(definition.key, "false");
        root["annotationTextStyle"] = invalid;
        write();
        QString error;
        CHECK(!project.open(file.fileName(), &error) && !error.isEmpty());
        CHECK(ProjectSerializer::serialize(scene, document) == before);
    }
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QTemporaryDir dir;
    CHECK(dir.isValid());
    MainWindow window;
    auto* menu = window.findChild<ResultMetricMenu*>();
    auto* project = window.findChild<ProjectController*>();
    auto* scene = window.findChild<FlowsheetScene*>();
    auto* document = window.findChild<FlowsheetDocument*>();
    auto* annotations = window.findChild<AnnotationManager*>();
    auto* calculation = window.findChild<CalculationController*>();
    CHECK(menu && project && scene && document && annotations && calculation);
    document->setComponents({{"cu", "Cu"}, {"zn", "Zn"}});
    const auto observe = [&](const QString& stream, double mass, double grade) {
        document->setDryMass(stream, mass);
        document->setGradePercent(stream, "cu", grade);
        document->setGradePercent(stream, "zn", 2 * grade);
    };
    observe("1:left", 30, 2);
    observe("1:right", 70, 1);
    document->setCalculationResult(calculation->calculate());
    CHECK(document->calculationResult()->fullySolved);
    const auto initial = leftCard(*scene)->text();
    CHECK(initial == "质量  30.00 g\n品位 Cu  2.00 %\n品位 Zn  4.00 %\n产率  30.00 %\n"
                     "回收率 Cu  46.15 %\n回收率 Zn  46.15 %");

    QSignalSpy toggles(menu, &ResultMetricMenu::metricVisibilityChanged);
    QSet<QString> keys;
    QSet<ResultMetric> metrics;
    const auto path = dir.filePath("display.json");
    for (const auto& definition : resultMetrics) {
        CHECK(!keys.contains(definition.key) && !metrics.contains(definition.metric));
        keys.insert(definition.key);
        metrics.insert(definition.metric);
        auto* action = menu->findChild<QAction*>(definition.key);
        CHECK(action && action->isChecked());
        toggles.clear();
        action->trigger();
        CHECK(toggles.count() == 1 && !annotations->isMetricVisible(definition.metric));
        CHECK(!leftCard(*scene)->text().contains(definition.cardLabel));
        const auto hidden = leftCard(*scene)->text();
        CHECK(project->save(path));
        QFile saved(path);
        CHECK(saved.open(QIODevice::ReadOnly));
        const auto style = QJsonDocument::fromJson(saved.readAll()).object()["annotationTextStyle"].toObject();
        CHECK(style.value(definition.key) == QJsonValue(false));
        saved.close();
        action->trigger();
        CHECK(leftCard(*scene)->text() == initial);
        CHECK(project->open(path));
        CHECK(!action->isChecked() && toggles.count() == 2);
        CHECK(leftCard(*scene)->text() == hidden && !project->isDirty());
        action->trigger();
        CHECK(leftCard(*scene)->text() == initial);
    }
    CHECK(keys.size() == 4);
    annotations->setMetricLabelMode(MetricLabelMode::Symbols);
    annotations->setCustomMassUnit("kg/h");
    CHECK(project->save(path) && project->open(path));
    CHECK(leftCard(*scene)->text().startsWith("m  30.00 kg/h\nβ Cu  2.00 %"));
    CHECK(leftCard(*scene)->text().contains("γ  30.00 %\nε Cu  46.15 %"));
    auto result = *document->calculationResult();
    result.components["zn"].relativeToExternalFeed.remove("1:left");
    document->setCalculationResult(result);
    CHECK(leftCard(*scene)->text().endsWith("ε Zn  —"));
    for (const auto& definition : resultMetrics) annotations->setMetricVisible(definition.metric, false);
    CHECK(!leftCard(*scene)->isVisible());
    document->setProductName("1:left", "精矿");
    annotations->setProductNamesVisible(true);
    CHECK(leftCard(*scene)->isVisible() && leftCard(*scene)->text() == "产品  精矿");
    checkLegacy(*scene, *document, *project, dir);
    qInfo("Result metric menu, cards and persistence checks passed");
}
