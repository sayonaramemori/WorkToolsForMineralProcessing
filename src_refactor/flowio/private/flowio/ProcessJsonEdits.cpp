#include "flowio/ProcessJson.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace afs {
namespace {
// Compare canonical writer output. Each visitor consumes only the coordinates
// it can replay. Reject extra fields, reordered items and structural changes.
template<class Visitor>
bool compareArray(QJsonObject& a, QJsonObject& b, const QString& key, Visitor visit) {
    const auto left = a.take(key).toArray();
    const auto right = b.take(key).toArray();
    if (left.size() != right.size()) return false;
    for (qsizetype i = 0; i < left.size(); ++i) {
        if (left.at(i) == right.at(i)) continue;
        auto oldItem = left.at(i).toObject();
        auto newItem = right.at(i).toObject();
        if (!visit(oldItem, newItem) || oldItem != newItem) return false;
    }
    return true;
}

std::optional<double> takeCoordinate(QJsonObject& object, const QString& key) {
    if (!object.value(key).isDouble()) return std::nullopt;
    return object.take(key).toDouble();
}
}

std::optional<UnitMovement> ProcessJson::unitMovement(
    const QByteArray& before, const QByteArray& after) {
    auto a = QJsonDocument::fromJson(before).object();
    auto b = QJsonDocument::fromJson(after).object();
    UnitMovement move;
    const auto unit = [&](QJsonObject& old, QJsonObject& next) {
        const auto id = old.value("id").toString();
        const auto x = takeCoordinate(old, "x"), y = takeCoordinate(old, "y");
        const auto nx = takeCoordinate(next, "x"), ny = takeCoordinate(next, "y");
        if (!x || !y || !nx || !ny) return false;
        const auto size = [](QJsonObject& object) {
            MovementState::Dimensions value{object.take("width").toDouble(),
                takeCoordinate(object, "ballMillDiameter"), takeCoordinate(object, "inputLength"), {}};
            const auto lengths = object.take("terminalLengths").toObject();
            for (auto it = lengths.begin(); it != lengths.end(); ++it)
                value.lengths.insert(it.key(), it.value().toDouble());
            return value;
        };
        if (old.value("width") != next.value("width")
            || old.value("ballMillDiameter") != next.value("ballMillDiameter")
            || old.value("inputLength") != next.value("inputLength")
            || old.value("terminalLengths") != next.value("terminalLengths")) {
            move.before.sizes.insert(id, size(old));
            move.after.sizes.insert(id, size(next));
        }
        move.before.positions.insert(id, {*x, *y});
        move.after.positions.insert(id, {*nx, *ny});
        return true;
    };
    const auto merge = [&](QJsonObject& old, QJsonObject& next) {
        const auto id = old.value("id").toString();
        const auto y = takeCoordinate(old, "mergeY"), ny = takeCoordinate(next, "mergeY");
        if (!y || !ny) return false;
        move.before.mergeYs.insert(id, *y);
        move.after.mergeYs.insert(id, *ny);
        return true;
    };
    const auto feed = [&](QJsonObject& old, QJsonObject& next) {
        const auto id = old.value("id").toString();
        const auto route = [&](QJsonObject& source, QJsonObject& target, bool primary) {
            auto stream = source.value(primary ? "processSource" : "source").toString();
            if (source.value(primary ? "processSourceType" : "type") == "merge") stream += ":output";
            const auto xKey = primary ? "processRouteX" : "routeX";
            const auto yKey = primary ? "processRouteY" : "routeY";
            const auto x = takeCoordinate(source, xKey), y = takeCoordinate(source, yKey);
            const auto nx = takeCoordinate(target, xKey), ny = takeCoordinate(target, yKey);
            if (x.has_value() != nx.has_value() || y.has_value() != ny.has_value()) return false;
            if (x != nx || y != ny) {
                move.before.feedRoutes.append({id, stream, x, y});
                move.after.feedRoutes.append({id, stream, nx, ny});
            }
            return true;
        };
        if (!route(old, next, true)) return false;
        return compareArray(old, next, "sources", [&](QJsonObject& source, QJsonObject& target) {
            return route(source, target, false);
        });
    };
    if (!compareArray(a, b, "units", unit) || move.before.positions.isEmpty()
        || !compareArray(a, b, "productMerges", merge)
        || !compareArray(a, b, "feedJunctions", feed) || a != b) return std::nullopt;
    return move;
}

bool ProcessJson::isUnitRename(const QByteArray& before, const QByteArray& after,
                                     const QString& id, const QString& oldName, const QString& newName) {
    auto root = QJsonDocument::fromJson(before).object();
    auto units = root.value("units").toArray();
    for (qsizetype i = 0; i < units.size(); ++i) {
        auto unit = units.at(i).toObject();
        if (unit.value("id").toString() != id) continue;
        if (unit.value("displayName").toString() != oldName) return false;
        if (newName.isEmpty()) unit.remove("displayName");
        else unit.insert("displayName", newName);
        units.replace(i, unit);
        root.insert("units", units);
        return QJsonDocument(root).toJson(QJsonDocument::Compact) == after;
    }
    return false;
}

} // namespace afs
