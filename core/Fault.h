#pragma once

// A fault as this plugin thinks of it, and what the car's table says of a code. Plain C++: no Theia, no gRPC, no clock.

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace diag {

enum class Origin { Unknown, Car, Signal, Unit };
enum class Status { Unknown, Present, Stored, Pending, LastHeard };
enum class Weight { Unknown, Note, Parked, Now };
enum class Drive { Unknown, On, Carefully, Stop };
enum class Heard { No, Yes, Partly };

// What a table says of one code.
struct Entry {
    std::string title, words, advice, thing, place;
    Weight weight = Weight::Unknown;
    Drive drive = Drive::Unknown;
    std::string manual;     // what to look for in the car's manual, in a manual's words; empty: the title
    std::string part;       // the system of the car, one of codes/systems.json: what her rules know of a fault beside its weight and drive. Empty: not said
    std::string lookUp;     // what to search the web for; empty: nobody has said it
};

struct Fault {
    std::string code;
    Origin origin = Origin::Unknown;
    std::string by;                 // the control unit; of a signal that is a list of codes: its path
    Status status = Status::Unknown;
    const Entry* entry = nullptr;   // none: nobody here knows the code
    int64_t since = 0;              // 0: not known
};

// Of no system that anybody could name: never left out, and never guessed.
inline constexpr const char* NoSystem = "vehicle_system";
// The system of the car that a fault belongs to, as the state has it.
inline std::string systemOf(const Fault& fault) { return fault.entry && !fault.entry->part.empty() ? fault.entry->part : NoSystem; }

// A table of codes: a car's own (form 1), or the standard codes, whose texts belong to groups (form 2). Data, not code
// (codes/README.md has both forms). What is wrong with it is told line by
// line, and the entries that are right count all the same: one bad word must not silence the others. An entry whose `part` is no system
// of the car counts too, as of NoSystem: what it says of driving on is worth more than that word. They are one line of `wrong`, which
// names no code; `strange` has each of them, for whoever writes the table.
class Codes {
public:
    Codes() = default;
    Codes(Codes&&) = default;   // never copied: a code points to its group
    Codes& operator=(Codes&&) = default;
    static Codes read(const std::string& text, std::vector<std::string>* wrong, std::vector<std::string>* strange = nullptr);
    const std::string& car() const { return car_; }
    size_t size() const { return entries_.size() + grouped_.size(); }
    // This table before the standard one. A code that both have is told in this one's words and is never milder than the standard
    // has it: no table can tell a driver to drive on with no brakes.
    void over(std::shared_ptr<const Codes> standard) { standard_ = std::move(standard); }
    // From how many percent on a part is worn, by the last word of its signal's path, as "PadWear". None: nobody has said it, so
    // the car's number is no fault, however high.
    std::optional<float> worn(std::string_view part) const;
    // "B1A00-13" is that one, or else what the table says of "B1A00": the part after the dash is only how it fails.
    const Entry* find(std::string_view code) const;
    // How it fails, by what stands after the dash: "13" is an open wire. Empty: not said, or nobody here knows it.
    std::string failure(std::string_view code) const;
    // Whether the code is one that each maker gives a meaning of its own, by its first letters: without that maker's table nobody
    // can say what it is.
    static bool makersOwn(std::string_view code);

private:
    std::string car_;
    std::map<std::string, Entry, std::less<>> entries_;
    std::map<std::string, float, std::less<>> worn_;
    std::map<std::string, Entry, std::less<>> groups_;      // form 2: what its codes have in common
    std::map<std::string, std::pair<std::string, const Entry*>, std::less<>> grouped_;      // code: its title, its group
    std::map<std::string, std::string, std::less<>> failures_;
    std::shared_ptr<const Codes> standard_;
    const Entry* own(std::string_view code) const;
    mutable std::map<std::string, Entry, std::less<>> made_;    // of the codes that were asked for, put together once
};

}  // namespace diag
