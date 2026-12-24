#include "app/SceneHistoryTarget.h"
#include "editor/CanvasProperties.h"
#include "document/FlowsheetDocument.h"
#include "projectio/ProjectCodec.h"
#include "calculation/FlowsheetCalculationService.h"
#include "adapters/CanvasTopologyBuilder.h"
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

std::optional<MeasurementEdit> SceneHistoryTarget::measurementEdit(
    const QByteArray& before, const QByteArray& after) const {
    return ProjectCodec::measurementEdit(before, after);
}

bool SceneHistoryTarget::applyMeasurements(const MeasurementState& state) {
    if (!m_document.restoreMeasurements(state)) return false;
    if (state.calculated)
        m_document.setCalculationResult(FlowsheetCalculationService::calculate(
            CanvasTopologyBuilder::build(m_scene), m_document));
    return true;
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
