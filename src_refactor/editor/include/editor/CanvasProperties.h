#pragma once
#include "contracts/NumericProperty.h"
#include <QString>
#include <QVector>
#include <optional>

namespace afs {
class FlowsheetScene;
struct UnitRename { QString id, before, after; };

class CanvasProperties final {
public:
    static ObjectPropertyState describe(const FlowsheetScene& scene);
    static bool apply(FlowsheetScene& scene, const QString& objectKey, const QString& key, double value);
    static std::optional<UnitRename> planUnitRename(
        const FlowsheetScene& scene, const QString& objectKey, const QString& name);
    static bool setUnitName(FlowsheetScene& scene, const QString& id, const QString& name);
    static bool resetRoutes(FlowsheetScene& scene, const QString& objectKey);
    static bool selectBranch(FlowsheetScene& scene, const QString& objectKey, const QString& branch);
};
}
