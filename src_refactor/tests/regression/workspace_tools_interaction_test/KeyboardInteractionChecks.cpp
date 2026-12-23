#include "WorkspaceToolsTestSupport.h"
#include "adapters/CanvasTopologyBuilder.h"
#include "annotations/AnnotationItem.h"
#include "annotations/AnnotationManager.h"
#include "annotations/ReagentAnnotationItem.h"
#include "graphics/items/ProductLineItem.h"
#include "persistence/ProjectSerializer.h"
#include "ui/TerminalProductTableModel.h"
#include <QComboBox>
#include <QLineEdit>
#include <QSignalSpy>
#include <QSortFilterProxyModel>
#include <QTableView>
#include <algorithm>

using namespace afs;
using namespace afs::tests;

void runKeyboardInteractionChecks() {
    ToolsUi ui;
    auto* table = ui.window.findChild<QTableView*>("terminalProductTable");
    auto* filter = ui.window.findChild<QComboBox*>("streamFilterCombo");
    auto* first = [&]() -> FlotationUnitItem* {
        for (auto* item : ui.scene->items())
            if (auto* unit = dynamic_cast<FlotationUnitItem*>(item)) return unit;
        return nullptr;
    }();
    require(table && filter && first, "Keyboard fixture is missing");
    auto* second = new FlotationUnitItem({"keyboard-unit", {4500, 2500}});
    ui.scene->addItem(second);
    require(ui.scene->mergeProducts(first->products().front(), second->products().front(), "keyboard-merge"),
            "Keyboard fixture merge could not be created");
    AnnotationRecord note;
    note.id = note.ownerId = "keyboard-note";
    note.kind = AnnotationKind::UserNote; note.ownerKind = AnnotationOwnerKind::Free;
    note.style = AnnotationStyle::Note; note.text = "文字全选测试";
    note.manualOffset = {-300, -200}; note.manuallyPlaced = true;
    ui.document->setAnnotationRecord(note);
    AnnotationRecord reagent;
    reagent.id = "keyboard-reagent"; reagent.ownerId = first->products().back()->streamId();
    reagent.kind = AnnotationKind::Reagent; reagent.ownerKind = AnnotationOwnerKind::Stream;
    reagent.text = "药剂";
    ui.document->setAnnotationRecord(reagent);
    ui.window.findChild<AnnotationManager*>()->synchronize(); flush();
    const auto before = ProjectSerializer::serialize(*ui.scene, *ui.document);
    QSignalSpy projectChanges(ui.document, &FlowsheetDocument::projectChanged);
    QSignalSpy calculations(ui.document, &FlowsheetDocument::calculationChanged);
    ui.canvas->centerOn(first); ui.canvas->setFocus();
    QTest::keyClick(ui.canvas->viewport(), Qt::Key_A, Qt::ControlModifier); flush();
    int notes = 0, reagents = 0;
    for (auto* item : ui.scene->items()) {
        if (item->isVisible() && item->isEnabled() && item->flags().testFlag(QGraphicsItem::ItemIsSelectable))
            require(item->isSelected(), "Ctrl+A missed a selectable canvas element");
        if (dynamic_cast<AnnotationItem*>(item)) ++notes;
        if (dynamic_cast<ReagentAnnotationItem*>(item)) ++reagents;
    }
    require(first->isSelected() && second->isSelected() && notes > 0 && reagents > 0,
            "Ctrl+A did not cover distant equipment and annotations");

    const auto step = [&](int key, int row, int column) {
        QTest::keyClick(table, static_cast<Qt::Key>(key)); flush();
        const auto expected = table->model()->index(row, column);
        require(table->currentIndex() == expected
            && table->selectionModel()->selectedIndexes() == QModelIndexList{expected},
            QString("Arrow %1 did not select cell %2,%3").arg(key).arg(row).arg(column));
        require(table->hasFocus(), "Arrow navigation moved focus away from the table");
    };
    table->setFocus(); table->setCurrentIndex(table->model()->index(1, 2));
    step(Qt::Key_Right, 1, 3); step(Qt::Key_Left, 1, 2);
    step(Qt::Key_Down, 2, 2); step(Qt::Key_Up, 1, 2);
    // Vertical navigation keeps the exact stream linked to the canvas.
    auto* proxy = qobject_cast<QSortFilterProxyModel*>(table->model());
    const auto* model = qobject_cast<TerminalProductTableModel*>(proxy->sourceModel());
    const auto* stream = model->streamAt(proxy->mapToSource(table->currentIndex()).row());
    auto* linked = CanvasTopologyBuilder::buildItemIndex(*ui.scene).itemForStream(stream->streamId);
    require(linked && linked->isSelected() && ui.scene->selectedItems().size() == 1,
            "Keyboard table navigation did not select its canvas stream");
    // Programmatic canvas-to-table synchronization must not bounce back and
    // collapse a multi-selection merely because the table still has focus.
    ui.scene->clearSelection(); first->setSelected(true); second->setSelected(true); flush();
    require(first->isSelected() && second->isSelected(), "Table focus collapsed a canvas multi-selection");
    table->setCurrentIndex(table->model()->index(0, 0));
    step(Qt::Key_Left, 0, 0); step(Qt::Key_Up, 0, 0);
    const int lastRow = table->model()->rowCount() - 1;
    const int lastColumn = table->model()->columnCount() - 1;
    table->setCurrentIndex(table->model()->index(lastRow, lastColumn));
    step(Qt::Key_Right, lastRow, lastColumn); step(Qt::Key_Down, lastRow, lastColumn);

    filter->setCurrentText("终端产品"); flush();
    require(table->model()->rowCount() >= 2, "Filtered keyboard fixture is too small");
    table->setFocus(); table->setCurrentIndex(table->model()->index(0, 2));
    step(Qt::Key_Down, 1, 2); step(Qt::Key_Up, 0, 2);
    require(filter->currentText() == "终端产品", "Keyboard navigation changed the display filter");

    // F2 enters an editor: arrows and Ctrl+A must continue to operate on text.
    table->setCurrentIndex(table->model()->index(0, TerminalProductTableModel::ProductNameColumn));
    QTest::keyClick(table, Qt::Key_F2); flush();
    auto* editor = qobject_cast<QLineEdit*>(QApplication::focusWidget());
    require(editor && table->isAncestorOf(editor), "F2 did not open the cell editor");
    QTest::keyClicks(editor, "Product");
    editor->setCursorPosition(3);
    const auto editing = table->currentIndex();
    const auto canvasSelection = ui.scene->selectedItems();
    QTest::keyClick(editor, Qt::Key_Left);
    require(editor->cursorPosition() == 2 && table->currentIndex() == editing,
            "Editor left arrow moved to a different cell");
    QTest::keyClick(editor, Qt::Key_Right);
    require(editor->cursorPosition() == 3, "Editor right arrow did not move its caret");
    QTest::keyClick(editor, Qt::Key_Up); QTest::keyClick(editor, Qt::Key_Down);
    require(table->currentIndex() == editing && editor->hasFocus(), "Editor vertical arrows moved to a different cell");
    QTest::keyClick(editor, Qt::Key_A, Qt::ControlModifier);
    require(editor->selectedText() == "Product" && ui.scene->selectedItems() == canvasSelection,
            "Text Ctrl+A was intercepted by canvas select-all");
    QTest::keyClick(editor, Qt::Key_Escape); flush();
    require(table->currentIndex() == editing && table->hasFocus(), "Canceling editing lost the current cell");
    step(Qt::Key_Down, 1, editing.column());
    require(projectChanges.isEmpty() && calculations.isEmpty()
        && ProjectSerializer::serialize(*ui.scene, *ui.document) == before,
            "Keyboard selection or canceled editing modified project content");

    const auto massCell = table->model()->index(0, TerminalProductTableModel::MassColumn);
    table->setCurrentIndex(massCell); QTest::keyClick(table, Qt::Key_F2); flush();
    editor = qobject_cast<QLineEdit*>(QApplication::focusWidget());
    require(editor && table->isAncestorOf(editor), "Mass cell did not open its numeric editor");
    QTest::keyClick(editor, Qt::Key_A, Qt::ControlModifier); QTest::keyClicks(editor, "12.5");
    QTest::keyClick(editor, Qt::Key_Return); flush();
    require(massCell.data(Qt::EditRole).toDouble() == 12.5 && table->hasFocus(),
            "Committing numeric input did not return focus to the table");
    const auto committed = table->currentIndex();
    step(Qt::Key_Down, std::min(committed.row() + 1, table->model()->rowCount() - 1), committed.column());

    // Reconciliation adds columns and horizontal scrolling; arrows use the
    // visible model, including read-only status cells, rather than fixed IDs.
    filter->setCurrentText("全部物流");
    ui.document->setComponents({{"component-1", "Cu"}, {"component-2", "Zn"}, {"component-3", "Pb"}});
    ui.document->setCalculationMode(CalculationMode::DataReconciliation); flush();
    table->setFocus(); table->setCurrentIndex(table->model()->index(0, 0));
    for (int column = 1; column < table->model()->columnCount(); ++column)
        step(Qt::Key_Right, 0, column);
    require(table->viewport()->rect().intersects(table->visualRect(table->currentIndex())),
            "Keyboard navigation did not scroll the current cell into view");
}
