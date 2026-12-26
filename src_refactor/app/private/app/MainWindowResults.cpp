#include "app/MainWindow.h"
#include "app/CalculationController.h"
#include "document/FlowsheetDocument.h"
#include "editor/FlowsheetScene.h"
#include "graphics/items/FlotationUnitItem.h"
#include "graphics/items/MergeJunctionItem.h"
#include "graphics/items/ProductLineItem.h"
#include "ui/TerminalProductDock.h"
#include <QStatusBar>
#include <algorithm>

namespace afs {

void MainWindow::refreshProductNames() {
    for (auto* item : m_scene->items()) {
        if (auto* unit = dynamic_cast<FlotationUnitItem*>(item)) {
            unit->setNameVisible(m_document->annotationTextSettings().showUnitNames);
        } else if (auto* product = dynamic_cast<ProductLineItem*>(item)) {
            product->setTextSettings(m_document->annotationTextSettings());
            product->setProductName(m_document->productName(product->streamId()));
        } else if (auto* merge = dynamic_cast<MergeJunctionItem*>(item)) {
            merge->setTextSettings(m_document->annotationTextSettings());
            merge->setProductName(m_document->productName(merge->outputStreamId()));
        }
    }
}

void MainWindow::refreshSelectionPanels() {
    schedulePropertyRefresh();
    refreshSelectionStatus();
}

void MainWindow::calculateFlowsheet() {
    auto result = m_calculationController->calculate();
    const bool complete = result.complete;
    const int issueCount = result.issues.size();
    const bool hasBalanceConflict = std::any_of(result.issues.cbegin(), result.issues.cend(),
        [](const topology::TopologyIssue& issue) {
            return issue.code == topology::IssueCode::InconsistentBalance
                && issue.severity == topology::IssueSeverity::Error;
        });
    m_document->setCalculationResult(std::move(result));
    if (!complete) {
        const auto* storedResult = m_document->calculationResult();
        if (storedResult) for (const auto& issue : storedResult->issues) {
            appendOperationLog(tr("%1：%2").arg(
                issue.severity == topology::IssueSeverity::Error ? tr("错误") : tr("提示"),
                issue.message));
        }
    }
    statusBar()->showMessage(complete ? tr("平衡计算成功")
        : tr("计算未完成，共发现 %1 个问题").arg(issueCount), 5000);
    refreshCalculationIssues(hasBalanceConflict);
}

} // namespace afs
