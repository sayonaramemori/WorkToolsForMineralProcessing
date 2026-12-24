#pragma once

#include "core/FlotationUnit.h"

#include <QGraphicsItem>

namespace afs {

class FlotationUnitItem final : public QGraphicsItem {
public:
    explicit FlotationUnitItem(FlotationUnit unit);

    [[nodiscard]] QRectF boundingRect() const override;
    [[nodiscard]] QPainterPath shape() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

    [[nodiscard]] const FlotationUnit& unit() const { return m_unit; }
    void setNameVisible(bool visible);
    static QString normalizedName(const QString& name);
    bool setDisplayName(QString name);
    void restoreDimensions(double width, std::optional<double> diameter, std::optional<double> input);
    bool adjustWidth(double delta);
    bool adjustInputLength(double delta);
    [[nodiscard]] double symbolWidth() const {
        return m_unit.kind == UnitKind::BallMill ? m_unit.ballMillDiameter : m_unit.width;
    }
    bool setLeftSplitPercent(double percent);
    [[nodiscard]] class InputLineItem* inputLine() const { return m_inputLine; }
    [[nodiscard]] QPointF inputAnchorScenePosition() const;
    [[nodiscard]] QList<class ProductLineItem*> products() const;

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;

private:
    QRectF symbolBounds() const;
    QRectF nameBounds() const;
    [[nodiscard]] QString poolDisplayLabel() const;

    bool m_nameVisible{false};
    FlotationUnit m_unit;
    class InputLineItem* m_inputLine{nullptr};
    class ProductLineItem* m_leftProduct{nullptr};
    class ProductLineItem* m_middleProduct{nullptr};
    class ProductLineItem* m_rightProduct{nullptr};
};

} // namespace afs
