#include "ui/TerminalProductDock.h"
#include "ui/TerminalProductTableModel.h"
#include <QInputDialog>
#include <utility>

namespace afs {

void TerminalProductDock::editComponents() {
    QStringList names;
    for (const auto& component : m_model->tableState().components) names.append(component.name);
    bool accepted = false;
    const QString text = QInputDialog::getMultiLineText(
        this, tr("组分设置"), tr("每行填写一个组分名称。下标用 _，上标用 ^，可用花括号分组，例如 SiO_2、SO_4^{2-}。"),
        names.join('\n'), &accepted);
    if (!accepted) return;
    m_session.submit(EditTableComponents{text.split('\n')});
}

} // namespace afs
