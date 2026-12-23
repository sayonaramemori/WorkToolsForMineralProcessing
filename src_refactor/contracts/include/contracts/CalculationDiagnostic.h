#pragma once
#include <QString>
#include <QVector>
namespace afs {
struct CalculationDiagnostic {
    QString objectId, streamId, componentId, title, message;
    bool error{false}, gradeField{false};
};
}
