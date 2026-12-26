#include <QColor>
#include "graphics/items/FlotationUnitItem.h"
#include "graphics/symbols/UnitSymbolPainter.h"
#include <QApplication>
#include <QPainter>
#include <QPalette>

namespace afs {
void FlotationUnitItem::paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) {
    painter->setRenderHint(QPainter::Antialiasing);
    const QPalette palette = QApplication::palette();
    const QColor color = isSelected() ? palette.color(QPalette::Highlight)
                                      : palette.color(QPalette::Text);
    painter->save();
    symbols::paintUnit(painter, m_unit, color, poolDisplayLabel());
    painter->restore();
    if (!m_nameVisible || m_unit.displayName.isEmpty()) return;
    painter->setPen(color);
    const auto bounds = nameBounds();
    painter->drawText(bounds, Qt::AlignLeft | Qt::AlignVCenter,
                      painter->fontMetrics().elidedText(m_unit.label(), Qt::ElideRight, int(bounds.width())));
}
}
