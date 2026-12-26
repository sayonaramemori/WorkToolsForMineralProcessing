#include "app/CanvasController.h"
#include "app/MainWindow.h"

#include "editor/CanvasView.h"

#include <QGraphicsScene>
#include <QInputDialog>
#include <QStatusBar>

namespace afs {

namespace {
QPointF canvasCenter(const CanvasView& view) {
    return view.mapToScene(view.viewport()->rect().center());
}

} // namespace

void MainWindow::addEquipment(const QString& definitionId) {
    const auto* definition = m_canvas->equipment().find(definitionId);
    if (!definition) return;
    std::optional<double> percent;
    if (definition->kind == UnitKind::BinarySplitter) {
        bool accepted = false;
        percent = QInputDialog::getDouble(
            this, tr("添加二分流器"), tr("左支路比例（右支路自动补足至 100%）"),
            50.0, 0.1, 99.9, 1, &accepted);
        if (!accepted) return;
    }
    if (!m_canvas->addEquipment(definitionId, canvasCenter(*m_view), percent))
        statusBar()->showMessage(tr("设备参数无效"), 3000);
}

void MainWindow::resizeSelectedUnits(double delta) {
    const auto result = m_canvas->resizeSelection(delta);
    if (result.resizedConnections > 0 && result.resizedUnits > 0) {
        statusBar()->showMessage(tr("已调整 %1 个设备尺寸和 %2 条连线长度")
                                     .arg(result.resizedUnits).arg(result.resizedConnections), 3000);
    } else if (result.resizedConnections > 0) {
        statusBar()->showMessage(tr("已调整 %1 条连线长度").arg(result.resizedConnections), 3000);
    } else if (result.resizedUnits > 0) {
        statusBar()->showMessage(tr("已调整 %1 个设备，当前宽度或直径：%2")
                                     .arg(result.resizedUnits).arg(result.lastUnitWidth, 0, 'f', 0), 3000);
    } else if (m_scene->selectedItems().isEmpty()) {
        statusBar()->showMessage(tr("请先选中设备、入料线或产品线"), 3000);
    } else {
        statusBar()->showMessage(tr("所选对象不支持此操作，或已达到允许的最小/最大长度"), 3000);
    }
}

void MainWindow::disconnectSelectedLines() {
    const int disconnected = m_canvas->disconnectSelection();
    statusBar()->showMessage(disconnected > 0
        ? tr("已断开 %1 条浮选单元连接线").arg(disconnected)
        : tr("请先选中已连接的产品线、产品汇流或入料回流汇合点"), 3000);
}

} // namespace afs
