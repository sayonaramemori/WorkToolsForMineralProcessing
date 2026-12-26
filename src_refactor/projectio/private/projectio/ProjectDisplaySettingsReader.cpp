#include "annotations/ResultMetrics.h"
#include "projectio/ProjectJsonReadSupport.h"
#include <QJsonArray>
#include <QSet>

namespace afs::project_serialization::json_read {

bool readSettings(const QJsonObject& root, ProjectData& data, QString* error, LegacyColorResolver legacy) {
    const auto components = root.value("components");
    const auto exportStreamOrder = root.value("exportStreamOrder");
    const auto annotationTextStyle = root.value("annotationTextStyle");

    {
        if (!components.isArray() || components.toArray().isEmpty()) {
            setError(error, "项目组分定义无效"); return false;
        }
        data.components.clear();
        QSet<QString> ids;
        for (const auto& value : components.toArray()) {
            if (!value.isObject()) { setError(error, "项目组分记录无效"); return false; }
            ComponentDefinition component;
            const auto object = value.toObject();
            if (!readRequiredString(object, "id", component.id)
                || !readRequiredString(object, "name", component.name)
                || component.id.size() > 80 || component.name.size() > 40
                || ids.contains(component.id)) {
                setError(error, "项目组分 ID 或名称无效"); return false;
            }
            ids.insert(component.id); data.components.append(std::move(component));
        }
    }
    {
        if (!exportStreamOrder.isArray()) {
            setError(error, "Excel 导出顺序无效"); return false;
        }
        for (const auto& value : exportStreamOrder.toArray()) {
            if (!value.isString() || value.toString().isEmpty()
                || value.toString().size() > 160
                || data.exportStreamOrder.contains(value.toString())) {
                setError(error, "Excel 导出顺序包含无效或重复物流"); return false;
            }
            data.exportStreamOrder.append(value.toString());
        }
    }
    {
        if (!annotationTextStyle.isObject()) {
            setError(error, "项目标注文字样式无效"); return false;
        }
        const auto style = annotationTextStyle.toObject();
        const int pointSize = style.value("pointSize").toInt(-1);
        const auto bold = style.value("bold");
        const auto colorValue = style.value("color");
        if (pointSize < 7 || pointSize > 36 || !bold.isBool() || !colorValue.isString()) {
            setError(error, "项目标注字号、粗体或颜色无效"); return false;
        }
        AnnotationTextSettings settings;
        settings.pointSize = pointSize;
        settings.bold = bold.toBool();
        // Old files may omit display options. Only absence inherits a default.
        const auto readFlag = [&](const QString& key, bool& destination) {
            const auto value = style.value(key);
            if (value.isUndefined()) return true;
            if (!value.isBool()) {
                setError(error, QString("项目显示选项 %1 必须为布尔值").arg(key));
                return false;
            }
            destination = value.toBool();
            return true;
        };
        if (!readFlag("resultAnnotationsVisible", settings.resultAnnotationsVisible)
            || !readFlag("showUnitNames", settings.showUnitNames)
            || !readFlag("showProductName", settings.showProductName)) return false;
        for (const auto& definition : resultMetrics)
            if (!readFlag(QString::fromUtf8(definition.key), settings.*definition.visibility)) return false;

        ColorValue color;
        if (!colorValue.toString().isEmpty()) {
            color = readColor(colorValue.toString(), legacy);
            if (!color.isValid()) { setError(error, "项目标注颜色无效"); return false; }
        }
        settings.color = color;
        const auto massUnitValue = style.value("massUnit");
        const QString massUnitKey = massUnitValue.isUndefined()
            ? massUnitSymbol(settings.massUnit) : massUnitValue.toString();
        if (massUnitKey == "kg") settings.massUnit = MassUnit::Kilogram;
        else if (massUnitKey == "t") settings.massUnit = MassUnit::Tonne;
        else if (massUnitKey != "g") {
            settings.customMassUnit = massUnitKey.simplified();
            if (settings.customMassUnit.isEmpty() || settings.customMassUnit.size() > 16) {
                setError(error, "项目自定义质量单位无效"); return false;
            }
            settings.massUnit = MassUnit::Custom;
        }
        const auto labelMode = style.value("metricLabelMode");
        if (!labelMode.isUndefined()) {
            if (labelMode.toString() == "symbols") settings.metricLabelMode = MetricLabelMode::Symbols;
            else if (labelMode.toString() != "chinese") {
                setError(error, "项目指标标签模式无效"); return false;
            }
        }
        data.annotationTextSettings = settings;
    }
    return true;
}

bool readSharedAnnotations(const QJsonObject& root, ProjectData& data, QString* error, LegacyColorResolver legacy) {
    const auto productNames = root.value("productNames");
    const auto annotations = root.value("annotations");

    for (const auto& value : productNames.toArray()) {
        if (!value.isObject()) { setError(error, "产品名称记录无效"); return false; }
        const auto object = value.toObject();
        QString streamId;
        QString name;
        if (!readRequiredString(object, "streamId", streamId)
            || !readRequiredString(object, "name", name)
            || name.size() > 120 || data.productNames.contains(streamId)) {
            setError(error, "产品名称记录缺少物流、名称过长或存在重复"); return false;
        }
        data.productNames.insert(streamId, name);
    }

    for (const auto& value : annotations.toArray()) {
        if (!value.isObject()) { setError(error, "标注记录无效"); return false; }
        const auto object = value.toObject();
        AnnotationRecord item;
        if (!readAnnotationRecord(object, item, error, legacy)) return false;
        if (item.kind == AnnotationKind::UserNote || data.annotations.contains(item.id)) {
            setError(error, "共享标注类型无效或 ID 重复"); return false;
        }
        data.annotations.insert(item.id, std::move(item));
    }
    return true;
}

} // namespace afs::project_serialization::json_read
