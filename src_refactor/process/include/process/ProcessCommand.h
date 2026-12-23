#pragma once
#include "process/ProcessGraph.h"
#include <variant>

namespace afs {
enum class ConnectionMode { Automatic, Direct, Additional };
struct ConnectStream {
    QString source, target;
    ConnectionMode mode{ConnectionMode::Automatic};
    QString junctionId;
};
struct DisconnectStream { QString source; };
struct MergeProducts { QString id, first, second; };
struct ExtendMerge { QString id, source; };
struct SplitMerge { QString id; };
struct DisconnectFeed { QString id, additionalSource; };
struct SetExternalFeed { QString id; bool enabled; };
struct RemoveUnits { QStringList ids; };
using ProcessCommand = std::variant<ConnectStream, DisconnectStream, MergeProducts, ExtendMerge,
                                    SplitMerge, DisconnectFeed, SetExternalFeed, RemoveUnits>;

// No graphics or callbacks during preparation. Publish only a validated result.
class ProcessCommandDispatcher {
public:
    [[nodiscard]] static std::optional<ProcessGraph> prepare(
        const ProcessGraph& current, const ProcessCommand& command, QString* error = nullptr);
};
} // namespace afs
