#include "history/ProjectUndoManager.h"
#include "document/FlowsheetDocument.h"
#include "editor/FlowsheetScene.h"
#include "persistence/ProjectSerializer.h"

#include <QTimer>
#include <QUndoCommand>
#include <QUndoStack>
#include <utility>

namespace afs {

namespace {
// The edit is already visible when the debounce timer pushes its command.
template<class State>
class AppliedCommand final : public QUndoCommand {
public:
    AppliedCommand(const QString& description, State before, State after,
                   std::function<void(const State&)> apply)
        : QUndoCommand(description), m_before(std::move(before)), m_after(std::move(after)),
          m_apply(std::move(apply)) {}

    void undo() override { m_apply(m_before); }
    void redo() override {
        if (!std::exchange(m_initialPush, false)) m_apply(m_after);
    }

private:
    State m_before, m_after;
    std::function<void(const State&)> m_apply;
    bool m_initialPush{true};
};
}

ProjectUndoManager::ProjectUndoManager(
    FlowsheetScene& scene, FlowsheetDocument& document,
    std::function<void()> beforeRestore, std::function<void()> afterRestore,
    QObject* parent)
    : QObject(parent), m_scene(scene), m_document(document),
      m_stack(new QUndoStack(this)), m_timer(new QTimer(this)),
      m_beforeRestore(std::move(beforeRestore)), m_afterRestore(std::move(afterRestore)) {
    connect(&scene, &FlowsheetScene::unitsMoving, this, [this] {
        if (!m_restoring) m_unitsMoved = true;
    });
    m_stack->setUndoLimit(50);
    m_timer->setSingleShot(true);
    m_timer->setInterval(200);
    connect(m_timer, &QTimer::timeout, this, &ProjectUndoManager::commitPending);
}

void ProjectUndoManager::initialize() {
    m_timer->stop();
    const bool wasPending = std::exchange(m_pending, false);
    m_unitsMoved = false;
    m_rename.reset();
    m_stack->clear();
    m_currentSnapshot = ProjectSerializer::serialize(m_scene, m_document);
    m_pendingDescription.clear();
    if (wasPending) emit pendingChanged();
}

bool ProjectUndoManager::renameUnit(const UnitRename& change) {
    if (m_restoring || m_currentSnapshot.isEmpty()) return false;
    if (m_pending && (!m_rename || m_rename->id != change.id)) commitPending();
    if (!CanvasProperties::setUnitName(m_scene, change.id, change.after)) return false;
    if (!m_rename) m_rename = change;
    else m_rename->after = change.after;
    scheduleCheckpoint(tr("修改单元名称"));
    emit unitRenamed();
    return true;
}

void ProjectUndoManager::replayName(const QString& id, const QString& name) {
    m_restoring = true;
    const bool restored = CanvasProperties::setUnitName(m_scene, id, name);
    if (restored) {
        m_currentSnapshot = ProjectSerializer::serialize(m_scene, m_document);
        emit unitRenamed();
    }
    m_restoring = false;
    if (!restored) emit restoreFailed(tr("找不到设备 %1").arg(id));
}

void ProjectUndoManager::replayMovement(const MovementState& state) {
    m_restoring = true;
    const bool restored = m_scene.applyMovement(state);
    if (restored) m_currentSnapshot = ProjectSerializer::serialize(m_scene, m_document);
    m_restoring = false;
    if (!restored) emit restoreFailed(tr("移动涉及的设备或线路已不存在"));
}

void ProjectUndoManager::scheduleCheckpoint(const QString& description) {
    if (m_restoring || m_currentSnapshot.isEmpty()) return;
    if (!description.isEmpty()) m_pendingDescription = description;
    m_timer->start();
    if (!m_pending) {
        m_pending = true;
        emit pendingChanged();
    }
}

void ProjectUndoManager::commitPending() {
    m_timer->stop();
    if (m_restoring || m_currentSnapshot.isEmpty()) return;
    const bool wasPending = std::exchange(m_pending, false);
    const bool moved = std::exchange(m_unitsMoved, false);
    const auto rename = std::exchange(m_rename, std::nullopt);
    const QByteArray next = ProjectSerializer::serialize(m_scene, m_document);
    if (next == m_currentSnapshot) {
        m_pendingDescription.clear();
        if (wasPending) emit pendingChanged();
        return;
    }
    const QString description = m_pendingDescription.isEmpty()
        ? QStringLiteral("编辑项目") : m_pendingDescription;
    // A movement signal is only a hint. Mixed edits require a full snapshot.
    auto movement = moved ? ProjectSerializer::unitMovement(m_currentSnapshot, next) : std::nullopt;
    if (movement) {
        m_stack->push(new AppliedCommand<MovementState>(description,
            std::move(movement->before), std::move(movement->after),
            [this](const MovementState& state) { replayMovement(state); }));
    } else if (rename && ProjectSerializer::isUnitRename(m_currentSnapshot, next, rename->id,
                                                   rename->before, rename->after)) {
        m_stack->push(new AppliedCommand<QString>(description, rename->before, rename->after,
            [this, id = rename->id](const QString& name) { replayName(id, name); }));
    } else {
        m_stack->push(new AppliedCommand<QByteArray>(description, m_currentSnapshot, next,
            [this](const QByteArray& snapshot) { restore(snapshot); }));
    }
    m_currentSnapshot = next;
    m_pendingDescription.clear();
    if (wasPending) emit pendingChanged();
}

void ProjectUndoManager::undo() {
    commitPending();
    if (m_stack->canUndo()) m_stack->undo();
}

void ProjectUndoManager::redo() {
    commitPending();
    if (m_stack->canRedo()) m_stack->redo();
}

void ProjectUndoManager::clearHistory() { initialize(); }

void ProjectUndoManager::markClean() {
    commitPending();
    m_stack->setClean();
}

void ProjectUndoManager::shutdown() {
    m_timer->stop();
    m_pendingDescription.clear();
    m_restoring = true;
    m_currentSnapshot.clear();
}

bool ProjectUndoManager::isClean() const { return !m_pending && m_stack->isClean(); }

bool ProjectUndoManager::restore(const QByteArray& snapshot) {
    m_timer->stop();
    m_restoring = true;
    if (m_beforeRestore) m_beforeRestore();
    QString error;
    const bool restored = ProjectSerializer::deserialize(
        m_scene, m_document, snapshot, &error);
    if (restored) m_currentSnapshot = snapshot;
    if (m_afterRestore) m_afterRestore();
    m_restoring = false;
    if (!restored) emit restoreFailed(error);
    return restored;
}

} // namespace afs
