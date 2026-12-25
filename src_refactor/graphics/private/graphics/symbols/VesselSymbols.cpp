#include <algorithm>
#include <QColor>
#include "graphics/symbols/SymbolPainters_p.h"
#include "graphics/FlotationGeometry.h"
#include "graphics/ThickenerGeometry.h"
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>

namespace afs::symbols {
namespace {
// Choose a whole number of waves so the last crest never crosses the wall.
void waterline(QPainter* p, double half, double y) {
    const int waves = std::max(1, qRound(half / 10));
    const double pitch = 2 * half / waves;
    QPainterPath path({-half, y});
    for (int i = 0; i < waves; ++i) {
        const double x = -half + pitch * i;
        path.cubicTo(x + pitch / 4, y - 5, x + pitch * .75, y + 5, x + pitch, y);
    }
    p->drawPath(path);
}
}

void paintBallMill(QPainter* painter, const FlotationUnit& unit, const QColor& color) {
    const double radius = unit.ballMillDiameter / 2.0;
    painter->setPen(QPen(color, FlotationGeometry::BodyLineWidth));
    painter->setBrush(Qt::NoBrush);
    painter->drawEllipse(QPointF(0, 0), radius, radius);
    // Grinding media sit along the lower shell. Keep a fixed stroke at any diameter.
    const double ball = radius * 0.12;
    for (const auto center : {QPointF(-.58, .34), QPointF(-.33, .59), QPointF(0, .68),
                              QPointF(.33, .59), QPointF(.58, .34), QPointF(-.16, .35),
                              QPointF(.16, .35)})
        painter->drawEllipse(center * radius, ball, ball);
    painter->drawArc(QRectF(-.72 * radius, -.72 * radius, 1.44 * radius, 1.44 * radius), 25 * 16, 130 * 16);
}

void paintThickener(QPainter* painter, const FlotationUnit& unit, const QColor& color) {
    painter->setPen(QPen(color, FlotationGeometry::BodyLineWidth,
                         Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    painter->setBrush(Qt::NoBrush);
    painter->drawEllipse(ThickenerGeometry::rim(unit.width));
    painter->drawPath(ThickenerGeometry::walls(unit.width));
    // Central shaft and rake identify the basin without adding a caption.
    painter->drawRect(QRectF(-8, -27, 16, 10));
    painter->drawLine(QPointF(0, -17), QPointF(0, 26));
    for (int side : {-1, 1}) {
        for (double t : {.33, .66, 1.0}) {
            const double x = side * unit.width * .28 * t;
            const double y = 26 - 18 * t;
            painter->drawLine(QPointF(x, y), QPointF(x, y + 7));
        }
    }
    painter->drawLine(QPointF(-unit.width * 0.28, 8), QPointF(0, 26));
    painter->drawLine(QPointF(0, 26), QPointF(unit.width * 0.28, 8));
}

void paintCylindricalTank(QPainter* painter, const FlotationUnit& unit, const QColor& color) {
    const double halfWidth = unit.width / 2.0;
    painter->setPen(QPen(color, FlotationGeometry::BodyLineWidth,
                         Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    painter->setBrush(Qt::NoBrush);
    constexpr double tankHalfWidth = 42.0;
    painter->drawLine(QPointF(tankHalfWidth, 0), QPointF(halfWidth, 0));
    painter->drawEllipse(QRectF(-tankHalfWidth, -28.0, tankHalfWidth * 2.0, 15.0));
    painter->drawLine(QPointF(-tankHalfWidth, -20.5), QPointF(-tankHalfWidth, 28.0));
    painter->drawLine(QPointF(tankHalfWidth, -20.5), QPointF(tankHalfWidth, 28.0));
    painter->drawArc(QRectF(-tankHalfWidth, 20.5, tankHalfWidth * 2.0, 15.0), 180 * 16,
                     180 * 16);
    waterline(painter, tankHalfWidth - 6, 3);
    if (unit.kind == UnitKind::MixingTank) {
        // A motor, shaft and impeller distinguish a mixing tank from the
        // otherwise similar media-storage barrel.
        painter->drawRect(QRectF(-9, -42, 18, 10));
        painter->drawLine(0, -32, 0, 21);
        painter->drawPolygon(QPolygonF{{0, 16}, {-18, 11}, {-18, 18}, {0, 20}});
        painter->drawPolygon(QPolygonF{{0, 16}, {18, 11}, {18, 18}, {0, 20}});
    } else {
        for (int x : {-24, -8, 8, 24}) painter->drawPoint(x, 14);
        for (int x : {-16, 0, 16}) painter->drawPoint(x, 22);
    }

}

void paintStoragePool(QPainter* painter, const FlotationUnit& unit, const QColor& color, const QString& label) {
    const double halfWidth = unit.width / 2.0;
    painter->setPen(QPen(color, FlotationGeometry::BodyLineWidth,
                         Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    painter->setBrush(Qt::NoBrush);
    // Open tank: deliberately no top edge; the wavy waterline makes the
    // pool distinct from a process vessel while retaining the same inlet.
    painter->drawLine(QPointF(-halfWidth, 0), QPointF(-halfWidth, 46.0));
    painter->drawLine(QPointF(halfWidth, 0), QPointF(halfWidth, 46.0));
    painter->drawLine(QPointF(-halfWidth, 46.0), QPointF(halfWidth, 46.0));
    waterline(painter, halfWidth - 8, 26);
    QFont font = painter->font();
    font.setPointSizeF(8.0);
    painter->setFont(font);
    painter->drawText(QRectF(-halfWidth + 8.0, 3.0, unit.width - 16.0, 16.0),
                      Qt::AlignHCenter | Qt::AlignVCenter, label);
}
}
