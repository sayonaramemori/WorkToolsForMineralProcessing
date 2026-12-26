#include "core/UnitRegistry.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QSet>
#include <cmath>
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
        {UnitKind::MirroredDenseMediumCyclone, "dense-medium-cyclone-mirrored", "重介质旋流器（镜像）", "重选设备", 360, 100},
        {UnitKind::SedimentationTank, "sedimentation-tank", "沉降箱", "重选设备", 360, 100},
        {UnitKind::DemediumScreen, "demedium-screen", "脱介筛", "重选设备", 360, 100},
        {UnitKind::Screening, "screening", "筛分机", "筛分分级设备", 360, 100},
        {UnitKind::Hydrocyclone, "hydrocyclone", "旋流器", "筛分分级设备", 240, 64},
        {UnitKind::Classification, "classification", "分级机", "筛分分级设备", 360, 100},
        {UnitKind::TailingsPool, "tailings-pool", "尾矿池", "贮池", 180, 150},
        {UnitKind::ConcentratePool, "concentrate-pool", "精矿池", "贮池", 180, 150},
        {UnitKind::WaterPool, "water-pool", "回水池", "贮池", 180, 150},
        {UnitKind::MediaTank, "media-tank", "介质桶", "重选设备", 180, 150},
        {UnitKind::MixingTank, "mixing-tank", "混料桶", "贮池", 180, 150},
        {UnitKind::BallMill, "ball-mill", "球磨机", "", 180, 100},
        {UnitKind::HighPressureGrindingRolls, "high-pressure-grinding-rolls", "高压辊磨机", "", 160, 100},
        {UnitKind::AgitationTank, "agitation-tank", "搅拌槽", "", 160, 100},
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
    unit.ports = ports;
    return unit;
}

bool isCustomUnitId(const QString& id) {
    static const QRegularExpression key(R"(^[a-z][a-z0-9-]{0,63}\z)");
    return key.match(id).hasMatch() && !unitKindFromKey(id);
}

bool validOutputPorts(const OutputPorts& ports, UnitKind kind) {
    if (ports.size() < 2 || ports.size() > maxOutputPorts) return false;
    if (ports.size() == 2 ? (kind != UnitKind::Screening && kind != UnitKind::Flotation)
                          : (kind != UnitKind::ThreeProductScreening && kind != UnitKind::ThreeProductFlotation))
        return false;
    static const QRegularExpression key(R"(^[a-z][a-z0-9-]{0,63}\z)");
    QSet<QString> ids{"feed", "output"};
    double sum = 0;
    const bool split = ports.first().percent.has_value();
    for (const auto& p : ports) {
        if (!key.match(p.id).hasMatch() || ids.contains(p.id) || p.role.trimmed().isEmpty()
            || p.role.size() > 80 || p.percent.has_value() != split) return false;
        ids.insert(p.id);
        if (split) {
            if (!(*p.percent > 0 && *p.percent < 100)) return false;
            sum += *p.percent;
        }
    }
    return !split || std::abs(sum - 100) <= 1e-9;
}

static std::optional<UnitKind> symbolKind(const QString& symbol, int count) {
    if (symbol == "screening")
        return count == 2 ? UnitKind::Screening : UnitKind::ThreeProductScreening;
    if (symbol == "flotation")
        return count == 2 ? UnitKind::Flotation : UnitKind::ThreeProductFlotation;
    return std::nullopt;
}

bool readConfiguredOutputs(const QJsonObject& object, const QString& symbol,
                           UnitKind& kind, OutputPorts& ports) {
    const auto array = object.value("ports").toArray();
    const auto strategy = symbolKind(symbol, array.size());
    if (!strategy || array.size() > maxOutputPorts || array.size() != object.value("outputs").toInt()
        || object.contains("leftSplitPercent")) return false;
    OutputPorts result;
    for (const auto& item : array) {
        const auto obj = item.toObject();
        OutputPort p{obj.value("id").toString(), obj.value("role").toString()};
        if (obj.contains("percent")) p.percent = obj.value("percent").toDouble();
        result.append(p);
    }
    if (!validOutputPorts(result, *strategy)
        || object.value("balanceModel") != (result.first().percent ? "split" : "separation"))
        return false;
    kind = *strategy;
    ports = result;
    return true;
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
    const auto symbol = obj.value("symbol").toString();
    if (obj.value("inputs").toInt() != 1) {
        error = "目前仅支持单入料设备"; return false;
    }
    UnitKind kind;
    OutputPorts ports;
    if (obj.contains("ports")) {
        if (!readConfiguredOutputs(obj, symbol, kind, ports)) {
            error = "出口数量、标识、角色或比例无效，分流比例之和必须为 100%"; return false;
        }
    } else {
        const auto strategy = symbolKind(symbol, outputs);
        if (!strategy || (outputs != 2 && outputs != 3) || obj.value("balanceModel") != "separation") {
            error = "无端口列表时仅支持二或三产品分选设备"; return false;
        }
        kind = *strategy;
    }
    const double width = obj.value("defaultWidth").toDouble();
    const double height = obj.value("defaultHeight").toDouble();
    if (!std::isfinite(width) || width < 160 || !std::isfinite(height) || height < 30) {
        error = "设备尺寸无效"; return false;
    }
    m_definitions.append({kind, id, name, "自定义设备", width, height, ports});
    return true;
}
} // namespace afs
