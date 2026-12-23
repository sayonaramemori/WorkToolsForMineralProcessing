#pragma once

#include "document/ComponentDefinition.h"
#include "document/ExperimentScenario.h"
#include <QDialog>
#include <QVector>

namespace afs {

struct ComparisonState {
    QHash<QString, QString> names;
    QVector<ComponentDefinition> components;
    QVector<ExperimentScenario> scenarios;
};
struct StreamDescriptor;

class ScenarioComparisonDialog final : public QDialog {
public:
    ScenarioComparisonDialog(ComparisonState state,
                             const QVector<StreamDescriptor>& streams,
                             QWidget* parent = nullptr);
};

} // namespace afs
