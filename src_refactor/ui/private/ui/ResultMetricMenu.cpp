#include "annotations/ResultMetrics.h"
#include "ui/ResultMetricMenu.h"

#include <QAction>
#include <QActionGroup>
#include <QMenu>
#include <QInputDialog>
#include <QLineEdit>
#include <QSignalBlocker>

namespace afs {

ResultMetricMenu::ResultMetricMenu(QWidget* parent) : QMenu(tr("指标设置"), parent) {
    auto* popup = this;
    const auto addGroup = [this](MetricGroup group) {
        for (const auto& definition : resultMetrics) {
            if (definition.group != group) continue;
            auto* action = addAction(tr(definition.menuLabel));
            action->setCheckable(true);
            action->setObjectName(QString::fromUtf8(definition.key));
            m_metricActions.insert(definition.metric, action);
            connect(action, &QAction::toggled, this,
                    [this, metric = definition.metric](bool visible) {
                        emit metricVisibilityChanged(metric, visible);
                    });
        }
    };
    addGroup(MetricGroup::Direct);
    m_productNameAction = popup->addAction(tr("显示产品名称"));
    m_productNameAction->setCheckable(true);
    connect(m_productNameAction, &QAction::toggled, this,
            [this](bool visible) { emit productNameVisibilityChanged(visible); });
    popup->addSeparator();
    addGroup(MetricGroup::Overall);
    popup->addSeparator();
    auto* labelsMenu = popup->addMenu(tr("指标标签"));
    labelsMenu->setToolTipsVisible(true);
    auto* labelGroup = new QActionGroup(this);
    labelGroup->setExclusive(true);
    m_chineseLabelAction = labelsMenu->addAction(tr("中文名称"));
    m_chineseLabelAction->setCheckable(true);
    m_chineseLabelAction->setChecked(true);
    labelGroup->addAction(m_chineseLabelAction);
    QStringList symbols, descriptions;
    for (const auto& definition : resultMetrics) {
        const auto symbol = QString::fromUtf8(definition.symbol);
        symbols.append(symbol);
        descriptions.append(symbol + "：" + tr(definition.menuLabel));
    }
    m_symbolLabelAction = labelsMenu->addAction(tr("符号（%1）").arg(symbols.join("、")));
    m_symbolLabelAction->setCheckable(true);
    m_symbolLabelAction->setToolTip(descriptions.join("，"));
    labelGroup->addAction(m_symbolLabelAction);
    connect(m_chineseLabelAction, &QAction::triggered, this,
            [this] { emit metricLabelModeChanged(MetricLabelMode::Chinese); });
    connect(m_symbolLabelAction, &QAction::triggered, this,
            [this] { emit metricLabelModeChanged(MetricLabelMode::Symbols); });
    popup->addSeparator();
    auto* unitMenu = popup->addMenu(tr("质量单位"));
    m_massUnitGroup = new QActionGroup(this);
    m_massUnitGroup->setExclusive(true);
    const auto addUnit = [this, unitMenu](const QString& label, MassUnit unit, bool checked) {
        auto* action = unitMenu->addAction(label);
        action->setCheckable(true);
        action->setChecked(checked);
        action->setData(static_cast<int>(unit));
        m_massUnitGroup->addAction(action);
        connect(action, &QAction::triggered, this,
                [this, unit] { emit massUnitChanged(unit); });
    };
    addUnit(tr("克（g）"), MassUnit::Gram, true);
    addUnit(tr("千克（kg）"), MassUnit::Kilogram, false);
    addUnit(tr("吨（t）"), MassUnit::Tonne, false);
    auto* custom = unitMenu->addAction(tr("自定义单位…"));
    custom->setCheckable(true);
    custom->setData(static_cast<int>(MassUnit::Custom));
    m_massUnitGroup->addAction(custom);
    connect(custom, &QAction::triggered, this, [this] {
        bool accepted = false;
        const QString unit = QInputDialog::getText(
            parentWidget(), tr("自定义质量单位"), tr("单位（最多 16 个字符）"),
            QLineEdit::Normal, m_customMassUnit, &accepted).simplified().left(16);
        if (accepted && !unit.isEmpty()) {
            m_massUnit = MassUnit::Custom;
            m_customMassUnit = unit;
            emit customMassUnitChanged(unit);
        } else {
            setMassUnit(m_massUnit, m_customMassUnit);
        }
    });
    setSettings(AnnotationTextSettings{});
}

void ResultMetricMenu::setSettings(const AnnotationTextSettings& settings) {
    // Project loading and the annotation-style dialog both update the document.
    // Reflect that state without sending UI-originated changes back to it.
    const auto setCheckedSilently = [](QAction* action, bool checked) {
        if (!action) return;
        const QSignalBlocker blocker(action);
        action->setChecked(checked);
    };
    for (const auto& definition : resultMetrics)
        setCheckedSilently(m_metricActions.value(definition.metric), definition.visible(settings));
    setCheckedSilently(m_productNameAction, settings.showProductName);
    setCheckedSilently(m_chineseLabelAction,
                       settings.metricLabelMode == MetricLabelMode::Chinese);
    setCheckedSilently(m_symbolLabelAction,
                       settings.metricLabelMode == MetricLabelMode::Symbols);
    setMassUnit(settings.massUnit, settings.customMassUnit);
}

void ResultMetricMenu::setMassUnit(MassUnit unit, const QString& customUnit) {
    if (!m_massUnitGroup) return;
    m_massUnit = unit;
    m_customMassUnit = customUnit;
    for (auto* action : m_massUnitGroup->actions()) {
        if (action->data().toInt() == static_cast<int>(unit)) {
            action->setChecked(true);
            return;
        }
    }
}

} // namespace afs
