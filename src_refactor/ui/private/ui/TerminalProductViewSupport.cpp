#include <QColor>
#include "ui/TerminalProductViewSupport.h"
#include "ui/TerminalProductTableModel.h"

#include <QDoubleValidator>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPainter>
#include <QStyle>

namespace afs {

void StreamFilterProxyModel::setMode(Mode mode) {
    beginFilterChange(); m_mode = mode; endFilterChange(Direction::Rows);
}

void StreamFilterProxyModel::setSelectedUnitIds(QSet<QString> ids) {
    if (m_selectedUnitIds == ids) return;
    beginFilterChange(); m_selectedUnitIds = std::move(ids);
    endFilterChange(Direction::Rows);
}

bool StreamFilterProxyModel::filterAcceptsRow(int row, const QModelIndex& parent) const {
    const auto* model = qobject_cast<const TerminalProductTableModel*>(sourceModel());
    const auto* stream = model ? model->streamAt(row) : nullptr;
    if (!model || !stream) return false;
    if (m_mode == SelectedUnit) {
        // ownerIds is produced by CanvasTopologyBuilder. It contains both
        // endpoints for a direct product line and the owning junction for a
        // merge/feed stream, so this remains one-hop rather than a recursive
        // traversal of the whole connected circuit.
        for (const auto& ownerId : stream->ownerIds)
            if (m_selectedUnitIds.contains(ownerId)) return true;
        return false;
    }
    if (m_mode == All) return true;
    const QString status = model->index(row, model->statusColumn(), parent)
                               .data(Qt::DisplayRole).toString();
    if (m_mode == Entered) return status == QStringLiteral("实测值")
        || status == QStringLiteral("协调值") || status == QStringLiteral("填写中");
    if (m_mode == NeedsInput) return status == QStringLiteral("填写中")
        || status == QStringLiteral("可填写");
    if (m_mode == Terminal) return stream->terminal;
    if (m_mode == Feed) return stream->feed;
    return stream->recycle;
}

bool CellEditorDelegate::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::KeyPress && qobject_cast<QLineEdit*>(watched)) {
        const auto* key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_Up || key->key() == Qt::Key_Down) {
            // A single-line editor has no vertical caret movement. Consume
            // these keys so they cannot bubble up and navigate the table.
            event->accept();
            return true;
        }
    }
    return QStyledItemDelegate::eventFilter(watched, event);
}

NumberDelegate::NumberDelegate(double maximum, QObject* parent)
    : CellEditorDelegate(parent), m_maximum(maximum) {}

QWidget* NumberDelegate::createEditor(QWidget* parent, const QStyleOptionViewItem&,
                                      const QModelIndex&) const {
    auto* editor = new QLineEdit(parent);
    auto* validator = new QDoubleValidator(0.0, m_maximum, 6, editor);
    validator->setNotation(QDoubleValidator::StandardNotation);
    editor->setValidator(validator); editor->setAlignment(Qt::AlignCenter);
    editor->setFrame(false);
    return editor;
}

void NumberDelegate::setEditorData(QWidget* editor, const QModelIndex& index) const {
    auto* lineEdit = static_cast<QLineEdit*>(editor);
    lineEdit->setText(index.data(Qt::EditRole).toString()); lineEdit->selectAll();
}

void NumberDelegate::setModelData(QWidget* editor, QAbstractItemModel* model,
                                  const QModelIndex& index) const {
    model->setData(index, static_cast<QLineEdit*>(editor)->text(), Qt::EditRole);
}

void StatusDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                           const QModelIndex& index) const {
    QStyleOptionViewItem base(option); initStyleOption(&base, index); base.text.clear();
    QStyledItemDelegate::paint(painter, base, index);
    const QString value = index.data(Qt::DisplayRole).toString();
    const bool ready = value == QStringLiteral("实测值")
        || value == QStringLiteral("计算值") || value == QStringLiteral("协调值");
    const QColor foreground = ready ? QColor("#17864b") : QColor("#a86400");
    QColor background = ready ? QColor("#dff5e8") : QColor("#fff0d6");
    if (option.state & QStyle::State_Selected) {
        background = option.palette.color(QPalette::HighlightedText); background.setAlpha(225);
    }
    const int width = QFontMetrics(option.font).horizontalAdvance(value) + 18;
    const QRect badge(option.rect.center().x() - width / 2,
                      option.rect.center().y() - 12, width, 24);
    painter->save(); painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(Qt::NoPen); painter->setBrush(background);
    painter->drawRoundedRect(badge, 12, 12); painter->setPen(foreground);
    painter->drawText(badge, Qt::AlignCenter, value); painter->restore();
}

} // namespace afs
