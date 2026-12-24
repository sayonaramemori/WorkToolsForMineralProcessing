#include "projectio/ProjectCodec.h"
#include "flowio/ProjectFormat.h"
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

using namespace afs;
using namespace afs::project_serialization;
#define CHECK(condition) do { if (!(condition)) qFatal("line %d: %s", __LINE__, #condition); } while (false)

static void roundTrip(const QByteArray& bytes) {
    ProjectData data;
    FlowsheetSnapshot snapshot;
    QString error;
    CHECK(ProjectCodec::decode(bytes, data, &error, nullptr, &snapshot));
    const auto input = QJsonDocument::fromJson(bytes).object();
    CHECK(data.design.graph.units.size() == input.value("units").toArray().size());
    CHECK(data.scenarios.size() == input.value("scenarios").toArray().size());
    CHECK(data.currentScenarioIndex == input.value("currentScenario").toInt());
    CHECK(!snapshot.reportStreams.isEmpty());
    if (input.value("version").toInt() == LegacyFormatVersion)
        CHECK(data.scenarios.first().noteAnnotations.size() == 3);
    for (const auto& value : input.value("scenarios").toArray()) {
        const auto scenario = value.toObject();
        CHECK(data.calculatedScenarioIds.contains(scenario.value("id").toString())
              == scenario.value("calculated").toBool());
    }
    const auto canonical = ProjectCodec::encode(data);
    CHECK(QJsonDocument::fromJson(canonical).object().value("version").toInt() == FormatVersion);
    ProjectData copy;
    CHECK(ProjectCodec::decode(canonical, copy));
    CHECK(ProjectCodec::encode(copy) == canonical);

    // Failure in the final scenario check must not publish a partial project.
    auto invalid = QJsonDocument::fromJson(canonical).object();
    invalid.insert("currentScenario", -1);
    data.productNames.insert("sentinel", "保留");
    snapshot.reportStreams.clear();
    CHECK(!ProjectCodec::decode(QJsonDocument(invalid).toJson(), data, &error, nullptr, &snapshot));
    CHECK(!error.isEmpty() && snapshot.reportStreams.isEmpty());
    CHECK(data.productNames.value("sentinel") == "保留");

    auto root = QJsonDocument::fromJson(canonical).object();
    auto style = root.value("annotationTextStyle").toObject();
    const auto withColor = [&](const QString& color) {
        style.insert("color", color);
        root.insert("annotationTextStyle", style);
        return QJsonDocument(root).toJson();
    };
    CHECK(ProjectCodec::decode(withColor("#00000000"), copy));
    CHECK(copy.annotationTextSettings.color.argb == 0u);
    CHECK(ProjectCodec::decode(withColor("#12AbEf"), copy));
    CHECK(copy.annotationTextSettings.color.argb == 0xff12abefu);
    CHECK(ProjectCodec::encode(copy).contains("#ff12abef"));
    CHECK(ProjectCodec::decode(withColor(""), copy));
    CHECK(!copy.annotationTextSettings.color.isValid());
    CHECK(!ProjectCodec::decode(withColor("#zzzzzz"), copy));
    CHECK(ProjectCodec::decode(withColor("red"), copy, nullptr, [](const QString& name) {
        ColorValue color;
        if (name == "red") color.argb = 0xffff0000u;
        return color;
    }));
    CHECK(copy.annotationTextSettings.color.argb == 0xffff0000u);
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    CHECK(argc > 1);
    for (int i = 1; i < argc; ++i) {
        QFile file(QString::fromLocal8Bit(argv[i]));
        CHECK(file.open(QIODevice::ReadOnly));
        roundTrip(file.readAll());
    }
    qInfo("QtCore project codec checks passed");
}
