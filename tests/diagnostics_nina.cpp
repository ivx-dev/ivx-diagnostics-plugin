// The car's faults with Nina, all real but her language model and the car: tools/rig run scripts/with-nina diagnostics.
// No diagnostic service here: what the car says, it says by its signals.
#include "Rig.h"

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    Rig rig(argc, argv);
    CHECK(rig.withNina());
    auto& d = rig.plugin("diagnostics");
    CHECK(rig.start() && rig.show(d, "full") && rig.attached(1));
    if (rig.driven()) return 0;

    auto said = rig.read("is anything wrong with the car", "diagnostics_now");
    CHECK(said.contains("DIAG_NOT_KNOWN") && !said.contains("DIAG_NOTHING_REPORTED") && !said.contains("DIAG_SOMETHING_WRONG"));
    CHECK(said.contains("I cannot tell: I have not heard from the car's control units, nor from the car's own signals or this screen's own software.") && said.contains("\"look_also\":\"the car's manual\"") && said.contains("stop where it is safe and have it looked at"));
    std::puts("PASS DN-01 the car could not be asked: she is told that it is not known");

    CHECK(rig.vehicle("signal Vehicle.Body.Lights.Brake.IsDefect is true\nsignal Vehicle.Diagnostics.DTCList list Z9999\nsignal Vehicle.Exterior.AirTemperature number -4.5\n"));
    CHECK(Rig::wait([&] { return rig.core->see("diagnostics")["state"].toObject()["faults"].toArray().size() == 2; }));
    said = rig.read("and now", "diagnostics_now");
    CHECK(said.contains("DIAG_SOMETHING_WRONG") && said.contains("The brake light is defective") && said.contains("DIAG_DRIVE_CAREFULLY") && said.contains("Z9999") && said.contains("\"stand_in\":true") && !said.contains("look_also") && said.contains("say_first_if_something_was_noticed"));
    std::puts("PASS DN-02 she has each fault by its title, whether to drive on, and that it is made up");

    const auto ask = [&](const char* line, const char* tool, const QString& args) {
        auto [right, is] = rig.ask(line, tool, args, "ok");
        return right ? is.remove('\\') : QString();
    };
    said = ask("what does it mean", "diagnostics_explain", R"({"code":"Body.Lights.Brake.IsDefect"})");
    CHECK(said.contains("Others see the car less well") && said.contains("Have the lamp replaced"));
    said = ask("what is Z9999", "diagnostics_explain", R"({"code":"Z9999"})");
    CHECK(said.contains("\"explained\":false") && said.contains("DIAG_DRIVE_UNKNOWN") && !said.contains("\"title\":\"F"));
    CHECK(ask("and B1234", "diagnostics_explain", R"({"code":"B1234"})").contains("PLUGIN_NO_SUCH"));
    std::puts("PASS DN-03 one fault in full; a code that nobody has explained is said as such, and one that is not there too");

    CHECK(rig.vehicle("signal Vehicle.Body.Lights.Brake.IsDefect is false\nsignal Vehicle.Diagnostics.DTCList list\n"));
    CHECK(Rig::wait([&] { return rig.core->see("diagnostics")["state"].toObject()["faults"].toArray().isEmpty(); }));
    said = ask("has the brake light failed before", "diagnostics_history", R"({"code":"Body.Lights.Brake.IsDefect"})");
    CHECK(said.contains("The brake light is defective") && said.contains("\"went\":\"20") && said.contains("-4.5") && !said.contains("Z9999"));
    CHECK(ask("and anything else", "diagnostics_history", "{}").contains("Z9999"));
    std::puts("PASS DN-04 what was before, with its times and the cold");

    CHECK(rig.noTool("clear the fault", "diagnostics_clear", "{}"));
    std::puts("PASS DN-05 there is nothing by which she could clear one");
    return 0;
}
