#pragma once

#include "editor/CanvasProperties.h"
#include <QByteArray>
#include <QObject>
#include <functional>
#include <optional>

class QTimer;
class QUndoStack;

namespace afs {

class FlowsheetDocument;
class FlowsheetScene;
struct MovementState;

class ProjectUndoManager final : public QObject {
    Q_OBJECT
public:
    ProjectUndoManager(FlowsheetScene& scene, FlowsheetDocument& document,
                       std::function<void()> beforeRestore,
                       std::function<void()> afterRestore,
                       QObject* parent = nullptr);

    void initialize();
    void scheduleCheckpoint(const QString& description = QStringLiteral("编辑项目"));
    bool renameUnit(const UnitRename& change);
    void clearHistory();
    void markClean();
    // Flush a discrete command boundary without marking the project clean.
    void commitPending();
    // Must be called before the scene/document referenced by this manager are
    // destroyed. It cancels delayed snapshot work that could otherwise run
    // while Qt is tearing down the window.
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
    bool m_unitsMoved{false};
    void replayMovement(const MovementState& state);
    std::optional<UnitRename> m_rename;
    void replayName(const QString& id, const QString& name);
    FlowsheetScene& m_scene;
    FlowsheetDocument& m_document;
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
