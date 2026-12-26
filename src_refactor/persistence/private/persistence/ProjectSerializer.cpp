#include "persistence/ProjectSerializer.h"
#include "document/FlowsheetDocument.h"
#include "editor/FlowsheetScene.h"
#include "flowio/ProcessJson.h"
#include "calculation/FlowsheetCalculationService.h"
#include "adapters/CanvasTopologyBuilder.h"
#include "projectio/ProjectCodec.h"
#include <QColor>

#include <QFile>
#include <QSaveFile>

namespace afs {
namespace {

ColorValue legacyColor(const QString& text) { return QColor(text); }

void setError(QString* destination, const QString& message) {
    if (destination) *destination = message;
}


} // namespace

QByteArray ProjectSerializer::serialize(const FlowsheetScene& scene,
                                        const FlowsheetDocument& document) {
    project_serialization::ProjectData data;
    data.design = CanvasTopologyBuilder::capture(scene);
    data.annotations = document.annotationRecords();
    data.productNames = document.productNames();
    data.components = document.components();
    data.annotationTextSettings = document.annotationTextSettings();
    data.exportStreamOrder = document.exportStreamOrder();
    data.currentScenarioIndex = document.currentScenarioIndex();
    data.scenarios = document.scenarios();
    for (const auto& scenario : std::as_const(data.scenarios))
        if (scenario.calculationResult) data.calculatedScenarioIds.insert(scenario.id);
    return ProjectCodec::encode(data);
}

bool ProjectSerializer::isUnitRename(const QByteArray& before, const QByteArray& after,
                                     const QString& id, const QString& oldName, const QString& newName) {
    return ProcessJson::isUnitRename(before, after, id, oldName, newName);
}

std::optional<UnitMovement> ProjectSerializer::unitMovement(
    const QByteArray& before, const QByteArray& after) {
    return ProcessJson::unitMovement(before, after);
}

bool ProjectSerializer::save(const FlowsheetScene& scene, const FlowsheetDocument& document,
                             const QString& filePath, QString* errorMessage) {
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        setError(errorMessage, QString("无法写入项目文件：%1").arg(file.errorString())); return false;
    }
    const auto bytes = serialize(scene, document);
    if (file.write(bytes) != bytes.size() || !file.commit()) {
        setError(errorMessage, QString("保存项目失败：%1").arg(file.errorString())); return false;
    }
    return true;
}

bool ProjectSerializer::load(FlowsheetScene& scene, FlowsheetDocument& document,
                             const QString& filePath, QString* errorMessage) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(errorMessage, QString("无法读取项目文件：%1").arg(file.errorString())); return false;
    }
    if (file.size() > ProjectCodec::MaximumBytes) {
        setError(errorMessage, "项目文件过大"); return false;
    }
    return deserialize(scene, document, file.readAll(), errorMessage);
}

bool ProjectSerializer::deserialize(FlowsheetScene& scene, FlowsheetDocument& document,
                                    const QByteArray& contents, QString* errorMessage) {
    project_serialization::ProjectData data;
    FlowsheetSnapshot snapshot;
    if (!ProjectCodec::decode(contents, data, errorMessage, legacyColor, &snapshot)) return false;

    if (!scene.replaceDesign(data.design, errorMessage)) return false;
    document.replaceProjectData(data.annotations, data.productNames,
                                data.annotationTextSettings, data.exportStreamOrder);
    document.setComponents(data.components);
    document.replaceScenarios(std::move(data.scenarios), data.currentScenarioIndex);
    if (!data.calculatedScenarioIds.isEmpty()) {
        const int requestedScenario = document.currentScenarioIndex();
        for (int index = 0; index < document.scenarios().size(); ++index) {
            if (!data.calculatedScenarioIds.contains(document.scenarios()[index].id)) continue;
            document.setCurrentScenario(index);
            document.setCalculationResult(
                FlowsheetCalculationService::calculate(snapshot, document));
        }
        document.setCurrentScenario(requestedScenario);
    }
    scene.notifyTopologyChanged();
    return true;
}

} // namespace afs
