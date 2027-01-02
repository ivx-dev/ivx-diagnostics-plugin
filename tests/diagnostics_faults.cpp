// The Onboard Debugger with all processes: planted faults of the stand-in service, of the car's signals and of our own unit.
//   ... as Rig.h has them, then STANDIN CODES.json STANDARD.json
#include "Rig.h"

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    CHECK(argc > 4);
    const auto standin = QFileInfo(argv[argc - 3]).canonicalFilePath(), codes = QFileInfo(argv[argc - 2]).canonicalFilePath(), standard = QFileInfo(argv[argc - 1]).canonicalFilePath();
    Rig rig(argc - 3, argv);
    auto& d = rig.plugin("diagnostics");
    d.env["IVX_DIAGNOSTICS_CODES"] = codes;
    // As it is installed (CMakeLists.txt; tests/installed_test.py): the standard codes beside the process, and nothing names them.
    const auto installed = rig.root + "/libexec/ivx/diagnostics";
    CHECK(QDir().mkpath(installed) && QFile::copy(d.program, installed + "/diagnostics") && QFile::copy(standard, installed + "/standard.json"));
    d.program = installed + "/diagnostics";
    const auto says = [&](const char* who, const QByteArray& lines) { return write(rig.root + "/" + who, lines); };
    const auto service = [&](const char* who, int instance) {
        return std::make_unique<Child>(standin, QStringList{QString("--tipc=diagnostic_source=0xd0495203:%1").arg(instance)}, QStringList{"IVX_DIAGNOSTICS_STANDIN=" + rig.root + "/" + who});
    };
    CHECK(rig.start() && rig.show(d, "card"));
    const auto state = [&] { return rig.core->see("diagnostics")["state"].toObject(); };
    const auto card = [&](const char* line, int ms = 8000) { return rig.core->says("diagnostics", "diagnostics.line", line, ms); };
    const auto becomes = [&](const char* verdict, int faults, int ms = 8000) {
        const bool ok = Rig::wait([&] { return state()["verdict"] == verdict && state()["faults"].toArray().size() == faults; }, ms);
        if (!ok) qCritical() << state() << "not" << verdict << faults;
        return ok;
    };
    const auto call = [&](const QString& what) { return QJsonDocument::fromJson(rig.core->ask("call diagnostics " + what).toUtf8()).object(); };
    const auto episodes = [&](const char* code) { return call(QString(R"(history {"code":"%1"})").arg(code))["episodes"].toArray(); };

    const auto part = [&](const char* code) {  // the system of the car that the state names with a fault
        for (const auto& one : state()["faults"].toArray())
            if (one.toObject()["code"] == code) return one.toObject()["part"].toString();
        return QString("no such fault");
    };

    constexpr int Late = 40000;  // ms: who did not answer is asked again after up to 30 s

    // ---- What is not known is not "nothing".
    CHECK(becomes("not known", 0) && card("The car cannot be asked now") && state()["car"] == "not heard" && state()["thisUnit"] == "not heard");
    CHECK(says("car", "starting\n"));
    auto car = service("car", 0);
    CHECK(card("The car is still being asked", Late) && state()["verdict"] == "not known" && state()["car"] == "partly");
    CHECK(says("car", "nolink\n") && card("The car cannot be asked now"));
    CHECK(says("car", "") && card("The car has reported no fault") && state()["verdict"] == "nothing reported" && state()["standIn"] == true);
    CHECK(rig.show(d, "full") && rig.core->says("diagnostics", "diagnostics.empty", "The car has reported no fault. Not heard: the car's own signals, this screen's own software. "
                                                                                       "A light, a noise or a smell that you notice counts all the same: look it up in the car's manual."));
    CHECK(rig.core->ask("grab diagnostics empty") == "ok" && rig.show(d, "card"));
    const auto unit = service("unit", 1);
    CHECK(Rig::wait([&] { return state()["thisUnit"] == "heard"; }, Late) && state()["verdict"] == "nothing reported");
    std::puts("PASS DG-01 not there, not reached, still asking and no fault are four things; only the last one is told as no fault");

    // ---- Planted faults of the service.
    CHECK(says("car", "fault X0202 brakes present\nfault X0303 climate stored\nfault Z9999-07 gearbox pending\nframe X0202 brakes speed 43 km/h\nframe X0202 brakes road_side left\n"));
    CHECK(becomes("something wrong", 3) && card("The left front wheel's speed sensor gives no signal, and 1 more"));
    CHECK(part("X0202") == "braking" && part("X0303") == "comfort_function" && part("Z9999-07") == "vehicle_system");  // nobody knows the last one
    CHECK(rig.show(d, "full") && rig.core->says("diagnostics", "diagnostics.fault.X0202/brakes", "The left front wheel's speed sensor gives no signal|Drive on carefully"));
    CHECK(rig.core->says("diagnostics", "diagnostics.fault.Z9999-07/gearbox", "Fault Z9999-07: not in this car's table|Not known whether to drive on"));
    CHECK(rig.core->says("diagnostics", "diagnostics.fault.X0303/climate", "The cabin air filter is full|over, only remembered"));
    CHECK(rig.core->says("diagnostics", "diagnostics.standIn", "Stand-in: these faults are made up") && rig.core->ask("grab diagnostics full") == "ok");
    CHECK(rig.core->says("diagnostics", "diagnostics.title", "The left front wheel's speed sensor gives no signal"));
    CHECK(rig.core->says("diagnostics", "diagnostics.drive", "Drive on carefully · X0202 · brakes"));
    CHECK(rig.core->says("diagnostics", "diagnostics.came", "When it came: speed 43 km/h, road side left"));
    CHECK(rig.core->ask("grab diagnostics one") == "ok");
    CHECK(rig.core->press("diagnostics", "diagnostics.fault.Z9999-07/gearbox"));
    CHECK(rig.core->says("diagnostics", "diagnostics.words", "Nobody here knows what this code means. A workshop does: tell them the code."));
    CHECK(call(R"(explain {"code":"nonsense"})")["done"] == false && call(R"(clear {"code":"X0202"})")["done"] == false && call("reset {}")["done"] == false);
    // In the table, which does not say whether to drive on: that is no yes.
    CHECK(says("car", "fault X0404 heater present\n") && rig.core->says("diagnostics", "diagnostics.fault.X0404/heater", "The rear window heater has no current|Not known whether to drive on"));
    CHECK(says("car", "fault X0202 brakes present\nfault X0303 climate stored\nfault Z9999-07 gearbox pending\n") && becomes("something wrong", 3));
    // A standard code, which the car's own table does not have.
    CHECK(says("car", "fault P0302 engine present\n") && becomes("something wrong", 1) && part("P0302") == "engine");
    CHECK(state()["faults"].toArray()[0].toObject()["explained"] == true && state()["faults"].toArray()[0].toObject()["drive"] == "carefully");
    CHECK(call(R"(explain {"code":"P0302"})")["words"].toString().size() > 20 && call(R"(explain {"code":"P1302"})")["done"] == false);
    CHECK(says("car", "fault X0202 brakes present\nfault X0303 climate stored\nfault Z9999-07 gearbox pending\n") && becomes("something wrong", 3));
    std::puts("PASS DG-02 a fault is told in plain words with what to do; a code that nobody has explained is said as such; nothing clears one");

    // ---- The car's own signals, and our own unit.
    // The codes come in the battery's list: with DTCList read the control units count as heard (core_test), and below they must fall silent.
    CHECK(rig.vehicle("signal Vehicle.Body.Lights.Brake.IsDefect is true\nsignal Vehicle.Powertrain.CombustionEngine.EngineOil.Level word LOW\n"
                      "signal Vehicle.Chassis.Axle.Row1.Wheel.Left.Brake.PadWear whole 40\nsignal Vehicle.Powertrain.TractionBattery.ErrorCodes list X0202 X0101\nsignal Vehicle.Exterior.AirTemperature number -4.5\n"));
    CHECK(says("unit", "fault nina_car_core supervisor present\n") && becomes("something wrong", 7));
    auto all = state()["faults"].toArray();
    CHECK(all[0].toObject()["title"] == "Engine oil low" || all[0].toObject()["code"] == "X0101");
    CHECK(all[6].toObject()["origin"] == "this unit" && all[6].toObject()["explained"] == false && all[5].toObject()["status"] == "stored");
    CHECK(part("X0101") == "braking" && part("X0202") == "braking" && part("Body.Lights.Brake.IsDefect") == "lamps" && part("Powertrain.CombustionEngine.EngineOil.Level") == "lubrication");
    CHECK(part("Z9999-07") == "vehicle_system" && part("nina_car_core") == "vehicle_system");  // it names none of the car's; whose it is, origin says
    CHECK(rig.show(d, "full") && rig.core->says("diagnostics", "diagnostics.ours.nina_car_core/supervisor", "Fault nina_car_core|this screen's software, not the car"));
    CHECK(call(R"(explain {"code":"Body.Lights.Brake.IsDefect"})")["words"].toString().startsWith("Others see the car less well"));
    CHECK(call(R"(explain {"code":"Body.Lights.Brake.IsDefect"})")["fault"].toObject()["part"] == "lamps");
    std::puts("PASS DG-03 lamps, oil and codes that the car says by its signals; a code said twice is one; ours stands apart");

    // ---- What was before.
    const auto lamp = episodes("Body.Lights.Brake.IsDefect");
    CHECK(lamp.size() == 1 && lamp[0].toObject()["still"] == true && lamp[0].toObject()["outside"].toDouble() == -4.5 && lamp[0].toObject()["carWas"] == "");
    CHECK(episodes("X0303").isEmpty());  // only remembered by the car: nobody here saw it
    car.reset();
    CHECK(Rig::wait([&] { return state()["car"] == "not heard"; }, 15000));
    CHECK(state()["verdict"] == "something wrong" && rig.core->says("diagnostics", "diagnostics.fault.Z9999-07/gearbox", "Fault Z9999-07: not in this car's table|so when it was last heard; not known now"));
    CHECK(part("X0202") == "braking" && part("Body.Lights.Brake.IsDefect") == "lamps");  // silence takes no system away
    CHECK(!episodes("X0202").isEmpty() && episodes("X0202")[0].toObject()["went"] == "");  // silence is no end
    CHECK(rig.kill(d) && Rig::wait([&] { return state()["signals"] == "partly"; }));
    CHECK(episodes("Body.Lights.Brake.IsDefect").size() == 1 && episodes("Z9999-07").size() == 1 && episodes("Z9999-07")[0].toObject()["still"] == false);
    CHECK(says("car", ""));
    car = service("car", 0);
    CHECK(Rig::wait([&] { return episodes("Z9999-07")[0].toObject()["went"] != ""; }, Late));
    // The oil was low, and its signal is gone: no fault is there, and still nobody may say that all is well.
    CHECK(rig.vehicle("signal Vehicle.Body.Lights.Brake.IsDefect is false\nsignal Vehicle.Powertrain.TractionBattery.ErrorCodes list\n") && says("unit", "") && becomes("not known", 1, 12000));
    CHECK(card("Last heard: Engine oil low") && state()["car"] == "heard");
    CHECK(rig.vehicle("signal Vehicle.Body.Lights.Brake.IsDefect is false\nsignal Vehicle.Powertrain.TractionBattery.ErrorCodes list\nsignal Vehicle.Powertrain.CombustionEngine.EngineOil.Level word NORMAL\n") && becomes("nothing reported", 0));
    CHECK(episodes("Body.Lights.Brake.IsDefect")[0].toObject()["went"] != "");
    CHECK(rig.show(d, "full") && rig.core->ask("grab diagnostics past") == "ok");
    std::puts("PASS DG-04 the history: silence and a crash end nothing, and what is seen to be gone has its end");

    // ---- Who hangs holds nobody up.
    CHECK(::kill(pid_t(car->process.processId()), SIGSTOP) == 0 && rig.vehicle("signal Vehicle.Body.Lights.Brake.IsDefect is true\n"));
    CHECK(becomes("something wrong", 1) && Rig::wait([&] { return state()["car"] == "not heard"; }));
    CHECK(rig.vehicle("signal Vehicle.Body.Lights.Brake.IsDefect is false\n") && becomes("not known", 0));
    CHECK(::kill(pid_t(car->process.processId()), SIGCONT) == 0 && becomes("nothing reported", 0, Late));
    std::puts("PASS DG-05 a service that hangs is not heard, the car's signals are told all the same, and nothing is called well");

    // ---- The two faces, over what the state says is open.
    CHECK(says("car", "fault X0101 brakes present\nfault X0202 brakes present\nfault X0303 climate stored\n") && becomes("something wrong", 3));
    const auto shows = [&](const char* what, const char* words) { return rig.core->says("diagnostics", what, words); };
    CHECK(rig.core->ask("show diagnostics full two_thirds") == "ok" && shows("diagnostics.title", "The brake booster has too little vacuum"));  // nobody has chosen: the worst
    CHECK(rig.core->press("diagnostics", "diagnostics.fault.X0202/brakes") && shows("diagnostics.title", "The left front wheel's speed sensor gives no signal"));
    CHECK(rig.core->ask("grab diagnostics face-two-thirds") == "ok" && rig.core->ask("room diagnostics third") == "ok");
    CHECK(shows("diagnostics.title", "The brake booster has too little vacuum") && shows("diagnostics.drive", "Stop where it is safe") && shows("diagnostics.more", "And one more: a wider view lists both"));
    CHECK(shows("diagnostics.advice", "Stop where it is safe and do not drive on.") && rig.core->ask("grab diagnostics face-third") == "ok");
    CHECK(rig.core->ask("room diagnostics whole") == "ok" && shows("diagnostics.title", "The left front wheel's speed sensor gives no signal") && rig.core->ask("grab diagnostics face-whole") == "ok");
    for (int i = 0; i < 6; ++i) CHECK(rig.core->ask(i % 2 ? "room diagnostics whole" : "room diagnostics third") == "ok");  // answers come to a face that has gone
    CHECK(state()["openCode"] == "X0202" && call(R"(open {"code":""})")["done"] == true && shows("diagnostics.title", "The brake booster has too little vacuum"));
    CHECK(says("car", "") && becomes("nothing reported", 0) && rig.core->ask("room diagnostics third") == "ok" && rig.core->ask("text diagnostics diagnostics.empty").startsWith("The car has reported no fault."));
    CHECK(rig.core->ask("grab diagnostics face-third-empty") == "ok");
    std::puts("PASS DG-06 a third shows the worst and what to do, two thirds and all of it the list with the one that is open; a change of size loses nothing");

    // ---- Who is not there is asked ever more rarely, after 1, 2, 4, 8, 16 s and at most 30, and said once.
    const auto logged = [&](const char* words) { return rig.supervisor->logged.count(words); };  // what the plugin's process says
    const auto tries = [&] { return logged("connect to {0xD0495203, 0} failed"); };              // Theia's own line for each
    const auto silent = [&] { return logged("(diagnostic_source 0) does not answer"); };
    const auto answers = [&] { return logged("(diagnostic_source 0) answers"); };
    const auto triesBefore = tries(), silentBefore = silent(), answersBefore = answers();
    car.reset();
    QTest::qWait(45000);
    const auto tried = tries() - triesBefore;
    std::printf("asked %d times in 45 s of silence\n", int(tried));
    CHECK(tried >= 4 && tried <= 8);  // each second: about 37
    CHECK(silent() - silentBefore == 1 && answers() == answersBefore && state()["car"] == "not heard" && state()["thisUnit"] == "heard");
    CHECK(says("car", "fault X0202 brakes present\n"));
    car = service("car", 0);
    CHECK(becomes("something wrong", 1, 35000) && answers() - answersBefore == 1 && silent() - silentBefore == 1);
    CHECK(says("car", "") && becomes("nothing reported", 0, 5000));  // and each second again
    std::puts("PASS DG-07 a service that is away for long is asked ever more rarely and said once; when it is back it is heard within the longest pause, and then each second");
    return 0;
}
