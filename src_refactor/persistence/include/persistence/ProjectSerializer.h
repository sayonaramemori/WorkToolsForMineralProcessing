#pragma once

#include "process/UnitMovement.h"
#include <QByteArray>
#include <QString>

namespace afs {

class FlowsheetDocument;
class FlowsheetScene;

class ProjectSerializer final {
public:
    ProjectSerializer() = delete;

    static bool save(const FlowsheetScene& scene, const FlowsheetDocument& document,
                     const QString& filePath, QString* errorMessage = nullptr);
    [[nodiscard]] static QByteArray serialize(
        const FlowsheetScene& scene, const FlowsheetDocument& document);
    // Accept local history only if the complete serialized difference is a rename.
    static bool isUnitRename(const QByteArray& before, const QByteArray& after,
                             const QString& id, const QString& oldName, const QString& newName);
    static std::optional<UnitMovement> unitMovement(
        const QByteArray& before, const QByteArray& after);
    static bool load(FlowsheetScene& scene, FlowsheetDocument& document,
                     const QString& filePath, QString* errorMessage = nullptr);
    static bool deserialize(FlowsheetScene& scene, FlowsheetDocument& document,
                            const QByteArray& contents, QString* errorMessage = nullptr);
};

} // namespace afs
