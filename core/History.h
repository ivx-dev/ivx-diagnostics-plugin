#pragma once

#include "Fault.h"

#include <functional>

namespace diag {

// Once that a fault was there. Its title is not kept: a better table explains old faults too.
struct Episode {
    std::string code;
    Origin origin = Origin::Unknown;
    std::string by;
    int64_t came = 0, went = 0;     // seconds of the car's clock; 0: not known. `went` 0 and not over: nobody saw it go
    bool over = false, seen = false;    // seen: it is there now, and that is heard
    std::string car;                // "parked", "ready", "driving"; empty: not known
    std::optional<float> outside;
};

// What the car had, on the disk of the car and nowhere else. A fault is over only when somebody who can know says that it is
// not there: a source that has fallen silent ends nothing.
class History {
public:
    static constexpr size_t Most = 200;
    static constexpr int64_t Again = 60;    // back within a minute: a loose contact, and the same time

    // `file` empty: it is kept in memory alone. What is wrong with the file is told, and the lines that are right count.
    History(std::string file, int64_t now, const std::function<void(const std::string&)>& log);

    // `gone`: it is known not to be there. False: the disk does not take it.
    bool look(std::vector<Fault>& faults, const std::function<bool(const Episode&)>& gone, int64_t now, const std::string& car, std::optional<float> outside);
    const std::vector<Episode>& all() const { return all_; }  // the oldest first
    int64_t since() const { return since_; }
    static bool same(const Episode& e, const Fault& f);

private:
    bool write() const;
    std::string file_;
    int64_t since_ = 0;
    std::vector<Episode> all_;
    bool unwritten_ = false;
};

}  // namespace diag
