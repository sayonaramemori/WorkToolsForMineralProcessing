#include "app/SceneHistoryTarget.h"
#include "editor/CanvasProperties.h"
#include "editor/FlowsheetScene.h"
#include "persistence/ProjectSerializer.h"

namespace afs {
QByteArray SceneHistoryTarget::capture() const {
    return ProjectSerializer::serialize(m_scene, m_document);
}

bool SceneHistoryTarget::restore(const QByteArray& snapshot, QString* error) {
    return ProjectSerializer::deserialize(m_scene, m_document, snapshot, error);
}

bool SceneHistoryTarget::setUnitName(const QString& id, const QString& name) {
    return CanvasProperties::setUnitName(m_scene, id, name);
}

bool SceneHistoryTarget::applyMovement(const MovementState& state) {
    return m_scene.applyMovement(state);
}

bool SceneHistoryTarget::isUnitRename(const QByteArray& before, const QByteArray& after,
                                      const UnitRename& change) const {
    return ProjectSerializer::isUnitRename(before, after, change.id, change.before, change.after);
}

std::optional<UnitMovement> SceneHistoryTarget::unitMovement(
    const QByteArray& before, const QByteArray& after) const {
    return ProjectSerializer::unitMovement(before, after);
}
} // namespace afs
