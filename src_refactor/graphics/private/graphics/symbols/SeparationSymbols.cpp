#include <algorithm>
#include <QColor>
#include "graphics/symbols/SymbolPainters_p.h"
#include "graphics/FlotationGeometry.h"
#include "graphics/SymbolGeometry.h"
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>

namespace afs::symbols {
void paintCyclone(QPainter* painter, const FlotationUnit& unit, const QColor& color) {
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(color, FlotationGeometry::BodyLineWidth,
                         Qt::SolidLine, Qt::SquareCap, Qt::RoundJoin));
    const bool dense = isDenseMediumCyclone(unit.kind);
    painter->save();
    painter->setTransform(SymbolGeometry::cycloneReflection(unit.kind), true);
    painter->drawPath(dense ? HydrocycloneGeometry::densePipes(unit.width)
                            : HydrocycloneGeometry::pipes(unit.width));
    painter->setTransform(HydrocycloneGeometry::orientation(dense), true);
    painter->drawPath(HydrocycloneGeometry::vessel());
    // Flanges at the overflow, tangential feed, cone joint and apex.
    painter->drawLine(-9, -40, 9, -40);
    painter->drawLine(38, -23, 38, -7);
    painter->drawLine(-29, 0, 29, 0);
    painter->drawLine(-8, 45, 8, 45);

