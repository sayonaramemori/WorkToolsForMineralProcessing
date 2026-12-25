#include "editor/FlowsheetScene.h"
#include "graphics/items/FeedJunctionItem.h"
#include "graphics/items/FlotationUnitItem.h"
#include "graphics/items/InputLineItem.h"
#include "graphics/items/MergeJunctionItem.h"
#include "graphics/items/ProductLineItem.h"
#include <QSignalBlocker>

namespace afs {
namespace {
template<class Source>
void detachTarget(Source* source) {
    if (auto* target = source->targetUnit()) {
        auto* input = target->inputLine();
        input->setSourceProduct(nullptr);
        input->setSourceMerge(nullptr);
        source->setTargetUnit(nullptr);
    }
}

void detachFeed(FeedJunctionItem* feed) {
    if (auto* product = feed->processProduct()) product->setFeedJunction(nullptr);
    if (auto* merge = feed->processMerge()) merge->setFeedJunction(nullptr);
    for (auto* product : feed->recycleProducts()) product->setFeedJunction(nullptr);
    for (auto* merge : feed->recycleMerges()) merge->setFeedJunction(nullptr);
    feed->targetUnit()->inputLine()->setFeedJunction(nullptr);
}
}

// A validated graph is the sole source of endpoints. Retain surviving item
// identities: drag handlers, selection and manual routes can refer to them.
void FlowsheetScene::projectConnections(const ProcessGraph& next) {
    QHash<QString, FlotationUnitItem*> units;
    QHash<QString, ProductLineItem*> products;
    QHash<QString, MergeJunctionItem*> merges;
    QHash<QString, FeedJunctionItem*> feeds;
    for (auto* item : items()) {
        if (auto* u = dynamic_cast<FlotationUnitItem*>(item)) {
            units.insert(u->unit().id, u);
            for (auto* p : u->products()) products.insert(p->streamId(), p);
        } else if (auto* m = dynamic_cast<MergeJunctionItem*>(item)) merges.insert(m->outputStreamId(), m);
        else if (auto* f = dynamic_cast<FeedJunctionItem*>(item)) feeds.insert(f->id(), f);
    }

    QHash<QString, QString> direct;
    QSet<QString> retainedMerges, retainedFeeds, retainedUnits;
    for (const auto& u : next.units) retainedUnits.insert(u.id);
    for (const auto& c : next.connections) direct.insert(c.sourceStreamId, c.targetUnitId);
    for (const auto& m : next.productMerges) {
        retainedMerges.insert(m.id + ":output");
        if (!m.targetUnitId.isEmpty()) direct.insert(m.id + ":output", m.targetUnitId);
    }
    for (const auto& f : next.feedJunctions) retainedFeeds.insert(f.id);

    // Remove references in reverse dependency order, before freeing a unit.
    for (auto* f : std::as_const(feeds)) {
        if (retainedFeeds.contains(f->id())) continue;
        detachFeed(f);
        delete f;
    }
    for (auto* p : std::as_const(products))
        if (p->targetUnit() && !direct.contains(p->streamId())) detachTarget(p);
    for (auto* m : std::as_const(merges)) {
        if (m->targetUnit() && !direct.contains(m->outputStreamId())) detachTarget(m);
        if (retainedMerges.contains(m->outputStreamId())) continue;
        for (auto* p : m->products()) p->setMergeJunction(nullptr);
        delete m;
    }

    for (const auto& m : next.productMerges) {
        auto*& merge = merges[m.id + ":output"];
        if (!merge) {
            merge = new MergeJunctionItem(m.id, products.value(m.streamIds[0]), products.value(m.streamIds[1]));
            addItem(merge);
        }
        for (const auto& id : m.streamIds) {
            auto* p = products.value(id);
            if (p->mergeJunction() == merge) continue;
            if (!merge->products().contains(p)) merge->addProduct(p);
            p->setMergeJunction(merge);
        }
    }

    for (auto it = direct.cbegin(); it != direct.cend(); ++it) {
        auto* target = units.value(it.value());
        if (auto* product = products.value(it.key())) {
            if (product->targetUnit() == target) continue;
            product->setTargetUnit(target);
            target->inputLine()->setSourceProduct(product);
        } else {
            auto* merge = merges.value(it.key());
            if (merge->targetUnit() == target) continue;
            merge->setTargetUnit(target);
            target->inputLine()->setSourceMerge(merge);
        }
    }

    for (const auto& f : next.feedJunctions) {
        auto* feed = feeds.value(f.id);
        if (!feed) {
            auto* target = units.value(f.targetUnitId);
            auto* primary = products.value(f.processStream);
            auto* primaryMerge = merges.value(f.processStream);
            const auto& first = f.additionalStreams.first();
            if (auto* product = products.value(first))
                feed = new FeedJunctionItem(f.id, product, target, primary, primaryMerge);
            else
                feed = new FeedJunctionItem(f.id, merges.value(first), target, primary, primaryMerge);
            addItem(feed);
            target->inputLine()->setFeedJunction(feed);
            if (primary) primary->setFeedJunction(feed);
            if (primaryMerge) primaryMerge->setFeedJunction(feed);
        } else {
            if (f.processStream.isEmpty() && feed->hasProcessSource()) {
                if (auto* p = feed->processProduct()) p->setFeedJunction(nullptr);
                if (auto* m = feed->processMerge()) m->setFeedJunction(nullptr);
                feed->clearProcessSource();
            }
            const auto previousProducts = feed->recycleProducts();
            const auto previousMerges = feed->recycleMerges();
            for (auto* p : previousProducts) {
                if (f.additionalStreams.contains(p->streamId())) continue;
                p->setFeedJunction(nullptr);
                feed->removeRecycleProduct(p);
            }
            for (auto* m : previousMerges) {
                if (f.additionalStreams.contains(m->outputStreamId())) continue;
                m->setFeedJunction(nullptr);
                feed->removeRecycleMerge(m);
            }
        }
        for (const auto& id : f.additionalStreams) {
            if (auto* p = products.value(id)) {
                if (p->feedJunction() == feed) continue;
                if (!feed->recycleProducts().contains(p)) feed->addRecycleProduct(p);
                p->setFeedJunction(feed);
            } else {
                auto* m = merges.value(id);
                if (m->feedJunction() == feed) continue;
                if (!feed->recycleMerges().contains(m)) feed->addRecycleMerge(m);
                m->setFeedJunction(feed);
            }
        }
        feed->setExternalFeed(f.hasExternalFeed);
    }
    for (auto* unit : std::as_const(units))
        if (!retainedUnits.contains(unit->unit().id)) delete unit;
    refreshConnections();
}

bool FlowsheetScene::replaceDesign(const ProcessDesign& design, QString* error) {
    if (!design.graph.snapshot(error)) return false;
    FlowsheetScene staging;
    for (const auto& u : design.graph.units) {
        auto* item = new FlotationUnitItem(design.materialize(u));
        staging.addItem(item);
        const auto lengths = design.layout.units.value(u.id).terminalLengths;
        for (auto* p : item->products()) {
            const auto key = p->streamId().section(':', 1);
            if (lengths.contains(key)) p->setTerminalLength(lengths.value(key));
        }
    }
    staging.projectConnections(design.graph);
    for (auto* item : staging.items()) {
        if (auto* p = dynamic_cast<ProductLineItem*>(item); p && p->targetUnit()) {
            p->setManualRouteY(design.layout.routes.value(p->streamId()).y);
        } else if (auto* m = dynamic_cast<MergeJunctionItem*>(item)) {
            if (design.layout.mergeYs.contains(m->id())) m->setManualMergeY(design.layout.mergeYs.value(m->id()));
        } else if (auto* f = dynamic_cast<FeedJunctionItem*>(item)) {
            const auto apply = [&](const QString& id) {
                const auto route = design.layout.routes.value(id);
                if (route.x) f->setManualRouteX(id, route.x);
                if (route.y) f->setManualRouteY(id, route.y);
            };
            if (f->hasProcessSource()) apply(f->processStreamId());
            for (auto* p : f->recycleProducts()) apply(p->streamId());
            for (auto* m : f->recycleMerges()) apply(m->outputStreamId());
        }
    }
    emit designAboutToBeReplaced();
    const QSignalBlocker block(this);
    clear();
    m_graph = design.graph;
    for (auto* item : staging.items(Qt::AscendingOrder))
        if (!item->parentItem()) addItem(item);
    resetGeneratedIds();
    refreshConnections();
    return true;
}
} // namespace afs
