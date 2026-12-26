#pragma once

#include "document/StreamDescriptor.h"
#include <QStringList>
#include <QVector>
#include <optional>

class QWidget;

namespace afs {

// Receives display values only. Filtering eligibility and committing the
// returned order remain responsibilities of the calling application command.
std::optional<QStringList> editStreamOrderDialog(
    QWidget* parent, const QVector<StreamDescriptor>& ordered,
    const QVector<StreamDescriptor>& flowOrder);

} // namespace afs
