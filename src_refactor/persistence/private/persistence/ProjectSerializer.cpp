#include "persistence/ProjectSerializer.h"
#include "document/FlowsheetDocument.h"
#include "editor/FlowsheetScene.h"
#include "calculation/FlowsheetCalculationService.h"
#include "persistence/ProjectJsonReader.h"
#include "persistence/ProjectJsonWriter.h"
#include "persistence/ProjectSerializationData.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

namespace afs {
namespace {

constexpr qint64 kMaximumProjectBytes = 64 * 1024 * 1024;

void setError(QString* destination, const QString& message) {
    if (destination) *destination = message;
}


} // namespace

QByteArray ProjectSerializer::serialize(const FlowsheetScene& scene,
                                        const FlowsheetDocument& document) {
    return ProjectJsonWriter::serialize(scene, document);
}

bool ProjectSerializer::isUnitRename(const QByteArray& before, const QByteArray& after,
                                     const QString& id, const QString& oldName, const QString& newName) {
    auto root = QJsonDocument::fromJson(before).object();
    auto units = root.value("units").toArray();
    for (qsizetype i = 0; i < units.size(); ++i) {
        auto unit = units.at(i).toObject();
        if (unit.value("id").toString() != id) continue;
        if (unit.value("displayName").toString() != oldName) return false;
        if (newName.isEmpty()) unit.remove("displayName");
        else unit.insert("displayName", newName);
        units.replace(i, unit);
        root.insert("units", units);
        return QJsonDocument(root).toJson(QJsonDocument::Compact) == after;
    }
    return false;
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
    if (file.size() > kMaximumProjectBytes) {
        setError(errorMessage, "项目文件过大"); return false;
    }
    return deserialize(scene, document, file.readAll(), errorMessage);
}

bool ProjectSerializer::deserialize(FlowsheetScene& scene, FlowsheetDocument& document,
                                    const QByteArray& contents, QString* errorMessage) {
    if (contents.size() > kMaximumProjectBytes) {
        setError(errorMessage, "项目快照过大"); return false;
    }
    project_serialization::ProjectData data;
    if (!ProjectJsonReader::parse(contents, data, errorMessage)) return false;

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
                FlowsheetCalculationService::calculate(data.snapshot, document));
        }
        document.setCurrentScenario(requestedScenario);
    }
    scene.notifyTopologyChanged();
    return true;
}

} // namespace afs
