#include "lib/DiagnosticsPlugin.hh"

#include "Kept.h"
#include "Services.h"
#include "TimerService.hh"
#include "lib/ivx_plugin_codecs.hh"
#include "model.h"

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string_view>

namespace system_diagnostics {
namespace {

namespace rt = ::theia::runtime;
using namespace system_ivx_plugin;

// No longer than the field, and not cut inside a letter.
template <size_t N> void put(char (&to)[N], std::string_view from) {
    size_t n = std::min(from.size(), N - 1);
    while (n < from.size() && n && (static_cast<unsigned char>(from[n]) & 0xC0) == 0x80) --n;
    from.copy(to, n);
    to[n] = '\0';
}

// The car's clock, once somebody has set it: before that a time would be a lie. 0: not known.
int64_t clock() {
    const auto now = std::time(nullptr);
    return now > 1735689600 ? now : 0;  // 2025
}
std::string words(int64_t time) {
    if (!time) return "";
    const std::time_t at = time;
    std::tm local{};
    char out[20];
    ::localtime_r(&at, &local);
    return std::string(out, std::strftime(out, sizeof out, "%Y-%m-%d %H:%M", &local));
}

DiagnosticsHeard told(diag::Heard h) { return h == diag::Heard::Yes ? DIAG_HEARD : h == diag::Heard::Partly ? DIAG_PARTLY : DIAG_NOT_HEARD; }
DiagnosticsVerdict told(diag::Picture::Verdict v) {
    using V = diag::Picture::Verdict;
    return v == V::NothingReported ? DIAG_NOTHING_REPORTED : v == V::SomethingWrong ? DIAG_SOMETHING_WRONG : DIAG_NOT_KNOWN;
}
DiagnosticsOrigin told(diag::Origin o) {
    return o == diag::Origin::Car ? DIAG_CAR : o == diag::Origin::Signal ? DIAG_SIGNAL : o == diag::Origin::Unit ? DIAG_THIS_UNIT : DIAG_ORIGIN_UNSET;
}
DiagnosticsStatus told(diag::Status s) {
    switch (s) {
    case diag::Status::Present: return DIAG_PRESENT;
    case diag::Status::Stored: return DIAG_STORED;
    case diag::Status::Pending: return DIAG_PENDING;
    case diag::Status::LastHeard: return DIAG_LAST_HEARD;
    default: return DIAG_STATUS_UNKNOWN;
    }
}
DiagnosticsWeight told(diag::Weight w) {
    return w == diag::Weight::Note ? DIAG_NOTE : w == diag::Weight::Parked ? DIAG_WHEN_PARKED : w == diag::Weight::Now ? DIAG_NOW : DIAG_WEIGHT_UNKNOWN;
}
DiagnosticsDrive told(diag::Drive d) {
    return d == diag::Drive::On ? DIAG_DRIVE_ON : d == diag::Drive::Carefully ? DIAG_DRIVE_CAREFULLY : d == diag::Drive::Stop ? DIAG_STOP_SAFELY : DIAG_DRIVE_UNKNOWN;
}

void fill(system_diagnostics_DiagnosticsFault& m, const diag::Fault& f) {
    put(m.code, f.code);
    m.origin = told(f.origin);
    put(m.said_by, f.origin == diag::Origin::Signal ? "" : f.by);
    m.status = told(f.status);
    put(m.since, words(f.since));
    m.explained = f.entry != nullptr;
    m.weight = DIAG_WEIGHT_UNKNOWN;
    m.drive = DIAG_DRIVE_UNKNOWN;
    put(m.part, diag::systemOf(f));
    if (!f.entry) return;
    put(m.title, f.entry->title);
    m.weight = told(f.entry->weight);
    m.drive = told(f.entry->drive);
    put(m.thing, f.entry->thing);
    put(m.place, f.entry->place);
}

DiagnosticsState state(const DiagnosticsPluginState& s, bool standIn) {
    const auto& p = s.picture;
    DiagnosticsState m{};
    m.stand_in = standIn;
    m.verdict = told(p.verdict);
    m.car = told(p.car);
    m.car_signals = told(p.signals);
    m.this_unit = told(p.unit);
    m.more = p.more;
    put(m.say, diag::say(p));
    put(m.look_also, *m.say ? "the car's manual" : "");
    put(m.say_first_if_something_was_noticed, diag::FirstIfNoticed);
    put(m.open_code, s.openCode);
    m.open_manual = s.openManual;
    for (const auto& f : p.faults)
        if (m.fault_count < std::size(m.fault)) fill(m.fault[m.fault_count++], f);
        else ++m.more;
    return m;
}

// Two states that say the same are one: the view and Nina are told of a change only.
std::string said(const DiagnosticsState& m) {
    std::string out = std::to_string(m.stand_in) + std::to_string(m.verdict) + std::to_string(m.car) + std::to_string(m.car_signals) + std::to_string(m.this_unit) + '|' + std::to_string(m.more);
    for (size_t i = 0; i < m.fault_count; ++i) out += '|' + std::string(m.fault[i].code) + '/' + m.fault[i].said_by + '/' + std::to_string(m.fault[i].status) + '/' + m.fault[i].since + '/' + m.fault[i].part;
    return out;
}

void look(DiagnosticsPlugin& node, DiagnosticsPluginState& s) {
    const auto car = s.car->now().value_or(diag::Answer{}), unit = s.unit->now().value_or(diag::Answer{});
    s.picture = diag::picture(s.codes, car, unit, s.vehicle ? s.vehicle->now() : diag::Read{});
    const bool kept = s.history->look(s.picture.faults, s.picture.gone, clock(), s.carState->now().value_or(""), s.picture.outside);
    diag::addLastHeard(s.picture, *s.history, s.codes);
    if (kept != s.kept) node.log().warn(kept ? "the history is written again" : "the history cannot be written: it is kept until the process ends");
    s.kept = kept;
    // What the signals say is a simulated car's unless the image says otherwise; the service says it of itself.
    auto m = state(s, car.standIn || unit.standIn || (!s.real && s.picture.signals != diag::Heard::No));
    auto now = said(m);
    if (now == s.told) return;
    s.told = std::move(now);
    m.has_stamp = true;
    put(m.stamp.start, s.start);
    m.stamp.revision = s.now.stamp.revision + 1;
    s.now = m;
    node.broadcast_events_diagnostics_state(m);
    s.nina->changed(m.stamp.revision);
}

std::string content(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

// What is installed beside this process (CMakeLists.txt); empty: it is not there.
std::string beside(const char* name) {
    std::error_code no;
    const auto file = std::filesystem::read_symlink("/proc/self/exe", no).parent_path() / name;
    return !no && std::filesystem::is_regular_file(file, no) ? file.string() : "";
}

}  // namespace

void DiagnosticsPlugin::init(DiagnosticsPluginState& s) {
    s.start = ivx::plugin::newStart();
    s.now.has_stamp = true;
    put(s.now.stamp.start, s.start);
    s.now.stamp.revision = 1;
    s.now.verdict = DIAG_NOT_KNOWN;  // until the first look
    s.now.car = s.now.car_signals = s.now.this_unit = DIAG_NOT_HEARD;
    put(s.now.say, diag::say(s.picture));
    put(s.now.look_also, "the car's manual");
    put(s.now.say_first_if_something_was_noticed, diag::FirstIfNoticed);
    pg_watch<DiagnosticsState>([this] { rt::post_info(*this, "listeners"); });
    const auto set = [](const char* name) { const char* value = std::getenv(name); return std::string(value ? value : ""); };

    auto file = set("IVX_DIAGNOSTICS_STANDARD");
    if (file.empty()) file = beside("standard.json");
    if (!file.empty()) {  // the standard codes, under the car's own table
        std::vector<std::string> wrong;
        auto standard = std::make_shared<diag::Codes>(diag::Codes::read(content(file), &wrong));
        for (const auto& one : wrong) log().warn(("the standard codes: " + one).c_str());
        log().info((std::to_string(standard->size()) + " standard codes").c_str());
        s.standard = std::move(standard);
    } else {
        log().warn("no table of the standard codes: no standard.json beside this process, and none is named (IVX_DIAGNOSTICS_STANDARD)");
    }
    if (const auto file = set("IVX_DIAGNOSTICS_CODES"); !file.empty()) {
        std::vector<std::string> wrong;
        s.codes = diag::Codes::read(content(file), &wrong);
        for (const auto& one : wrong) log().warn(("the table of codes: " + one).c_str());
        log().info(("the table of codes: " + std::to_string(s.codes.size()) + " codes of " + s.codes.car()).c_str());
    } else {
        log().warn("no table of codes is named (IVX_DIAGNOSTICS_CODES): only the standard codes can be explained");
    }
    s.codes.over(s.standard);
    s.history = std::make_unique<diag::History>(ivx::plugin::folder(ivx::plugin::Folder::State, "diagnostics") + "/history", clock(),
                                                [this](const std::string& words) { log().warn(words.c_str()); });
    s.real = set("IVX_VEHICLE_KIND") == "vehicle";
    if (const auto address = set("IVX_VEHICLE_BROKER"); !address.empty())
        s.vehicle = std::make_unique<ivx::vehicle::Broker>(ivx::vehicle::Broker::To{address, set("IVX_VEHICLE_BROKER_CA"), set("IVX_VEHICLE_BROKER_NAME"), set("IVX_VEHICLE_BROKER_TOKEN"), ""},
                                                           diag::rows(), [this](const std::string& words) { log().info(words.c_str()); });
    else log().warn("no Databroker is named (IVX_VEHICLE_BROKER): the car's own signals are not read");
    // Neither has to be there: ivx's ledger of addresses has instance 0 alone, and Theia has no such service yet.
    const auto source = [this](Service of, const char* name) {
        return std::make_unique<Poll<diag::Answer>>([of] { return faults(of); }, std::chrono::seconds(1), std::chrono::seconds(30), [this, name](bool answers) {
            log().info((std::string(name) + (answers ? " answers" : " does not answer: it is asked ever more rarely, every 30 s in the end")).c_str());
        });
    };
    s.car = source(Service::Car, "the source of the car's faults (diagnostic_source 0)");
    s.unit = source(Service::Unit, "the source of our own unit's faults (diagnostic_source 1)");
    s.carState = std::make_unique<Poll<std::string>>([] { return carState(); });

    const ivx::plugin::Identity me{tipc_instance(), "diagnostics", s.start, "0.2.5", ivx::plugin::Model};
    s.core = std::make_unique<ivx::plugin::Attach>(ivx::plugin::Peer::Core, me);
    s.nina = std::make_unique<ivx::plugin::Attach>(ivx::plugin::Peer::Nina, me);
    rt::post_info(*this, "tick");
}

void DiagnosticsPlugin::handle_info(const char* info, DiagnosticsPluginState& s) {
    const std::string_view what = info;
    if (what == "tick") {
        look(*this, s);
        rt::process_timers().send_after(1000, *this, "tick");
    } else if (what == "listeners") {
        broadcast_events_diagnostics_state(s.now);
    }
}

DiagnosticsState DiagnosticsPlugin::handle_call(const DiagnosticsNow&, DiagnosticsPluginState& s) { return s.now; }

// Nina is not told: what is wrong with the car is what it was.
DiagnosticsState DiagnosticsPlugin::handle_call(const DiagnosticsOpen& ask, DiagnosticsPluginState& s) {
    const bool manual = ask.manual && *ask.code;
    if (s.openCode == ask.code && s.openManual == manual) return s.now;
    s.openCode = ask.code;
    s.openManual = manual;
    put(s.now.open_code, s.openCode);
    s.now.open_manual = manual;
    ++s.now.stamp.revision;
    broadcast_events_diagnostics_state(s.now);
    return s.now;
}

DiagnosticsExplanation DiagnosticsPlugin::handle_call(const DiagnosticsExplain& ask, DiagnosticsPluginState& s) {
    DiagnosticsExplanation m{};
    const std::string_view code = ask.code;
    const auto& now = s.picture.faults;
    const auto f = std::find_if(now.begin(), now.end(), [&](const auto& one) { return one.code == code; });
    const auto& past = s.history->all();
    const auto of = [&](const auto& e) { return e.code == code; };
    m.times = uint32_t(std::count_if(past.begin(), past.end(), of));
    m.has_fault = true;
    diag::Fault one;
    if (f != now.end()) {
        one = *f;
    } else {
        one.code = code;
        if (const auto last = std::find_if(past.rbegin(), past.rend(), of); last != past.rend()) one.origin = last->origin, one.by = last->by;
        one.entry = diag::entryOf(s.codes, one.origin, code);
        if (code.empty() || (!one.entry && !m.times)) return m.reason = PLUGIN_NO_SUCH, m;
    }
    m.reason = PLUGIN_OK;
    m.present = f != now.end() && one.status != diag::Status::Stored && one.status != diag::Status::LastHeard;
    m.explained = one.entry != nullptr;
    fill(m.fault, one);
    if (f == now.end()) m.fault.status = DIAG_STATUS_UNSET;
    if (one.entry) put(m.words, one.entry->words), put(m.advice, one.entry->advice);
    if (f != now.end() && one.origin == diag::Origin::Car)
        for (const auto& value : detail(one.code, one.by)) {
            if (m.when_it_came_count == std::size(m.when_it_came)) break;
            auto& to = m.when_it_came[m.when_it_came_count++];
            put(to.name, value.name), put(to.value, value.value), put(to.unit, value.unit);
        }
    return m;
}

DiagnosticsManualPassage DiagnosticsPlugin::handle_call(const DiagnosticsManual& ask, DiagnosticsPluginState& s) {
    DiagnosticsManualPassage m{};
    const std::string_view code = ask.code;
    const auto& now = s.picture.faults;
    const auto f = std::find_if(now.begin(), now.end(), [&](const auto& one) { return one.code == code; });
    const auto entry = f != now.end() ? f->entry : diag::entryOf(s.codes, diag::Origin::Unknown, code);
    if (!entry) return m.says = DIAG_MANUAL_NO_WORDS, m;
    const auto is = manual(entry->manual.empty() ? entry->title : entry->manual);
    using Says = Passage::Says;
    m.says = is.says == Says::Something ? DIAG_MANUAL_SAYS : is.says == Says::NotInIt ? DIAG_MANUAL_NOT_IN_IT : is.says == Says::None ? DIAG_MANUAL_NONE
             : is.says == Says::Unreadable ? DIAG_MANUAL_UNREADABLE : DIAG_MANUAL_NO_ANSWER;
    m.made_up = is.madeUp;
    put(m.place, is.place);
    put(m.text, is.text);
    if (is.page) m.page[m.page_count++] = *is.page;
    return m;
}

DiagnosticsPast DiagnosticsPlugin::handle_call(const DiagnosticsHistory& ask, DiagnosticsPluginState& s) {
    DiagnosticsPast m{};
    m.reason = PLUGIN_OK;
    put(m.kept_since, words(s.history->since()));
    const auto& all = s.history->all();
    for (auto e = all.rbegin(); e != all.rend(); ++e) {
        if (*ask.code && e->code != ask.code) continue;
        if (m.episode_count == std::size(m.episode)) {
            ++m.more;
            continue;
        }
        auto& to = m.episode[m.episode_count++];
        put(to.code, e->code);
        to.origin = told(e->origin);
        if (const auto entry = diag::entryOf(s.codes, e->origin, e->code)) put(to.title, entry->title);
        put(to.came, words(e->came));
        put(to.went, words(e->went));
        to.there_still = e->seen;
        put(to.car_was, e->car);
        if (e->outside) to.outside_celsius[to.outside_celsius_count++] = *e->outside;
    }
    return m;
}

}  // namespace system_diagnostics
