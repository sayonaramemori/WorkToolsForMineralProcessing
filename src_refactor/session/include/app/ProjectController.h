#pragma once

#include "app/SceneHistoryTarget.h"
#include "history/ProjectUndoManager.h"
#include "document/FlowsheetSnapshot.h"
#include <QPointF>

namespace afs {
class ProjectSession;

class ProjectController final : public QObject {
    Q_OBJECT
public:
    explicit ProjectController(ProjectSession& session);
    void create(const QPointF& center = {});
    bool open(const QString& path, QString* error = nullptr);
    bool save(const QString& path, QString* error = nullptr);
    const QString& path() const { return m_path; }
    bool isDirty() const { return m_path.isEmpty() || !m_history.isClean(); }
    bool needsSavePrompt();
    FlowsheetSnapshot snapshot() const;
    ProjectUndoManager& history() { return m_history; }

signals:
    void stateChanged();
    void streamsChanged();
    void projectRestored();

private:
    ProjectSession& m_session;
    QString m_path;
    bool m_replacing{false};
    SceneHistoryTarget m_historyTarget;
    ProjectUndoManager m_history;
    void refreshStreams(bool labelsOnly = false);
    void finishReplacement(const QString& path);
    void checkpoint(const QString& description);
};
} // namespace afs
