#include "app/MainWindow.h"
#include "core/UnitRegistry.h"
#include <QAction>
#include <QDir>
#include <QFile>
#include <QMenu>
#include <QStandardPaths>

namespace afs {
void MainWindow::populateEquipmentMenu(QMenu* flowMenu) {
    UnitRegistry registry;
    const QDir directory(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
                         + "/equipment");
    for (const QString& fileName : directory.entryList({"*.json"}, QDir::Files, QDir::Name)) {
        QFile file(directory.filePath(fileName));
        QString error;
        if (!file.open(QIODevice::ReadOnly)) error = file.errorString();
        else if (file.size() > 65536) error = tr("配置超过 64 KiB");
        else registry.registerJson(file.readAll(), error);
        if (!error.isEmpty()) {
            qWarning().noquote() << file.fileName() << error;
            appendOperationLog(tr("未加载设备 %1，%2").arg(fileName, error));
        }
    }

    QHash<QString, QMenu*> groups;
    for (const auto& definition : registry.definitions()) {
        QMenu* menu = flowMenu;
        if (!definition.group.isEmpty()) {
            auto& group = groups[definition.group];
            if (!group) group = flowMenu->addMenu(tr("添加%1").arg(definition.group));
            menu = group;
        }
        auto* action = menu->addAction(tr("添加%1").arg(definition.name));
        if (definition.kind == UnitKind::BallMill) action->setObjectName("addBallMillAction");
        else if (definition.kind == UnitKind::Thickener) action->setObjectName("addThickenerAction");
        else action->setObjectName("add-" + definition.id);
        connect(action, &QAction::triggered, this, [this, definition] { addEquipment(definition); });
    }
}
} // namespace afs
