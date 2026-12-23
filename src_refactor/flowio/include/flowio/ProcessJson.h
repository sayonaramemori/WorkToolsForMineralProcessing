#pragma once
#include "process/ProcessGraph.h"
#include <QJsonObject>

namespace afs {
// Read only the flow section. Scenario measurements and annotations belong
// to the project codec and are deliberately not needed to validate wiring.
class ProcessJson {
public:
    static bool read(const QJsonObject& root, ProcessDesign& result, QString* error = nullptr,
                     FlowsheetSnapshot* validated = nullptr);
    static void write(const ProcessDesign& design, QJsonObject& root);
};
} // namespace afs
