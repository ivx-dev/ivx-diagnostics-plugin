#include "Fault.h"

#include <nlohmann/json.hpp>

#include <algorithm>

namespace diag {
namespace {

using nlohmann::json;

struct Field { const char* name; std::string Entry::*to; size_t most; bool must; };
constexpr Field Fields[] = {  // no longer than the model's messages carry (system/diagnostics/package.art)
    {"title", &Entry::title, 79, true},   {"words", &Entry::words, 399, false}, {"advice", &Entry::advice, 239, false},
    {"thing", &Entry::thing, 31, false}, {"place", &Entry::place, 31, false},
    {"manual", &Entry::manual, 199, false}, {"look_up", &Entry::lookUp, 119, false},
};

template <class E, size_t N> bool word(const json& is, const char* const (&names)[N], E* to) {
    if (!is.is_string()) return false;
    const auto one = std::find(std::begin(names), std::end(names), is.get<std::string>());
    if (one == std::end(names)) return false;
    *to = E(one - std::begin(names) + 1);  // 0 is "not said", which nobody writes
    return true;
}
constexpr const char* Worn[] = {"PadWear", "ClutchWear", "WiperWear"};
constexpr const char* Parts[] = {  // codes/systems.json, which has them from Nina's contract; core_test compares
    NoSystem, "braking", "steering", "wheels", "restraint", "traction_battery", "engine", "engine_cooling", "lubrication", "transmission",
    "fuel_supply", "exhaust", "charging", "lamps", "driver_assistance", "comfort_function", "vehicle_network"};
constexpr const char* Weights[] = {"note", "parked", "now"};
constexpr const char* Drives[] = {"on", "carefully", "stop"};

std::string entry(const json& is, Entry* to, bool* strange, bool group = false) {  // what is wrong, or nothing; strange: its part is no system of the car
    if (!is.is_object()) return "is not an object";
    for (const auto& [key, value] : is.items()) {
        const auto field = std::find_if(std::begin(Fields), std::end(Fields), [&](const auto& f) { return key == f.name; });
        if (field != std::end(Fields)) {
            if (!value.is_string()) return key + " is not a text";
            to->*(field->to) = value.get<std::string>();
            if ((to->*(field->to)).size() > field->most) return key + " is longer than " + std::to_string(field->most) + " bytes";
        } else if (key == "part") {
            to->part = value.is_string() ? value.get<std::string>() : "";
            if (std::find(std::begin(Parts), std::end(Parts), to->part) == std::end(Parts)) *strange = true, to->part = NoSystem;
        } else if (group && (key == "weight" || key == "drive") && value == "unknown") {
        } else if (key == "weight") {
            if (!word(value, Weights, &to->weight)) return "weight is note, parked or now";
        } else if (key == "drive") {
            if (!word(value, Drives, &to->drive)) return "drive is on, carefully or stop";
        } else {
            return "has an unknown word: " + key;
        }
    }
    for (const auto& f : Fields)
        if (f.must && !group && (to->*(f.to)).empty()) return std::string("has no ") + f.name;
    return "";
}

}  // namespace

Codes Codes::read(const std::string& text, std::vector<std::string>* wrong, std::vector<std::string>* strange) {
    Codes out;
    size_t strangers = 0;
    const auto count = [&](const std::string& name) { ++strangers; if (strange) strange->push_back(name); };
    const auto all = json::parse(text, nullptr, false);
    if (all.is_discarded() || !all.is_object()) return wrong->push_back("not a JSON object"), std::move(out);
    const auto form = all.find("form"), codes = all.find("codes"), car = all.find("car");
    if (form == all.end() || (*form != 1 && *form != 2)) return wrong->push_back("form is not 1 or 2"), std::move(out);
    if (codes == all.end() || !codes->is_object()) return wrong->push_back("codes is missing"), std::move(out);
    if (car == all.end() || !car->is_string() || car->get<std::string>().empty()) wrong->push_back("car is missing: which car's codes are these?");
    else out.car_ = car->get<std::string>();
    if (const auto worn = all.find("worn"); worn != all.end()) {
        if (!worn->is_object()) wrong->push_back("worn is not an object");
        else
            for (const auto& [part, percent] : worn->items()) {
                if (std::find(std::begin(Worn), std::end(Worn), part) == std::end(Worn)) wrong->push_back("worn: no such part: " + part);
                else if (!percent.is_number() || percent.get<float>() <= 0 || percent.get<float>() > 100) wrong->push_back("worn: " + part + " is a percentage above 0");
                else out.worn_[part] = percent.get<float>();
            }
    }
    if (*form == 2) {
        if (const auto groups = all.find("groups"); groups != all.end() && groups->is_object())
            for (const auto& [name, is] : groups->items()) {
                Entry one;
                bool odd = false;
                if (const auto bad = entry(is, &one, &odd, true); !bad.empty()) wrong->push_back("group " + name + " " + bad);
                else {
                    out.groups_[name] = std::move(one);
                    if (odd) count("group " + name);
                }
            }
        if (const auto failures = all.find("failures"); failures != all.end() && failures->is_object())
            for (const auto& [byte, words] : failures->items()) {
                if (words.is_string() && words.get<std::string>().size() < 80) out.failures_[byte] = words.get<std::string>();
                else wrong->push_back("failures: " + byte + " is no text of up to 79 bytes");
            }
    }
    for (const auto& [code, is] : codes->items()) {
        if (*form == 2 && is.is_array()) {  // ["its title", "its group"]
            const bool right = is.size() == 2 && is[0].is_string() && is[1].is_string() && !code.empty() && code.size() <= 15;
            const auto title = right ? is[0].get<std::string>() : "";
            const auto group = right ? out.groups_.find(is[1].get<std::string>()) : out.groups_.end();
            if (title.empty() || title.size() > 79 || group == out.groups_.end()) wrong->push_back(code + " is not [title, group]");
            else out.grouped_[code] = {title, &group->second};
            continue;
        }
        Entry one;
        bool odd = false;
        auto bad = code.empty() || code.size() > 15 ? "is no code: 1 to 15 letters" : entry(is, &one, &odd);
        if (!bad.empty()) wrong->push_back(code + " " + bad);
        else {
            out.entries_[code] = std::move(one);
            if (odd) count(code);
        }
    }
    if (strangers) wrong->push_back("the part of " + std::to_string(strangers) + " entries is no system of the car (codes/systems.json): they are taken as " + NoSystem);
    return out;
}

std::optional<float> Codes::worn(std::string_view part) const {
    const auto one = worn_.find(part);
    return one == worn_.end() ? std::nullopt : std::optional(one->second);
}

const Entry* Codes::own(std::string_view code) const {
    if (const auto one = entries_.find(code); one != entries_.end()) return &one->second;
    const auto one = grouped_.find(code);
    if (one == grouped_.end()) return nullptr;
    auto [made, anew] = made_.try_emplace(one->first, *one->second.second);
    if (anew) {
        made->second.title = one->second.first;
        if (!made->second.lookUp.empty()) made->second.lookUp = one->first + " " + made->second.lookUp;
    }
    return &made->second;
}

const Entry* Codes::find(std::string_view code) const {
    const auto stem = code.substr(0, code.find('-'));
    auto one = own(code);
    if (!one) one = own(stem);
    if (!standard_) return one;
    const auto standard = standard_->find(code);
    if (!one || !standard) return one ? one : standard;
    auto [both, anew] = made_.try_emplace(std::string(code), *one);
    auto& it = both->second;
    if (anew) {
        it.weight = std::max(it.weight, standard->weight);  // both are in the order of how serious they are, unknown first
        it.drive = std::max(it.drive, standard->drive);
        for (const auto field : {&Entry::words, &Entry::advice, &Entry::part, &Entry::lookUp})
            if ((it.*field).empty()) it.*field = standard->*field;
    }
    return &it;
}

std::string Codes::failure(std::string_view code) const {
    const auto dash = code.find('-');
    if (dash == code.npos) return "";
    if (const auto one = failures_.find(code.substr(dash + 1)); one != failures_.end()) return one->second;
    return standard_ ? standard_->failure(code) : "";
}

bool Codes::makersOwn(std::string_view code) {
    if (code.size() < 5 || std::string_view("PCBU").find(code[0]) == code.npos) return false;
    if (code[0] == 'P') return code[1] == '1' || (code[1] == '3' && code[2] < '4');
    return code[1] == '1' || code[1] == '2' || (code[1] == '3' && code[0] != 'U');
}

}  // namespace diag
