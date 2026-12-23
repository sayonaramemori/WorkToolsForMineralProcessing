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
    for (auto* item : scene.items()) {
        if (auto* unit = dynamic_cast<FlotationUnitItem*>(item)) {
            QHash<QString, double> lengths;
            for (auto* product : unit->products()) {
                if (auto length = product->terminalLengthOverride())
                    lengths.insert(productSideSuffix(product->side()).mid(1), *length);
                if (auto* target = product->targetUnit()) {
                    design.graph.connections.append({product->streamId(), target->unit().id});
                    if (auto y = product->manualRouteY()) design.layout.routes[product->streamId()].y = y;
                }
            }
            design.appendUnit(unit->unit(), std::move(lengths));
        } else if (auto* merge = dynamic_cast<MergeJunctionItem*>(item)) {
            ProductMerge record{merge->id()};
            for (auto* product : merge->products()) record.streamIds.append(product->streamId());
            if (merge->targetUnit()) record.targetUnitId = merge->targetUnit()->unit().id;
            if (auto y = merge->manualMergeY()) design.layout.mergeYs.insert(record.id, *y);
            design.graph.productMerges.append(std::move(record));
        } else if (auto* feed = dynamic_cast<FeedJunctionItem*>(item)) {
            FeedJunction record{feed->id(), feed->targetUnit()->unit().id};
            record.hasExternalFeed = feed->hasExternalFeed();
            if (feed->processProduct()) record.processStream = feed->processProduct()->streamId();
            if (feed->processMerge()) record.processStream = feed->processMerge()->outputStreamId();
            for (auto* product : feed->recycleProducts()) record.additionalStreams.append(product->streamId());
            for (auto* merge : feed->recycleMerges()) record.additionalStreams.append(merge->outputStreamId());
            for (const auto& id : record.additionalStreams) {
                if (feed->manualRouteXs().contains(id)) design.layout.routes[id].x = feed->manualRouteXs().value(id);
                if (feed->manualRouteYs().contains(id)) design.layout.routes[id].y = feed->manualRouteYs().value(id);
            }
            design.graph.feedJunctions.append(std::move(record));
        }
    }
    design.canonicalize();
    return design;
}

FlowsheetSnapshot CanvasTopologyBuilder::build(const FlowsheetScene& scene) {
    QString error;
    auto result = capture(scene).graph.snapshot(&error);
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
