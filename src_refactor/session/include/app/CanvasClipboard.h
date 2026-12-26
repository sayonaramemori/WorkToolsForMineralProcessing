#pragma once
#include "clipboard/FlowGroupClipboard.h"
#include "clipboard/ReagentClipboard.h"

namespace afs {
class ProjectUndoManager;
class AnnotationManager;

class CanvasClipboard final {
public:
    enum class Kind { Empty, FlowGroup, Reagent };
    enum class ReagentPaste { Applied, UnknownStream, Empty };
    CanvasClipboard(FlowsheetScene& scene, FlowsheetDocument& document,
                    AnnotationManager& annotations, ProjectUndoManager& history);
    Kind kind() const { return m_kind; }
    flow_group::CopyResult copySelection();
    flow_group::PasteResult pasteGroup();
    bool copyReagent(const QString& id);
    QString selectedTarget() const;
    ReagentPaste pasteReagent(const QString& stream);
    flow_group::CopyResult captureTemplate(flow_group::Snapshot& snapshot) const;
    flow_group::PasteResult insertTemplate(const flow_group::Snapshot& snapshot, QPointF offset);

private:
    void finishPaste(const flow_group::PasteResult& result);
    FlowsheetScene& m_scene;
    FlowsheetDocument& m_document;
    AnnotationManager& m_annotations;
    ProjectUndoManager& m_history;
    Kind m_kind{Kind::Empty};
    FlowGroupClipboard m_group;
    ReagentClipboard m_reagent;
};
} // namespace afs
