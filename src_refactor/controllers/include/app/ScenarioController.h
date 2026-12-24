#pragma once

#include "contracts/ScenarioState.h"
#include <optional>

namespace afs {
class FlowsheetDocument;
struct FlowsheetSnapshot;

class ScenarioController final {
public:
    explicit ScenarioController(FlowsheetDocument& document) : m_document(document) {}
    ScenarioList list() const;
    bool select(int index);
    bool add(QString name, bool copyCurrent);
    bool renameCurrent(QString name);
    bool removeCurrent();
    std::optional<ComparisonState> comparison(const FlowsheetSnapshot& flow) const;

private:
    FlowsheetDocument& m_document;
};
} // namespace afs
