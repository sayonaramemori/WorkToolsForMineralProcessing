#include "editor/FlowsheetScene.h"
#include "graphics/items/FlotationUnitItem.h"
#include "graphics/items/FeedJunctionItem.h"
#include "graphics/items/InputLineItem.h"
#include "graphics/items/MergeJunctionItem.h"
#include "graphics/items/ProductLineItem.h"
#include <QSignalBlocker>
#include <algorithm>

namespace afs {
namespace {
bool local(const FlowsheetScene* scene, const QGraphicsItem* item) {
    return item && item->scene() == scene;
}
}

ProcessGraph FlowsheetScene::processGraph() const {
    ProcessGraph graph = m_graph;
    graph.units.clear();
    for (auto* item : items()) {
        if (const auto* unit = dynamic_cast<FlotationUnitItem*>(item)) {
            const auto& u = unit->unit();
            graph.units.append({u.id, u.kind, u.definitionId, u.displayName, u.poolLabel, u.leftSplitPercent, u.ports});
        }
    }
    const auto byId = [](const auto& a, const auto& b) { return a.id < b.id; };
    std::sort(graph.units.begin(), graph.units.end(), byId);
    return graph;
}

void FlowsheetScene::clear() {
    m_graph = {};
    m_nextMergeId = m_nextFeedJunctionId = 1;
    QGraphicsScene::clear();
}

QSet<QString> FlowsheetScene::usedObjectIds() const {
    QSet<QString> used;
    for (auto* item : items())
        if (auto* unit = dynamic_cast<FlotationUnitItem*>(item)) used.insert(unit->unit().id);
    for (const auto& m : m_graph.productMerges) used.insert(m.id);
    for (const auto& f : m_graph.feedJunctions) used.insert(f.id);
    return used;
}

QString FlowsheetScene::freeId(const QString& prefix, int start) const {
    const auto used = usedObjectIds();
    while (used.contains(prefix + QString::number(start))) ++start;
    return prefix + QString::number(start);
}

bool FlowsheetScene::submit(const ProcessCommand& command, FlotationUnitItem* align,
                            const QPointF& delta) {
    auto next = ProcessCommandDispatcher::prepare(processGraph(), command);
    if (!next) return false;
    if (std::holds_alternative<RemoveUnits>(command)) emit unitsAboutToBeRemoved();
    const auto selected = selectedItems();
    {
        const QSignalBlocker block(this);
        if (align && std::none_of(next->feedJunctions.cbegin(), next->feedJunctions.cend(),
                [align](const auto& f) { return f.targetUnitId == align->unit().id; }))
            moveComponent(align, delta, true);
        projectConnections(*next);
        if (next->productMerges.size() > m_graph.productMerges.size()) ++m_nextMergeId;
        if (next->feedJunctions.size() > m_graph.feedJunctions.size()) ++m_nextFeedJunctionId;
        ProcessDesign ordered{std::move(*next), {}};
        ordered.canonicalize();
        m_graph = std::move(ordered.graph);
    }
    if (selected != selectedItems()) emit selectionChanged();
    notifyTopologyChanged();
    return true;
}

bool FlowsheetScene::connectProduct(ProductLineItem* product, InputLineItem* input, bool align) {
    if (!local(this, product) || !local(this, input)) return false;
    return submit(ConnectStream{product->streamId(), input->unit()->unit().id,
                                ConnectionMode::Automatic, freeId("feed-merge-", m_nextFeedJunctionId)},
                  align ? input->unit() : nullptr,
                  product->unconnectedEndScenePosition() - input->startScenePosition());
}

bool FlowsheetScene::connectProductDirect(ProductLineItem* product, InputLineItem* input) {
    return local(this, product) && local(this, input)
        && submit(ConnectStream{product->streamId(), input->unit()->unit().id, ConnectionMode::Direct});
}

bool FlowsheetScene::connectMerge(MergeJunctionItem* merge, InputLineItem* input, bool align) {
    if (!local(this, merge) || !local(this, input)) return false;
    return submit(ConnectStream{merge->outputStreamId(), input->unit()->unit().id,
                                ConnectionMode::Automatic, freeId("feed-merge-", m_nextFeedJunctionId)},
                  align ? input->unit() : nullptr, merge->outputEndPosition() - input->startScenePosition());
}

bool FlowsheetScene::connectMergeDirect(MergeJunctionItem* merge, InputLineItem* input) {
    return local(this, merge) && local(this, input)
        && submit(ConnectStream{merge->outputStreamId(), input->unit()->unit().id, ConnectionMode::Direct});
}

FeedJunctionItem* FlowsheetScene::connectRecycle(ProductLineItem* product, InputLineItem* input,
                                                const QString& id) {
    if (!local(this, product) || !local(this, input)) return nullptr;
    const auto key = id.isEmpty() ? freeId("feed-merge-", m_nextFeedJunctionId) : id;
    return submit(ConnectStream{product->streamId(), input->unit()->unit().id,
                                ConnectionMode::Additional, key}) ? input->feedJunction() : nullptr;
}

FeedJunctionItem* FlowsheetScene::connectMergedProduct(MergeJunctionItem* merge, InputLineItem* input,
                                                      const QString& id) {
    if (!local(this, merge) || !local(this, input)) return nullptr;
    const auto key = id.isEmpty() ? freeId("feed-merge-", m_nextFeedJunctionId) : id;
    return submit(ConnectStream{merge->outputStreamId(), input->unit()->unit().id,
                                ConnectionMode::Additional, key}) ? input->feedJunction() : nullptr;
}

MergeJunctionItem* FlowsheetScene::mergeProducts(ProductLineItem* first, ProductLineItem* second,
                                                const QString& id) {
    if (!local(this, first) || !local(this, second)) return nullptr;
    const auto key = id.isEmpty() ? freeId("merge-", m_nextMergeId) : id;
    return submit(MergeProducts{key, first->streamId(), second->streamId()}) ? first->mergeJunction() : nullptr;
}

bool FlowsheetScene::addProductToMerge(ProductLineItem* product, MergeJunctionItem* merge) {
    return local(this, product) && local(this, merge) && submit(ExtendMerge{merge->id(), product->streamId()});
}
bool FlowsheetScene::splitMerge(MergeJunctionItem* merge) {
    return local(this, merge) && submit(SplitMerge{merge->id()});
}
bool FlowsheetScene::disconnectProduct(ProductLineItem* product) {
    return local(this, product) && submit(DisconnectStream{product->streamId()});
}
bool FlowsheetScene::disconnectMerge(MergeJunctionItem* merge) {
    return local(this, merge) && submit(DisconnectStream{merge->outputStreamId()});
}
bool FlowsheetScene::disconnectRecycle(FeedJunctionItem* feed) {
    return local(this, feed) && submit(DisconnectFeed{feed->id(), {}});
}
bool FlowsheetScene::disconnectFeedSource(FeedJunctionItem* feed, const QString& stream) {
    return local(this, feed) && !stream.isEmpty() && submit(DisconnectFeed{feed->id(), stream});
}
bool FlowsheetScene::setExternalFeed(FeedJunctionItem* feed, bool enabled) {
    return local(this, feed) && submit(SetExternalFeed{feed->id(), enabled});
}
bool FlowsheetScene::removeUnit(FlotationUnitItem* unit) {
    return local(this, unit) && removeUnits({unit->unit().id});
}
bool FlowsheetScene::removeUnits(const QStringList& ids) {
    return submit(RemoveUnits{ids});
}
} // namespace afs
