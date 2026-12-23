#include "app/EquipmentController.h"
#include <QCoreApplication>
#include <QDebug>

using namespace afs;
int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    UnitRegistry registry;
    QVector<FlotationUnit> inserted;
    EquipmentController controller(registry, [&](FlotationUnit unit) {
        inserted.append(unit);
        return true;
    });
    if (controller.submit({"unknown", "1", {}})
        || controller.submit({"binary-splitter", "1", {}, 100.0})
        || controller.submit({"flotation", "1", {}, 10.0})
        || !inserted.isEmpty()) return 7;
    if (!controller.submit({"binary-splitter", "1", {20, 30}, 25.0})
        || inserted.size() != 1 || inserted.first().leftSplitPercent != 25.0) return 8;
    qInfo() << "Headless equipment command checks passed";
    return 0;
}
