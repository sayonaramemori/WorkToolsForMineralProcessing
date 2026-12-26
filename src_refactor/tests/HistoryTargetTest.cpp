#include "history/ProjectUndoManager.h"
#include <QCoreApplication>
#include <QUndoStack>

using namespace afs;
#define CHECK(condition) do { if (!(condition)) qFatal("line %d: %s", __LINE__, #condition); } while (false)

// No application scene, project JSON, or file system is needed for replay.
class MemoryTarget final : public HistoryTarget {
public:
    QString name{"A"};
    int x{0};
    int restores{0};

    QByteArray capture() const override { return name.toUtf8() + '/' + QByteArray::number(x); }
    bool restore(const QByteArray& bytes, QString*) override {
        ++restores;
        name = QString::fromUtf8(bytes.first(bytes.indexOf('/')));
        x = bytes.mid(bytes.indexOf('/') + 1).toInt();
        return true;
    }
    bool setUnitName(const QString& id, const QString& value) override {
        if (id != "unit") return false;
        name = value;
        return true;
    }
    bool applyMovement(const MovementState& state) override {
        x = state.positions.value("unit").toPoint().x();
        return true;
    }
    bool isUnitRename(const QByteArray& before, const QByteArray& after,
                      const UnitRename& change) const override {
        return before == change.before.toUtf8() + '/' + QByteArray::number(x)
            && after == capture();
    }
    std::optional<UnitMovement> unitMovement(
        const QByteArray& before, const QByteArray& after) const override {
        const auto prefix = name.toUtf8() + '/';
        if (!before.startsWith(prefix) || after != capture()) return std::nullopt;
        UnitMovement change;
        change.before.positions.insert("unit", QPointF(before.mid(prefix.size()).toInt(), 0));
        change.after.positions.insert("unit", QPointF(x, 0));
        return change;
    }
};

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    MemoryTarget target;
    int starts = 0, finishes = 0;
    ProjectUndoManager history(target, [&] { ++starts; }, [&] { ++finishes; });
    history.initialize();
    CHECK(!history.renameUnit({"missing", "A", "B"}));
    CHECK(history.renameUnit({"unit", "A", "B"}));
    history.markClean();
    history.noteMovement();
    target.x = 12;
    history.scheduleCheckpoint();
    history.undo();
    CHECK(target.capture() == "B/0" && history.isClean());
    history.undo();
    CHECK(target.capture() == "A/0" && !history.isClean());
    history.redo();
    history.redo();
    CHECK(target.capture() == "B/12" && target.restores == 0);
    history.noteMovement();
    target.x = 24;
    target.name = "C";
    history.undo();
    CHECK(target.capture() == "B/12" && starts == 1 && finishes == 1);
    history.redo();
    CHECK(target.capture() == "C/24" && starts == 2 && finishes == 2);
    history.undo();
    CHECK(history.renameUnit({"unit", "B", "D"}));
    history.commitPending();
    CHECK(!history.stack()->canRedo() && target.capture() == "D/12");
    history.shutdown();
    qInfo("Detached history checks passed");
}
