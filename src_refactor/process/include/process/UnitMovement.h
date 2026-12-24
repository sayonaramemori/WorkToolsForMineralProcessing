#pragma once

#include <QHash>
#include <QPointF>
#include <QString>
#include <QVector>
#include <optional>

namespace afs {
// Absolute scene coordinates. Product routes are local to their source unit.
struct MovementState {
    struct FeedRoute {
        QString feedId, streamId;
        std::optional<double> x, y;
    };
    struct Dimensions {
        double width;
        std::optional<double> diameter, input;
        QHash<QString, double> lengths;
    };
    QHash<QString, Dimensions> sizes;
    QHash<QString, QPointF> positions;
    QHash<QString, double> mergeYs;
    QVector<FeedRoute> feedRoutes;
};

struct UnitMovement {
    MovementState before, after;
};
} // namespace afs
