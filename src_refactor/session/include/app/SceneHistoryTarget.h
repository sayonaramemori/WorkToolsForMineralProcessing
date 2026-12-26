#pragma once

#include "history/HistoryTarget.h"

namespace afs {
class FlowsheetScene;
class FlowsheetDocument;

class SceneHistoryTarget final : public HistoryTarget {
public:
    SceneHistoryTarget(FlowsheetScene& scene, FlowsheetDocument& document)
        : m_scene(scene), m_document(document) {}

    QByteArray capture() const override;
    bool restore(const QByteArray& snapshot, QString* error) override;
    bool setUnitName(const QString& id, const QString& name) override;
    bool applyMovement(const MovementState& state) override;
    std::optional<MeasurementEdit> measurementEdit(const QByteArray& before, const QByteArray& after) const override;
    bool applyMeasurements(const MeasurementState& state) override;
    bool isUnitRename(const QByteArray& before, const QByteArray& after,
                      const UnitRename& change) const override;
    std::optional<UnitMovement> unitMovement(
        const QByteArray& before, const QByteArray& after) const override;

private:
    FlowsheetScene& m_scene;
    FlowsheetDocument& m_document;
};
} // namespace afs
