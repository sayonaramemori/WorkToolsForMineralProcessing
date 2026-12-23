#pragma once
#include "core/UnitRegistry.h"
#include "editor/CanvasActions.h"
#include "editor/CanvasProperties.h"
#include <QObject>
#include <QSet>

namespace afs {
class AnnotationManager;
class FlowsheetDocument;
class ProjectController;

struct SelectedUnits {
    QStringList ids;
    QString firstLabel;
    QString firstType;
    QString firstName;
};

class CanvasController final : public QObject {
    Q_OBJECT
public:
    CanvasController(FlowsheetScene& scene, FlowsheetDocument& document,
                     AnnotationManager& annotations, ProjectController& project,
                     QObject* parent = nullptr);
    UnitRegistry& equipment() { return m_equipment; }
    bool addEquipment(const QString& definition, QPointF center,
                      std::optional<double> percent = {});
    SelectedUnits selectedUnits() const;
    bool removeUnits(const QStringList& ids);
    ResizeSelectionResult resizeSelection(double delta);
    int disconnectSelection();

    ObjectPropertyState properties() const;
    bool apply(const QString& object, const QString& key, double value);
    bool renameUnit(const QString& object, const QString& name);
    void renameStream(const QString& object, const QString& name);
    void selectBranch(const QString& object, const QString& branch);
    void resetRoutes(const QString& object);

    std::optional<QPointF> selectStream(const QString& stream);
    std::optional<QPointF> locateIssue(const QString& object, const QString& stream);

signals:
    void tableSelectionChanged(QSet<QString> units, QStringList streams);

private:
    void publishSelection();
    FlowsheetScene& m_scene;
    FlowsheetDocument& m_document;
    AnnotationManager& m_annotations;
    ProjectController& m_project;
    UnitRegistry m_equipment;
    bool m_syncing{false};
};
} // namespace afs
