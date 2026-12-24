#pragma once

#include "annotations/AnnotationManager.h"
#include "app/CalculationController.h"
#include "app/CanvasController.h"
#include "app/CanvasClipboard.h"
#include "app/ProjectController.h"
#include "app/ScenarioController.h"
#include "app/TerminalTableController.h"
#include "document/FlowsheetDocument.h"
#include "editor/FlowsheetScene.h"

namespace afs {

// Lifetime follows declaration order. Views borrow these objects across loads.
class ProjectSession final : public QObject {
public:
    explicit ProjectSession(QObject* parent = nullptr);
    ~ProjectSession() override;

    FlowsheetDocument document;
    FlowsheetScene scene;
    AnnotationManager annotations;
    TerminalTableController table;
    CalculationController calculations;
    ScenarioController scenarios;
    ProjectController project;
    CanvasController canvas;
    CanvasClipboard clipboard;
};
} // namespace afs
