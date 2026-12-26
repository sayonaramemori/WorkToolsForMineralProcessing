#include "app/CanvasController.h"
#include "adapters/CanvasTopologyBuilder.h"
#include "editor/FlowsheetScene.h"
#include "graphics/items/FlotationUnitItem.h"
#include "graphics/items/InputLineItem.h"
#include "graphics/items/ProductLineItem.h"
#include "graphics/items/MergeJunctionItem.h"
#include "graphics/items/FeedJunctionItem.h"
#include <QScopedValueRollback>

namespace afs {
namespace {
FeedJunctionItem* feedForStream(QGraphicsItem* item) {
    if (auto* product = dynamic_cast<ProductLineItem*>(item)) return product->feedJunction();
    if (auto* merge = dynamic_cast<MergeJunctionItem*>(item)) return merge->feedJunction();
    return nullptr;
}
}

SelectedUnits CanvasController::selectedUnits() const {
    SelectedUnits result;
    for (auto* item : m_scene.selectedItems()) {
        auto* unit = dynamic_cast<FlotationUnitItem*>(item);
        if (!unit) continue;
        const auto& value = unit->unit();
        if (result.ids.isEmpty()) {
            result.firstLabel = value.label();
            result.firstType = unitTypeName(value.kind);
            result.firstName = value.displayName.isEmpty() ? value.id : value.displayName;
        }
        result.ids.append(value.id);
    }
    return result;
}

void CanvasController::publishSelection() {
    if (m_syncing) return;
    const QScopedValueRollback guard(m_syncing, true);
    const auto ids = selectedUnits().ids;
    const auto selected = m_scene.selectedItems();
    QStringList streams;
    if (!selected.isEmpty())
        streams = CanvasTopologyBuilder::buildItemIndex(m_scene).streamsForItem(selected.first());
    emit tableSelectionChanged(QSet<QString>(ids.cbegin(), ids.cend()), streams);
}

std::optional<QPointF> CanvasController::selectStream(const QString& stream) {
    if (m_syncing) return {};
    auto* item = CanvasTopologyBuilder::buildItemIndex(m_scene).itemForStream(stream);
    if (!item) return {};
    // Row navigation must preserve the table filter throughout the click.
    const QScopedValueRollback guard(m_syncing, true);
    m_scene.clearSelection();
    if (auto* feed = feedForStream(item); feed && feed->selectSourceStream(stream))
        return feed->sourceAnnotationAnchor(stream);
    item->setSelected(true);
    return item->sceneBoundingRect().center();
}

std::optional<QPointF> CanvasController::locateIssue(const QString& object, const QString& streamId) {
    if (m_syncing) return {};
    auto* item = CanvasTopologyBuilder::buildItemIndex(m_scene).itemForStream(streamId);
    for (auto* candidate : m_scene.items()) {
        auto* unit = dynamic_cast<FlotationUnitItem*>(candidate);
        if (unit && unit->unit().id == object) { item = unit; break; }
    }
    if (!item) return {};
    auto* branchOwner = feedForStream(item);
    auto anchor = item->sceneBoundingRect().center();
    if (auto* product = dynamic_cast<ProductLineItem*>(item)) {
        anchor = product->sourceAnchorScenePosition();
        if (auto* merge = product->mergeJunction()) item = merge;
    }
    if (auto* input = dynamic_cast<InputLineItem*>(item); input && !input->isVisible()) {
        item = input->unit();
        anchor = item->scenePos();
    }
    const QScopedValueRollback guard(m_syncing, true);
    m_scene.clearSelection();
    if (branchOwner && branchOwner->selectSourceStream(streamId))
        return branchOwner->sourceAnnotationAnchor(streamId);
    item->setSelected(true);
    return anchor;
}
} // namespace afs
