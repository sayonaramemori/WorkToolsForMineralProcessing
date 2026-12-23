#pragma once

#include "process/ProcessGraph.h"

namespace afs {
class FlowsheetScene;

class ProjectSceneRestorer final {
public:
    ProjectSceneRestorer() = delete;
    static bool restore(const ProcessDesign& design,
                        FlowsheetScene& scene, QString* errorMessage = nullptr);
};
} // namespace afs
