#include "app/CanvasClipboard.h"
#include "app/UnitIds.h"
#include "adapters/CanvasTopologyBuilder.h"
#include "annotations/AnnotationManager.h"
#include "document/FlowsheetDocument.h"
#include "clipboard/FlowGroupSnapshotOperations.h"
#include "history/ProjectUndoManager.h"
#include "annotations/AnnotationItem.h"
#include "annotations/ReagentAnnotationItem.h"
#include "editor/FlowsheetScene.h"
#include "graphics/items/FeedJunctionItem.h"
#include "graphics/items/FlotationUnitItem.h"
#include "graphics/items/InputLineItem.h"
#include "graphics/items/MergeJunctionItem.h"
#include "graphics/items/ProductLineItem.h"

namespace afs {
CanvasClipboard::CanvasClipboard(FlowsheetScene& scene, FlowsheetDocument& document,
                                 AnnotationManager& annotations, ProjectUndoManager& history)
    : m_scene(scene), m_document(document), m_annotations(annotations), m_history(history) {}

flow_group::CopyResult CanvasClipboard::copySelection() {
    m_kind = Kind::Empty;
    const auto selected = m_scene.selectedItems();
    if (selected.size() == 1) {
        if (auto* reagent = dynamic_cast<ReagentAnnotationItem*>(selected.front())) {
            copyReagent(reagent->record().id);
            return {};
        }
    }
    const auto copied = m_group.copy(m_scene, m_document);
    if (copied.units || copied.notes) m_kind = Kind::FlowGroup;
    return copied;
}

flow_group::PasteResult CanvasClipboard::pasteGroup() {
    if (m_kind != Kind::FlowGroup) return {};
    m_history.commitPending();
    UnitIds ids(m_scene);
    const auto result = m_group.paste(m_scene, m_document, [&ids] { return ids.next(); });
    finishPaste(result);
    return result;
}

flow_group::CopyResult CanvasClipboard::captureTemplate(flow_group::Snapshot& snapshot) const {
    return flow_group::capture(m_scene, m_document, snapshot);
}

flow_group::PasteResult CanvasClipboard::insertTemplate(const flow_group::Snapshot& snapshot,
                                                        QPointF offset) {
    m_history.commitPending();
    UnitIds ids(m_scene);
    const auto result = flow_group::paste(snapshot, offset, m_scene, m_document,
                                          [&ids] { return ids.next(); });
    finishPaste(result);
    return result;
}

void CanvasClipboard::finishPaste(const flow_group::PasteResult& result) {
    m_history.commitPending();
    if (result.noteIds.isEmpty() && !result.reagents) return;
    m_annotations.synchronize();
    const QSet<QString> notes(result.noteIds.cbegin(), result.noteIds.cend());
    for (auto* item : m_scene.items()) {
        if (auto* note = dynamic_cast<AnnotationItem*>(item);
            note && notes.contains(note->record().id)) note->setSelected(true);
    }
}

bool CanvasClipboard::copyReagent(const QString& id) {
    if (!m_reagent.copy(m_document.annotationRecord(id))) return false;
    m_kind = Kind::Reagent;
    m_annotations.setReagentPasteAvailable(true);
    return true;
}

QString CanvasClipboard::selectedTarget() const {
    const auto selected = m_scene.selectedItems();
    QString streamId;
    if (selected.size() == 1) {
        auto* item = selected.front();
        if (auto* product = dynamic_cast<ProductLineItem*>(item)) streamId = product->streamId();
        else if (auto* input = dynamic_cast<InputLineItem*>(item)) streamId = input->unit()->unit().id + ":feed";
        else if (auto* merge = dynamic_cast<MergeJunctionItem*>(item)) streamId = merge->selectedAnnotationStreamId();
        else if (auto* feed = dynamic_cast<FeedJunctionItem*>(item)) streamId = feed->selectedAnnotationStreamId();
        else if (auto* reagent = dynamic_cast<ReagentAnnotationItem*>(item)) streamId = reagent->record().ownerId;
    }
    return streamId;
}

CanvasClipboard::ReagentPaste CanvasClipboard::pasteReagent(const QString& stream) {
    const auto snapshot = CanvasTopologyBuilder::build(m_scene);
    if (!snapshot.graph.stream(stream)) return ReagentPaste::UnknownStream;
    const auto record = m_reagent.makePaste(stream, m_document.annotationRecords());
    if (!record) return ReagentPaste::Empty;
    m_history.commitPending();
    m_document.setAnnotationRecord(*record);
    m_annotations.revealPastedReagent(record->id);
    m_history.scheduleCheckpoint(QStringLiteral("粘贴药剂标注"));
    m_history.commitPending();
    return ReagentPaste::Applied;
}
} // namespace afs
