#include "app/CanvasController.h"
#include "app/MainWindow.h"
#include "app/FlowTemplatePreviewSession.h"
#include "annotations/AnnotationManager.h"
#include "document/FlowsheetDocument.h"
#include "editor/FlowsheetScene.h"
#include "preferences/ThemeService.h"
#include "ui/AnnotationTextStyleDialog.h"
#include "ui/OperationLogDock.h"
#include "ui/TerminalProductDock.h"
#include <QAction>
#include <QLabel>
#include <QSignalBlocker>

namespace afs {


void MainWindow::appendOperationLog(const QString& message) {
    if (m_operationLog) m_operationLog->appendMessage(message);
}

void MainWindow::editAnnotationTextStyle() {
    if (const auto settings = editAnnotationTextStyleDialog(this, m_document->annotationTextSettings()))
        m_document->setAnnotationTextSettings(*settings);
}

void MainWindow::refreshSelectionStatus() {
    const auto selected = m_canvas->selectedUnits();
    if (selected.ids.isEmpty()) {
        m_selectionStatusLabel->setText(tr("当前未选中流程单元"));
        return;
    }
    QString text = tr("当前已选中：“%1 %2”").arg(selected.firstType, selected.firstName);
    if (selected.ids.size() > 1) text += tr("（共 %1 个单元）").arg(selected.ids.size());
    m_selectionStatusLabel->setText(text);
}

void MainWindow::applyTheme(bool dark, bool saveSetting) {
    m_darkTheme = dark;
    m_scene->setBackgroundBrush(ThemeService::applyApplicationPalette(dark));
    if (m_themeAction) {
        const QSignalBlocker blocker(m_themeAction);
        m_themeAction->setChecked(dark);
        m_themeAction->setText(dark ? tr("明亮主题") : tr("CAD 暗色画布"));
    }
    static_cast<FlowsheetScene*>(m_scene)->refreshAppearance();
    if (m_terminalDock) m_terminalDock->refreshAppearance();
    if (m_annotationManager) m_annotationManager->refreshAppearance();
    if (m_templatePreview) m_templatePreview->refreshAppearance(m_document->annotationTextSettings());
    if (saveSetting) ThemeService::saveDarkPreference(dark);
}

} // namespace afs
