#pragma once
#include "editor/FlowsheetScene.h"
#include <QSet>

namespace afs {
// Scan once per command. A paste can request many IDs before it finishes.
class UnitIds {
public:
    explicit UnitIds(const FlowsheetScene& scene) : m_used(scene.usedObjectIds()) {}
    QString next() {
        while (m_used.contains(QString::number(m_next))) ++m_next;
        return QString::number(m_next++);
    }
private:
    QSet<QString> m_used;
    int m_next{1};
};
}
