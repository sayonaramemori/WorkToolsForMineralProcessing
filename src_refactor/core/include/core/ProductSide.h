#pragma once
#include <QString>
#include <QVector>
#include <optional>

namespace afs {
enum class ProductSide { Left = -1, Middle = 0, Right = 1, ConfiguredFirst, ConfiguredLast = ConfiguredFirst + 7 };

struct OutputPort {
    QString id, role;
    std::optional<double> percent;
};
using OutputPorts = QVector<OutputPort>;
inline constexpr int maxOutputPorts = 8;

inline int configuredIndex(ProductSide side) {
    return int(side) - int(ProductSide::ConfiguredFirst);
}

inline double outletDirection(ProductSide side, int count) {
    return count > 1 ? 2.0 * configuredIndex(side) / (count - 1) - 1.0 : int(side);
}

[[nodiscard]] inline QString productSideSuffix(ProductSide side, const OutputPorts& ports = {}) {
    if (!ports.isEmpty()) return ":" + ports.at(configuredIndex(side)).id;
    switch (side) {
    case ProductSide::Left: return ":left";
    case ProductSide::Middle: return ":middle";
    case ProductSide::Right: return ":right";
    default: return {};
    }
}

[[nodiscard]] inline QString productSideLabel(ProductSide side, const OutputPorts& ports = {}) {
    if (!ports.isEmpty()) return ports.at(configuredIndex(side)).role;
    switch (side) {
    case ProductSide::Left: return QStringLiteral("左");
    case ProductSide::Middle: return QStringLiteral("中");
    case ProductSide::Right: return QStringLiteral("右");
    default: return {};
    }
}

[[nodiscard]] inline int productSideDirection(ProductSide side) {
    return static_cast<int>(side);
}

} // namespace afs
