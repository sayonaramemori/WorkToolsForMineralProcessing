#include "adapters/CanvasTopologyBuilder.h"
#include "editor/FlowsheetScene.h"
#include "graphics/items/FlotationUnitItem.h"
#include "graphics/items/FeedJunctionItem.h"
#include "graphics/items/InputLineItem.h"
#include "graphics/items/MergeJunctionItem.h"
#include "graphics/items/ProductLineItem.h"

#include <QDebug>

namespace afs {
ProcessDesign CanvasTopologyBuilder::capture(const FlowsheetScene& scene) {
    ProcessDesign design;
    design.graph = scene.processGraph();
    for (auto* item : scene.items()) {
        if (auto* unit = dynamic_cast<FlotationUnitItem*>(item)) {
            const auto& u = unit->unit();
            auto& layout = design.layout.units[u.id];
            layout = {u.position, u.width, u.bodyHeight, u.ballMillDiameter, u.inputLength, {}};
            for (auto* product : unit->products()) {
                if (auto length = product->terminalLengthOverride())
                    layout.terminalLengths.insert(product->streamId().section(':', 1), *length);
                if (product->targetUnit() && product->manualRouteY())
                    design.layout.routes[product->streamId()].y = product->manualRouteY();
            }
        } else if (auto* merge = dynamic_cast<MergeJunctionItem*>(item)) {
            if (auto y = merge->manualMergeY()) design.layout.mergeYs.insert(merge->id(), *y);
        } else if (auto* feed = dynamic_cast<FeedJunctionItem*>(item)) {
            const auto save = [&](const QString& id) {
                const auto x = feed->manualRouteXs().constFind(id);
                const auto y = feed->manualRouteYs().constFind(id);
                if (x != feed->manualRouteXs().cend()) design.layout.routes[id].x = *x;
                if (y != feed->manualRouteYs().cend()) design.layout.routes[id].y = *y;
            };
            if (feed->hasProcessSource()) save(feed->processStreamId());
            for (auto* p : feed->recycleProducts()) save(p->streamId());
            for (auto* m : feed->recycleMerges()) save(m->outputStreamId());
        }
    }
    design.canonicalize();
    return design;
}

FlowsheetSnapshot CanvasTopologyBuilder::build(const FlowsheetScene& scene) {
    QString error;
    auto result = scene.processGraph().snapshot(&error);
    if (!result) qWarning().noquote() << error;
    return result.value_or(FlowsheetSnapshot{});
}

CanvasItemIndex CanvasTopologyBuilder::buildItemIndex(const FlowsheetScene& scene) {
    CanvasItemIndex index;
    for (auto* item : scene.items()) {
        if (auto* unit = dynamic_cast<FlotationUnitItem*>(item)) {
            auto* input = unit->inputLine();
            if (!input->sourceProduct() && !input->sourceMerge() && !input->feedJunction())
                index.insert(unit->unit().id + ":feed", input);
            for (auto* product : unit->products()) index.insert(product->streamId(), product);
        } else if (auto* merge = dynamic_cast<MergeJunctionItem*>(item)) {
            index.insert(merge->outputStreamId(), merge);
        } else if (auto* feed = dynamic_cast<FeedJunctionItem*>(item)) {
            if (feed->hasExternalFeed()) index.insert(feed->externalFeedStreamId(), feed);
            index.insert(feed->outputStreamId(), feed);
        }
    }
    return index;
}

} // namespace afs
