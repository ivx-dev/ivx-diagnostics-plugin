#pragma once

// A fault as this plugin thinks of it, and what the car's table says of a code. Plain C++: no Theia, no gRPC, no clock.

#include <cstdint>
#include <map>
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
};

struct Fault {
    std::string code;
    Origin origin = Origin::Unknown;
    std::string by;                 // the control unit; of a signal that is a list of codes: its path
    Status status = Status::Unknown;
    const Entry* entry = nullptr;   // none: nobody here knows the code
    int64_t since = 0;              // 0: not known
};

// The owner's table of a car's codes: data, not code (codes/README.md has its form). What is wrong with it is told line by
// line, and the entries that are right count all the same: one bad word must not silence the others.
class Codes {
public:
    static Codes read(const std::string& text, std::vector<std::string>* wrong);
    const std::string& car() const { return car_; }
    size_t size() const { return entries_.size(); }
    // From how many percent on a part is worn, by the last word of its signal's path, as "PadWear". None: nobody has said it, so
    // the car's number is no fault, however high.
    std::optional<float> worn(std::string_view part) const;
    // "B1A00-13" is that one, or else what the table says of "B1A00": the part after the dash is only how it fails.
    const Entry* find(std::string_view code) const;

private:
    std::string car_;
    std::map<std::string, Entry, std::less<>> entries_;
    std::map<std::string, float, std::less<>> worn_;
};

}  // namespace diag
