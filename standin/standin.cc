// A stand-in for the diagnostic service, for tests and the emulator: it talks to no car and says so in every answer. What it
// says is in the file that IVX_DIAGNOSTICS_STANDIN names, read again each time; no file: it is ready, and there is no fault.
//
//   starting | nolink                              in place of being ready
//   fault X0101 brake_control present              or stored, or pending
//   frame X0101 brake_control speed 43 km/h        what the unit kept of that moment; without the last word: no measure
//   more 3                                         so many beyond these
#include "lib/DiagnosticSource.hh"

#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

namespace system_diagnostic_source {
namespace {

std::vector<std::vector<std::string>> lines() {
    const char* path = std::getenv("IVX_DIAGNOSTICS_STANDIN");
    std::ifstream file(path ? path : "");
    std::vector<std::vector<std::string>> out;
    for (std::string line; std::getline(file, line);) {
        std::istringstream in(line);
        std::vector<std::string> words;
        for (std::string word; in >> word;) words.push_back(word);
        if (!words.empty()) out.push_back(words);
    }
    return out;
}
template <size_t N> void put(char (&to)[N], const std::string& from) { to[from.copy(to, N - 1)] = '\0'; }

}  // namespace

void DiagnosticSource::init(DiagnosticSourceState&) { log().warn("a stand-in: these faults are made up"); }
void DiagnosticSource::handle_info(const char*, DiagnosticSourceState&) {}

SourceFaults DiagnosticSource::handle_call(const SourceFaultsGet&, DiagnosticSourceState&) {
    SourceFaults m{};
    m.stand_in = true;
    m.readiness = SOURCE_READY;
    for (const auto& w : lines()) {
        if (w[0] == "starting") m.readiness = SOURCE_STARTING;
        if (w[0] == "nolink") m.readiness = SOURCE_NO_LINK;
        if (w[0] == "more" && w.size() == 2) m.more = uint32_t(std::strtoul(w[1].c_str(), nullptr, 10));
        if (w[0] != "fault" || w.size() != 4 || m.fault_count == std::size(m.fault)) continue;
        auto& f = m.fault[m.fault_count++];
        put(f.code, w[1]);
        put(f.unit, w[2]);
        f.status = w[3] == "present" ? SOURCE_FAULT_PRESENT : w[3] == "stored" ? SOURCE_FAULT_STORED : w[3] == "pending" ? SOURCE_FAULT_PENDING : SOURCE_FAULT_STATUS_UNSET;
    }
    return m;
}

SourceDetail DiagnosticSource::handle_call(const SourceDetailGet& get, DiagnosticSourceState&) {
    SourceDetail m{};
    for (const auto& w : lines()) {
        if (w[0] != "frame" || w.size() < 5 || w[1] != get.code || w[2] != get.unit || m.value_count == std::size(m.value)) continue;
        m.found = true;
        auto& v = m.value[m.value_count++];
        put(v.name, w[3]);
        put(v.value, w[4]);
        if (w.size() > 5) put(v.unit, w[5]);
    }
    return m;
}

}  // namespace system_diagnostic_source
