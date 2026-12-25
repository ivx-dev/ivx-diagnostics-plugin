#pragma once

// All sources together: what is wrong now, by whom it is known, and what is known not to be there.

#include "History.h"
#include "Signals.h"

namespace diag {

// What a diagnostic service answered (system/diagnostic_source).
struct Answer {
    Heard heard = Heard::No;    // Partly: it is there, and not every unit has answered it
    bool standIn = false;
    std::vector<Fault> faults;  // code, by and status; the rest is ours to say
    uint32_t more = 0;
};
using Read = std::vector<std::optional<ivx::vehicle::Reading>>;  // of rows()

struct Picture {
    std::vector<Fault> faults;  // the most serious first
    uint32_t more = 0;
    Heard car = Heard::No, signals = Heard::No, unit = Heard::No;
    enum class Verdict { NotKnown, NothingReported, SomethingWrong } verdict = Verdict::NotKnown;
    std::optional<float> outside;
    std::function<bool(const Episode&)> gone;
};
Picture picture(const Codes& codes, const Answer& car, const Answer& unit, const Read& read);

// Then the history looks at it (History::look), and what it holds to be there still, though its source has fallen silent, comes
// back into the picture as Status::LastHeard. While there is such a one of the car, nothing is called well.
void addLastHeard(Picture& picture, const History& history, const Codes& codes);

// The one sentence of a car that has no fault to tell, with whom nobody heard; empty: there is one. It never says that nothing is
// wrong: a person who sees a warning light asks too, and the car may not know of it.
std::string say(const Picture& picture);

// To somebody who noticed something. The car may not know of it, so it stands beside every list, a full one too.
inline constexpr const char* FirstIfNoticed = "If it is red, blinking, burning, smoking or shaking: stop where it is safe and have it looked at. "
                                              "Anything else: drive carefully and have it looked at soon.";

const Entry* entryOf(const Codes& codes, Origin origin, std::string_view code);

}  // namespace diag
