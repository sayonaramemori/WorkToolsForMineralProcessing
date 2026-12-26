#pragma once

#include "history/HistoryTarget.h"
#include <QByteArray>
#include <QObject>
#include <functional>
#include <optional>

class QTimer;
class QUndoStack;

namespace afs {

class ProjectUndoManager final : public QObject {
    Q_OBJECT
public:
    // The target must outlive the manager.
    ProjectUndoManager(HistoryTarget& target,
                       std::function<void()> beforeRestore,
                       std::function<void()> afterRestore,
                       QObject* parent = nullptr);

    void initialize();
    void noteMeasurements() { if (!m_restoring) m_measurementsChanged = true; }
    void noteMovement() { if (!m_restoring) m_unitsMoved = true; }
    void scheduleCheckpoint(const QString& description = QStringLiteral("编辑项目"));
    bool renameUnit(const UnitRename& change);
    void clearHistory();
    void markClean();
    // Flush a discrete command boundary without marking the project clean.
    void commitPending();
    // Cancel delayed work before the target starts tearing down its state.
    void shutdown();
    [[nodiscard]] bool hasPending() const { return m_pending; }
    [[nodiscard]] bool isClean() const;
    [[nodiscard]] QUndoStack* stack() const { return m_stack; }

public slots:
    void undo();
    void redo();

signals:
    void unitRenamed();
    void pendingChanged();
    void restoreFailed(const QString& message);

private:
    bool m_measurementsChanged{false};
    bool m_unitsMoved{false};
    void replayMovement(const MovementState& state);
    std::optional<UnitRename> m_rename;
    void replayName(const QString& id, const QString& name);
    HistoryTarget& m_target;
    QUndoStack* m_stack;
    QTimer* m_timer;
    QByteArray m_currentSnapshot;
    QString m_pendingDescription;
    bool m_pending{false};
    bool m_restoring{false};
    std::function<void()> m_beforeRestore;
    std::function<void()> m_afterRestore;

    bool restore(const QByteArray& snapshot);
};

} // namespace afs
