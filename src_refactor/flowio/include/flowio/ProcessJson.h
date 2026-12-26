#pragma once
#include "process/ProcessGraph.h"
#include "process/UnitMovement.h"
#include <QJsonObject>

namespace afs {
// Read only the flow section. Scenario measurements and annotations belong
// to the project codec and are deliberately not needed to validate wiring.
class ProcessJson {
public:
    static bool read(const QJsonObject& root, ProcessDesign& result, QString* error = nullptr,
                     FlowsheetSnapshot* validated = nullptr);
    // Compare canonical serialized states. Reject changes outside the flow
    // section without interpreting measurements or other project fields.
    static std::optional<UnitMovement> unitMovement(
        const QByteArray& before, const QByteArray& after);
    static bool isUnitRename(const QByteArray& before, const QByteArray& after,
                             const QString& id, const QString& oldName, const QString& newName);
    static void write(const ProcessDesign& design, QJsonObject& root);
};
} // namespace afs
