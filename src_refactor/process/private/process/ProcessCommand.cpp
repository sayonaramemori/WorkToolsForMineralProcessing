#include "process/ProcessCommand.h"
#include <QSet>
#include <algorithm>

namespace afs {
namespace {
QString owner(const QString& stream) { return stream.left(stream.lastIndexOf(':')); }

// Reachability includes unfinished product merges and both kinds of feed.
bool connected(const ProcessGraph& graph, const QString& from, const QString& target) {
    QHash<QString, QStringList> edges;
    auto join = [&](const QString& a, const QString& b) {
        edges[a].append(b);
        edges[b].append(a);
    };
    for (const auto& c : graph.connections) join(owner(c.sourceStreamId), c.targetUnitId);
    for (const auto& m : graph.productMerges) {
        for (const auto& id : m.streamIds) join(owner(id), m.id);
        if (!m.targetUnitId.isEmpty()) join(m.id, m.targetUnitId);
    }
    for (const auto& f : graph.feedJunctions) {
        if (!f.processStream.isEmpty()) join(owner(f.processStream), f.targetUnitId);
        for (const auto& id : f.additionalStreams) join(owner(id), f.targetUnitId);
    }
    QSet<QString> visited{from};
    QStringList pending{from};
    while (!pending.isEmpty()) {
        const auto node = pending.takeLast();
        if (node == target) return true;
        for (const auto& peer : edges.value(node)) {
            if (visited.contains(peer)) continue;
            visited.insert(peer);
            pending.append(peer);
        }
    }
    return false;
}

struct Edit {
    ProcessGraph& g;

    bool direct(const QString& source, const QString& target) {
        if (!source.endsWith(":output")) {
            g.connections.append(DirectConnection{source, target});
            return true;
        }
        for (auto& m : g.productMerges) {
            if (m.id == owner(source) && m.targetUnitId.isEmpty()) {
                m.targetUnitId = target;
                return true;
            }
        }
        return false;
    }

    bool operator()(const ConnectStream& c) {
        if (c.source.isEmpty() || c.target.isEmpty()) return false;
        if (c.mode == ConnectionMode::Direct) return direct(c.source, c.target);
        for (auto& f : g.feedJunctions) {
            if (f.targetUnitId != c.target) continue;
            f.additionalStreams.append(c.source);
            return true;
        }
        FeedJunction feed{c.junctionId, c.target};
        for (int i = 0; i < g.connections.size(); ++i) {
            if (g.connections[i].targetUnitId == c.target) {
                feed.processStream = g.connections.takeAt(i).sourceStreamId;
                break;
            }
        }
        for (auto& m : g.productMerges) {
            if (m.targetUnitId == c.target) {
                feed.processStream = m.id + ":output";
                m.targetUnitId.clear();
                break;
            }
        }
        if (feed.processStream.isEmpty() && c.mode == ConnectionMode::Automatic
            && !connected(g, owner(c.source), c.target)) return direct(c.source, c.target);
        feed.hasExternalFeed = feed.processStream.isEmpty();
        feed.additionalStreams.append(c.source);
        g.feedJunctions.append(feed);
        return true;
    }

    bool operator()(const DisconnectStream& c) {
        for (auto& m : g.productMerges) {
            if (m.id + ":output" == c.source && !m.targetUnitId.isEmpty()) {
                m.targetUnitId.clear();
                return true;
            }
        }
        return g.connections.removeIf([&](const auto& link) { return link.sourceStreamId == c.source; });
    }

    bool operator()(const MergeProducts& c) {
        g.productMerges.append(ProductMerge{c.id, {c.first, c.second}, {}});
        return true;
    }

    bool operator()(const ExtendMerge& c) {
        for (auto& m : g.productMerges) {
            if (m.id != c.id || !m.targetUnitId.isEmpty()) continue;
            for (const auto& f : std::as_const(g.feedJunctions))
                if (f.processStream == c.id + ":output" || f.additionalStreams.contains(c.id + ":output"))
                    return false;
            m.streamIds.append(c.source);
            return true;
        }
        return false;
    }

    bool operator()(const SetExternalFeed& c) {
        for (auto& f : g.feedJunctions) {
            if (f.id != c.id || f.hasExternalFeed == c.enabled) continue;
            f.hasExternalFeed = c.enabled;
            return true;
        }
        return false;
    }

    bool operator()(const DisconnectFeed& c) {
        for (int i = 0; i < g.feedJunctions.size(); ++i) {
            auto& f = g.feedJunctions[i];
            if (f.id != c.id) continue;
            if (!c.additionalSource.isEmpty()) {
                if (!f.additionalStreams.removeOne(c.additionalSource)) return false;
                if (!f.additionalStreams.isEmpty()) return true;
            }
            if (!f.processStream.isEmpty() && !direct(f.processStream, f.targetUnitId)) return false;
            g.feedJunctions.removeAt(i);
            return true;
        }
        return false;
    }

    bool operator()(const SplitMerge& c) {
        if (!g.productMerges.removeIf([&](const auto& m) { return m.id == c.id; })) return false;
        const auto output = c.id + ":output";
        for (int i = 0; i < g.feedJunctions.size(); ++i) {
            const auto f = g.feedJunctions.at(i);
            if (f.processStream == output) {
                g.feedJunctions.removeAt(i);
                return true;
            }
            if (f.additionalStreams.contains(output)) return (*this)(DisconnectFeed{f.id, {}});
        }
        return true;
    }

    bool operator()(const RemoveUnits& c) {
        if (c.ids.isEmpty()) return false;
        const QSet<QString> ids(c.ids.begin(), c.ids.end());
        if (g.units.removeIf([&](const auto& u) { return ids.contains(u.id); }) != c.ids.size())
            return false;
        QStringList split;
        for (auto& m : g.productMerges) {
            if (ids.contains(m.targetUnitId)) m.targetUnitId.clear();
            for (const auto& source : std::as_const(m.streamIds)) {
                if (ids.contains(owner(source))) { split.append(m.id); break; }
            }
        }
        for (const auto& id : split) if (!(*this)(SplitMerge{id})) return false;
        for (int i = g.feedJunctions.size() - 1; i >= 0; --i) {
            auto& f = g.feedJunctions[i];
            if (ids.contains(f.targetUnitId)) { g.feedJunctions.removeAt(i); continue; }
            if (ids.contains(owner(f.processStream))) {
                f.processStream.clear();
                f.hasExternalFeed = true;
            }
            f.additionalStreams.removeIf([&](const auto& id) { return ids.contains(owner(id)); });
            if (f.additionalStreams.isEmpty() && !(*this)(DisconnectFeed{f.id, {}})) return false;
        }
        g.connections.removeIf([&](const auto& link) {
            return ids.contains(link.targetUnitId) || ids.contains(owner(link.sourceStreamId));
        });
        return true;
    }
};
} // namespace

std::optional<ProcessGraph> ProcessCommandDispatcher::prepare(
        const ProcessGraph& current, const ProcessCommand& command, QString* error) {
    ProcessGraph next = current;
    if (!std::visit(Edit{next}, command)) {
        if (error) *error = "流程编辑目标不存在或状态不允许";
        return std::nullopt;
    }
    if (!next.snapshot(error)) return std::nullopt;
    return next;
}
} // namespace afs
