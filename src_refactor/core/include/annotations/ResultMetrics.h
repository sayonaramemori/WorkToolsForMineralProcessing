#pragma once

#include "annotations/AnnotationTypes.h"
#include <array>

namespace afs {

enum class MetricUnit { Mass, Percent };
enum class MetricScope { Stream, Component };
enum class MetricGroup { Direct, Overall };

struct ResultMetricDefinition {
    ResultMetric metric;
    const char* key;
    const char* menuLabel;
    const char* cardLabel;
    const char* symbol;
    MetricUnit unit;
    MetricScope scope;
    MetricGroup group;
    int precision;
    bool AnnotationTextSettings::*visibility;

    bool visible(const AnnotationTextSettings& settings) const {
        return settings.*visibility;
    }
    void setVisible(AnnotationTextSettings& settings, bool enabled) const {
        settings.*visibility = enabled;
    }
    QString unitLabel(const AnnotationTextSettings& settings) const {
        if (unit == MetricUnit::Percent) return QStringLiteral("%");
        return settings.massUnit == MassUnit::Custom
            ? settings.customMassUnit : massUnitSymbol(settings.massUnit);
    }
};

// Card order is stable. The member pointers bind existing project fields
// directly, so display and persistence share the same defaults and values.
inline constexpr std::array resultMetrics{
    ResultMetricDefinition{ResultMetric::DryMass, "showDryMass", "干质量", "质量", "m",
        MetricUnit::Mass, MetricScope::Stream, MetricGroup::Direct, 2, &AnnotationTextSettings::showDryMass},
    ResultMetricDefinition{ResultMetric::Grade, "showGrade", "品位", "品位", "β",
        MetricUnit::Percent, MetricScope::Component, MetricGroup::Direct, 2, &AnnotationTextSettings::showGrade},
    ResultMetricDefinition{ResultMetric::OverallYield, "showOverallYield", "全流程产率", "产率", "γ",
        MetricUnit::Percent, MetricScope::Stream, MetricGroup::Overall, 2, &AnnotationTextSettings::showOverallYield},
    ResultMetricDefinition{ResultMetric::OverallRecovery, "showOverallRecovery", "全流程回收率", "回收率", "ε",
        MetricUnit::Percent, MetricScope::Component, MetricGroup::Overall, 2, &AnnotationTextSettings::showOverallRecovery}
};

inline const ResultMetricDefinition* findResultMetric(ResultMetric metric) {
    for (const auto& definition : resultMetrics)
        if (definition.metric == metric) return &definition;
    return nullptr;
}

} // namespace afs
