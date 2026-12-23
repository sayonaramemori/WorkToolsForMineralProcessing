#include "app/CanvasController.h"
#include "app/EquipmentController.h"
#include "app/ProjectController.h"
#include "app/UnitIds.h"
#include "graphics/items/FlotationUnitItem.h"
#include "adapters/CanvasTopologyBuilder.h"
#include "annotations/AnnotationManager.h"
#include "document/FlowsheetDocument.h"

namespace afs {
CanvasController::CanvasController(FlowsheetScene& scene, FlowsheetDocument& document,
                                   AnnotationManager& annotations, ProjectController& project,
                                   QObject* parent)
    : QObject(parent), m_scene(scene), m_document(document),
      m_annotations(annotations), m_project(project) {
    connect(&scene, &FlowsheetScene::unitsAboutToBeRemoved,
            &annotations, &AnnotationManager::clearGraphicsItems);
    connect(&scene, &FlowsheetScene::selectionChanged, this, &CanvasController::publishSelection);
    connect(&project, &ProjectController::streamsChanged, this, &CanvasController::publishSelection);
}

bool CanvasController::addEquipment(const QString& definition, QPointF center,
                                    std::optional<double> percent) {
    EquipmentController controller(m_equipment, [this](FlotationUnit unit) {
        m_scene.addItem(new FlotationUnitItem(std::move(unit)));
        m_scene.notifyTopologyChanged();
        return true;
    });
    return controller.submit({definition, UnitIds(m_scene).next(), center, percent});
}

bool CanvasController::removeUnits(const QStringList& ids) {
    if (!m_scene.removeUnits(ids)) return false;
    const auto streams = CanvasTopologyBuilder::build(m_scene).graph.streamIds();
    m_document.removeUnknownStreams(QSet<QString>(streams.cbegin(), streams.cend()));
    m_annotations.synchronize();
    return true;
}

ResizeSelectionResult CanvasController::resizeSelection(double delta) {
    return CanvasActions::resizeSelection(m_scene, delta);
}

int CanvasController::disconnectSelection() {
    return CanvasActions::disconnectSelection(m_scene);
}

ObjectPropertyState CanvasController::properties() const {
    return CanvasProperties::describe(m_scene);
}

bool CanvasController::apply(const QString& object, const QString& key, double value) {
    return CanvasProperties::apply(m_scene, object, key, value);
}

bool CanvasController::renameUnit(const QString& object, const QString& name) {
    if (!CanvasProperties::renameUnit(m_scene, object, name)) return false;
    m_project.history().scheduleCheckpoint(tr("修改单元名称"));
    m_project.refreshStreams();
    return true;
}

void CanvasController::renameStream(const QString& object, const QString& name) {
    const auto state = properties();
    if (state.objectKey == object && !state.streamId.isEmpty())
        m_document.setProductName(state.streamId, name);
}

void CanvasController::selectBranch(const QString& object, const QString& branch) {
    CanvasProperties::selectBranch(m_scene, object, branch);
}

void CanvasController::resetRoutes(const QString& object) {
    CanvasProperties::resetRoutes(m_scene, object);
}
} // namespace afs