    painter->setPen(QPen(color, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    QPainterPath swirl({26, -15});
    swirl.cubicTo(7, -25, -21, -20, -18, -11);
    swirl.cubicTo(-15, -2, 17, -4, 16, -12);
    swirl.cubicTo(15, -18, -8, -15, -8, -10);
    painter->drawPath(swirl);
    painter->setPen(Qt::NoPen);
    painter->setBrush(color);
    painter->drawPolygon(QPolygonF{{-11, -12}, {-5, -13}, {-7, -7}});
    painter->restore();
}

void paintBinarySplitter(QPainter* painter, const FlotationUnit& unit, const QColor& color) {
    const double halfWidth = unit.width / 2.0;
    painter->setPen(QPen(color, FlotationGeometry::BodyLineWidth,
                         Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    painter->setBrush(Qt::NoBrush);
    const double radius = 18.0;
    QPainterPath diamond;
    diamond.moveTo(0, -radius);
    diamond.lineTo(radius, 0);
    diamond.lineTo(0, radius);
    diamond.lineTo(-radius, 0);
    diamond.closeSubpath();
    painter->drawPath(diamond);
    painter->drawPolyline(QPolygonF{{-8, 3}, {0, -2}, {8, 3}});
    painter->drawLine(0, -9, 0, -2);
    painter->drawLine(QPointF(-radius, 0), QPointF(-halfWidth, 0));
    painter->drawLine(QPointF(radius, 0), QPointF(halfWidth, 0));
}

namespace {
// Roll the corners of an outlet without tilting its editable vertical segment.
void drain(QPainter* p, const FlotationUnit& unit, QPointF start, int side) {
    const double x = side * unit.width / 2;
    const double y = SymbolGeometry::ports(unit).outlet;
    QPainterPath pipe(start);
    pipe.lineTo(x - side * 7, start.y());
    pipe.quadTo(x, start.y(), x, start.y() + 7);
    pipe.lineTo(x, y);
    p->drawPath(pipe);
}

void chamberPen(QPainter* p, const QColor& color) {
    p->setPen(QPen(color, FlotationGeometry::BodyLineWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p->setBrush(Qt::NoBrush);
}
}

void paintGravitySeparator(QPainter* p, const FlotationUnit& unit, const QColor& color) {
    chamberPen(p, color);
    const auto feed = SymbolGeometry::ports(unit).feed;
    p->drawLine(QPointF(0, feed), QPointF(0, -28));
    if (unit.kind == UnitKind::SpiralChute) {
        // A helical trough with three exposed turns, ending in two take-offs.
        p->drawEllipse(QRectF(-32, -28, 64, 12));
        for (int y : {-22, -6, 10}) {
            QPainterPath turn({-32, double(y)});
            turn.cubicTo(-32, y + 8, 32, y + 8, 32, y + 16);
            turn.lineTo(32, y + 22);
            turn.cubicTo(32, y + 14, -32, y + 14, -32, y + 6);
            turn.closeSubpath();
            p->drawPath(turn);
            // Only show the exposed portions of the return behind each turn.
            if (y == -22) p->drawLine(32, y, 32, y + 5);
            p->drawLine(32, y + 5, 17, y + 8);
            p->drawLine(-17, y + 13, -32, y + 16);
        }
        p->drawLine(-32, 26, -12, 27);
        drain(p, unit, {-32, 26}, -1);
        drain(p, unit, {32, 29}, 1);
    } else {
        // Riffled deck, eccentric drive, springs and collection chutes.
        p->drawPolyline(QPolygonF{{-14, -28}, {-8, -18}, {8, -16}, {14, -28}, {-14, -28}});
        p->drawPolygon(QPolygonF{{-40, -22}, {44, -10}, {38, 18}, {-46, 6}});
        for (int i = 0; i < 7; ++i)
            p->drawLine(QPointF(-32 + 10 * i, -16 + i * 1.45), QPointF(-36 + 10 * i, 2 + i * 1.45));
        p->drawEllipse(QPointF(-56, -12), 6, 6);
        p->drawLine(-50, -12, -42, -12);
        for (int x : {-24, 20}) {
            const double y = x < 0 ? 9 : 15;
            p->save();
            p->translate(x, y);
            p->drawPolyline(QPolygonF{{0, 0}, {-4, 4}, {4, 8}, {0, 12}});
            p->drawLine(-8, 12, 8, 12);
            p->restore();
        }
        drain(p, unit, {-46, 6}, -1);
        drain(p, unit, {38, 18}, 1);
    }
}

void paintSedimentationTank(QPainter* p, const FlotationUnit& unit, const QColor& color) {
    chamberPen(p, color);
    p->drawPolygon(QPolygonF{{-48, -25}, {48, -25}, {48, 8}, {8, 28}, {-8, 28}, {-48, 8}});
    p->drawLine(QPointF(0, SymbolGeometry::ports(unit).feed), QPointF(0, -25));
    p->drawPolyline(QPolygonF{{-8, -25}, {-8, -4}, {8, -4}, {8, -25}});
    for (int start : {-42, 12}) {
        QPainterPath water({double(start), -12});
        for (int i = start; i < start + 30; i += 15)
            water.cubicTo(i + 4, -17, i + 11, -7, i + 15, -12);
        p->drawPath(water);
    }
    p->drawLine(-44, 10, 44, 10);
    for (int x : {-24, -12, 0, 12, 24}) p->drawPoint(x, 4);
    for (int x : {-12, 0, 12}) p->drawPoint(x, 16);
    drain(p, unit, {-48, -12}, -1);
    p->drawLine(0, 28, 0, 36);
    drain(p, unit, {0, 36}, 1);
}

namespace {
void paintDemediumScreen(QPainter* p, const FlotationUnit& unit) {
    const auto ports = SymbolGeometry::ports(unit);
    const bool separateMedia = unit.kind == UnitKind::ThreeProductDemediumScreen;
    p->save();
    if (separateMedia) p->scale(-1.0, 1.0);
    p->drawLine(QPointF(0, ports.feed), QPointF(0, -12));
    p->drawLine(-45, -31, 45, -31);
    for (int x : {-45, -23, 23, 45})
        p->drawPolyline(QPolygonF{{x - 4., -23}, {double(x), -31}, {x + 4., -23}});
    p->drawRect(QRectF(-60, -12, 120, 12));
    for (int x = -54; x < 60; x += 12)
        p->drawEllipse(QPointF(x, -6), 1.5, 1.5);
    drain(p, unit, {-60, -12}, -1);

    // The deck's lower edge closes the wide mouth of each collecting hopper.
    const auto hopper = [p](double center, double halfWidth) {
        p->drawPolyline(QPolygonF{{center - halfWidth, 0}, {center - 9, 22},
                                  {center + 9, 22}, {center + halfWidth, 0}});
    };
    if (separateMedia) {
        hopper(-30, 28);
        hopper(30, 28);
        // After reflection the right hopper drains dilute medium to the center.
        QPainterPath centerPipe({-30, 22});
        centerPipe.lineTo(-30, 28);
        centerPipe.quadTo(-30, 34, -24, 34);
        centerPipe.lineTo(-6, 34);
        centerPipe.quadTo(0, 34, 0, 40);
        centerPipe.lineTo(0, ports.outlet);
        p->drawPath(centerPipe);
    } else {
        hopper(0, 58);
    }
    const double outerX = separateMedia ? 30 : 0;
    QPainterPath outerPipe({outerX, 22});
    outerPipe.lineTo(outerX, 28);
    outerPipe.quadTo(outerX, 34, outerX + 6, 34);
    p->drawPath(outerPipe);
    drain(p, unit, {outerX + 6, 34}, 1);
    p->restore();
}
}

void paintSizingSeparator(QPainter* p, const FlotationUnit& unit, const QColor& color) {
    chamberPen(p, color);
    const double feed = SymbolGeometry::ports(unit).feed;
    if (unit.kind == UnitKind::Classification) {
        p->drawLine(QPointF(0, feed), QPointF(0, -15));
        p->drawPolygon(QPolygonF{{-48, -15}, {48, -15}, {36, 26}, {-36, 26}});
        p->drawLine(-37, -7, 34, 18);
        p->save();
        p->translate(-37, -7);
        p->rotate(19.4);
        for (int i = 0; i < 5; ++i) p->drawEllipse(QRectF(5 + i * 14, -9, 7, 18));
        p->restore();
        drain(p, unit, {-45, -5}, -1);
        drain(p, unit, {38, 19}, 1);
        return;
    }
    if (unit.kind == UnitKind::DemediumScreen || unit.kind == UnitKind::ThreeProductDemediumScreen) {
        paintDemediumScreen(p, unit);
        return;
    }
    const int count = productSides(unit.kind, unit.ports).size();
    const int top = count > 2 ? -12 : -6;
    p->drawLine(QPointF(0, feed), QPointF(0, top));
    for (int i = 0; i < (count > 2 ? 2 : 1); ++i) {
        const int y = top + 17 * i;
        p->save();
        p->translate(0, y);
        p->drawPolygon(QPolygonF{{-44, -6}, {44, 6}, {42, 18}, {-46, 6}});
        for (int j = -3; j <= 3; ++j)
            p->drawEllipse(QPointF(j * 11, 6 + j * 1.5), 1.45, 1.45);
        p->restore();
    }
    drain(p, unit, {-45, double(top)}, -1);
    drain(p, unit, {43, double(top + 12)}, 1);
    if (count > 2) {
        p->drawLine(-40, -5, -40, 0);
        p->drawLine(38, 5, 38, 10);
        const double edge = unit.width / 2 - unit.width / (count - 1);
        const double lip = std::max(12., edge);
        p->drawPolyline(QPolygonF{{-38, 12}, {-lip, 32}, {lip, 32}, {36, 22}});
        for (int i = 1; i < count - 1; ++i) {
            const double x = unit.width * (double(i) / (count - 1) - 0.5);
            p->drawLine(QPointF(x, 32), QPointF(x, SymbolGeometry::ports(unit).outlet));
        }
    } else {
        p->drawLine(-29, 2, -36, 18);
        p->drawLine(30, 10, 36, 26);
        p->drawLine(-42, 18, -30, 18);
        p->drawLine(30, 26, 42, 26);
    }
}

void paintMagneticSeparator(QPainter* p, const FlotationUnit& unit, const QColor& color) {
    chamberPen(p, color);
    const double half = unit.width / 2;
    p->drawLine(QPointF(0, SymbolGeometry::ports(unit).feed), QPointF(0, -25));
    p->drawLine(QPointF(-half, 0), QPointF(-46, 0));
    p->drawLine(QPointF(46, 0), QPointF(half, 0));
    p->drawPolygon(QPolygonF{{-46, -25}, {46, -25}, {46, 10}, {32, 25}, {-32, 25}, {-46, 10}});
    if (unit.kind == UnitKind::StrongMagneticSeparation) {
        p->drawEllipse(QRectF(-13, -20, 26, 40));
        p->drawEllipse(QRectF(-7, -14, 14, 28));
        for (int x : {-28, 28}) {
            p->drawRect(x-7, -15, 14, 30);
            for (int y : {-8, 0, 8}) p->drawLine(x-7, y + 3, x + 7, y-3);
        }
    } else if (unit.kind == UnitKind::WeakMagneticSeparation) {
        p->drawEllipse(QPointF(0, 0), 19, 19);
        p->drawEllipse(QPointF(0, 0), 4, 4);
        p->drawArc(QRectF(-13, -13, 26, 26), 180 * 16, 180 * 16);
        for (int x : {-28, 28}) p->drawLine(x, -12, x, 12);
    } else {
        p->drawEllipse(QPointF(-17, 0), 14, 14);
        p->drawEllipse(QPointF(-17, 0), 4, 4);
        QPainterPath magnet({8, -13});
        magnet.lineTo(8, 3);
        magnet.cubicTo(8, 20, 34, 20, 34, 3);
        magnet.lineTo(34, -13);
        magnet.lineTo(26, -13);
        magnet.lineTo(26, 3);
        magnet.cubicTo(26, 10, 16, 10, 16, 3);
        magnet.lineTo(16, -13);
        magnet.closeSubpath();
        p->drawPath(magnet);
        p->drawLine(8, -6, 16, -6);
        p->drawLine(26, -6, 34, -6);
    }
}

void paintFlotation(QPainter* painter, const FlotationUnit& unit, const QColor& color) {
    const double halfWidth = unit.width / 2.0;
    painter->setPen(QPen(color, FlotationGeometry::BodyLineWidth,
                         Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    painter->setBrush(Qt::NoBrush);
    painter->drawLine(QPointF(-halfWidth, 0), QPointF(-halfWidth, FlotationGeometry::DoubleLineGap));
    painter->drawLine(QPointF(halfWidth, 0), QPointF(halfWidth, FlotationGeometry::DoubleLineGap));
    painter->drawLine(QPointF(-halfWidth, FlotationGeometry::DoubleLineGap),
                      QPointF(halfWidth, FlotationGeometry::DoubleLineGap));

    // 参考论文图：槽体最上方横线更粗，并与两侧竖线闭合。
    painter->setPen(QPen(color, FlotationGeometry::TopLineWidth,
                         Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    painter->drawLine(QPointF(-halfWidth, 0), QPointF(halfWidth, 0));
}
}
