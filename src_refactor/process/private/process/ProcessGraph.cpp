#include "process/ProcessGraph.h"
#include "core/UnitRegistry.h"
#include <QSet>

namespace afs {
namespace {
using namespace topology;

QString productDisplayLabel(const ProcessUnit& unit, ProductSide side) {
    if (!unit.ports.isEmpty()) return productSideLabel(side, unit.ports);
    if (unit.kind == UnitKind::BallMill) return QStringLiteral("磨矿");
    if (unit.kind == UnitKind::HighPressureGrindingRolls) return QStringLiteral("辊磨");
    if (unit.kind == UnitKind::AgitationTank) return QStringLiteral("搅拌");
    if (unit.kind == UnitKind::Thickener) return QStringLiteral("浓密出料");
    if (isStoragePool(unit.kind)) return QStringLiteral("池出料");
    if (unit.kind == UnitKind::SpiralChute)
        return side == ProductSide::Left ? QStringLiteral("螺旋精") : QStringLiteral("螺旋尾");
    if (unit.kind == UnitKind::ShakingTable)
        return side == ProductSide::Left ? QStringLiteral("摇床精矿") : QStringLiteral("摇床尾矿");
    if (isDenseMediumCyclone(unit.kind)) {
        const auto heavy = unit.kind == UnitKind::MirroredDenseMediumCyclone
            ? ProductSide::Right : ProductSide::Left;
        return side == heavy ? QStringLiteral("重") : QStringLiteral("轻");
    }
    if (unit.kind == UnitKind::SedimentationTank)
        return side == ProductSide::Left ? QStringLiteral("溢流") : QStringLiteral("底流");
    if (unit.kind == UnitKind::DemediumScreen || unit.kind == UnitKind::ThreeProductDemediumScreen) {
        if (side == ProductSide::Left) return QStringLiteral("脱介");
        if (side == ProductSide::Middle) return QStringLiteral("合格介质");
        return QStringLiteral("稀介质");
    }
    if (unit.kind == UnitKind::Screening)
        return side == ProductSide::Left ? QStringLiteral("筛上") : QStringLiteral("筛下");
    if (unit.kind == UnitKind::Classification || unit.kind == UnitKind::Hydrocyclone)
        return side == ProductSide::Left ? QStringLiteral("溢流") : QStringLiteral("沉砂");
    if (unit.kind == UnitKind::ThreeProductScreening) {
        if (side == ProductSide::Left) return QStringLiteral("筛上");
        if (side == ProductSide::Middle) return QStringLiteral("筛中");
        return QStringLiteral("筛下");
    }
    if (isMagneticSeparation(unit.kind)) {
        if (side == ProductSide::Left) return QStringLiteral("磁性");
        if (side == ProductSide::Right) return QStringLiteral("非磁性");
    }
    return productSideLabel(side);
}

PortKind outletPort(UnitKind kind, ProductSide side) {
    if (configuredIndex(side) >= 0) return configuredPort(configuredIndex(side));
    if (isNonSeparatingUnit(kind)) return PortKind::PoolOutput;
    if (side == ProductSide::Left) return PortKind::LeftProduct;
    if (side == ProductSide::Middle) return PortKind::MiddleProduct;
    return PortKind::RightProduct;
}
} // namespace

std::optional<FlowsheetSnapshot> ProcessGraph::snapshot(QString* error) const {
    using namespace topology;
    if (error) error->clear();
    const auto fail = [error](const QString& message) {
        if (error) *error = message;
        return std::nullopt;
    };
    FlowsheetSnapshot result;
    auto& graph = result.graph;
    QHash<QString, const ProcessUnit*> devices;
    QHash<QString, QString> products;
    QHash<QString, const FeedJunction*> feeds;
    QSet<QString> merged, occupied;
    QHash<QString, PortRef> targets;
    for (const auto& u : units) {
        if (u.id.isEmpty() || u.id.contains(':') || devices.contains(u.id) || unitKindKey(u.kind).isEmpty())
            return fail("无效或重复设备：" + u.id);
        if (!u.ports.isEmpty() && (!isCustomUnitId(u.definitionId) || !validOutputPorts(u.ports, u.kind)))
            return fail("自定义出口无效：" + u.id);
        devices.insert(u.id, &u);
        if (isNonSeparatingUnit(u.kind)) {
            graph.addStoragePoolNode({u.id, isTerminalStoragePool(u.kind)});
        } else {
            FlotationNode node{u.id};
            node.hasMiddleProduct = u.ports.isEmpty() && hasMiddleProduct(u.kind);
            node.configuredCount = u.ports.size();
            for (const auto& p : u.ports)
                if (p.percent) node.splitPercents.append(*p.percent);
            if (u.kind == UnitKind::BinarySplitter) {
                if (!(u.leftSplitPercent > 0 && u.leftSplitPercent < 100))
                    return fail("无效分流比例：" + u.id);
                node.leftSplitPercent = u.leftSplitPercent;
            }
            graph.addFlotationNode(node);
        }
        for (auto side : u.outlets()) products.insert(u.id + productSideSuffix(side, u.ports), u.id);
    }
    const auto occupy = [&](const QString& id) {
        if (!devices.contains(id) || occupied.contains(id)) return false;
        occupied.insert(id);
        return true;
    };
    for (const auto& c : connections) {
        if (!products.contains(c.sourceStreamId) || targets.contains(c.sourceStreamId)
            || products.value(c.sourceStreamId) == c.targetUnitId || !occupy(c.targetUnitId))
            return fail("普通连接无效或端口被占用：" + c.sourceStreamId);
        targets.insert(c.sourceStreamId, {c.targetUnitId, PortKind::Feed});
    }
    for (const auto& m : productMerges) {
        if (!graph.addMergeNode({m.id, MergeRole::ProductMerge}) || m.streamIds.size() < 2)
            return fail("无效合流：" + m.id);
        QSet<QString> owners;
        for (const auto& id : m.streamIds) {
            const auto owner = products.value(id);
            if (owner.isEmpty() || owners.contains(owner) || targets.contains(id))
                return fail("合流支路无效或重复：" + id);
            owners.insert(owner);
            targets.insert(id, {m.id, PortKind::MergeInput});
        }
        const QString output = m.id + ":output";
        merged.insert(output);
        if (!m.targetUnitId.isEmpty()) {
            if (!occupy(m.targetUnitId)) return fail("合流目标无效或已占用：" + m.targetUnitId);
            targets.insert(output, {m.targetUnitId, PortKind::Feed});
        }
    }
    for (const auto& f : feedJunctions) {
        if (!graph.addMergeNode({f.id, MergeRole::FeedJunction}) || !occupy(f.targetUnitId)
            || f.additionalStreams.isEmpty()) return fail("入料汇合无效：" + f.id);
        feeds.insert(f.id, &f);
        auto sources = f.additionalStreams;
        if (!f.processStream.isEmpty()) sources.prepend(f.processStream);
        for (const auto& id : sources) {
            if (targets.contains(id) || (!products.contains(id) && !merged.contains(id))
                || products.value(id) == f.targetUnitId) return fail("入料来源无效或重复：" + id);
            targets.insert(id, {f.id, PortKind::MergeInput});
        }
    }

    // Report order is part of the table/export contract. A branch entering a
    // product merge inherits the feed role of its output, not its owner ID.
    const auto publish = [&](const QString& id, PortRef source, QString name) {
        std::optional<PortRef> target;
        if (targets.contains(id)) target = targets.value(id);
        graph.addStream({id, source, target});
        StreamDescriptor d{id, name};
        d.ownerIds.append(source.nodeId);
        d.terminal = !target;
        if (target) {
            d.ownerIds.append(target->nodeId);
            if (target->port == PortKind::Feed) {
                const auto* unit = devices.value(target->nodeId);
                d.terminal = isTerminalStoragePool(unit->kind);
                d.feed = true;
                d.displayName += QString("（%1 主入料）").arg(unit->label());
            } else {
                d.mergeBranch = !feeds.contains(target->nodeId);
                const auto via = d.mergeBranch ? target->nodeId + ":output" : id;
                if (auto* f = feeds.value(targets.value(via).nodeId)) {
                    d.feed = f->processStream == via;
                    d.recycle = !d.feed;
                    if (!d.mergeBranch)
                        d.displayName += (d.feed ? QString("（%1 主入料）") : QString("（回流至%1）"))
                                             .arg(devices.value(f->targetUnitId)->label());
                }
            }
        }
        result.productStreams.append(d);
        if (!target) result.terminalProducts.append(d);
    };
    for (const auto& u : units) {
        if (!occupied.contains(u.id)) {
            const auto id = u.id + ":feed";
            graph.addStream({id, std::nullopt, PortRef{u.id, PortKind::Feed}});
            result.reportStreams.append({id, u.label() + " 主入料（无回流）", false, false, true, false, {u.id}});
        }
        for (auto side : u.outlets())
            publish(u.id + productSideSuffix(side, u.ports), {u.id, outletPort(u.kind, side)},
                    QString("%1 - %2产品").arg(u.label(), productDisplayLabel(u, side)));
    }
    for (const auto& m : productMerges)
        publish(m.id + ":output", {m.id, PortKind::MergeOutput}, "合流产品 · " + m.id);
    for (const auto& f : feedJunctions) {
        const auto label = devices.value(f.targetUnitId)->label();
        if (f.hasExternalFeed) {
            const auto id = f.id + ":external-feed";
            graph.addStream({id, std::nullopt, PortRef{f.id, PortKind::MergeInput}});
            result.reportStreams.append({id, label + " 主入料（不含回流）", false, false, true, false,
                                         {f.id, f.targetUnitId}});
        }
        const auto id = f.id + ":output";
        graph.addStream({id, PortRef{f.id, PortKind::MergeOutput}, PortRef{f.targetUnitId, PortKind::Feed}});
        result.reportStreams.append({id, label + " 总入料（含回流）", false, false, true, false,
                                     {f.id, f.targetUnitId}});
    }
    result.reportStreams += result.productStreams;
    return result;
}
} // namespace afs
