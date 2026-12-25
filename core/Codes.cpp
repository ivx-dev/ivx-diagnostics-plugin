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
    {"manual", &Entry::manual, 199, false},
};

template <class E, size_t N> bool word(const json& is, const char* const (&names)[N], E* to) {
    if (!is.is_string()) return false;
    const auto one = std::find(std::begin(names), std::end(names), is.get<std::string>());
    if (one == std::end(names)) return false;
    *to = E(one - std::begin(names) + 1);  // 0 is "not said", which nobody writes
    return true;
}
constexpr const char* Parts[] = {"PadWear", "ClutchWear", "WiperWear"};
constexpr const char* Weights[] = {"note", "parked", "now"};
constexpr const char* Drives[] = {"on", "carefully", "stop"};

std::string entry(const json& is, Entry* to) {  // what is wrong, or nothing
    if (!is.is_object()) return "is not an object";
    for (const auto& [key, value] : is.items()) {
        const auto field = std::find_if(std::begin(Fields), std::end(Fields), [&](const auto& f) { return key == f.name; });
        if (field != std::end(Fields)) {
            if (!value.is_string()) return key + " is not a text";
            to->*(field->to) = value.get<std::string>();
            if ((to->*(field->to)).size() > field->most) return key + " is longer than " + std::to_string(field->most) + " bytes";
        } else if (key == "weight") {
            if (!word(value, Weights, &to->weight)) return "weight is note, parked or now";
        } else if (key == "drive") {
            if (!word(value, Drives, &to->drive)) return "drive is on, carefully or stop";
        } else {
            return "has an unknown word: " + key;
        }
    }
    for (const auto& f : Fields)
        if (f.must && (to->*(f.to)).empty()) return std::string("has no ") + f.name;
    return "";
}

}  // namespace

Codes Codes::read(const std::string& text, std::vector<std::string>* wrong) {
    Codes out;
    const auto all = json::parse(text, nullptr, false);
    if (all.is_discarded() || !all.is_object()) return wrong->push_back("not a JSON object"), out;
    const auto form = all.find("form"), codes = all.find("codes"), car = all.find("car");
    if (form == all.end() || *form != 1) return wrong->push_back("form is not 1"), out;
    if (codes == all.end() || !codes->is_object()) return wrong->push_back("codes is missing"), out;
    if (car == all.end() || !car->is_string() || car->get<std::string>().empty()) wrong->push_back("car is missing: which car's codes are these?");
    else out.car_ = car->get<std::string>();
    if (const auto worn = all.find("worn"); worn != all.end()) {
        if (!worn->is_object()) wrong->push_back("worn is not an object");
        else
            for (const auto& [part, percent] : worn->items()) {
                if (std::find(std::begin(Parts), std::end(Parts), part) == std::end(Parts)) wrong->push_back("worn: no such part: " + part);
                else if (!percent.is_number() || percent.get<float>() <= 0 || percent.get<float>() > 100) wrong->push_back("worn: " + part + " is a percentage above 0");
                else out.worn_[part] = percent.get<float>();
            }
    }
    for (const auto& [code, is] : codes->items()) {
        Entry one;
        auto bad = code.empty() || code.size() > 15 ? "is no code: 1 to 15 letters" : entry(is, &one);
        if (bad.empty()) out.entries_[code] = std::move(one);
        else wrong->push_back(code + " " + bad);
    }
    return out;
}

std::optional<float> Codes::worn(std::string_view part) const {
    const auto one = worn_.find(part);
    return one == worn_.end() ? std::nullopt : std::optional(one->second);
}

const Entry* Codes::find(std::string_view code) const {
    auto one = entries_.find(code);
    if (one == entries_.end()) one = entries_.find(code.substr(0, code.find('-')));
    return one == entries_.end() ? nullptr : &one->second;
}

}  // namespace diag
