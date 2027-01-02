#include "Signals.h"

namespace diag {
namespace {

using ivx::vehicle::Kind;
using Readings = std::vector<ivx::vehicle::Row>;

std::vector<Signal> make() {
    std::vector<Signal> all;
    const auto add = [&](std::string_view path, Kind kind, float most, std::function<bool(float, const Codes&)> wrong, Entry says, std::vector<std::string_view> words = {}) {
        all.push_back({{path, kind, 0, most, false, std::move(words)}, std::move(wrong), std::move(says)});
    };
    const auto is = [&](std::string_view path, Entry says) { add(path, Kind::Switch, 1, [](float v, const Codes&) { return v != 0; }, std::move(says)); };

    // The codes themselves, where the car publishes them. 255: more than it could list.
    add("Vehicle.Diagnostics.DTCList", Kind::List, 255, {}, {});
    add("Vehicle.Powertrain.TractionBattery.ErrorCodes", Kind::List, 255, {}, {});

    is("Vehicle.IsBrokenDown", {"The car reports a breakdown", "The car itself says that it cannot go on.",
                                "Stop where it is safe, switch the hazard lights on and call for help.", "car", "", Weight::Now, Drive::Stop});
    is("Vehicle.Service.IsServiceDue", {"A service is due", "The car asks for its regular service.", "Make an appointment with a workshop.", "car", "", Weight::Note, Drive::On});

    struct Lamp { std::string_view path; const char *name, *place, *words; Weight weight; Drive drive; };
    constexpr auto Seen = "Others see the car less well, or do not see what it is about to do.", See = "You see less in the dark.";
    static constexpr Lamp Lamps[] = {
        {"Vehicle.Body.Lights.Beam.Low.IsDefect", "low beam", "front", See, Weight::Parked, Drive::Carefully},
        {"Vehicle.Body.Lights.Beam.High.IsDefect", "high beam", "front", See, Weight::Note, Drive::On},
        {"Vehicle.Body.Lights.Brake.IsDefect", "brake light", "rear", Seen, Weight::Parked, Drive::Carefully},
        {"Vehicle.Body.Lights.DirectionIndicator.Left.IsDefect", "left indicator", "left", Seen, Weight::Parked, Drive::Carefully},
        {"Vehicle.Body.Lights.DirectionIndicator.Right.IsDefect", "right indicator", "right", Seen, Weight::Parked, Drive::Carefully},
        {"Vehicle.Body.Lights.Hazard.IsDefect", "hazard light", "", Seen, Weight::Parked, Drive::Carefully},
        {"Vehicle.Body.Lights.Running.IsDefect", "daytime running light", "front", Seen, Weight::Parked, Drive::On},
        {"Vehicle.Body.Lights.Parking.IsDefect", "parking light", "", Seen, Weight::Note, Drive::On},
        {"Vehicle.Body.Lights.LicensePlate.IsDefect", "number plate light", "rear", Seen, Weight::Note, Drive::On},
        {"Vehicle.Body.Lights.Backup.IsDefect", "reversing light", "rear", Seen, Weight::Note, Drive::On},
        {"Vehicle.Body.Lights.Fog.Front.IsDefect", "front fog light", "front", See, Weight::Note, Drive::On},
        {"Vehicle.Body.Lights.Fog.Rear.IsDefect", "rear fog light", "rear", Seen, Weight::Note, Drive::On},
    };
    for (const auto& l : Lamps)
        is(l.path, {std::string("The ") + l.name + " is defective", l.words, "Have the lamp replaced.", "lamp", l.place, l.weight, l.drive, "changing a bulb headlights rear lights workshop"});

    struct Help { std::string_view path; const char *name, *words; Weight weight; Drive drive; const char* manual = ""; };
    static constexpr Help Helps[] = {
        {"Vehicle.ADAS.ABS.IsError", "anti-lock braking (ABS)", "The brakes work, but the wheels may lock when you brake hard.", Weight::Now, Drive::Carefully, "ABS light"},
        {"Vehicle.ADAS.EBD.IsError", "brake force distribution (EBD)", "The brakes work, but the rear may break away when you brake hard.", Weight::Now, Drive::Carefully},
        {"Vehicle.ADAS.EBA.IsError", "emergency brake assist (EBA)", "The brakes work, but the car does not add force in an emergency.", Weight::Parked, Drive::Carefully},
        {"Vehicle.ADAS.ESC.IsError", "stability control (ESC)", "The car no longer helps when it begins to skid.", Weight::Now, Drive::Carefully},
        {"Vehicle.ADAS.TCS.IsError", "traction control (TCS)", "The wheels may spin when you start or accelerate on a slippery road.", Weight::Parked, Drive::Carefully},
        {"Vehicle.ADAS.CruiseControl.IsError", "cruise control", "Hold the speed yourself.", Weight::Note, Drive::On},
        {"Vehicle.ADAS.LaneDepartureDetection.IsError", "lane departure warning", "The car does not warn you when you leave the lane.", Weight::Parked, Drive::On},
        {"Vehicle.ADAS.DMS.IsError", "driver monitoring", "The car does not notice when you are tired.", Weight::Note, Drive::On},
        {"Vehicle.ADAS.ObstacleDetection.Front.Left.IsError", "obstacle detection, front left", nullptr, Weight::Parked, Drive::On},
        {"Vehicle.ADAS.ObstacleDetection.Front.Center.IsError", "obstacle detection, front centre", nullptr, Weight::Parked, Drive::On},
        {"Vehicle.ADAS.ObstacleDetection.Front.Right.IsError", "obstacle detection, front right", nullptr, Weight::Parked, Drive::On},
        {"Vehicle.ADAS.ObstacleDetection.Rear.Left.IsError", "obstacle detection, rear left", nullptr, Weight::Parked, Drive::On},
        {"Vehicle.ADAS.ObstacleDetection.Rear.Center.IsError", "obstacle detection, rear centre", nullptr, Weight::Parked, Drive::On},
        {"Vehicle.ADAS.ObstacleDetection.Rear.Right.IsError", "obstacle detection, rear right", nullptr, Weight::Parked, Drive::On},
    };
    for (const auto& h : Helps)
        is(h.path, {std::string("Not working: ") + h.name, h.words ? h.words : "The car does not warn you of what stands there.",
                    "Have it looked at in a workshop.", "assistance", "", h.weight, h.drive, h.manual});

    struct Wheel { std::string_view pads, low; const char* place; };
    static constexpr Wheel Wheels[] = {
        {"Vehicle.Chassis.Axle.Row1.Wheel.Left.Brake.PadWear", "Vehicle.Chassis.Axle.Row1.Wheel.Left.Brake.IsFluidLevelLow", "front left"},
        {"Vehicle.Chassis.Axle.Row1.Wheel.Right.Brake.PadWear", "Vehicle.Chassis.Axle.Row1.Wheel.Right.Brake.IsFluidLevelLow", "front right"},
        {"Vehicle.Chassis.Axle.Row2.Wheel.Left.Brake.PadWear", "Vehicle.Chassis.Axle.Row2.Wheel.Left.Brake.IsFluidLevelLow", "rear left"},
        {"Vehicle.Chassis.Axle.Row2.Wheel.Right.Brake.PadWear", "Vehicle.Chassis.Axle.Row2.Wheel.Right.Brake.IsFluidLevelLow", "rear right"},
    };
    // How much is too much is the car's maker's to say, so it is in the table.
    const auto worn = [](const char* part) { return [part](float percent, const Codes& codes) { const auto most = codes.worn(part); return most && percent >= *most; }; };
    for (const auto& w : Wheels) {
        const std::string place = w.place;
        add(w.pads, Kind::Whole, 100, worn("PadWear"), {"Brake pad worn, " + place, "The car measures that this pad is worn down to its limit.",
                                             "Have the brake pads replaced soon.", "brake", place, Weight::Parked, Drive::Carefully, "brake pads worn"});
        is(w.low, {"Brake fluid low, " + place, "With too little fluid the brakes can fail.", "Stop where it is safe and have the brakes looked at before you drive on.",
                   "brake", place, Weight::Now, Drive::Stop, "brake light red circle exclamation mark brake fluid missing"});
    }
    add("Vehicle.Powertrain.Transmission.ClutchWear", Kind::Whole, 100, worn("ClutchWear"),
        {"The clutch is worn", "The car measures that the clutch is worn down to its limit.", "Have the clutch looked at soon.", "clutch", "", Weight::Parked, Drive::Carefully});
    add("Vehicle.Body.Windshield.Front.Wiping.WiperWear", Kind::Whole, 100, worn("WiperWear"), {"The front wiper is worn", "It wipes badly in the rain.", "Replace the wiper blades.", "wiper", "front", Weight::Note, Drive::On});
    add("Vehicle.Body.Windshield.Rear.Wiping.WiperWear", Kind::Whole, 100, worn("WiperWear"), {"The rear wiper is worn", "It wipes badly in the rain.", "Replace the wiper blade.", "wiper", "rear", Weight::Note, Drive::On});

    const auto low = [](float place, const Codes&) { return place == 0 || place == 1; };
    const std::vector<std::string_view> levels{"CRITICALLY_LOW", "LOW", "NORMAL", "HIGH", "CRITICALLY_HIGH"};
    add("Vehicle.Powertrain.CombustionEngine.EngineOil.Level", Kind::Word, 4, low, {"Engine oil low", "With too little oil the engine is damaged.", "Stop where it is safe, switch the engine off and check the oil.", "engine", "", Weight::Now, Drive::Stop, "oil pressure light red oil can"}, levels);
    add("Vehicle.Powertrain.CombustionEngine.EngineCoolant.Level", Kind::Word, 4, low, {"Engine coolant low", "The engine can overheat.", "Stop where it is safe and let the engine cool down before anybody opens the cap.", "engine", "", Weight::Now, Drive::Stop, "coolant temperature light red thermometer"}, levels);
    add("Vehicle.Powertrain.ElectricMotor.EngineCoolant.Level", Kind::Word, 4, low, {"Motor coolant low", "The electric motor can overheat, and the car then gives less power.", "Drive gently and have it looked at soon.", "motor", "", Weight::Parked, Drive::Carefully}, levels);

    // Which system of the car, for her rules: the first whose word is in the signal's path.
    constexpr std::pair<std::string_view, const char*> Of[] = {{"Lights", "lamps"}, {"Wiper", "comfort_function"}, {"Brake", "braking"}, {"ABS", "braking"}, {"EBD", "braking"}, {"EBA", "braking"},
        {"ESC", "braking"}, {"TCS", "braking"}, {"ADAS", "driver_assistance"}, {"ClutchWear", "transmission"}, {"EngineOil", "lubrication"}, {"EngineCoolant", "engine_cooling"}};
    for (auto& one : all) {
        one.says.part = NoSystem;
        for (const auto& [word, part] : Of)
            if (one.row.path.find(word) != one.row.path.npos) { one.says.part = part; break; }
    }
    return all;
}

}  // namespace

const std::vector<Signal>& signals() {
    static const auto all = make();
    return all;
}
std::vector<ivx::vehicle::Row> rows() {
    std::vector<ivx::vehicle::Row> out;
    for (const auto& one : signals()) out.push_back(one.row);
    out.push_back({Outside, Kind::Float, -60, 80});
    out.push_back({Count, Kind::Whole, 0, 255});
    return out;
}
const Entry* ofSignal(std::string_view code) {
    for (const auto& one : signals())
        if (one.wrong && one.row.path.substr(8) == code) return &one.says;
    return nullptr;
}

}  // namespace diag
