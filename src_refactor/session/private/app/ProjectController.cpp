#include "app/ProjectSession.h"
#include "adapters/CanvasTopologyBuilder.h"
#include "core/UnitRegistry.h"
#include "graphics/items/FlotationUnitItem.h"
#include "persistence/ProjectSerializer.h"
#include <QUndoStack>

namespace afs {

ProjectController::ProjectController(ProjectSession& session)
    : QObject(&session), m_session(session),
      m_historyTarget(session.scene, session.document),
      m_history(m_historyTarget,
          [this] { m_replacing = true; },
          [this] {
              m_session.scene.refreshAppearance();
              m_replacing = false;
              emit projectRestored();
          }, this) {
    connect(&session.scene, &FlowsheetScene::geometryChanged, &m_history, &ProjectUndoManager::noteMovement);
    connect(&session.document, &FlowsheetDocument::measurementChanged, &m_history,
            [this](const QString& id) { if (!id.isEmpty()) m_history.noteMeasurements(); });
    connect(&m_history, &ProjectUndoManager::unitRenamed, this, [this] { refreshStreams(true); });
    connect(&session.scene, &FlowsheetScene::topologyChanged, this, [this] {
        // Deserialization has already recalculated the saved scenarios.
        if (!m_replacing) m_session.document.invalidateAllCalculations();
        refreshStreams();
        checkpoint(tr("编辑流程拓扑"));
    });
    connect(&session.scene, &FlowsheetScene::geometryChanged,
            this, [this] { checkpoint(tr("调整流程图")); });
    connect(&session.document, &FlowsheetDocument::projectChanged,
            this, [this] { checkpoint(tr("编辑项目数据")); });
    const auto publish = [this] { if (!m_replacing) emit stateChanged(); };
    connect(&m_history, &ProjectUndoManager::pendingChanged, this, publish);
    connect(m_history.stack(), &QUndoStack::cleanChanged, this, publish);
}

void ProjectController::checkpoint(const QString& description) {
    if (!m_replacing) m_history.scheduleCheckpoint(description);
}

FlowsheetSnapshot ProjectController::snapshot() const {
    return CanvasTopologyBuilder::build(m_session.scene);
}

void ProjectController::refreshStreams(bool labelsOnly) {
    auto flow = snapshot();
    m_session.table.setStreams(flow.reportStreams);
    using Change = CalculationController::Change;
    m_session.calculations.setSnapshot(std::move(flow), labelsOnly ? Change::LabelsOnly : Change::Inputs);
    emit streamsChanged();
}

void ProjectController::create(const QPointF& center) {
    m_replacing = true;
    m_session.annotations.clearGraphicsItems();
    m_session.scene.clear();
    m_session.document.replaceProjectData({}, {});
    m_session.document.setComponents({{DefaultComponentId, DefaultComponentName}});
    const UnitRegistry defaults;
    const auto* flotation = defaults.find(QStringLiteral("flotation"));
    m_session.scene.addItem(new FlotationUnitItem(flotation->create(QStringLiteral("1"), center)));
    m_session.scene.notifyTopologyChanged();
    finishReplacement({});
}

bool ProjectController::open(const QString& path, QString* error) {
    m_replacing = true;
    if (!ProjectSerializer::load(m_session.scene, m_session.document, path, error)) {
        m_replacing = false;
        return false;
    }
    finishReplacement(path);
    return true;
}

void ProjectController::finishReplacement(const QString& path) {
    m_path = path;
    m_session.scene.clearSelection();
    m_session.scene.refreshAppearance();
    m_history.initialize();
    m_replacing = false;
    emit projectRestored();
    emit stateChanged();
}

bool ProjectController::save(const QString& path, QString* error) {
    m_history.commitPending();
    if (!ProjectSerializer::save(m_session.scene, m_session.document, path, error)) return false;
    m_path = path;
    m_history.markClean();
    emit stateChanged();
    return true;
}

bool ProjectController::needsSavePrompt() {
    m_history.commitPending();
    return isDirty();
}

} // namespace afs
