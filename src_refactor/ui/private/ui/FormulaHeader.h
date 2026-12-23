#pragma once

#include <QAbstractTextDocumentLayout>
#include <QHeaderView>
#include <QPainter>
#include <QStyleOptionHeader>
#include <QTextDocument>

namespace afs {

class FormulaHeader final : public QHeaderView {
public:
    explicit FormulaHeader(QWidget* parent) : QHeaderView(Qt::Horizontal, parent) {}
    static constexpr int HtmlRole = Qt::UserRole + 1;

protected:
    void paintSection(QPainter* painter, const QRect& rect, int index) const override {
        const QString html = model()->headerData(index, orientation(), HtmlRole).toString();
        if (html.isEmpty()) {
            QHeaderView::paintSection(painter, rect, index);
            return;
        }
        QStyleOptionHeader option;
        initStyleOption(&option);
        initStyleOptionForIndex(&option, index);
        option.rect = rect;
        option.text.clear();
        painter->save();
        style()->drawControl(QStyle::CE_Header, &option, painter, this);
        QTextDocument document;
        document.setDefaultFont(painter->font());
        document.setDocumentMargin(0);
        document.setHtml(html);
        painter->setClipRect(rect, Qt::IntersectClip);
        painter->translate(rect.x() + qMax(2.0, (rect.width() - document.idealWidth()) / 2),
                           rect.y() + (rect.height() - document.size().height()) / 2);
        QAbstractTextDocumentLayout::PaintContext context;
        context.palette.setColor(QPalette::Text, option.palette.color(QPalette::ButtonText));
        document.documentLayout()->draw(painter, context);
        painter->restore();
    }
};
}
