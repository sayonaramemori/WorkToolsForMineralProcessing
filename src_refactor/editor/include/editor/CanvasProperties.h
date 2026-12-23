#pragma once
#include "contracts/NumericProperty.h"
#include <QString>
#include <QVector>

namespace afs {
class FlowsheetScene;
class CanvasProperties final {
public:
    static ObjectPropertyState describe(const FlowsheetScene& scene);
    static bool apply(FlowsheetScene& scene, const QString& objectKey, const QString& key, double value);
    static bool renameUnit(FlowsheetScene& scene, const QString& objectKey, const QString& name);
    static bool resetRoutes(FlowsheetScene& scene, const QString& objectKey);
    static bool selectBranch(FlowsheetScene& scene, const QString& objectKey, const QString& branch);
};
}
