#include "app/MainWindow.h"

#include "app/ProjectSession.h"
#include "ui/ScenarioComparisonDialog.h"
#include "ui/TerminalProductDock.h"

#include <QComboBox>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QSignalBlocker>

namespace afs {

void MainWindow::refreshScenarioUi() {
    if (!m_scenarioCombo) return;
    const QSignalBlocker blocker(m_scenarioCombo);
    const auto state = m_session->scenarios.list();
    m_scenarioCombo->clear();
    for (const auto& scenario : state.entries)
        m_scenarioCombo->addItem(scenario.name, scenario.id);
    m_scenarioCombo->setCurrentIndex(state.current);
    if (m_terminalDock) m_terminalDock->setScenarioName(state.currentName());
}

void MainWindow::addScenario(bool copyCurrent) {
    bool accepted = false;
    const auto state = m_session->scenarios.list();
    const QString suggested = copyCurrent
        ? tr("%1 - 副本").arg(state.currentName())
        : tr("方案 %1").arg(state.entries.size() + 1);
    const QString name = QInputDialog::getText(
        this, copyCurrent ? tr("复制试验方案") : tr("新增试验方案"),
        tr("方案名称"), QLineEdit::Normal, suggested, &accepted);
    if (accepted) m_session->scenarios.add(name, copyCurrent);
}

void MainWindow::renameScenario() {
    bool accepted = false;
    const QString name = QInputDialog::getText(
        this, tr("重命名试验方案"), tr("方案名称"), QLineEdit::Normal,
        m_session->scenarios.list().currentName(), &accepted);
    if (accepted) m_session->scenarios.renameCurrent(name);
}

void MainWindow::deleteScenario() {
    const auto state = m_session->scenarios.list();
    if (!state.canRemove()) {
        QMessageBox::information(this, tr("删除试验方案"), tr("项目至少需要保留一个试验方案。"));
        return;
    }
    if (QMessageBox::question(this, tr("删除试验方案"),
            tr("确定删除“%1”及其文字标注、药剂和实验数据吗？").arg(
                state.currentName())) != QMessageBox::Yes) return;
    m_session->scenarios.removeCurrent();
}

void MainWindow::compareScenarios() {
    auto state = m_session->scenarios.comparison(m_project->snapshot());
    if (!state) {
        QMessageBox::information(this, tr("方案对比"), tr("当前流程没有可对比的终端产品。"));
        return;
    }
    ScenarioComparisonDialog(std::move(*state), this).exec();
}

} // namespace afs
