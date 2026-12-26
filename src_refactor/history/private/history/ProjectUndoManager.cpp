#include "history/ProjectUndoManager.h"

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
    HistoryTarget& target,
    std::function<void()> beforeRestore, std::function<void()> afterRestore,
    QObject* parent)
    : QObject(parent), m_target(target),
      m_stack(new QUndoStack(this)), m_timer(new QTimer(this)),
      m_beforeRestore(std::move(beforeRestore)), m_afterRestore(std::move(afterRestore)) {
    m_stack->setUndoLimit(50);
    m_timer->setSingleShot(true);
    m_timer->setInterval(200);
    connect(m_timer, &QTimer::timeout, this, &ProjectUndoManager::commitPending);
}

void ProjectUndoManager::initialize() {
    m_timer->stop();
    const bool wasPending = std::exchange(m_pending, false);
    m_unitsMoved = false;
    m_measurementsChanged = false;
    m_rename.reset();
    m_stack->clear();
    m_currentSnapshot = m_target.capture();
    m_pendingDescription.clear();
    if (wasPending) emit pendingChanged();
}

bool ProjectUndoManager::renameUnit(const UnitRename& change) {
    if (m_restoring || m_currentSnapshot.isEmpty()) return false;
    if (m_pending && (!m_rename || m_rename->id != change.id)) commitPending();
    if (!m_target.setUnitName(change.id, change.after)) return false;
    if (!m_rename) m_rename = change;
    else m_rename->after = change.after;
    scheduleCheckpoint(tr("修改单元名称"));
    emit unitRenamed();
    return true;
}

void ProjectUndoManager::replayName(const QString& id, const QString& name) {
    m_restoring = true;
    const bool restored = m_target.setUnitName(id, name);
    if (restored) {
        m_currentSnapshot = m_target.capture();
        emit unitRenamed();
    }
    m_restoring = false;
    if (!restored) emit restoreFailed(tr("找不到设备 %1").arg(id));
}

void ProjectUndoManager::replayMovement(const MovementState& state) {
    m_restoring = true;
    const bool restored = m_target.applyMovement(state);
    if (restored) m_currentSnapshot = m_target.capture();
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
    const bool measured = std::exchange(m_measurementsChanged, false);
    const bool moved = std::exchange(m_unitsMoved, false);
    const auto rename = std::exchange(m_rename, std::nullopt);
    const QByteArray next = m_target.capture();
    if (next == m_currentSnapshot) {
        m_pendingDescription.clear();
        if (wasPending) emit pendingChanged();
        return;
    }
    const QString description = m_pendingDescription.isEmpty()
        ? QStringLiteral("编辑项目") : m_pendingDescription;
    // A movement signal is only a hint. Mixed edits require a full snapshot.
    auto movement = moved ? m_target.unitMovement(m_currentSnapshot, next) : std::nullopt;
    auto measurements = measured ? m_target.measurementEdit(m_currentSnapshot, next) : std::nullopt;
    if (measurements) {
        m_stack->push(new AppliedCommand<MeasurementState>(description,
            std::move(measurements->before), std::move(measurements->after),
            [this](const MeasurementState& state) {
                m_restoring = true;
                const bool ok = m_target.applyMeasurements(state);
                if (ok) m_currentSnapshot = m_target.capture();
                m_restoring = false;
                if (!ok) emit restoreFailed(tr("实测数据所属方案已变更"));
            }));
    } else if (movement) {
        m_stack->push(new AppliedCommand<MovementState>(description,
            std::move(movement->before), std::move(movement->after),
            [this](const MovementState& state) { replayMovement(state); }));
    } else if (rename && m_target.isUnitRename(m_currentSnapshot, next, *rename)) {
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
    const bool restored = m_target.restore(snapshot, &error);
    if (restored) m_currentSnapshot = snapshot;
    if (m_afterRestore) m_afterRestore();
    m_restoring = false;
    if (!restored) emit restoreFailed(error);
    return restored;
}

} // namespace afs
