#include "app/MainWindow.h"
#include "app/ProjectSession.h"
#include "persistence/ProjectSerializer.h"
#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QFile>
#include <QMessageBox>
#include <QPointer>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QUndoStack>

using namespace afs;
#define CHECK(condition) do { if (!(condition)) qFatal("line %d: %s", __LINE__, #condition); } while (false)

static void lifecycle(const QTemporaryDir& dir) {
    const auto first = dir.filePath("a.json");
    const auto second = dir.filePath("b.json");
    QFile broken(dir.filePath("broken.json"));
    CHECK(broken.open(QIODevice::WriteOnly));
    broken.write("{");
    broken.close();

    ProjectSession a, b;
    auto& project = a.project;
    auto& history = project.history();
    project.create();
    b.project.create();
    CHECK(project.needsSavePrompt());
    a.document.setCalculationResult(a.calculations.calculate());
    CHECK(project.save(first));
    CHECK(!project.isDirty());
    a.document.setProductName("1:left", "一");
    CHECK(project.isDirty());
    CHECK(!project.save(dir.path()));
    CHECK(project.path() == first && project.isDirty());
    history.undo();
    CHECK(!project.isDirty() && a.document.calculationResult());
    history.redo();
    CHECK(project.isDirty() && a.document.productName("1:left") == "一");
    CHECK(project.save(second));
    CHECK(!project.needsSavePrompt());
    CHECK(b.document.productName("1:left").isEmpty() && b.project.path().isEmpty());

    a.document.setProductName("1:left", "二");
    const auto before = ProjectSerializer::serialize(a.scene, a.document);
    const auto index = history.stack()->index();
    QSignalSpy replacements(&a.scene, &FlowsheetScene::designAboutToBeReplaced);
    QString error;
    CHECK(!project.open(broken.fileName(), &error) && !error.isEmpty());
    CHECK(replacements.isEmpty() && history.stack()->index() == index);
    CHECK(project.path() == second && project.isDirty());
    CHECK(ProjectSerializer::serialize(a.scene, a.document) == before);
    history.undo();
    CHECK(!project.isDirty() && a.document.productName("1:left") == "一");

    a.document.setProductName("1:left", "三");
    CHECK(project.open(first));
    CHECK(a.document.productName("1:left").isEmpty() && a.document.calculationResult());
    CHECK(project.open(second));
    QTest::qWait(300);
    CHECK(a.document.productName("1:left") == "一" && a.document.calculationResult());
    CHECK(history.stack()->count() == 0 && !project.isDirty());
    a.scene.notifyTopologyChanged();
    CHECK(!a.document.calculationResult());
    project.create();
    CHECK(project.path().isEmpty() && !history.stack()->canUndo());
    CHECK(a.document.productName("1:left").isEmpty());
}

static void windowLifecycle(const QTemporaryDir& dir) {
    QPointer<ProjectController> project;
    {
        MainWindow window;
        window.show();
        QApplication::processEvents();
        project = window.findChild<ProjectController*>();
        auto* document = window.findChild<FlowsheetDocument*>();
        CHECK(project && document && window.windowTitle().endsWith('*'));
        CHECK(project->save(dir.filePath("window.json")));
        CHECK(!window.windowTitle().endsWith('*'));
        QAction* undo = nullptr;
        for (auto* action : window.findChildren<QAction*>())
            if (action->shortcut() == QKeySequence::Undo) undo = action;
        CHECK(undo && !undo->isEnabled());
        document->setProductName("1:left", "立即撤销");
        CHECK(undo->isEnabled());
        undo->trigger();
        CHECK(!window.windowTitle().endsWith('*') && document->productName("1:left").isEmpty());
        document->setProductName("1:left", "临时编辑");
        document->setProductName("1:left", {});
        QTest::qWait(300);
        CHECK(!window.windowTitle().endsWith('*') && !undo->isEnabled());
        document->setProductName("1:left", "编辑");
        CHECK(window.windowTitle().endsWith('*'));
        bool prompted = false;
        QTimer::singleShot(0, &window, [&] {
            auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            CHECK(box);
            prompted = true;
            box->button(QMessageBox::Cancel)->click();
        });
        CHECK(!window.close() && prompted);
        project->history().undo();
        CHECK(!window.windowTitle().endsWith('*'));
        project->history().redo();
        CHECK(window.windowTitle().endsWith('*'));
        project->history().undo();
        CHECK(window.close());
        document->setProductName("1:left", "待提交");
    }
    CHECK(!project);
    QTest::qWait(300);
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QTemporaryDir dir;
    CHECK(dir.isValid());
    lifecycle(dir);
    windowLifecycle(dir);
    qInfo("Project session and window checks passed");
}
