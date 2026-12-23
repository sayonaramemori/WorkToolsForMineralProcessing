#include <QColor>
#include "flowio/ProcessJson.h"
#include "adapters/CanvasTopologyBuilder.h"
#include "services/ProjectJsonWriter.h"
#include "services/ProjectFormat.h"
#include "annotations/AnnotationTypes.h"
#include "document/FlowsheetDocument.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>

namespace afs {
namespace {
QJsonObject annotationObject(const AnnotationRecord& value) {
    return QJsonObject{{"id", value.id},
            {"kind", static_cast<int>(value.kind)}, {"style", static_cast<int>(value.style)},
            {"ownerKind", static_cast<int>(value.ownerKind)}, {"ownerId", value.ownerId},
            {"offsetX", value.manualOffset.x()}, {"offsetY", value.manualOffset.y()},
            {"manuallyPlaced", value.manuallyPlaced}, {"visible", value.visible},
            {"text", value.text}, {"dosage", value.dosage},
            {"dosageUnit", value.dosageUnit}, {"note", value.note},
            {"noteFontFamily", value.noteFontFamily},
            {"notePointSize", value.notePointSize}, {"noteBold", value.noteBold},
            {"noteBorderVisible", value.noteBorderVisible},
            {"noteColor", value.noteColor.isValid()
                ? QColor::fromRgba(*value.noteColor.argb).name(QColor::HexArgb) : QString{}}};
}

QJsonObject measurementObject(const QString& streamId, const StreamMeasurement& value) {
    QJsonObject object{{"streamId", streamId}};
    object.insert("dryMass", value.dryMass ? QJsonValue(*value.dryMass) : QJsonValue::Null);
    object.insert("dryMassSharePercent", value.dryMassSharePercent ? QJsonValue(*value.dryMassSharePercent) : QJsonValue::Null);
    object.insert("dryMassStdDev", value.dryMassStdDev ? QJsonValue(*value.dryMassStdDev) : QJsonValue::Null);
    QJsonObject grades;
    for (auto it = value.components.cbegin(); it != value.components.cend(); ++it)
        if (it->gradePercent) grades.insert(it.key(), *it->gradePercent);
    object.insert("gradePercents", grades);
    QJsonObject gradeStdDevs;
    for (auto it = value.components.cbegin(); it != value.components.cend(); ++it)
        if (it->gradeStdDev) gradeStdDevs.insert(it.key(), *it->gradeStdDev);
    object.insert("gradeStdDevs", gradeStdDevs);
    QJsonObject shares;
    for (auto it = value.components.cbegin(); it != value.components.cend(); ++it)
        if (it->sharePercent) shares.insert(it.key(), *it->sharePercent);
    object.insert("componentSharePercents", shares);
    return object;
}
}

QByteArray ProjectJsonWriter::serialize(const FlowsheetScene& scene,
                                        const FlowsheetDocument& document) {
    QJsonArray annotationArray;
    QStringList annotationIds = document.annotationRecords().keys();
    std::sort(annotationIds.begin(), annotationIds.end());
    for (const auto& id : annotationIds) {
        const auto value = document.annotationRecords().value(id);
        if (value.kind == AnnotationKind::Reagent || value.kind == AnnotationKind::UserNote) continue;
        annotationArray.append(annotationObject(value));
    }
    QJsonArray scenarioArray;
    for (const auto& scenario : document.scenarios()) {
        QJsonArray scenarioMeasurements;
        QStringList ids = scenario.measurements.keys(); std::sort(ids.begin(), ids.end());
        for (const auto& id : ids)
            scenarioMeasurements.append(measurementObject(id, scenario.measurements.value(id)));
        QJsonArray notes;
        QStringList noteIds = scenario.noteAnnotations.keys();
        std::sort(noteIds.begin(), noteIds.end());
        for (const auto& id : noteIds)
            notes.append(annotationObject(scenario.noteAnnotations.value(id)));
        QJsonArray reagents;
        QStringList reagentIds = scenario.reagentAnnotations.keys();
        std::sort(reagentIds.begin(), reagentIds.end());
        for (const auto& id : reagentIds) {
            const auto& record = scenario.reagentAnnotations[id];
            reagents.append(QJsonObject{{"id", record.id}, {"ownerId", record.ownerId},
                {"text", record.text}, {"dosage", record.dosage},
                {"unit", record.dosageUnit}, {"note", record.note},
                {"offsetY", record.manualOffset.y()},
                {"manuallyPlaced", record.manuallyPlaced}});
        }
        scenarioArray.append(QJsonObject{{"id", scenario.id}, {"name", scenario.name},
            {"calculationMode", scenario.calculationMode == CalculationMode::DataReconciliation
                ? "reconciliation" : "strict"},
            {"calculated", scenario.calculationResult.has_value()},
            {"measurements", scenarioMeasurements}, {"reagents", reagents}, {"notes", notes}});
    }
    QJsonArray productNameArray;
    QStringList namedStreamIds = document.productNames().keys();
    std::sort(namedStreamIds.begin(), namedStreamIds.end());
    for (const auto& id : namedStreamIds)
        productNameArray.append(QJsonObject{{"streamId", id},
                                            {"name", document.productNames().value(id)}});
    const auto& textSettings = document.annotationTextSettings();
    QJsonArray componentArray;
    for (const auto& component : document.components())
        componentArray.append(QJsonObject{{"id", component.id}, {"name", component.name}});
    QJsonArray exportOrderArray;
    for (const auto& streamId : document.exportStreamOrder()) exportOrderArray.append(streamId);
    const QJsonObject annotationTextStyleObject{
        {"pointSize", textSettings.pointSize}, {"bold", textSettings.bold},
        {"color", textSettings.color.isValid() ? QColor::fromRgba(*textSettings.color.argb).name(QColor::HexArgb)
                                                 : QString()},
        {"massUnit", textSettings.massUnit == MassUnit::Custom
             ? textSettings.customMassUnit : massUnitSymbol(textSettings.massUnit)},
        {"resultAnnotationsVisible", textSettings.resultAnnotationsVisible},
        {"showDryMass", textSettings.showDryMass}, {"showGrade", textSettings.showGrade},
        {"showOverallYield", textSettings.showOverallYield},
        {"showOverallRecovery", textSettings.showOverallRecovery},
        {"showUnitNames", textSettings.showUnitNames},
        {"showProductName", textSettings.showProductName},
        {"metricLabelMode", textSettings.metricLabelMode == MetricLabelMode::Symbols
             ? "symbols" : "chinese"}};
    QJsonObject root{{"format", "AutoFlotationSheet"}, {"version", project_serialization::FormatVersion},
        {"productNames", productNameArray},
        {"components", componentArray},
        {"exportStreamOrder", exportOrderArray},
        {"annotationTextStyle", annotationTextStyleObject},
        {"scenarios", scenarioArray}, {"currentScenario", document.currentScenarioIndex()},
        {"annotations", annotationArray}};

    ProcessJson::write(CanvasTopologyBuilder::capture(scene), root);
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

} // namespace afs
