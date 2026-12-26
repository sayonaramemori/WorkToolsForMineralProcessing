#include "annotations/AnnotationContentFormatter.h"
#include "annotations/ResultMetrics.h"

#include <QStringList>

namespace afs {
namespace {

// Read calculated values only. Missing overall metrics are not zeroes.
std::optional<double> metricValue(ResultMetric metric, const topology::StreamValue& value,
                                  const topology::ProductMetrics* overall,
                                  const ComponentDisplayValue* component) {
    switch (metric) {
    case ResultMetric::DryMass: return value.dryMass;
    case ResultMetric::Grade: return component ? component->gradePercent : value.gradePercent();
    case ResultMetric::OverallYield:
        if (overall) return overall->massYieldPercent;
        break;
    case ResultMetric::OverallRecovery:
        if (component) overall = component->overall;
        if (overall) return overall->recoveryPercent;
        break;
    }
    return std::nullopt;
}

} // namespace

QString AnnotationContentFormatter::formatStreamResult(
    const topology::StreamValue& value, const topology::ProductMetrics* overall,
    const AnnotationTextSettings& settings,
    const QVector<ComponentDisplayValue>& components, const QString& productName) {
    QStringList lines;
    if (settings.showProductName && !productName.simplified().isEmpty())
        lines.append(QStringLiteral("产品  %1").arg(productName.simplified()));
    for (const auto& definition : resultMetrics) {
        if (!definition.visible(settings)) continue;
        const auto label = QString::fromUtf8(settings.metricLabelMode == MetricLabelMode::Symbols
                                            ? definition.symbol : definition.cardLabel);
        const auto append = [&](const ComponentDisplayValue* component) {
            QString line = label;
            if (component) line += " " + component->name;
            const auto number = metricValue(definition.metric, value, overall, component);
            line += "  ";
            line += number ? QString::number(*number, 'f', definition.precision)
                             + " " + definition.unitLabel(settings)
                           : QStringLiteral("—");
            lines.append(line);
        };
        if (definition.scope == MetricScope::Component && !components.isEmpty()) {
            for (const auto& component : components) append(&component);
        } else append(nullptr);
    }
    return lines.join('\n');
}

} // namespace afs
