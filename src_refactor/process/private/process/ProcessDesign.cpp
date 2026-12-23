#include "process/ProcessGraph.h"
#include <algorithm>

namespace afs {
QVector<ProductSide> ProcessUnit::outlets() const {
    if (isTerminalStoragePool(kind)) return {};
    if (isNonSeparatingUnit(kind)) return {ProductSide::Right};
    if (hasMiddleProduct(kind)) return {ProductSide::Left, ProductSide::Middle, ProductSide::Right};
    return {ProductSide::Left, ProductSide::Right};
}

void ProcessDesign::appendUnit(const FlotationUnit& u, QHash<QString, double> lengths) {
    graph.units.append({u.id, u.kind, u.definitionId, u.displayName, u.poolLabel, u.leftSplitPercent});
    layout.units.insert(u.id, {u.position, u.width, u.bodyHeight, u.ballMillDiameter,
                               u.inputLength, std::move(lengths)});
}

FlotationUnit ProcessDesign::materialize(const ProcessUnit& u) const {
    const auto l = layout.units.value(u.id);
    FlotationUnit result{u.id, l.position, l.width, l.bodyHeight, u.kind};
    result.definitionId = u.definitionId;
    result.displayName = u.displayName;
    result.poolLabel = u.poolLabel;
    result.leftSplitPercent = u.leftSplitPercent;
    result.inputLength = l.inputLength;
    result.ballMillDiameter = l.ballMillDiameter;
    return result;
}

void ProcessDesign::canonicalize() {
    const auto byId = [](const auto& a, const auto& b) { return a.id < b.id; };
    std::sort(graph.units.begin(), graph.units.end(), byId);
    std::sort(graph.productMerges.begin(), graph.productMerges.end(), byId);
    std::sort(graph.feedJunctions.begin(), graph.feedJunctions.end(), byId);
    // Branch order affects routing. Keep each junction's sources in input order.
    std::sort(graph.connections.begin(), graph.connections.end(), [](const auto& a, const auto& b) {
        return a.sourceStreamId < b.sourceStreamId;
    });
}
} // namespace afs
