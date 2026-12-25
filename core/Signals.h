#pragma once

// The signals by which a car says itself that something is wrong (VSS 6.0; IVX-VEH-002 5.11), and what each means. Read only.
// Not here: IsWarning of lane departure, obstacles and driver monitoring. By the catalogue's own words it says that the
// lane was left or something stands in the way, not that anything is broken.

#include "Fault.h"
#include "Readings.h"

#include <functional>

namespace diag {

struct Signal {
    ivx::vehicle::Row row;
    std::function<bool(float, const Codes&)> wrong;   // none: a list of codes, which are looked up in the car's table
    Entry says;
};
const std::vector<Signal>& signals();
constexpr std::string_view Outside = "Vehicle.Exterior.AirTemperature";
constexpr std::string_view Count = "Vehicle.Diagnostics.DTCCount";
std::vector<ivx::vehicle::Row> rows();  // signals() in their order, then Outside, then Count

// The code of a signal's fault: its path without "Vehicle.".
inline std::string codeOf(std::string_view path) { return std::string(path.substr(8)); }
const Entry* ofSignal(std::string_view code);  // none: no signal of ours

}  // namespace diag
