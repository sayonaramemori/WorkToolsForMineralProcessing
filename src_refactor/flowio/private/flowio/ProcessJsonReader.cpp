#include "flowio/ProcessJson.h"
#include "flowio/ProjectFormat.h"
#include "flowio/JsonFields.h"
#include "core/UnitRegistry.h"
#include <QJsonArray>
#include <QSet>

namespace afs {
bool ProcessJson::read(const QJsonObject& root, ProcessDesign& result, QString* error,
                       FlowsheetSnapshot* validated) {
    using namespace project_serialization;
    using namespace project_serialization::json_read;
    ProcessDesign data;
    if (root.value("format") != "AutoFlotationSheet"
        || (root.value("version") != FormatVersion && root.value("version") != LegacyFormatVersion)) {
        setError(error, "项目格式或版本无效"); return false;
    }
    const auto units = root.value("units");
    const auto connections = root.value("connections");
    const auto productMerges = root.value("productMerges");
    const auto feedJunctions = root.value("feedJunctions");

    if (!units.isArray() || !connections.isArray() || !productMerges.isArray() || !feedJunctions.isArray()) {
        setError(error, "项目缺少流程数组"); return false;
    }
    QSet<QString> unitIds;
    for (const auto& value : units.toArray()) {
        if (!value.isObject()) { setError(error, "浮选单元记录无效"); return false; }
        const auto object = value.toObject();
        FlotationUnit unit;
        QHash<QString, double> lengthsBySide;
        double x = 0, y = 0;
        double width = 0.0, bodyHeight = 0.0;
        if (!readRequiredString(object, "id", unit.id) || unit.id.contains(':')) {
            setError(error, "浮选单元 ID 无效");
            return false;
        }
        if (unitIds.contains(unit.id)) {
            setError(error, QString("项目包含重复的浮选单元 ID：“%1”").arg(unit.id));
            return false;
        }
        if (!finiteNumber(object.value("x"), x) || !finiteNumber(object.value("y"), y)
            || !finiteNumber(object.value("width"), width) || width <= 0.0
            || !finiteNumber(object.value("bodyHeight"), bodyHeight) || bodyHeight <= 0.0) {
            const QString unitName = unit.id.isEmpty() ? QStringLiteral("<未命名>")
                                                              : unit.id;
            setError(error, QString("浮选单元“%1”的位置或尺寸无效；"
                                    "请检查 x、y、width、bodyHeight 字段")
                                .arg(unitName));
            return false;
        }
        unitIds.insert(unit.id);
        unit.position = {x, y};
        unit.width = width;
        unit.bodyHeight = bodyHeight;
        const auto kind = object.value("kind");
        const bool configured = kind == "configured-screening" || kind == "configured-flotation";
        if (configured) {
            if (!readConfiguredOutputs(object, kind.toString().section('-', 1), unit.kind, unit.ports)) {
                setError(error, "自定义出口配置无效"); return false;
            }
        } else {
            const auto parsedKind = kind.isString() ? unitKindFromKey(kind.toString()) : std::nullopt;
            if (!parsedKind) {
                setError(error, "流程单元类型无效"); return false;
            }
            unit.kind = *parsedKind;
            if (*parsedKind == UnitKind::BinarySplitter) {
                double split = 0.0;
                if (!finiteNumber(object.value("leftSplitPercent"), split)
                    || split <= 0.0 || split >= 100.0) {
                    setError(error, "二分流器比例无效"); return false;
                }
                unit.leftSplitPercent = split;
            }
        }
        const auto definition = object.value("definitionId");
        if (!definition.isUndefined()) {
            if (!isCustomUnitId(definition.toString())) {
                setError(error, "自定义设备标识无效"); return false;
            }
            unit.definitionId = definition.toString();
        }
        if (configured ? unit.definitionId.isEmpty() : object.contains("ports")) {
            setError(error, "自定义出口配置无效"); return false;
        }
        const auto name = object.value("displayName");
        if (!name.isUndefined()) {
            if (!name.isString() || name.toString().size() > 80) {
                setError(error, "单元名称无效"); return false;
            }
            unit.displayName = name.toString().simplified();
        }
        const auto poolLabel = object.value("poolLabel");
        const auto inputLength = object.value("inputLength");
        if (!inputLength.isUndefined()) {
            double length = 0.0;
            if (!finiteNumber(inputLength, length) || length < 30.0 || length > 5000.0) {
                setError(error, "入料线长度无效"); return false;
            }
            unit.inputLength = length;
        }
        const auto diameterValue = object.value("ballMillDiameter");
        if (!diameterValue.isUndefined()) {
            double diameter = 0.0;
            if (unit.kind != UnitKind::BallMill || !finiteNumber(diameterValue, diameter)
                || diameter < 40.0 || diameter > 720.0) {
                setError(error, "球磨机直径无效"); return false;
            }
            unit.ballMillDiameter = diameter;
        }
        if (!poolLabel.isUndefined()) {
            const QString label = poolLabel.isString() ? poolLabel.toString().simplified() : QString{};
            if (!isStoragePool(unit.kind) || !poolLabel.isString() || label.isEmpty()
                || label.size() > 48) {
                setError(error, "贮池名称无效"); return false;
            }
            unit.poolLabel = label;
        }
        const auto terminalLengths = object.value("terminalLengths");
        if (!terminalLengths.isUndefined()) {
            if (!terminalLengths.isObject()) {
                setError(error, "终端产品线长度记录无效"); return false;
            }
            const auto lengths = terminalLengths.toObject();
            QStringList allowedKeys;
            for (auto side : productSides(unit.kind, unit.ports))
                allowedKeys.append(productSideSuffix(side, unit.ports).mid(1));
            for (auto it = lengths.constBegin(); it != lengths.constEnd(); ++it) {
                double length = 0.0;
                if (!allowedKeys.contains(it.key()) || !finiteNumber(it.value(), length)
                    || length < 30.0 || length > 5000.0) {
                    setError(error, "终端产品线长度记录无效"); return false;
                }
                lengthsBySide.insert(it.key(), length);
            }
        }
        data.appendUnit(unit, std::move(lengthsBySide));
    }

    for (const auto& value : connections.toArray()) {
        if (!value.isObject()) { setError(error, "普通连接记录无效"); return false; }
        DirectConnection item;
        const auto object = value.toObject();
        if (!readRequiredString(object, "source", item.sourceStreamId)
            || !readRequiredString(object, "targetUnit", item.targetUnitId)) {
            setError(error, "普通连接缺少来源或目标"); return false;
        }
        bool routeValid = true;
        if (auto y = readOptionalNumber(object, "routeY", routeValid)) data.layout.routes[item.sourceStreamId].y = y;
        if (!routeValid) { setError(error, "普通连接的手动路线无效"); return false; }
        data.graph.connections.append(std::move(item));
    }
    for (const auto& value : productMerges.toArray()) {
        if (!value.isObject()) { setError(error, "产品合流记录无效"); return false; }
        ProductMerge item;
        const auto object = value.toObject();
        if (!readRequiredString(object, "id", item.id)) {
            setError(error, "产品合流记录缺少有效端点"); return false;
        }
        const auto branches = object.value("branches");
        if (!branches.isArray()) {
            setError(error, "产品合流支路数组无效"); return false;
        }
        QSet<QString> ids;
        for (const auto& branch : branches.toArray()) {
            if (!branch.isString() || branch.toString().isEmpty()
                || ids.contains(branch.toString())) {
                setError(error, "产品合流支路无效或重复"); return false;
            }
            ids.insert(branch.toString()); item.streamIds.append(branch.toString());
        }
        if (item.streamIds.size() < 2) {
            setError(error, "产品合流至少需要两条支路"); return false;
        }
        const auto target = object.value("targetUnit");
        if (!target.isUndefined() && !target.isNull()) {
            if (!target.isString() || target.toString().isEmpty()) {
                setError(error, "产品合流的下游单元无效"); return false;
            }
            item.targetUnitId = target.toString();
        }
        bool routeValid = true;
        if (auto y = readOptionalNumber(object, "mergeY", routeValid)) data.layout.mergeYs.insert(item.id, *y);
        if (!routeValid) { setError(error, "产品合流的手动路线无效"); return false; }
        data.graph.productMerges.append(std::move(item));
    }
    for (const auto& value : feedJunctions.toArray()) {
        if (!value.isObject()) { setError(error, "入料回流记录无效"); return false; }
        FeedJunction item;
        const auto object = value.toObject();
        if (!readRequiredString(object, "id", item.id)
            || !readRequiredString(object, "targetUnit", item.targetUnitId)) {
            setError(error, "入料回流记录缺少有效端点"); return false;
        }
        const auto sources = object.value("sources");
        if (!sources.isArray()) {
            setError(error, "入料汇合来源数组无效"); return false;
        }
        QSet<QString> endpoints;
        for (const auto& sourceValue : sources.toArray()) {
            if (!sourceValue.isObject()) {
                setError(error, "入料汇合来源无效"); return false;
            }
            const auto sourceObject = sourceValue.toObject();
            QString type;
            QString source;
            if (!readRequiredString(sourceObject, "type", type)
                || !readRequiredString(sourceObject, "source", source)
                || (type != "product" && type != "merge")
                || endpoints.contains(type + ':' + source)) {
                setError(error, "入料汇合来源无效或重复"); return false;
            }
            endpoints.insert(type + ':' + source);
            if (type == "product" && source.endsWith(":output")) {
                setError(error, "产品来源不能引用合流输出"); return false;
            }
            const QString stream = type == "merge" ? source + ":output" : source;
            item.additionalStreams.append(stream);
            bool routeValid = true;
            if (auto v = readOptionalNumber(sourceObject, "routeX", routeValid)) data.layout.routes[stream].x = v;
            if (auto v = readOptionalNumber(sourceObject, "routeY", routeValid)) data.layout.routes[stream].y = v;
            if (!routeValid) { setError(error, "入料汇合支路路线无效"); return false; }
        }
        if (item.additionalStreams.isEmpty()) {
            setError(error, "入料汇合至少需要一个附加来源"); return false;
        }
        const auto processType = object.value("processSourceType");
        const auto processSource = object.value("processSource");
        if (!processType.isUndefined() || !processSource.isUndefined()) {
            if (!processType.isString() || !processSource.isString()
                || processSource.toString().isEmpty()
                || (processType.toString() != "product"
                    && processType.toString() != "merge")) {
                setError(error, "入料汇合的正常上游端点无效"); return false;
            }
            item.processStream = processSource.toString();
            if (processType == "merge") item.processStream += ":output";
            else if (item.processStream.endsWith(":output")) {
                setError(error, "正常产品来源不能引用合流输出"); return false;
            }
        }
        if (object.contains("processRouteX") || object.contains("processRouteY")) {
            bool valid = !item.processStream.isEmpty();
            const auto x = readOptionalNumber(object, "processRouteX", valid);
            const auto y = readOptionalNumber(object, "processRouteY", valid);
            if (!valid) { setError(error, "主入料路线无效"); return false; }
            data.layout.routes[item.processStream] = {x, y};
        }
        const auto externalFeed = object.value("hasExternalFeed");
        if (!externalFeed.isBool()) {
            setError(error, "入料汇合的外部入料标记无效"); return false;
        }
        item.hasExternalFeed = externalFeed.toBool();
        data.graph.feedJunctions.append(std::move(item));
    }
    data.canonicalize();
    auto snapshot = data.graph.snapshot(error);
    if (!snapshot) return false;
    if (validated) *validated = std::move(*snapshot);
    result = std::move(data);
    return true;
}
} // namespace afs
