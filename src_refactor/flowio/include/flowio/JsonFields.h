#pragma once
#include <QJsonObject>
#include <optional>

namespace afs::project_serialization::json_read {
void setError(QString* destination, const QString& message);
bool finiteNumber(const QJsonValue& value, double& result);
bool readRequiredString(const QJsonObject& object, const char* key, QString& result);
std::optional<double> readOptionalNumber(const QJsonObject& object, const char* key, bool& valid);

}
