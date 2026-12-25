#pragma once

// Whom this plugin asks over Theia: the car's diagnostic service, the one for our own unit, and State Management for how
// the car stands. Each call has an end, whether it is answered or not.

#include "Picture.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace system_diagnostics {

enum class Service { Car, Unit };  // the instances of system/diagnostic_source

struct Measure { std::string name, value, unit; };

std::optional<diag::Answer> faults(Service of);
std::vector<Measure> detail(const std::string& code, const std::string& unit);  // of the car's service; empty: none, or no answer
std::optional<std::string> carState();  // "parked", "ready", "driving"; empty: it is not known

}  // namespace system_diagnostics
