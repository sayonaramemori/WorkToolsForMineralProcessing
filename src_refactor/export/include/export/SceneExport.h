#pragma once

#include <QString>
#include <optional>

class QGraphicsScene;

namespace afs {
struct SceneExport {
    enum class Format { Svg, Png, Jpeg };
    QString path;
    Format format;

    // An explicit file extension takes precedence over the selected filter.
    static std::optional<SceneExport> resolve(QString path, Format fallback);
    bool write(QGraphicsScene& scene, const QString& title, qreal scale = 1.0) const;
};
} // namespace afs
