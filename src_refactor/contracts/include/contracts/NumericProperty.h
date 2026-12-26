#pragma once
#include <QString>
#include <QVector>
#include <limits>
namespace afs {
struct NumericProperty {
    QString key, label;
    double value{0}, minimum{0}, maximum{std::numeric_limits<double>::max()};
};
struct PropertyBranch { QString id, label; };
struct ObjectPropertyState {
    QString objectKey, title, streamId;
    QVector<NumericProperty> fields;
    QVector<PropertyBranch> branches;
    QString unitId, unitName;
    QString activeBranch;
    bool canResetRoute{false};
};
}
