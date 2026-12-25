#pragma once

#include <QGraphicsPathItem>
#include <QHash>
#include <QString>
#include <QVector>
#include <optional>

namespace afs {

class FlotationUnitItem;
class MergeJunctionItem;
class ProductLineItem;

class FeedJunctionItem final : public QGraphicsPathItem {
public:
    FeedJunctionItem(QString id, ProductLineItem* recycleProduct,
                     FlotationUnitItem* targetUnit,
                     ProductLineItem* processProduct = nullptr,
                     MergeJunctionItem* processMerge = nullptr);
    FeedJunctionItem(QString id, MergeJunctionItem* recycleMerge,
                     FlotationUnitItem* targetUnit,
                     ProductLineItem* processProduct = nullptr,
                     MergeJunctionItem* processMerge = nullptr);

    [[nodiscard]] const QString& id() const { return m_id; }
    [[nodiscard]] QString externalFeedStreamId() const { return m_id + ":external-feed"; }
    [[nodiscard]] QString outputStreamId() const { return m_id + ":output"; }
    [[nodiscard]] const QVector<ProductLineItem*>& recycleProducts() const {
        return m_recycleProducts;
    }
    [[nodiscard]] const QVector<MergeJunctionItem*>& recycleMerges() const {
        return m_recycleMerges;
    }
    bool addRecycleProduct(ProductLineItem* product);
    bool addRecycleMerge(MergeJunctionItem* merge);
    bool removeRecycleProduct(ProductLineItem* product);
    bool removeRecycleMerge(MergeJunctionItem* merge);
    [[nodiscard]] ProductLineItem* processProduct() const { return m_processProduct; }
    [[nodiscard]] MergeJunctionItem* processMerge() const { return m_processMerge; }
    [[nodiscard]] QString processStreamId() const;
    [[nodiscard]] QPointF routeCorner(const QString& id) const {
        return {m_verticalHandles.value(id).x(), m_horizontalHandles.value(id).y()};
    }
    void clearProcessSource();
    [[nodiscard]] bool hasProcessSource() const {
        return m_processProduct || m_processMerge;
    }
    [[nodiscard]] bool hasExternalFeed() const { return m_hasExternalFeed; }
    void setExternalFeed(bool enabled);
    [[nodiscard]] FlotationUnitItem* targetUnit() const { return m_targetUnit; }
    [[nodiscard]] QPointF junctionPosition() const { return m_junctionPosition; }
    [[nodiscard]] QPointF sourceAnnotationAnchor(const QString& streamId) const {
        return m_sourceAnnotationAnchors.value(streamId, m_junctionPosition);
    }
    [[nodiscard]] const QHash<QString, double>& manualRouteXs() const { return m_manualRouteXs; }
    [[nodiscard]] const QHash<QString, double>& manualRouteYs() const { return m_manualRouteYs; }
    void setManualRouteX(const QString& streamId, std::optional<double> x);
    void setManualRouteY(const QString& streamId, std::optional<double> y);
    void resetManualRoutes();
    void translateManualRoutes(const QPointF& delta);
    [[nodiscard]] QString selectedSourceStreamId() const { return m_selectedStreamId; }
    bool selectSourceStream(const QString& streamId);
    [[nodiscard]] QPointF externalFeedAnchor() const { return m_externalFeedAnchor; }
    [[nodiscard]] QPointF outputAnchor() const { return m_outputAnchor; }
    [[nodiscard]] QPointF processAnnotationAnchor() const {
        return m_processAnnotationAnchor;
    }

    [[nodiscard]] QPainterPath shape() const override;
    [[nodiscard]] QString streamAtScenePosition(const QPointF& position) const;
    void selectAnnotationStreamAt(const QPointF& position) { m_selectedAnnotationStreamId = streamAtScenePosition(position); }
    [[nodiscard]] QString selectedAnnotationStreamId() const { return m_selectedAnnotationStreamId; }
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
               QWidget* widget) override;
    void updatePath();
    void refreshAppearance();

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    static constexpr double JunctionRadius = 4.5;

    QString m_id;
    QVector<ProductLineItem*> m_recycleProducts;
    QVector<MergeJunctionItem*> m_recycleMerges;
    ProductLineItem* m_processProduct{nullptr};
    MergeJunctionItem* m_processMerge{nullptr};
    bool m_hasExternalFeed{false};
    FlotationUnitItem* m_targetUnit;
    QPointF m_junctionPosition;
    QPointF m_externalFeedAnchor;
    QPointF m_outputAnchor;
    QPointF m_processAnnotationAnchor;
    QPainterPath m_linePath;
    QPainterPath m_commonPath;
    QPainterPath m_arrowPath;
    QHash<QString, QPainterPath> m_sourcePaths;
    QHash<QString, QPainterPath> m_sourceArrowPaths;
    QHash<QString, QPointF> m_sourceAnnotationAnchors;
    QHash<QString, QPointF> m_verticalHandles;
    QHash<QString, QPointF> m_horizontalHandles;
    QHash<QString, double> m_manualRouteXs;
    QHash<QString, double> m_manualRouteYs;
    QString m_selectedStreamId;
    QString m_selectedAnnotationStreamId;
    QString m_editingStreamId;
    enum class EditingAxis { None, Horizontal, Vertical };
    EditingAxis m_editingAxis{EditingAxis::None};

    [[nodiscard]] QPointF processSourceAnchor() const;
    void forgetSource(const QString& id);
    void appendProcessPath();
    void appendSourcePath(QPainterPath& path, const QString& streamId, const QPointF& start,
                          const QPointF& end, bool routeLeft, int routeIndex, int entryIndex);
};

} // namespace afs
