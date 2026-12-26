#pragma once
#include <QPointF>
#include <QString>
#include <optional>

namespace afs {
struct AddUnitCommand {
    QString definitionId;
    QString instanceId;
    QPointF position;
    std::optional<double> leftSplitPercent;
};
} // namespace afs
