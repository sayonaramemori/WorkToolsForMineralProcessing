#include "process/ProcessCommand.h"
#include "flowio/ProcessJson.h"
#include "flowio/ProjectFormat.h"
#include "document/FlowsheetDocument.h"
#include "calculation/FlowsheetCalculationService.h"
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <cmath>

using namespace afs;
#define CHECK(condition) do { if (!(condition)) qFatal("line %d: %s", __LINE__, #condition); } while (false)

static void compare(const FlowsheetSnapshot& a, const FlowsheetSnapshot& b) {
    CHECK(a.reportStreams == b.reportStreams && a.terminalProducts == b.terminalProducts);
    CHECK(a.productStreams == b.productStreams && a.graph.nodeIds() == b.graph.nodeIds());
    CHECK(a.graph.streamIds() == b.graph.streamIds());
    for (const auto& id : a.graph.streamIds()) {
        CHECK(a.graph.stream(id)->source == b.graph.stream(id)->source);
        CHECK(a.graph.stream(id)->target == b.graph.stream(id)->target);
    }
}

static void roundTrip(const QJsonObject& root) {
    QString error;
    ProcessDesign original, restored;
    CHECK(ProcessJson::read(root, original, &error));
    QJsonObject copy = root;
    ProcessJson::write(original, copy);
    CHECK(ProcessJson::read(copy, restored, &error));
    compare(original.graph.snapshot().value(), restored.graph.snapshot().value());
    QJsonObject second = root;
    ProcessJson::write(restored, second);
    CHECK(second == copy);
}

static void commands() {
    ProcessGraph graph;
    for (const auto* id : {"A", "B", "C", "D"}) graph.units.append(ProcessUnit{id});
    auto apply = [&](const ProcessCommand& command) {
        auto next = ProcessCommandDispatcher::prepare(graph, command);
        CHECK(next);
        graph = std::move(*next);
    };
    apply(ConnectStream{"A:left", "B"});
    apply(ConnectStream{"B:left", "A", ConnectionMode::Automatic, "F"});
    CHECK(graph.feedJunctions.first().hasExternalFeed);
    CHECK(!ProcessCommandDispatcher::prepare(graph, DisconnectFeed{"F", "missing"}));
    apply(DisconnectFeed{"F", {}});
    apply(MergeProducts{"M", "C:right", "D:right"});
    apply(ExtendMerge{"M", "B:right"});
    apply(ConnectStream{"M:output", "B", ConnectionMode::Automatic, "F"});
    CHECK(graph.feedJunctions.first().processStream == "A:left");
    CHECK(!ProcessCommandDispatcher::prepare(graph, ExtendMerge{"M", "A:right"}));
    apply(SplitMerge{"M"});
    CHECK(graph.feedJunctions.isEmpty() && graph.connections.first().sourceStreamId == "A:left");
    CHECK(!ProcessCommandDispatcher::prepare(graph, RemoveUnits{{"B","missing"}}));
    apply(RemoveUnits{{"B","C"}});
    CHECK(graph.units.size() == 2 && graph.connections.isEmpty());
}

int main(int argc, char** argv) {
    commands();
    QCoreApplication app(argc, argv);
    ProcessDesign design;
    for (const auto& id : {"A", "B", "C", "D"}) design.appendUnit({id, {}});
    auto& g = design.graph;
    g.connections.append(DirectConnection{"A:left", "B"});
    g.productMerges.append(ProductMerge{"M", {"B:left", "C:left"}, {}});
    g.feedJunctions.append(FeedJunction{"F", "C", "A:right", {"M:output", "D:right"}, false});
    design.layout.routes["M:output"] = {-75, 66};
    design.layout.mergeYs["M"] = 130;
    design.layout.units["C"].terminalLengths["left"] = 190;
    const auto snapshot = g.snapshot();
    CHECK(snapshot);
    CHECK(snapshot->graph.externalFeedStreams() == QStringList({"A:feed", "D:feed"}));
    CHECK(snapshot->graph.stream("M:output")->target->nodeId == "F");
    CHECK(snapshot->graph.stream("F:output")->target->nodeId == "C");
    for (const auto& d : snapshot->productStreams) {
        if (d.streamId == "B:left") CHECK(d.mergeBranch && d.recycle && !d.feed);
        if (d.streamId == "A:right") CHECK(!d.mergeBranch && !d.recycle && d.feed);
    }
    design.layout.units["A"].position = {500, 30};
    design.layout.units["B"].width = 540;
    compare(*snapshot, g.snapshot().value());

    QJsonObject root{{"format", "AutoFlotationSheet"}, {"version", project_serialization::FormatVersion}};
    ProcessJson::write(design, root);
    roundTrip(root);
    QString error;
    auto broken = root;
    broken.insert("connections", QJsonArray{QJsonObject{{"source", "A:left"}, {"targetUnit", "missing"}}});
    CHECK(!ProcessJson::read(broken, design, &error) && !error.isEmpty());
    compare(*snapshot, design.graph.snapshot().value());
    CHECK(design.layout.routes.value("M:output").x == -75);
    for (const auto& link : QVector<DirectConnection>{{"A:left","D"}, {"B:right","B"},
                                                      {"C:right","B"}, {"A:middle","D"}}) {
        auto bad = g;
        bad.connections.append(link);
        CHECK(!bad.snapshot(&error) && !error.isEmpty());
    }
    auto bad = g;
    bad.productMerges.first().streamIds = {"B:left", "B:right"};
    CHECK(!bad.snapshot());
    bad = g;
    bad.feedJunctions.first().additionalStreams.append("A:right");
    CHECK(!bad.snapshot());

    ProcessGraph simple;
    simple.units.append(ProcessUnit{"mill", UnitKind::BallMill});
    const auto mill = simple.snapshot();
    CHECK(mill && mill->terminalProducts.size() == 1);
    FlowsheetDocument doc;
    doc.setDryMass("mill:feed", 40);
    doc.setGradePercent("mill:feed", 12);
    const auto result = FlowsheetCalculationService::calculate(*mill, doc);
    CHECK(result.complete && std::abs(result.values.value("mill:right").dryMass - 40) < 1e-8);
    for (int i = 1; i < argc; ++i) {
        QFile f(QString::fromLocal8Bit(argv[i]));
        CHECK(f.open(QIODevice::ReadOnly));
        roundTrip(QJsonDocument::fromJson(f.readAll()).object());
    }
    qInfo("QtCore process graph checks passed");
}
