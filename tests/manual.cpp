// The Onboard Debugger asks the car's manual, both plugins whole.   ... as Rig.h has them, then STANDIN CODES.json
#include "Rig.h"
#include "StandInManual.h"

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    CHECK(argc > 3);
    const auto codes = QFileInfo(argv[argc - 1]).canonicalFilePath();
    Rig rig(argc - 2, argv);
    auto& d = rig.plugin("diagnostics");
    auto& manual = rig.plugin("car-manual");
    d.env["IVX_DIAGNOSTICS_CODES"] = codes;
    const auto folder = rig.root + "/manuals";
    CHECK(QDir().mkpath(folder) && write(folder + "/stand-in.manual", QByteArray(reinterpret_cast<const char*>(StandInManual), sizeof StandInManual)));
    manual.env["IVX_MANUALS"] = folder;
    manual.env["IVX_MANUAL_CAR"] = "IVX/Stand-in/2026";
    CHECK(rig.start() && rig.show(manual, "card") && rig.show(d, "full"));
    const auto asks = [&](const char* code) { return QJsonDocument::fromJson(rig.core->ask(QString(R"(call diagnostics manual {"code":"%1"})").arg(code)).toUtf8()).object(); };

    CHECK(rig.vehicle("signal Vehicle.Powertrain.CombustionEngine.EngineOil.Level word LOW\nsignal Vehicle.Body.Lights.Brake.IsDefect is true\n"));
    CHECK(rig.core->press("diagnostics", "diagnostics.fault.Powertrain.CombustionEngine.EngineOil.Level/") && rig.core->press("diagnostics", "diagnostics.manual"));
    CHECK(rig.core->says("diagnostics", "diagnostics.drive", "Stop where it is safe"));
    CHECK(rig.core->says("diagnostics", "diagnostics.manualPlace", "Warning lights and messages > Oil pressure light, red oil can"));
    CHECK(rig.core->ask("text diagnostics diagnostics.manualText").contains("Stop at once") && rig.core->says("diagnostics", "diagnostics.manualNote", "The manual of a made-up car, page 24"));
    CHECK(rig.core->ask("grab diagnostics manual") == "ok");
    CHECK(rig.core->see("car-manual")["state"].toObject()["asked"] == "");  // it was no person who looked there
    std::puts("PASS DM-01 what the manual says of a fault, as it is written, with its place and page");

    // The red brake light of the manual is another thing than a lamp that does not shine.
    const auto lamp = asks("Body.Lights.Brake.IsDefect");
    qInfo() << lamp["says"] << lamp["place"];
    CHECK(!lamp["place"].toString().contains("Brake light, red"));
    CHECK(asks("X0202")["place"].toString().contains("ABS light") && asks("Z9999")["says"] == "no words");
    CHECK(asks("Body.Windshield.Rear.Wiping.WiperWear")["says"] != "no answer" && asks("Service.IsServiceDue")["says"] != "no answer");
    std::puts("PASS DM-02 a defective lamp is not the red brake light; a code that nobody knows is not looked up");

    CHECK(QFile::remove(folder + "/stand-in.manual") && rig.kill(manual) && Rig::wait([&] { return asks("X0202")["says"] == "none"; }));
    CHECK(::kill(Rig::pid(manual), SIGSTOP) == 0 && asks("X0202")["says"] == "no answer");
    CHECK(rig.core->ask("see diagnostics").contains("Engine oil low"));
    std::puts("PASS DM-03 no manual and no answer are two things, and the faults are told without either");
    return 0;
}
