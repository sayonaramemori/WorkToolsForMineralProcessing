#pragma once

#include "process/UnitMovement.h"
#include "process/UnitRename.h"
#include "document/MeasurementEdit.h"
#include <QByteArray>

namespace afs {

// Snapshots are opaque to the history stack. The target owns their format and
// decides whether an edit can be replayed without restoring the entire state.
class HistoryTarget {
public:
    virtual ~HistoryTarget() = default;
    virtual QByteArray capture() const = 0;
    virtual bool restore(const QByteArray& snapshot, QString* error) = 0;
    virtual bool setUnitName(const QString& id, const QString& name) = 0;
    virtual bool applyMovement(const MovementState& state) = 0;
    virtual std::optional<MeasurementEdit> measurementEdit(const QByteArray&, const QByteArray&) const {
        return std::nullopt;
    }
    virtual bool applyMeasurements(const MeasurementState&) { return false; }
    virtual bool isUnitRename(const QByteArray& before, const QByteArray& after,
                              const UnitRename& change) const = 0;
    virtual std::optional<UnitMovement> unitMovement(
        const QByteArray& before, const QByteArray& after) const = 0;
};

} // namespace afs
