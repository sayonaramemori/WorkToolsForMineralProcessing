#include "app/EquipmentController.h"
#include <cmath>
#include <utility>

namespace afs {
EquipmentController::EquipmentController(const UnitRegistry& registry, Insert insert)
    : m_registry(registry), m_insert(std::move(insert)) {}

bool EquipmentController::submit(const AddUnitCommand& command) const {
    const auto* definition = m_registry.find(command.definitionId);
    if (!definition || !m_insert || command.instanceId.trimmed().isEmpty()
        || !std::isfinite(command.position.x()) || !std::isfinite(command.position.y()))
        return false;
    const auto split = command.leftSplitPercent;
    if ((definition->kind == UnitKind::BinarySplitter) != split.has_value()) return false;
    if (split && !(*split > 0 && *split < 100)) return false;

    auto unit = definition->create(command.instanceId, command.position);
    if (split) unit.leftSplitPercent = *split;
    return m_insert(std::move(unit));
}
} // namespace afs
