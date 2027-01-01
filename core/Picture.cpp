#include "Picture.h"

#include <algorithm>
#include <tuple>

namespace diag {
namespace {

bool has(const std::vector<Fault>& all, std::string_view code, Origin origin) {
    return std::any_of(all.begin(), all.end(), [&](const auto& f) { return f.code == code && f.origin == origin; });
}
// The same fault, told by another: one of them may not say how it fails ("C0035-13").
bool told(const std::vector<Fault>& all, std::string_view code) {
    const auto stem = [](std::string_view c) { return c.substr(0, c.find('-')); };
    return std::any_of(all.begin(), all.end(), [&](const auto& f) {
        return f.origin == Origin::Car && stem(f.code) == stem(code) && (f.code == code || f.code.size() == stem(code).size() || code.size() == stem(code).size());
    });
}
// Worse first. What nobody can explain stands before a mere note: it may be anything.
auto order(const Fault& f) {
    const auto weight = f.entry ? f.entry->weight : Weight::Unknown;
    const auto drive = f.entry ? f.entry->drive : Drive::Unknown;
    const int rank = weight == Weight::Now ? 0 : weight == Weight::Parked ? 1 : weight == Weight::Unknown ? 2 : 3;
    const int on = drive == Drive::Stop ? 0 : drive == Drive::Carefully ? 1 : drive == Drive::Unknown ? 2 : 3;
    const int when = f.status == Status::Stored ? 2 : f.status == Status::LastHeard ? 1 : 0;
    return std::tuple(f.origin == Origin::Unit, when, rank, on, f.code, f.by);
}

void sort(std::vector<Fault>& faults) {
    std::sort(faults.begin(), faults.end(), [](const auto& a, const auto& b) { return order(a) < order(b); });
}

}  // namespace

Picture picture(const Codes& codes, const Answer& car, const Answer& unit, const Read& read) {
    Picture out;
    out.car = car.heard;
    out.unit = unit.heard;
    out.more = car.more;
    for (auto f : car.faults) {
        f.origin = Origin::Car;
        f.entry = codes.find(f.code);
        out.faults.push_back(std::move(f));
    }
    size_t known = 0;
    const auto& all = signals();
    for (size_t i = 0; i < all.size(); ++i) {
        if (i >= read.size() || !read[i]) continue;
        ++known;
        const auto& one = all[i];
        if (one.wrong) {
            if (one.wrong(read[i]->value, codes)) out.faults.push_back({codeOf(one.row.path), Origin::Signal, "", Status::Present, &one.says});
            continue;
        }
        // The car's provider gives its codes to KUKSA: with that list heard, the control units are heard.
        if (out.car == Heard::No && one.row.path == "Vehicle.Diagnostics.DTCList") out.car = Heard::Yes;
        for (const auto& code : read[i]->list)  // the service says more of the same code
            if (!code.empty() && !told(out.faults, code) && !has(out.faults, code, Origin::Signal))
                out.faults.push_back({code.substr(0, 63), Origin::Signal, codeOf(one.row.path), Status::Present, codes.find(code)});
    }
    out.signals = !known ? Heard::No : known == all.size() ? Heard::Yes : Heard::Partly;
    if (read.size() == all.size() + 2) {
        if (const auto& outside = read[all.size()]) out.outside = outside->value;
        // The car counts more than anybody lists.
        if (const auto& count = read[all.size() + 1]) {
            const auto listed = std::count_if(out.faults.begin(), out.faults.end(), [](const auto& f) { return f.origin == Origin::Car || !f.by.empty(); });
            if (count->value > float(listed) + float(out.more)) out.more = uint32_t(count->value) - uint32_t(listed);
        }
    }
    const bool now = out.more || std::any_of(out.faults.begin(), out.faults.end(), [](const auto& f) { return f.status != Status::Stored; });
    out.verdict = now ? Picture::Verdict::SomethingWrong : out.car == Heard::Yes ? Picture::Verdict::NothingReported : Picture::Verdict::NotKnown;
    for (auto f : unit.faults) {
        f.origin = Origin::Unit;  // no fault of the car, and no word of the car's table
        out.faults.push_back(std::move(f));
    }
    sort(out.faults);

    out.gone = [read, car = car.heard == Heard::Yes && !car.more, unit = unit.heard == Heard::Yes && !unit.more](const Episode& e) {
        if (e.origin == Origin::Car) return car;
        if (e.origin == Origin::Unit) return unit;
        const auto& all = signals();
        const auto path = e.by.empty() ? e.code : e.by;
        for (size_t i = 0; i < all.size() && i < read.size(); ++i)
            if (codeOf(all[i].row.path) == path) return read[i].has_value();
        return false;
    };
    return out;
}

std::string say(const Picture& picture) {
    const auto ofCar = [](const auto& f) { return f.origin != Origin::Unit; };
    if (picture.more || std::any_of(picture.faults.begin(), picture.faults.end(), [&](const auto& f) { return ofCar(f) && f.status != Status::Stored; })) return "";
    const bool remembers = std::any_of(picture.faults.begin(), picture.faults.end(), ofCar);
    std::string out = picture.car == Heard::Yes ? remembers ? "The car has reported only faults to me that it remembers from before" : "The car has reported no fault to me"
                      : picture.car == Heard::Partly ? "I cannot tell: not every control unit of the car has answered me yet" : "I cannot tell: I have not heard from the car's control units";
    const bool signals = picture.signals == Heard::No, unit = picture.unit == Heard::No;
    if (signals || unit) {
        out += picture.car == Heard::Yes ? ", but I have not heard from " : picture.car == Heard::Partly ? ", and I have not heard from " : ", nor from ";
        out += signals ? "the car's own signals" : "";
        out += signals && unit ? " or " : "";
        out += unit ? "this screen's own software" : "";
    }
    return out + ".";
}

const Entry* entryOf(const Codes& codes, Origin origin, std::string_view code) {
    if (origin == Origin::Unit) return nullptr;  // no word of the car's table
    const auto one = ofSignal(code);
    return one ? one : codes.find(code);
}

void addLastHeard(Picture& picture, const History& history, const Codes& codes) {
    for (const auto& e : history.all()) {
        if (e.over || e.seen) continue;
        picture.faults.push_back({e.code, e.origin, e.by, Status::LastHeard, entryOf(codes, e.origin, e.code), e.came});
        if (e.origin != Origin::Unit && picture.verdict == Picture::Verdict::NothingReported) picture.verdict = Picture::Verdict::NotKnown;
    }
    sort(picture.faults);
}

}  // namespace diag
