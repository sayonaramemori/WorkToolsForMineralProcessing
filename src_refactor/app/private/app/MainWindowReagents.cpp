#include "app/CanvasClipboard.h"
#include "app/MainWindow.h"
#include "annotations/AnnotationManager.h"
#include "editor/CanvasView.h"
#include "editor/FlowsheetScene.h"
#include <QStatusBar>

namespace afs {
void MainWindow::setupReagentClipboard() {
    connect(m_annotationManager, &AnnotationManager::reagentCopyRequested, this, &MainWindow::copyReagentAnnotation);
    connect(m_annotationManager, &AnnotationManager::reagentPasteRequested, this, &MainWindow::pasteReagentAnnotation);
}

void MainWindow::copyReagentAnnotation(const QString& id) {
    if (!m_clipboard->copyReagent(id)) {
        statusBar()->showMessage(tr("该药剂标注已不存在，请重新选择。"), 4000); return;
    }
    statusBar()->showMessage(tr("已复制药剂标注，选中目标物流线后按 Ctrl+V，或右键粘贴。"), 4000);
}

void MainWindow::pasteReagentAnnotation(const QString& streamId) {
    const auto result = m_clipboard->pasteReagent(streamId);
    if (result == CanvasClipboard::ReagentPaste::UnknownStream) {
        statusBar()->showMessage(tr("目标物流已不存在，请重新选择线路。"), 4000); return;
    }
    if (result == CanvasClipboard::ReagentPaste::Empty) {
        statusBar()->showMessage(tr("请先复制一条药剂标注。"), 4000); return;
    }
    for (auto* item : m_scene->selectedItems()) m_view->ensureVisible(item, 24, 24);
    statusBar()->showMessage(tr("已将药剂标注粘贴到 %1").arg(streamId), 4000);
}
}
