#pragma once
#include "core/ProductSide.h"

#include <QPointF>
#include <QString>
#include <optional>

namespace afs {

// "FlotationUnit" is the legacy name of the common one-in/multiple-out
// process-unit model.  UnitKind controls its process semantics and drawing.
enum class UnitKind {
    Flotation,
    // Kept for projects created before weak/strong magnetic separation was
    // introduced. New diagrams should prefer one of the explicit variants.
    MagneticSeparation,
    WeakMagneticSeparation,
    StrongMagneticSeparation,
    SpiralChute,
    ShakingTable,
    DenseMediumCyclone,
    SedimentationTank,
    DemediumScreen,
    Screening,
    Classification,
    TailingsPool,
    ConcentratePool,
    WaterPool,
    MediaTank,
    MixingTank,
    BinarySplitter,
    ThreeProductFlotation,
    ThreeProductScreening,
    ThreeProductDemediumScreen,
    BallMill,
    Thickener,
    Hydrocyclone,
    MirroredDenseMediumCyclone,
    HighPressureGrindingRolls,
    AgitationTank
};

[[nodiscard]] inline bool isDenseMediumCyclone(UnitKind kind) {
    return kind == UnitKind::DenseMediumCyclone || kind == UnitKind::MirroredDenseMediumCyclone;
}

[[nodiscard]] inline bool isMagneticSeparation(UnitKind kind) {
    return kind == UnitKind::MagneticSeparation
        || kind == UnitKind::WeakMagneticSeparation
        || kind == UnitKind::StrongMagneticSeparation;
}

[[nodiscard]] inline bool isStoragePool(UnitKind kind) {
    return kind == UnitKind::TailingsPool || kind == UnitKind::ConcentratePool
        || kind == UnitKind::WaterPool || kind == UnitKind::MediaTank
        || kind == UnitKind::MixingTank;
}

[[nodiscard]] inline bool hasCenteredVerticalPorts(UnitKind kind) {
    return kind == UnitKind::BallMill || kind == UnitKind::Thickener
        || kind == UnitKind::HighPressureGrindingRolls || kind == UnitKind::AgitationTank;
}

// These units retain total mass and each component in at most one outlet.
[[nodiscard]] inline bool isNonSeparatingUnit(UnitKind kind) {
    return isStoragePool(kind) || kind == UnitKind::BallMill || kind == UnitKind::Thickener
        || kind == UnitKind::HighPressureGrindingRolls || kind == UnitKind::AgitationTank;
}

[[nodiscard]] inline bool isMediaTank(UnitKind kind) {
    return kind == UnitKind::MediaTank;
}

[[nodiscard]] inline bool isCylindricalTank(UnitKind kind) {
    return kind == UnitKind::MediaTank || kind == UnitKind::MixingTank;
}

// These remain ordinary two-product separation units.  Their distinction is
// visual and in the default stream names, not in the material-balance model.
[[nodiscard]] inline bool isSizingSeparation(UnitKind kind) {
    return kind == UnitKind::DemediumScreen || kind == UnitKind::Screening
        || kind == UnitKind::Hydrocyclone
        || kind == UnitKind::Classification
        || kind == UnitKind::ThreeProductScreening
        || kind == UnitKind::ThreeProductDemediumScreen;
}

[[nodiscard]] inline bool hasMiddleProduct(UnitKind kind) {
    return kind == UnitKind::ThreeProductFlotation
        || kind == UnitKind::ThreeProductScreening
        || kind == UnitKind::ThreeProductDemediumScreen;
}

[[nodiscard]] inline bool isTerminalStoragePool(UnitKind kind) {
    return kind == UnitKind::TailingsPool;
}

inline QVector<ProductSide> productSides(UnitKind kind, const OutputPorts& ports) {
    if (isTerminalStoragePool(kind)) return {};
    if (isNonSeparatingUnit(kind)) return {ProductSide::Right};
    if (!ports.isEmpty()) {
        QVector<ProductSide> sides;
        for (int i = 0; i < ports.size(); ++i)
            sides.append(ProductSide(int(ProductSide::ConfiguredFirst) + i));
        return sides;
    }
    if (hasMiddleProduct(kind)) return {ProductSide::Left, ProductSide::Middle, ProductSide::Right};
    return {ProductSide::Left, ProductSide::Right};
}

struct FlotationUnit {
    QString id;
    QPointF position;
    double width{360.0};
    double bodyHeight{150.0};
    UnitKind kind{UnitKind::Flotation};
    double leftSplitPercent{50.0};
    // Display-only name rendered above the liquid wave for storage pools.
    // An empty value uses the kind-specific default (tailings/concentrate/water pool).
    QString poolLabel;
    std::optional<double> inputLength;
    double ballMillDiameter{64.0};
    QString displayName;
    QString definitionId; // Optional custom identity. kind remains the portable strategy.
    OutputPorts ports;

    [[nodiscard]] QString label() const {
        return displayName.isEmpty() ? QStringLiteral("单元 %1").arg(id) : displayName;
    }
};

} // namespace afs
