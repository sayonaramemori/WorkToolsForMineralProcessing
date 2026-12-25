#include "graphics/items/FeedJunctionItem.h"
#include "graphics/CanvasInteraction.h"
#include <QGraphicsSceneMouseEvent>
#include <QKeyEvent>
#include <QLineF>
#include <cmath>

namespace afs {

void FeedJunctionItem::mousePressEvent(QGraphicsSceneMouseEvent* event) {
    if (event->button() != Qt::LeftButton) {
        QGraphicsPathItem::mousePressEvent(event);
        return;
    }
    QString closest;
    EditingAxis axis = EditingAxis::None;
    double distance = 14.0;
    const auto closer = [&](double candidate, const QString& id) {
        return candidate < distance || (candidate == distance && id == m_selectedStreamId);
    };
    for (auto it = m_verticalHandles.cbegin(); it != m_verticalHandles.cend(); ++it) {
        const double verticalDistance = QLineF(event->scenePos(), it.value()).length();
        if (closer(verticalDistance, it.key())) {
            distance = verticalDistance; closest = it.key(); axis = EditingAxis::Horizontal;
        }
        const auto horizontal = m_horizontalHandles.value(it.key());
        if (horizontal.x() == m_junctionPosition.x()) continue;
        const double horizontalDistance = QLineF(event->scenePos(), horizontal).length();
        if (closer(horizontalDistance, it.key())) {
            distance = horizontalDistance; closest = it.key(); axis = EditingAxis::Vertical;
        }
    }
    if (closest.isEmpty()) {
        const auto id = streamAtScenePosition(event->scenePos());
        if (m_sourcePaths.contains(id)) closest = id;
    }
    if (!closest.isEmpty()) {
        if (!(event->modifiers() & Qt::ControlModifier)) scene()->clearSelection();
        selectSourceStream(closest);
        selectAnnotationStreamAt(event->scenePos());
        m_editingStreamId = axis == EditingAxis::None ? QString{} : closest;
        m_editingAxis = axis;
        update();
        event->accept();
        return;
    }
    QGraphicsPathItem::mousePressEvent(event);
    if (isSelected()) selectAnnotationStreamAt(event->scenePos());
}

void FeedJunctionItem::mouseMoveEvent(QGraphicsSceneMouseEvent* event) {
    if (m_editingStreamId.isEmpty()) {
        QGraphicsPathItem::mouseMoveEvent(event);
        return;
    }
    if (m_editingAxis == EditingAxis::Horizontal)
        m_manualRouteXs.insert(m_editingStreamId,
                              std::round(event->scenePos().x() / 10.0) * 10.0);
    else if (m_editingAxis == EditingAxis::Vertical)
        m_manualRouteYs.insert(m_editingStreamId,
                              std::round(event->scenePos().y() / 10.0) * 10.0);
    updatePath();
    event->accept();
}

void FeedJunctionItem::mouseReleaseEvent(QGraphicsSceneMouseEvent* event) {
    if (m_editingStreamId.isEmpty()) {
        QGraphicsPathItem::mouseReleaseEvent(event);
        return;
    }
    m_editingStreamId.clear();
    m_editingAxis = EditingAxis::None;
    if (auto* host = canvasGeometryHost(scene())) host->notifyRouteChanged();
    event->accept();
}

void FeedJunctionItem::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Delete
        && (!m_manualRouteXs.isEmpty() || !m_manualRouteYs.isEmpty())) {
        resetManualRoutes();
        if (auto* host = canvasGeometryHost(scene())) host->notifyRouteChanged();
        event->accept();
        return;
    }
    QGraphicsPathItem::keyPressEvent(event);
}

} // namespace afs
