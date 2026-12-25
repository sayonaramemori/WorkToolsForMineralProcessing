#pragma once

#include <QPainterPath>
#include <QPainterPathStroker>
#include <QTransform>

namespace afs::HydrocycloneGeometry {
inline constexpr double FeedY = -72;
inline constexpr double OutletY = 72;
inline constexpr double Bend = 8;

// Keep the vessel proportions fixed when changing the outlet spacing.
inline QPainterPath vessel() {
    QPainterPath path({-6, -40});
    path.lineTo(6, -40);
    path.lineTo(6, -28);
    path.lineTo(26, -28);
    path.lineTo(26, -20);
    path.lineTo(38, -20);
    path.lineTo(38, -10);
    path.lineTo(26, -10);
    path.lineTo(26, 0);
    path.lineTo(5, 45);
    path.lineTo(5, 56);
    path.lineTo(-5, 56);
    path.lineTo(-5, 45);
    path.lineTo(-26, 0);
    path.lineTo(-26, -28);
    path.lineTo(-6, -28);
    path.closeSubpath();
    return path;
}

inline QPainterPath pipes(double width) {
    const double half = width / 2;
    QPainterPath path({0, FeedY});
    const double inlet = FeedY + Bend;
    path.quadTo(0, inlet, Bend, inlet);
    path.lineTo(48, inlet);
    path.quadTo(56, inlet, 56, inlet + Bend);
    path.lineTo(56, -23);
    path.quadTo(56, -15, 48, -15);
    path.lineTo(38, -15);
    path.moveTo(0, -40);
    path.quadTo(0, -48, -8, -48);
    path.lineTo(-half + 8, -48);
    path.quadTo(-half, -48, -half, -40);
    path.lineTo(-half, OutletY);
    path.moveTo(0, 56);
    const double base = OutletY - Bend;
    path.quadTo(0, base, Bend, base);
    path.lineTo(half - Bend, base);
    path.quadTo(half, base, half, OutletY);
    return path;
}

// Mirror the inlet before inclining the barrel so that the heavy product
// leaves at lower left and the light product leaves at upper right.
inline QTransform orientation(bool dense) {
    QTransform transform;
    if (dense) transform.rotate(60).scale(-1, 1);
    return transform;
}

inline constexpr double DenseFeedY = -62;
inline constexpr double DenseOutletY = 46;

inline QPainterPath densePipes(double width) {
    const auto transform = orientation(true);
    const auto point = [&](double x, double y) { return transform.map(QPointF(x, y)); };
    const double half = width / 2;
    QPainterPath path({0, DenseFeedY});
    path.cubicTo({0, DenseFeedY + 12}, point(51, -15), point(38, -15));
    path.moveTo(point(0, 56));
    path.quadTo(point(0, 66), {-66, 33});
    path.lineTo(-half + Bend, 33);
    path.quadTo(-half, 33, -half, 33 + Bend);
    path.lineTo(-half, DenseOutletY);
    path.moveTo(point(0, -40));
    path.quadTo(point(0, -52), {55, -26});
    path.lineTo(half - Bend, -26);
    path.quadTo(half, -26, half, -26 + Bend);
    path.lineTo(half, DenseOutletY);
    return path;
}

inline QPainterPath shape(double width, bool dense) {
    QPainterPathStroker stroke;
    stroke.setWidth(8);
    const auto body = orientation(dense).map(vessel());
    const auto routes = dense ? densePipes(width) : pipes(width);
    return body.united(stroke.createStroke(body)).united(stroke.createStroke(routes));
}
} // namespace afs::HydrocycloneGeometry
