#include "app/ProjectSession.h"

namespace afs {

ProjectSession::ProjectSession(QObject* parent)
    : QObject(parent), document(this), scene(this), annotations(scene, document, this),
      table(document, this), calculations(document, this), scenarios(document), project(*this),
      canvas(scene, document, annotations, project, this),
      clipboard(scene, document, annotations, project.history()) {
    connect(&scene, &FlowsheetScene::designAboutToBeReplaced,
            &annotations, &AnnotationManager::clearGraphicsItems);
}

ProjectSession::~ProjectSession() {
    scene.blockSignals(true);
    project.history().shutdown();
    scene.removeEventFilter(&annotations);
    annotations.clearGraphicsItems();
    scene.clear();
}

} // namespace afs
