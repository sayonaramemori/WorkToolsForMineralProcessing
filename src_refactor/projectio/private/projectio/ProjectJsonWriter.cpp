#include "flowio/ProcessJson.h"
#include "projectio/ProjectCodec.h"
#include "flowio/ProjectFormat.h"
#include "annotations/ResultMetrics.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>

namespace afs {
namespace {
QString colorString(ColorValue color) {
    return color.argb ? QStringLiteral("#%1").arg(*color.argb, 8, 16, QLatin1Char('0')) : QString{};
}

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
            {"noteColor", colorString(value.noteColor)}};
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

QByteArray ProjectCodec::encode(const project_serialization::ProjectData& data) {
    QJsonArray annotationArray;
    QStringList annotationIds = data.annotations.keys();
    std::sort(annotationIds.begin(), annotationIds.end());
    for (const auto& id : annotationIds) {
        const auto value = data.annotations.value(id);
        if (value.kind == AnnotationKind::Reagent || value.kind == AnnotationKind::UserNote) continue;
        annotationArray.append(annotationObject(value));
    }
    QJsonArray scenarioArray;
    for (const auto& scenario : data.scenarios) {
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
            {"calculated", data.calculatedScenarioIds.contains(scenario.id)},
            {"measurements", scenarioMeasurements}, {"reagents", reagents}, {"notes", notes}});
    }
    QJsonArray productNameArray;
    QStringList namedStreamIds = data.productNames.keys();
    std::sort(namedStreamIds.begin(), namedStreamIds.end());
    for (const auto& id : namedStreamIds)
        productNameArray.append(QJsonObject{{"streamId", id},
                                            {"name", data.productNames.value(id)}});
    const auto& textSettings = data.annotationTextSettings;
    QJsonArray componentArray;
    for (const auto& component : data.components)
        componentArray.append(QJsonObject{{"id", component.id}, {"name", component.name}});
    QJsonArray exportOrderArray;
    for (const auto& streamId : data.exportStreamOrder) exportOrderArray.append(streamId);
    QJsonObject annotationTextStyleObject{
        {"pointSize", textSettings.pointSize}, {"bold", textSettings.bold},
        {"color", colorString(textSettings.color)},
        {"massUnit", textSettings.massUnit == MassUnit::Custom
             ? textSettings.customMassUnit : massUnitSymbol(textSettings.massUnit)},
        {"resultAnnotationsVisible", textSettings.resultAnnotationsVisible},
        {"showUnitNames", textSettings.showUnitNames},
        {"showProductName", textSettings.showProductName},
        {"metricLabelMode", textSettings.metricLabelMode == MetricLabelMode::Symbols
             ? "symbols" : "chinese"}};
    for (const auto& definition : resultMetrics)
        annotationTextStyleObject.insert(QString::fromUtf8(definition.key), definition.visible(textSettings));
    QJsonObject root{{"format", "AutoFlotationSheet"}, {"version", project_serialization::FormatVersion},
        {"productNames", productNameArray},
        {"components", componentArray},
        {"exportStreamOrder", exportOrderArray},
        {"annotationTextStyle", annotationTextStyleObject},
        {"scenarios", scenarioArray}, {"currentScenario", data.currentScenarioIndex},
        {"annotations", annotationArray}};

    ProcessJson::write(data.design, root);
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

} // namespace afs
