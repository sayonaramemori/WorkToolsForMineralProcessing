#pragma once

#include "annotations/AnnotationTypes.h"
#include "process/ProcessGraph.h"
#include "document/ComponentDefinition.h"
#include "document/ExperimentScenario.h"
#include "document/StreamMeasurement.h"

#include <QHash>
#include <QSet>
#include <QStringList>
#include <QVector>
#include <optional>

namespace afs::project_serialization {

struct ProjectData {
    ProcessDesign design;
    FlowsheetSnapshot snapshot; // Validated once at the JSON boundary.
    QHash<QString, QString> productNames;
    QHash<QString, AnnotationRecord> annotations;
    QVector<ExperimentScenario> scenarios;
    QSet<QString> calculatedScenarioIds;
    int currentScenarioIndex{0};
    AnnotationTextSettings annotationTextSettings;
    QVector<ComponentDefinition> components;
    QStringList exportStreamOrder;
};

} // namespace afs::project_serialization
