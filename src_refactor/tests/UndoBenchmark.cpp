#include "app/ProjectSession.h"
#include "graphics/items/FlotationUnitItem.h"
#include "persistence/ProjectSerializer.h"
#include "process/ProcessGraph.h"
#include <QApplication>
#include <QCryptographicHash>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QUndoStack>
#include <cstdio>

using namespace afs;
#define CHECK(condition) do { if (!(condition)) qFatal("line %d: %s", __LINE__, #condition); } while (false)

namespace {
qint64 residentKiB() {
#ifdef Q_OS_LINUX
    QFile status("/proc/self/status");
    if (status.open(QIODevice::ReadOnly)) {
        for (const auto& line : status.readAll().split('\n'))
            if (line.startsWith("VmRSS:")) return line.simplified().split(' ').at(1).toLongLong();
    }
#endif
    return -1;
}

double milliseconds(auto action) {
    QElapsedTimer timer;
    timer.start();
    action();
    return timer.nsecsElapsed() / 1e6;
}

// Parallel five-stage circuits. Measure every terminal outlet, leaving the
// intermediate flows and external feeds for the solver.
void populate(ProjectSession& session, int units, int scenarios, bool calculated) {
    ProcessDesign design;
    auto& doc = session.document;
    const auto observe = [&](const QString& id, double mass) {
        doc.setDryMass(id, mass);
        doc.setGradePercent(id, 2.0);
    };
    for (int i = 0; i < units; ++i) {
        const auto id = QString::number(i + 1);
        design.appendUnit({id, QPointF((i / 5) * 800, (i % 5) * 500)});
        if (i % 5) design.graph.connections.append({QString::number(i) + ":right", id});
        observe(id + ":left", 10);
        if (i % 5 == 4) observe(id + ":right", 50);
    }
    CHECK(session.scene.replaceDesign(design, nullptr));
    session.scene.notifyTopologyChanged();
    if (calculated) {
        auto result = session.calculations.calculate();
        CHECK(result.complete && result.fullySolved);
        doc.setCalculationResult(std::move(result));
    }
    for (int i = 1; i < scenarios; ++i)
        CHECK(doc.addScenario(QString("Case %1").arg(i + 1), true) == i);
}

struct Step {
    QString operation;
    double edit{}, commit{}, idle{}, undo{}, redo{};
    double readUndo{}, readRedo{}, afterUndo{}, afterRedo{};
};

QByteArray fingerprint(const QByteArray& bytes) {
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
}
} // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    const auto args = app.arguments();
    CHECK(args.size() == 5);
    const int units = args[1].toInt(), scenarios = args[2].toInt(), depth = args[4].toInt();
    const QString workload = args[3];
    CHECK(units > 0 && scenarios > 0);
    const bool fixture = workload == "fixture" || workload == "move-fixture";
    const bool move = workload == "move" || workload == "move-calculated" || workload == "move-fixture";
    const bool calculated = fixture || workload == "calculated" || workload == "move-calculated";
    CHECK(workload == "mixed" || workload == "rename" || calculated || move
          || workload == "resize" || workload == "measure");
    QTemporaryDir dir;
    CHECK(dir.isValid());
    ProjectSession session;
    auto& history = session.project.history();
    CHECK(depth > 0 && depth <= history.stack()->undoLimit());
    QObject::connect(&history, &ProjectUndoManager::restoreFailed,
                     [](const QString& error) { qFatal("%s", qPrintable(error)); });
    if (fixture) {
        CHECK(session.project.open("tests/fixtures/ball-mill-five-recycles.afs.json"));
    } else {
        CHECK(units % 5 == 0);
        populate(session, units, scenarios, calculated);
    }
    const auto file = dir.filePath("initial.json");
    CHECK(session.project.save(file) && session.project.open(file));
    CHECK(session.scene.processGraph().units.size() == units);
    const auto checkResults = [&] {
        CHECK(session.document.scenarios().size() == scenarios);
        for (const auto& scenario : session.document.scenarios()) {
            const auto& result = scenario.calculationResult;
            CHECK(result.has_value() == calculated);
            if (fixture) CHECK(result->values.contains("12:feed"));
            else if (calculated) CHECK(result->complete && result->fullySolved);
        }
    };
    checkResults();

    FlotationUnitItem* unit = nullptr;
    for (auto* item : session.scene.items())
        if (auto* u = dynamic_cast<FlotationUnitItem*>(item); u && u->unit().id == "1") unit = u;
    CHECK(unit);
    unit->setSelected(true);
    const auto snapshot = [&] { return ProjectSerializer::serialize(session.scene, session.document); };
    QVector<QByteArray> expected;
    qint64 totalBytes = 0;
    const auto remember = [&] {
        const auto bytes = snapshot();
        totalBytes += bytes.size();
        expected.append(fingerprint(bytes));
    };
    remember();
    const auto initialBytes = totalBytes;
    QVector<Step> steps(depth);
    // Request the result once before draining the Qt queue. This isolates
    // preview cache misses from other work scheduled by scene restoration.
    const auto readResult = [&] { session.calculations.displayResult(); };
    const auto events = [] { QCoreApplication::processEvents(); };
    events();
    const auto rssBefore = residentKiB();
    // Each step is a completed gesture. Exclude the 200 ms idle interval,
    // queued previews, validation serialization and hashing from timings.
    for (int i = 0; i < depth; ++i) {
        auto& step = steps[i];
        const int operation = workload == "mixed" ? i % 4 : move ? 0
            : workload == "resize" ? 1 : workload == "measure" ? 3 : 2;
        step.operation = QStringList{"move", "resize", "rename", "measure"}.at(operation);
        step.edit = milliseconds([&] {
            switch (operation) {
            case 0: unit->moveBy(5, 2); break;
            case 1: CHECK(session.canvas.resizeSelection(2).resizedUnits == 1); break;
            case 2: CHECK(session.canvas.renameUnit("unit/1", QString("Unit %1").arg(i))); break;
            case 3: session.document.setDryMass("1:left", 11.0 + i); break;
            }
        });
        step.commit = milliseconds([&] { history.commitPending(); });
        CHECK(history.stack()->index() == i + 1 && session.project.isDirty());
        events();
        // The current history manager serializes even at a clean boundary.
        step.idle = milliseconds([&] { history.commitPending(); });
        CHECK(history.stack()->count() == i + 1);
        remember();
    }
    const auto rssFull = residentKiB();
    const auto verify = [&](int index) {
        CHECK(history.stack()->index() == index);
        CHECK(session.project.isDirty() == (index != 0));
        checkResults();
        CHECK(fingerprint(snapshot()) == expected.at(index));
    };
    for (int i = depth - 1; i >= 0; --i) {
        steps[i].undo = milliseconds([&] { history.undo(); });
        steps[i].readUndo = milliseconds(readResult);
        steps[i].afterUndo = milliseconds(events);
        verify(i);
    }
    for (int i = 0; i < depth; ++i) {
        steps[i].redo = milliseconds([&] { history.redo(); });
        steps[i].readRedo = milliseconds(readResult);
        steps[i].afterRedo = milliseconds(events);
        verify(i + 1);
    }
    QJsonArray samples;
    for (const auto& s : steps)
        samples.append(QJsonObject{{"op", s.operation}, {"edit", s.edit}, {"commit", s.commit},
                                   {"idle", s.idle}, {"undo", s.undo}, {"redo", s.redo},
                                   {"readUndo", s.readUndo}, {"readRedo", s.readRedo},
                                   {"afterUndo", s.afterUndo}, {"afterRedo", s.afterRedo}});
    const QJsonObject report{{"units", units}, {"scenarios", scenarios}, {"workload", workload},
                             {"initialBytes", initialBytes}, {"allStatesBytes", totalBytes},
                             {"rssBeforeKiB", rssBefore}, {"rssFullKiB", rssFull},
                             {"qt", qVersion()}, {"samples", samples}};
    std::puts(QJsonDocument(report).toJson(QJsonDocument::Compact).constData());
}
