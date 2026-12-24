#pragma once
#include "document/StreamMeasurement.h"

namespace afs {
struct MeasurementState {
    QString scenarioId;
    bool calculated{};
    // Missing rows and rows with every field blank are distinct in a project.
    QHash<QString, std::optional<StreamMeasurement>> rows;
};
struct MeasurementEdit { MeasurementState before, after; };
}
