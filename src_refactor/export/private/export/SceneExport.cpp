#include "export/SceneExport.h"
#include "export/RasterExporter.h"
#include "export/SvgExporter.h"
#include <QFileInfo>
#include <QGraphicsScene>
#include <QScopeGuard>

namespace afs {
std::optional<SceneExport> SceneExport::resolve(QString path, Format fallback) {
    if (path.isEmpty()) return std::nullopt;
    const auto suffix = QFileInfo(path).suffix().toLower();
    if (suffix.isEmpty()) {
        path += fallback == Format::Svg ? ".svg" : fallback == Format::Png ? ".png" : ".jpg";
        return SceneExport{path, fallback};
    }
    if (suffix == "svg") return SceneExport{path, Format::Svg};
    if (suffix == "png") return SceneExport{path, Format::Png};
    if (suffix == "jpg" || suffix == "jpeg") return SceneExport{path, Format::Jpeg};
    return std::nullopt;
}

bool SceneExport::write(QGraphicsScene& scene, const QString& title, qreal scale) const {
    const auto background = scene.backgroundBrush();
    const auto restore = qScopeGuard([&] { scene.setBackgroundBrush(background); });
    scene.setBackgroundBrush(Qt::white);
    if (format == Format::Svg) return SvgExporter::exportScene(scene, path, title);
    return RasterExporter::exportScene(scene, path, format == Format::Png ? "png" : "jpeg", scale);
}
} // namespace afs
