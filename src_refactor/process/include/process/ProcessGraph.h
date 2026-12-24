#pragma once

#include "core/FlotationUnit.h"
#include "core/ProductSide.h"
#include "document/FlowsheetSnapshot.h"
#include <QHash>

namespace afs {
struct ProcessUnit {
    QString id;
    UnitKind kind{UnitKind::Flotation};
    QString definitionId, displayName, poolLabel;
    double leftSplitPercent{50};
    OutputPorts ports;
    QString label() const { return displayName.isEmpty() ? QString("单元 %1").arg(id) : displayName; }
    QVector<ProductSide> outlets() const;
};

struct DirectConnection { QString sourceStreamId, targetUnitId; };
struct ProductMerge { QString id; QStringList streamIds; QString targetUnitId; };
struct FeedJunction {
    QString id, targetUnitId;
    // Always use the full stream ID, including :output for a product merge.
    QString processStream;
    QStringList additionalStreams;
    bool hasExternalFeed{false};
};

struct ProcessGraph {
    QVector<ProcessUnit> units;
    QVector<DirectConnection> connections;
    QVector<ProductMerge> productMerges;
    QVector<FeedJunction> feedJunctions;

    // Allows incomplete diagrams and recycle loops. Reject dangling or multiply
    // occupied endpoints before publishing any part of a calculation snapshot.
    [[nodiscard]] std::optional<FlowsheetSnapshot> snapshot(QString* error = nullptr) const;
};

struct UnitLayout {
    QPointF position;
    double width{360}, bodyHeight{150}, ballMillDiameter{64};
    std::optional<double> inputLength;
    QHash<QString, double> terminalLengths;
};
struct RouteLayout { std::optional<double> x, y; };
struct ProcessLayout {
    QHash<QString, UnitLayout> units;
    QHash<QString, RouteLayout> routes; // source stream ID
    QHash<QString, double> mergeYs;     // junction ID
};

struct ProcessDesign {
    ProcessGraph graph;
    ProcessLayout layout;
    void appendUnit(const FlotationUnit& unit, QHash<QString, double> lengths = {});
    FlotationUnit materialize(const ProcessUnit& unit) const;
    void canonicalize();
};
} // namespace afs
