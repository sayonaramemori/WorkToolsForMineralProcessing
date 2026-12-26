#pragma once

#include "document/ComponentDefinition.h"
#include "document/ExperimentScenario.h"
#include "document/StreamDescriptor.h"

namespace afs {
struct ScenarioList {
    struct Entry { QString id, name; };
    QVector<Entry> entries;
    int current{};
    QString currentName() const { return entries.value(current).name; }
    bool canRemove() const { return entries.size() > 1; }
};

struct ComparisonState {
    QHash<QString, QString> names;
    QVector<ComponentDefinition> components;
    QVector<ExperimentScenario> scenarios;
    QVector<StreamDescriptor> streams;
};
} // namespace afs
