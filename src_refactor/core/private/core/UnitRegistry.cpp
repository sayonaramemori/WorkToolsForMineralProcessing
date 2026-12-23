#include "core/UnitRegistry.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace afs {
namespace {
const QVector<UnitDefinition>& builtins() {
    static const QVector<UnitDefinition> entries{
        {UnitKind::Flotation, "flotation", "浮选单元", "", 360, 150},
        {UnitKind::MagneticSeparation, "magnetic-separation", "通用磁选机", "磁选机", 360, 100},
        {UnitKind::WeakMagneticSeparation, "weak-magnetic-separation", "弱磁选机", "磁选机", 360, 100},
        {UnitKind::StrongMagneticSeparation, "strong-magnetic-separation", "强磁选机", "磁选机", 360, 100},
        {UnitKind::SpiralChute, "spiral-chute", "螺旋溜槽", "重选设备", 360, 100},
        {UnitKind::ShakingTable, "shaking-table", "摇床", "重选设备", 360, 100},
        {UnitKind::DenseMediumCyclone, "dense-medium-cyclone", "重介质旋流器", "重选设备", 360, 100},
        {UnitKind::SedimentationTank, "sedimentation-tank", "沉降箱", "重选设备", 360, 100},
        {UnitKind::DemediumScreen, "demedium-screen", "脱介筛", "重选设备", 360, 100},
        {UnitKind::Screening, "screening", "筛分机", "筛分分级设备", 360, 100},
        {UnitKind::Classification, "classification", "分级机", "筛分分级设备", 360, 100},
        {UnitKind::TailingsPool, "tailings-pool", "尾矿池", "贮池", 180, 150},
        {UnitKind::ConcentratePool, "concentrate-pool", "精矿池", "贮池", 180, 150},
        {UnitKind::WaterPool, "water-pool", "回水池", "贮池", 180, 150},
        {UnitKind::MediaTank, "media-tank", "介质桶", "重选设备", 180, 150},
        {UnitKind::MixingTank, "mixing-tank", "混料桶", "贮池", 180, 150},
        {UnitKind::BallMill, "ball-mill", "球磨机", "", 180, 100},
        {UnitKind::Thickener, "thickener", "浓密池", "", 180, 100},
        {UnitKind::BinarySplitter, "binary-splitter", "二分流器", "", 360, 110},
        {UnitKind::ThreeProductFlotation, "three-product-flotation", "三产品浮选单元", "", 360, 150},
        {UnitKind::ThreeProductScreening, "three-product-screening", "三产品筛分器", "筛分分级设备", 360, 100},
        {UnitKind::ThreeProductDemediumScreen, "three-product-demedium-screen", "三产品脱介筛", "重选设备", 360, 100},
    };
    return entries;
}
}

UnitRegistry::UnitRegistry() : m_definitions(builtins()) {}

QString unitKindKey(UnitKind kind) {
    for (const auto& d : builtins()) if (d.kind == kind) return d.id;
    return {};
}

QString unitTypeName(UnitKind kind) {
    for (const auto& d : builtins()) if (d.kind == kind) return d.name;
    return {};
}

std::optional<UnitKind> unitKindFromKey(const QString& key) {
    for (const auto& d : builtins()) if (d.id == key) return d.kind;
    return std::nullopt;
}

const UnitDefinition* UnitRegistry::find(const QString& id) const {
    for (const auto& d : m_definitions) if (d.id == id) return &d;
    return nullptr;
}

FlotationUnit UnitDefinition::create(QString instanceId, QPointF position) const {
    FlotationUnit unit{instanceId, position, width, height, kind};
    if (id != unitKindKey(kind)) {
        unit.definitionId = id;
        unit.displayName = name;
    }
    return unit;
}

bool isCustomUnitId(const QString& id) {
    static const QRegularExpression key(R"(^[a-z][a-z0-9-]{0,63}\z)");
    return key.match(id).hasMatch() && !unitKindFromKey(id);
}

bool UnitRegistry::registerJson(const QByteArray& bytes, QString& error) {
    error.clear();
    const auto obj = QJsonDocument::fromJson(bytes).object();
    const QString id = obj.value("id").toString();
    const QString name = obj.value("name").toString().simplified();
    if (!isCustomUnitId(id) || find(id) || name.isEmpty() || name.size() > 80) {
        error = "设备标识无效、重复或名称无效"; return false;
    }
    const int outputs = obj.value("outputs").toInt();
    if (obj.value("inputs").toInt() != 1 || (outputs != 2 && outputs != 3)
        || obj.value("balanceModel") != "separation") {
        error = "目前仅支持单入料、二或三产品的分选模型"; return false;
    }
    const auto symbol = obj.value("symbol").toString();
    UnitKind kind;
    if (symbol == "screening")
        kind = outputs == 2 ? UnitKind::Screening : UnitKind::ThreeProductScreening;
    else if (symbol == "flotation")
        kind = outputs == 2 ? UnitKind::Flotation : UnitKind::ThreeProductFlotation;
    else { error = "不支持的设备符号"; return false; }
    const double width = obj.value("defaultWidth").toDouble();
    const double height = obj.value("defaultHeight").toDouble();
    if (width < 160 || width > 720 || height < 30 || height > 5000) {
        error = "设备尺寸无效"; return false;
    }
    m_definitions.append({kind, id, name, "自定义设备", width, height});
    return true;
}
} // namespace afs
