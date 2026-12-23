#include "app/ProjectSession.h"
#include "core/UnitRegistry.h"
#include "app/MainWindow.h"
#include "app/CalculationController.h"
#include "app/TerminalTableController.h"
#include "ui/CalculationExplanationDialog.h"
#include "app/FlowTemplatePreviewSession.h"
#include "adapters/CanvasTopologyBuilder.h"
#include "annotations/AnnotationManager.h"
#include "document/FlowsheetDocument.h"
#include "editor/CanvasView.h"
#include "editor/FlowsheetScene.h"
#include "graphics/items/FlotationUnitItem.h"
#include "services/ProjectUndoManager.h"
#include "services/ThemeService.h"
#include "ui/TerminalProductDock.h"
#include "ui/OperationLogDock.h"
#include "ui/ObjectPropertiesDock.h"
#include "ui/CalculationIssuesDock.h"
#include "ui/FlowTemplateDock.h"
#include "ui/WorkspaceSidebar.h"

#include <QAction>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QScopedValueRollback>
#include <QStatusBar>
#include <QUndoStack>

namespace afs {

MainWindow::MainWindow() {
    m_session = std::make_unique<ProjectSession>(this);
    m_project = &m_session->project;
    m_undoManager = &m_project->history();
    m_scene = &m_session->scene;
    m_document = &m_session->document;
    m_annotationManager = &m_session->annotations;
    m_calculationController = &m_session->calculations;
    m_scene->setSceneRect(-900, -600, 1800, 1200);
    m_view = new CanvasView(m_scene, this);
    m_view->setRenderHints(QPainter::Antialiasing);
    m_view->setDragMode(QGraphicsView::RubberBandDrag);
    m_view->setViewportUpdateMode(QGraphicsView::MinimalViewportUpdate);
    setCentralWidget(m_view);

    m_selectionStatusLabel = new QLabel(tr("当前未选中浮选单元"), this);
    m_selectionStatusLabel->setMinimumWidth(260);
    m_selectionStatusLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    statusBar()->addPermanentWidget(m_selectionStatusLabel, 1);

    m_view->setVerticalNudgeHandler([this](qreal delta) {
        return m_annotationManager->nudgeSelectedReagents(delta);
    });
    m_view->setDeleteHandler([this] { return deleteSelectedUnits(); });
    m_terminalDock = new TerminalProductDock(m_session->table, this);
    connect(m_calculationController, &CalculationController::stateChanged,
            m_terminalDock, &TerminalProductDock::setCalculationState);
    connect(m_terminalDock, &TerminalProductDock::calculationExplanationRequested, this, [this] {
        showCalculationExplanationDialog(this, m_calculationController->displayResult(), m_document->calculationMode());
    });
    m_operationLog = new OperationLogDock(this);
    setupWorkspaceTools();
    setupReagentClipboard();
    connect(statusBar(), &QStatusBar::messageChanged, this,
            [this](const QString& message) {
                if (!message.isEmpty()) appendOperationLog(message);
            });
    connect(m_project, &ProjectController::streamsChanged, this, [this] {
        refreshProductNames();
        syncCanvasSelectionToTable();
    });
    connect(m_project, &ProjectController::projectRestored, this, [this] {
        updateNextUnitId();
        refreshSelectionStatus();
    });
    connect(m_project, &ProjectController::stateChanged, this, &MainWindow::refreshProjectTitle);
    connect(m_scene, &QGraphicsScene::selectionChanged,
            this, [this] { syncCanvasSelectionToTable(); });
    connect(m_terminalDock, &TerminalProductDock::streamRequested, this,
            [this](const QString& streamId) {
                auto* item = CanvasTopologyBuilder::buildItemIndex(*static_cast<FlowsheetScene*>(m_scene)).itemForStream(streamId);
                if (!item) return;
                // Selecting a table row navigates within its existing filter.
                // Do not invalidate the proxy while it handles the click.
                const QScopedValueRollback<bool> selecting(m_selectingGraphicsFromTable, true);
                m_scene->clearSelection();
                item->setSelected(true);
                m_view->centerOn(item);
            });
    connect(m_terminalDock, &TerminalProductDock::calculationRequested,
            this, [this] { calculateFlowsheet(); });
    connect(m_document, &FlowsheetDocument::productNameChanged,
            this, [this](const QString&) { refreshProductNames(); });
    connect(m_document, &FlowsheetDocument::annotationTextSettingsChanged,
            this, [this] { refreshProductNames(); });
    connect(m_document, &FlowsheetDocument::scenariosChanged,
            this, [this] { refreshScenarioUi(); });
    connect(m_document, &FlowsheetDocument::currentScenarioChanged, this, [this] {
        refreshScenarioUi();
        m_scene->clearSelection();
        statusBar()->showMessage(tr("已切换至：%1").arg(m_document->currentScenarioName()), 3000);
    });

    const auto undoActions = createToolbar();

    m_project->create(m_view->mapToScene(m_view->viewport()->rect().center()));
    refreshScenarioUi();
    applyTheme(ThemeService::loadDarkPreference(), false);
    resize(1440, 900);
    connect(m_undoManager, &ProjectUndoManager::restoreFailed, this,
            [this](const QString& error) {
                QMessageBox::warning(this, tr("撤销失败"), error);
            });
    const auto refreshHistoryActions = [this, undoActions] {
        const auto* stack = m_undoManager->stack();
        const bool pending = m_undoManager->hasPending();
        undoActions.undo->setEnabled(pending || stack->canUndo());
        undoActions.redo->setEnabled(!pending && stack->canRedo());
    };
    connect(m_undoManager, &ProjectUndoManager::pendingChanged, this, refreshHistoryActions);
    connect(m_undoManager->stack(), &QUndoStack::canUndoChanged, this, refreshHistoryActions);
    connect(m_undoManager->stack(), &QUndoStack::canRedoChanged, this, refreshHistoryActions);
    refreshHistoryActions();
    statusBar()->showMessage(
        tr("单击选择，拖动图元；滚轮缩放画布，按住鼠标中键拖动画布"));
}

MainWindow::~MainWindow() {
    // Removing selected annotations emits selectionChanged. Stop scene
    // callbacks before any of the panels they access are destroyed.
    if (m_scene) m_scene->blockSignals(true);
    // Property editors can emit editingFinished while losing focus. Tear down
    // value-only tool panels before their scene/document dependencies.
    for (auto* dock : {static_cast<QDockWidget*>(m_propertiesDock),
                       static_cast<QDockWidget*>(m_issuesDock),
                       static_cast<QDockWidget*>(m_templatesDock)}) {
        if (!dock) continue;
        disconnect(dock, nullptr, this, nullptr);
        delete dock;
    }
    m_propertiesDock = nullptr; m_issuesDock = nullptr; m_templatesDock = nullptr;
    // The preview view has been destroyed; its independent scene can now go.
    m_templatePreview.reset();
    // Release the views before their borrowed session objects.
    if (m_terminalDock) {
        delete m_terminalDock;
        m_terminalDock = nullptr;
    }
    if (m_operationLog) {
        delete m_operationLog;
        m_operationLog = nullptr;
    }
    if (m_workspaceSidebar) {
        removeDockWidget(m_workspaceSidebar);
        delete m_workspaceSidebar; m_workspaceSidebar = nullptr;
    }

    m_view->setScene(nullptr);
    m_session.reset();
}

} // namespace afs
