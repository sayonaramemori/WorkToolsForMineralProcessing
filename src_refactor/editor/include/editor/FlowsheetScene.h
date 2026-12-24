#pragma once
#include "graphics/CanvasInteraction.h"
#include "process/ProcessCommand.h"

#include <QGraphicsScene>
#include <QSet>

class QGraphicsSceneMouseEvent;

namespace afs {

struct MovementState;
class FlotationUnitItem;
class FeedJunctionItem;
class ProductLineItem;
class InputLineItem;
class MergeJunctionItem;

class FlowsheetScene final : public QGraphicsScene, public CanvasGeometryHost, public CanvasConnectionHost {
    Q_OBJECT
public:
    explicit FlowsheetScene(QObject* parent = nullptr);

    // Coalesce notifications, not writes. A partially accepted paste still
    // publishes the successfully applied edits at the outermost boundary.
    class EditScope {
    public:
        explicit EditScope(FlowsheetScene& scene) : m_scene(scene) { ++m_scene.m_editDepth; }
        ~EditScope();
        Q_DISABLE_COPY_MOVE(EditScope)
    private:
        FlowsheetScene& m_scene;
    };
    [[nodiscard]] QSet<QString> usedObjectIds() const;
    [[nodiscard]] ProcessGraph processGraph() const;
    [[nodiscard]] bool replaceDesign(const ProcessDesign& design, QString* error);
    void clear();
    bool removeUnits(const QStringList& ids);
    bool setExternalFeed(FeedJunctionItem* feed, bool enabled);

    // Normal connections preserve the manually arranged downstream layout.
    // Ctrl-drag requests the optional legacy alignment behavior.
    bool connectProduct(ProductLineItem* product, InputLineItem* input,
                        bool alignDownstream = false) override;
    bool connectProductDirect(ProductLineItem* product, InputLineItem* input);
    bool disconnectProduct(ProductLineItem* product);
    FeedJunctionItem* connectRecycle(ProductLineItem* product, InputLineItem* input,
                                     const QString& id = {});
    FeedJunctionItem* connectMergedProduct(MergeJunctionItem* merge, InputLineItem* input,
                                           const QString& id = {});
    bool connectMerge(MergeJunctionItem* merge, InputLineItem* input,
                      bool alignDownstream = false) override;
    bool connectMergeDirect(MergeJunctionItem* merge, InputLineItem* input);
    bool disconnectMerge(MergeJunctionItem* merge);
    bool disconnectFeedSource(FeedJunctionItem* junction, const QString& streamId);
    bool disconnectRecycle(FeedJunctionItem* junction);
    bool removeUnit(FlotationUnitItem* unit);
    MergeJunctionItem* mergeProducts(ProductLineItem* first, ProductLineItem* second,
                                     const QString& id = {}) override;
    bool addProductToMerge(ProductLineItem* product, MergeJunctionItem* junction) override;
    bool splitMerge(MergeJunctionItem* junction);
    bool applyMovement(const MovementState& state);
    void moveConnectedPeers(FlotationUnitItem* movedUnit, const QPointF& delta) override;
    void refreshConnections() override;
    void sourceWidthChanged(FlotationUnitItem* source, double oldWidth) override;
    bool adjustConnectionLength(ProductLineItem* product, double delta, bool allowReverse = false);
    [[nodiscard]] InputLineItem* inputAtDropPosition(const QPointF& scenePosition) const override;
    void refreshAppearance();
    void resetGeneratedIds();
    void notifyTopologyChanged() override;
    void notifyRouteChanged() override;

signals:
    void designAboutToBeReplaced();
    void unitsAboutToBeRemoved();
    void topologyChanged();
    void unitsMoving();
    void geometryChanged();

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
    void drawForeground(QPainter* painter, const QRectF& rect) override;

private:
    // Authoritative relationships. Unit properties still come from the device editor.
    ProcessGraph m_graph;
    int m_editDepth{0};
    bool m_pendingTopology{false};
    bool m_pendingGeometry{false};
    bool submit(const ProcessCommand& command, FlotationUnitItem* align = nullptr,
                const QPointF& delta = {});
    void projectConnections(const ProcessGraph& next);
    QString freeId(const QString& prefix, int start) const;
    bool m_applyingMovement{false};
    bool m_movingComponent{false};
    bool m_dispatchingMouseMove{false};
    QSet<FlotationUnitItem*> m_groupMovedUnits;
    int m_nextMergeId{1};
    int m_nextFeedJunctionId{1};
    [[nodiscard]] QSet<FlotationUnitItem*> connectedComponent(FlotationUnitItem* start) const;
    void moveComponent(FlotationUnitItem* start, const QPointF& delta, bool includeStart);
    void translateComponentRoutes(const QSet<FlotationUnitItem*>& component,
                                  const QPointF& delta);
};

} // namespace afs
