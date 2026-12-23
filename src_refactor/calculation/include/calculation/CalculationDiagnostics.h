#pragma once
#include "contracts/CalculationDiagnostic.h"
#include "topology/TopologyTypes.h"
namespace afs {
class FlowsheetDocument;
struct FlowsheetSnapshot;
class CalculationDiagnostics final {
public:
    static QVector<CalculationDiagnostic> build(const FlowsheetSnapshot& snapshot,
                                               const FlowsheetDocument& document,
                                               const topology::CalculationResult& result);
};
}
