#include "app/MainWindow.h"

#include <QAbstractButton>
#include <QApplication>
#include <QFont>
#include <QMessageBox>
#include <QTimer>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setStyle("Fusion");
    QApplication::setApplicationName("AutoFlotationSheetRefactor");
    QApplication::setOrganizationName("AutoFlotationSheetRefactor");
    app.setFont(QFont("Microsoft YaHei", 10));
    afs::MainWindow window;
    window.show();
    const QStringList arguments = app.arguments();
    const int openProjectArgument = arguments.indexOf(QStringLiteral("--open-project"));
    bool loaded = openProjectArgument < 0;
    if (openProjectArgument >= 0 && openProjectArgument + 1 < arguments.size()) {
        const QString projectPath = arguments.at(openProjectArgument + 1);
        QTimer::singleShot(0, &window, [&window, &loaded, projectPath] {
            loaded = window.openProject(projectPath);
        });
    }
    if (arguments.contains("--smoke-test") || qEnvironmentVariableIsSet("AFS_SMOKE_TEST")) {
        // A startup project is loaded asynchronously and may first need to
        // discard the unsaved blank document. Keep the smoke route entirely
        // non-interactive so it exercises the same load/teardown sequence.
        for (int delay = 100; delay <= 700; delay += 100) {
            QTimer::singleShot(delay, &app, [] {
                for (auto* widget : QApplication::topLevelWidgets()) {
                    if (auto* messageBox = qobject_cast<QMessageBox*>(widget)) {
                        if (auto* discard = messageBox->button(QMessageBox::Discard)) discard->click();
                        else messageBox->reject();
                    }
                }
            });
        }
        // A blank window is initially dirty. Avoid opening a new save prompt
        // after the last dismissal timer; stack unwinding still destroys it.
        QTimer::singleShot(800, &app, [&app, &loaded] { app.exit(loaded ? 0 : 1); });
    }
    return app.exec();
}
