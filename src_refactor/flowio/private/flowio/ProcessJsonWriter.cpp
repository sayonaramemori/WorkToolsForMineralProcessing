#include "flowio/ProcessJson.h"
#include "core/UnitRegistry.h"
#include <QJsonArray>

namespace afs {
namespace {
void writeSource(QJsonObject& object, const QString& stream, bool primary) {
    const bool merged = stream.endsWith(":output");
    object.insert(primary ? "processSourceType" : "type", merged ? "merge" : "product");
    object.insert(primary ? "processSource" : "source", merged ? stream.chopped(7) : stream);
}
}

void ProcessJson::write(const ProcessDesign& design, QJsonObject& root) {
    const auto& layout = design.layout;
    QJsonArray unitArray;
    for (const auto& unit : design.graph.units) {
        const auto value = design.materialize(unit);
        QJsonObject unitObject{{"id", value.id}, {"x", value.position.x()},
            {"y", value.position.y()}, {"width", value.width}, {"bodyHeight", value.bodyHeight},
            {"kind", unitKindKey(value.kind)}};
        if (!value.definitionId.isEmpty()) unitObject.insert("definitionId", value.definitionId);
        if (!value.ports.isEmpty()) {
            // Legacy readers must reject this kind rather than drop unrecognized outlets.
            unitObject.insert("kind", isSizingSeparation(value.kind)
                ? "configured-screening" : "configured-flotation");
            unitObject.insert("balanceModel", value.ports.first().percent ? "split" : "separation");
            unitObject.insert("outputs", int(value.ports.size()));
            QJsonArray ports;
            for (const auto& p : value.ports) {
                QJsonObject port{{"id", p.id}, {"role", p.role}};
                if (p.percent) port.insert("percent", *p.percent);
                ports.append(port);
            }
            unitObject.insert("ports", ports);
        }
        if (!value.displayName.isEmpty()) unitObject.insert("displayName", value.displayName);
        if (value.inputLength) unitObject.insert("inputLength", *value.inputLength);
        if (value.kind == UnitKind::BallMill)
            unitObject.insert("ballMillDiameter", value.ballMillDiameter);
        if (value.kind == UnitKind::BinarySplitter)
            unitObject.insert("leftSplitPercent", value.leftSplitPercent);
        if (isStoragePool(value.kind) && !value.poolLabel.isEmpty())
            unitObject.insert("poolLabel", value.poolLabel);
        QJsonObject terminalLengths;
        const auto lengths = layout.units.value(unit.id).terminalLengths;
        for (auto it = lengths.cbegin(); it != lengths.cend(); ++it)
            terminalLengths.insert(it.key(), it.value());
        if (!terminalLengths.isEmpty()) unitObject.insert("terminalLengths", terminalLengths);
        unitArray.append(unitObject);
    }
    QJsonArray connectionArray;
    for (const auto& link : design.graph.connections) {
        QJsonObject object{{"source", link.sourceStreamId}, {"targetUnit", link.targetUnitId}};
        if (auto y = layout.routes.value(link.sourceStreamId).y) object.insert("routeY", *y);
        connectionArray.append(object);
    }
    QJsonArray mergeArray;
    for (const auto& merge : design.graph.productMerges) {
        QJsonObject object{{"id", merge.id}, {"branches", QJsonArray::fromStringList(merge.streamIds)}};
        if (!merge.targetUnitId.isEmpty()) object.insert("targetUnit", merge.targetUnitId);
        if (layout.mergeYs.contains(merge.id)) object.insert("mergeY", layout.mergeYs.value(merge.id));
        mergeArray.append(object);
    }
    QJsonArray feedArray;
    for (const auto& feed : design.graph.feedJunctions) {
        QJsonArray sources;
        for (const auto& stream : feed.additionalStreams) {
            QJsonObject source;
            writeSource(source, stream, false);
            const auto route = layout.routes.value(stream);
            if (route.x) source.insert("routeX", *route.x);
            if (route.y) source.insert("routeY", *route.y);
            sources.append(source);
        }
        QJsonObject object{{"id", feed.id}, {"sources", sources}, {"targetUnit", feed.targetUnitId},
                           {"hasExternalFeed", feed.hasExternalFeed}};
        if (!feed.processStream.isEmpty()) {
            writeSource(object, feed.processStream, true);
            const auto route = layout.routes.value(feed.processStream);
            if (route.x) object.insert("processRouteX", *route.x);
            if (route.y) object.insert("processRouteY", *route.y);
        }
        feedArray.append(object);
    }
    root.insert("units", unitArray);
    root.insert("connections", connectionArray);
    root.insert("productMerges", mergeArray);
    root.insert("feedJunctions", feedArray);
}
} // namespace afs
