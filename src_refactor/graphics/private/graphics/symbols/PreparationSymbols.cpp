#include "graphics/symbols/SymbolPainters_p.h"
#include "graphics/FlotationGeometry.h"
#include <QPainter>
#include <QPainterPath>

namespace afs::symbols {
namespace {
// Both drawings use a 160 by 120 grid. Keep the stroke aligned with the process lines.
void setup(QPainter* p, const FlotationUnit& unit, const QColor& color) {
    const double scale = unit.width / 160.0;
    p->scale(scale, scale);
    p->setPen(QPen(color, FlotationGeometry::BodyLineWidth / scale,
                   Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p->setBrush(Qt::NoBrush);
}
}

void paintGrindingRolls(QPainter* p, const FlotationUnit& unit, const QColor& color) {
    p->save();
    setup(p, unit, color);
    p->drawLine(0, -60, 0, -50);
    p->drawPolyline(QPolygonF{{-8,-24}, {-8,-31}, {-29,-50}, {29,-50}, {8,-31}, {8,-24}});
    p->drawPolyline(QPolygonF{{-52,22}, {-52,30}, {-9,47}, {9,47}, {52,30}, {52,22}});
    p->drawLine(0, 47, 0, 60);
    for (int side : {1, -1}) {
        p->save();
        p->scale(side, 1);
        p->drawEllipse(QPointF(-29,0), 26, 26);
        p->drawEllipse(QPointF(-29,0), 22, 22);
        p->drawEllipse(QPointF(-29,0), 5, 5);
        // The upper surfaces turn inward toward the nip.
        p->drawArc(QRectF(-44,-15,30,30), 160 * 16, -122 * 16);
        p->drawLine(-78, 0, -60, 0);
        p->setBrush(color);
        p->drawPolygon(QPolygonF{{-15,-5}, {-22,-10}, {-16,-14}});
        p->drawPolygon(QPolygonF{{-59,0}, {-67,-4}, {-67,4}});
        p->restore();
    }
    p->restore();
}

void paintAgitationTank(QPainter* p, const FlotationUnit& unit, const QColor& color) {
    p->save();
    setup(p, unit, color);
    // Offset the feed around the drive so the shaft stays distinct from the feed line.
    QPainterPath feed({0,-60});
    feed.lineTo(0,-58);
    feed.quadTo(0,-53,-5,-53);
    feed.lineTo(-29,-53);
    feed.quadTo(-35,-53,-35,-47);
    feed.lineTo(-35,-14);
    p->drawPath(feed);
    p->drawRoundedRect(QRectF(-13,-42,26,17), 3, 3);
    for (int x : {-6, 0, 6}) p->drawLine(x, -38, x, -30);
    p->drawLine(-19,-25,19,-25);
    p->drawLine(0,-25,0,31);
    p->drawEllipse(QRectF(-53,-23,106,16));
    p->drawLine(-53,-15,-53,37);
    p->drawLine(53,-15,53,37);
    p->drawArc(QRectF(-53,27,106,20), 180 * 16, 180 * 16);
    p->drawLine(0,47,0,60);
    QPainterPath surface({-48,3});
    for (int x = -48; x < 48; x += 16)
        surface.cubicTo(x+5,-3,x+11,9,x+16,3);
    p->drawPath(surface);
    for (int side : {-1,1}) {
        p->save();
        p->scale(side,1);
        p->drawLine(43,10,43,32);
        p->drawPolygon(QPolygonF{{0,21},{27,15},{27,24},{0,30}});
        p->restore();
    }
    p->restore();
}
} // namespace afs::symbols
