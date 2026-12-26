#include "app/ScenarioController.h"
#include "document/FlowsheetDocument.h"
#include "document/FlowsheetSnapshot.h"

namespace afs {
ScenarioList ScenarioController::list() const {
    ScenarioList result;
    result.current = m_document.currentScenarioIndex();
    for (const auto& scenario : m_document.scenarios())
        result.entries.append({scenario.id, scenario.name});
    return result;
}

bool ScenarioController::select(int index) {
    return m_document.setCurrentScenario(index);
}

bool ScenarioController::add(QString name, bool copyCurrent) {
    const int added = m_document.addScenario(std::move(name), copyCurrent);
    return added >= 0 && select(added);
}

bool ScenarioController::renameCurrent(QString name) {
    return m_document.renameScenario(m_document.currentScenarioIndex(), std::move(name));
}

bool ScenarioController::removeCurrent() {
    return m_document.removeScenario(m_document.currentScenarioIndex());
}

std::optional<ComparisonState> ScenarioController::comparison(const FlowsheetSnapshot& flow) const {
    if (flow.terminalProducts.isEmpty()) return std::nullopt;
    return ComparisonState{m_document.productNames(), m_document.components(),
                           m_document.scenarios(), flow.reportStreams};
}
} // namespace afs
