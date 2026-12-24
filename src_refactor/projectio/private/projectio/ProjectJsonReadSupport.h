#pragma once

#include "projectio/ProjectCodec.h"

#include "flowio/JsonFields.h"
#include <QJsonValue>

namespace afs::project_serialization::json_read {

ColorValue readColor(const QString& text, LegacyColorResolver legacy);

bool readAnnotationRecord(const QJsonObject& object, AnnotationRecord& item, QString* error, LegacyColorResolver legacy);

bool readSettings(const QJsonObject& root, ProjectData& data, QString* error, LegacyColorResolver legacy);
bool readSharedAnnotations(const QJsonObject& root, ProjectData& data, QString* error, LegacyColorResolver legacy);
bool readScenarios(const QJsonObject& root, ProjectData& data, QString* error, LegacyColorResolver legacy);

} // namespace afs::project_serialization::json_read
