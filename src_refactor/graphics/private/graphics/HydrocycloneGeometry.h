#pragma once

#include <QPainterPath>
#include <QPainterPathStroker>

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

inline QPainterPath shape(double width) {
    QPainterPathStroker stroke;
    stroke.setWidth(8);
    const auto body = vessel();
    return body.united(stroke.createStroke(body)).united(stroke.createStroke(pipes(width)));
}
} // namespace afs::HydrocycloneGeometry
