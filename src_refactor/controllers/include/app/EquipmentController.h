#pragma once
#include "contracts/AddUnitCommand.h"
#include "core/UnitRegistry.h"
#include <functional>

namespace afs {
class EquipmentController {
public:
    // Only the destination knows whether this instance ID is already occupied.
    using Insert = std::function<bool(FlotationUnit)>;
    EquipmentController(const UnitRegistry& registry, Insert insert);
    [[nodiscard]] bool submit(const AddUnitCommand& command) const;
private:
    const UnitRegistry& m_registry;
    Insert m_insert;
};
} // namespace afs
