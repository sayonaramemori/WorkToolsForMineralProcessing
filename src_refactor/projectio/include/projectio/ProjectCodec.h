#pragma once

#include "projectio/ProjectData.h"
#include "document/MeasurementEdit.h"
#include <QByteArray>

namespace afs {

// The writer emits #aarrggbb. Desktop clients may additionally accept legacy
// colour names without introducing QtGui into the project format.
using LegacyColorResolver = ColorValue (*)(const QString&);

class ProjectCodec final {
public:
    ProjectCodec() = delete;
    static constexpr qsizetype MaximumBytes = 64 * 1024 * 1024;
    // Publish both outputs only after the entire project passes validation.
    static bool decode(const QByteArray& contents, project_serialization::ProjectData& result,
                       QString* error = nullptr, LegacyColorResolver legacy = nullptr,
                       FlowsheetSnapshot* validated = nullptr);
    static std::optional<MeasurementEdit> measurementEdit(const QByteArray& before, const QByteArray& after);
    static QByteArray encode(const project_serialization::ProjectData& data);
};

} // namespace afs
