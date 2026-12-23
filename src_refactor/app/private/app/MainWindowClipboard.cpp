#include "app/CanvasClipboard.h"
#include "app/MainWindow.h"
#include <QStatusBar>

namespace afs {
void MainWindow::copyCanvasSelection() {
    const auto result = m_clipboard->copySelection();
    if (m_clipboard->kind() == CanvasClipboard::Kind::FlowGroup) {
        statusBar()->showMessage(tr("已复制 %1 个单元、%2 条连接、%3 个文字标注、%4 个药剂标注")
            .arg(result.units).arg(result.connections).arg(result.notes).arg(result.reagents), 3000);
    } else if (m_clipboard->kind() == CanvasClipboard::Kind::Reagent) {
        statusBar()->showMessage(tr("已复制药剂标注，选中目标物流线后按 Ctrl+V，或右键粘贴。"), 4000);
    } else {
        statusBar()->showMessage(tr("请选择流程单元、自定义文字或一条药剂标注进行复制。"), 4000);
    }
}

void MainWindow::pasteCanvasSelection() {
    if (m_clipboard->kind() == CanvasClipboard::Kind::Empty) {
        statusBar()->showMessage(tr("请先复制流程单元、自定义文字或一条药剂标注。"), 4000);
        return;
    }
    if (m_clipboard->kind() == CanvasClipboard::Kind::FlowGroup) {
        const auto result = m_clipboard->pasteGroup();
        statusBar()->showMessage(tr("已粘贴 %1 个单元、%2 条连接、%3 个文字标注、%4 个药剂标注")
            .arg(result.units).arg(result.connections).arg(result.noteIds.size()).arg(result.reagents), 3000);
        return;
    }
    const auto streamId = m_clipboard->selectedTarget();
    if (streamId.isEmpty()) {
        statusBar()->showMessage(tr("请单击选中一段可明确区分的目标物流线，再按 Ctrl+V 粘贴药剂标注。"), 4000);
        return;
    }
    pasteReagentAnnotation(streamId);
}
}
