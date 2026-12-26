#include "app/ScenarioController.h"
#include "document/FlowsheetDocument.h"
#include "document/FlowsheetSnapshot.h"
#include <QCoreApplication>

using namespace afs;
#define CHECK(condition) do { if (!(condition)) qFatal("line %d: %s", __LINE__, #condition); } while (false)

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    FlowsheetDocument document;
    ScenarioController scenarios(document);
    CHECK(!scenarios.removeCurrent() && !scenarios.list().canRemove());
    CHECK(!scenarios.select(-1) && !scenarios.add("   ", false));
    document.setDryMass("1:left", 20);
    document.setProductName("1:left", "精矿");
    CHECK(scenarios.add("  复制   测试  ", true));
    const auto copy = scenarios.list();
    CHECK(copy.current == 1 && copy.currentName() == "复制 测试");
    CHECK(copy.entries.first().id != copy.entries.last().id);
    CHECK(document.measurement("1:left").dryMass == 20);
    document.setDryMass("1:left", 35);
    CHECK(scenarios.renameCurrent("对照"));
    CHECK(scenarios.select(0) && document.measurement("1:left").dryMass == 20);
    CHECK(scenarios.add("空白", false) && !document.measurement("1:left").dryMass);
    FlowsheetSnapshot flow;
    CHECK(!scenarios.comparison(flow));
    flow.reportStreams.append(StreamDescriptor{"1:left", "产品"});
    flow.terminalProducts = flow.reportStreams;
    const auto comparison = scenarios.comparison(flow);
    CHECK(comparison && comparison->names.value("1:left") == "精矿");
    CHECK(comparison->streams == flow.reportStreams && comparison->scenarios.size() == 3);
    CHECK(scenarios.removeCurrent() && scenarios.list().currentName() == "对照");
    CHECK(document.measurement("1:left").dryMass == 35);
    CHECK(scenarios.removeCurrent() && !scenarios.removeCurrent());
    CHECK(comparison->scenarios.size() == 3);
    qInfo("QtCore scenario controller checks passed");
}
