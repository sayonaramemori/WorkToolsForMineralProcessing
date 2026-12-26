#pragma once
#include "core/FlotationUnit.h"
#include "graphics/HydrocycloneGeometry.h"
#include "graphics/ThickenerGeometry.h"

namespace afs::SymbolGeometry {
struct Ports { double feed, outlet; };

inline bool isCyclone(UnitKind kind) {
    return kind == UnitKind::Hydrocyclone || isDenseMediumCyclone(kind);
}

// Reflect the body and fixed pipework only. Labels and editable outlets
// stay in the scene's left-to-right coordinate system.
inline QTransform cycloneReflection(UnitKind kind) {
    return QTransform::fromScale(kind == UnitKind::MirroredDenseMediumCyclone ? -1 : 1, 1);
}

// Local Y coordinates shared by the painter and the editable connection lines.
inline Ports ports(const FlotationUnit& u) {
    switch (u.kind) {
    case UnitKind::Hydrocyclone: return {HydrocycloneGeometry::FeedY, HydrocycloneGeometry::OutletY};
    case UnitKind::MirroredDenseMediumCyclone:
    case UnitKind::DenseMediumCyclone: return {HydrocycloneGeometry::DenseFeedY, HydrocycloneGeometry::DenseOutletY};
    case UnitKind::Thickener: return {ThickenerGeometry::Top, ThickenerGeometry::Bottom};
    case UnitKind::HighPressureGrindingRolls:
    case UnitKind::AgitationTank: return {-u.width * 0.375, u.width * 0.375};
    case UnitKind::BallMill: return {-u.ballMillDiameter / 2, u.ballMillDiameter / 2};
    case UnitKind::MediaTank: return {-28, 0};
    case UnitKind::MixingTank: return {-42, 0};
    case UnitKind::BinarySplitter: return {-18, 0};
    case UnitKind::SpiralChute:
    case UnitKind::ShakingTable:
    case UnitKind::SedimentationTank: return {-40, 44};
    default:
        if (isMagneticSeparation(u.kind)) return {-34, 0};
        if (isSizingSeparation(u.kind)) return {-40, 44};
        return {0, 0};
    }
}

inline std::optional<QRectF> frame(const FlotationUnit& u) {
    const auto anchors = ports(u);
    double bottom = anchors.outlet;
    if (isStoragePool(u.kind)) bottom = 50;
    else if (u.kind == UnitKind::BinarySplitter) bottom = 20;
    else if (isMagneticSeparation(u.kind)) bottom = 32;
    if (bottom <= anchors.feed) return std::nullopt;
    return QRectF(-u.width / 2, anchors.feed, u.width, bottom - anchors.feed);
}
} // namespace afs::SymbolGeometry
