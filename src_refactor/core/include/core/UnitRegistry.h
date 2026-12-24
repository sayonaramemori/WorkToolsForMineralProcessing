#pragma once
#include "core/FlotationUnit.h"
#include <QVector>
#include <QJsonObject>

namespace afs {
struct UnitDefinition {
    UnitKind kind;
    QString id, name, group;
    double width, height;
    OutputPorts ports;
    FlotationUnit create(QString instanceId, QPointF position) const;
};

class UnitRegistry {
public:
    UnitRegistry();
    const QVector<UnitDefinition>& definitions() const { return m_definitions; }
    const UnitDefinition* find(const QString& id) const;
    // Register one complete definition or leave the registry unchanged.
    bool registerJson(const QByteArray& bytes, QString& error);
private:
    QVector<UnitDefinition> m_definitions;
};

bool validOutputPorts(const OutputPorts& ports, UnitKind kind);
// Shared by equipment definitions and self-contained project records.
bool readConfiguredOutputs(const QJsonObject& object, const QString& symbol,
                           UnitKind& kind, OutputPorts& ports);
bool isCustomUnitId(const QString& id);
QString unitKindKey(UnitKind kind);
std::optional<UnitKind> unitKindFromKey(const QString& key);
QString unitTypeName(UnitKind kind);
} // namespace afs
