#pragma once

#include "persistence/ProjectSerializationData.h"

#include "flowio/JsonFields.h"
#include <QJsonValue>

namespace afs::project_serialization::json_read {

bool readAnnotationRecord(const QJsonObject& object, AnnotationRecord& item, QString* error);

bool readSettings(const QJsonObject& root, ProjectData& data, QString* error);
bool readSharedAnnotations(const QJsonObject& root, ProjectData& data, QString* error);
bool readScenarios(const QJsonObject& root, ProjectData& data, QString* error);

} // namespace afs::project_serialization::json_read
