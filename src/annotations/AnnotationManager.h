#pragma once

#include <QHash>
#include <QObject>
#include <QSet>
#include "annotations/AnnotationTypes.h"

class QGraphicsItem;
class QGraphicsSceneContextMenuEvent;

namespace afs {

class AnnotationItem;
class FlowsheetDocument;
class FlowsheetScene;
class ReagentAnnotationItem;

class AnnotationManager final : public QObject {
    Q_OBJECT
public:
    AnnotationManager(FlowsheetScene& scene, FlowsheetDocument& document, QObject* parent = nullptr);

    void synchronize();
    void refreshPositions();
    void refreshAppearance();
    void setAnnotationsVisible(bool visible);
    void setMetricVisible(ResultMetric metric, bool visible);
    void setProductNamesVisible(bool visible);
    void setDistinguishValueSources(bool enabled);
    [[nodiscard]] bool distinguishValueSources() const { return m_settings.distinguishValueSources; }
    void setCalculatedResultBorderWidth(qreal width);
    [[nodiscard]] qreal calculatedResultBorderWidth() const { return m_calculatedResultBorderWidth; }
    void setMetricLabelMode(MetricLabelMode mode);
    void setMassUnit(MassUnit unit);
    void setCustomMassUnit(const QString& unit);
    void clearGraphicsItems();
    void refreshTextSettings();
    bool nudgeSelectedReagents(qreal verticalDelta);
    void setReagentPasteAvailable(bool enabled) { m_reagentPasteAvailable = enabled; }
    void revealPastedReagent(const QString& annotationId);
    [[nodiscard]] bool isMetricVisible(ResultMetric metric) const { return m_settings.visible(metric); }
    [[nodiscard]] int annotationCount() const { return m_items.size(); }

signals:
    void valueSourcesVisibilityChanged(bool enabled);
    void reagentCopyRequested(const QString& annotationId);
    void reagentPasteRequested(const QString& streamId);

private:
    FlowsheetScene& m_scene;
    FlowsheetDocument& m_document;
    QHash<QString, AnnotationItem*> m_items;
    QHash<QString, ReagentAnnotationItem*> m_reagentItems;
    QHash<QString, AnnotationItem*> m_noteItems;
    // Result cards hidden with Delete for the current calculation only.
    // This is intentionally not persisted in FlowsheetDocument.
    QSet<QString> m_temporarilyHiddenResults;
    bool m_visible{true};
    bool m_reagentPasteAvailable{false};
    ResultAnnotationSettings m_settings;
    qreal m_calculatedResultBorderWidth{ResultBorderStyle::DefaultWidth};

    [[nodiscard]] bool anchorForStream(const QString& streamId, QPointF& anchor,
                                       QPointF& defaultOffset, qreal* inputEndY = nullptr) const;
    void synchronizeReagents();
    void synchronizeNotes();
    void loadDisplayPreferences();
    void synchronizeDisplaySettings();
    bool eventFilter(QObject* watched, QEvent* event) override;
    bool showContextMenu(QGraphicsSceneContextMenuEvent* event);
};

} // namespace afs
