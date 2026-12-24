#pragma once

#include "contracts/ScenarioState.h"
#include <QDialog>

namespace afs {
class ScenarioComparisonDialog final : public QDialog {
public:
    explicit ScenarioComparisonDialog(ComparisonState state, QWidget* parent = nullptr);
};
} // namespace afs
