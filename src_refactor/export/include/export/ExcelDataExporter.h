#pragma once

#include "document/FlowsheetSnapshot.h"
#include <QString>

namespace afs {

class FlowsheetDocument;

class ExcelDataExporter final {
public:
    ExcelDataExporter() = delete;
    enum class Order { Configured, Flow };
    // Export and the order picker must use the same eligibility rules.
    static QVector<StreamDescriptor> namedStreams(
        const FlowsheetDocument& document, const FlowsheetSnapshot& snapshot,
        Order order = Order::Configured);
    static bool exportWorkbook(const FlowsheetDocument& document,
                               const FlowsheetSnapshot& snapshot,
                               const QString& filePath, QString* error = nullptr);
};

} // namespace afs
