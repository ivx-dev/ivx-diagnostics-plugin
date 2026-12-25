#include "History.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <fstream>
#include <iterator>

#include <fcntl.h>
#include <unistd.h>

namespace diag {
namespace {

constexpr std::string_view Head = "diagnostics history 1";

std::vector<std::string> split(const std::string& line) {
    std::vector<std::string> out(1);
    for (char c : line)
        if (c == '\t') out.emplace_back();
        else out.back() += c;
    return out;
}
std::string clean(std::string word) {  // a unit's own words must not break a line
    std::replace_if(word.begin(), word.end(), [](unsigned char c) { return c < ' '; }, ' ');
    return word;
}
bool number(const std::string& word, int64_t* to) {
    const auto end = word.data() + word.size();
    return std::from_chars(word.data(), end, *to).ptr == end && !word.empty();
}
bool parse(const std::string& line, Episode* e) {
    const auto w = split(line);
    int64_t origin = 0, over = 0, outside = 0;
    if (w.size() != 8 || w[0].empty() || !number(w[1], &origin) || origin < 1 || origin > 3 || !number(w[3], &e->came) || !number(w[4], &e->went) || !number(w[5], &over)) return false;
    e->code = w[0];
    e->origin = Origin(origin);
    e->by = w[2];
    e->over = over != 0;
    e->car = w[6];
    if (!w[7].empty()) {
        if (!number(w[7], &outside)) return false;
        e->outside = float(outside) / 10;
    }
    return true;
}

}  // namespace

History::History(std::string file, int64_t now, const std::function<void(const std::string&)>& log) : file_(std::move(file)), since_(now) {
    if (file_.empty()) return;
    std::ifstream in(file_);
    std::string line;
    if (!std::getline(in, line)) return;
    const auto head = split(line);
    if (head.size() != 2 || head[0] != Head || !number(head[1], &since_)) {
        // Another form, or a broken disk: put aside for a person to look at, not written over.
        std::rename(file_.c_str(), (file_ + ".unread").c_str());
        since_ = now;
        log("the history cannot be read and begins anew; the old file is " + file_ + ".unread");
        return;
    }
    size_t bad = 0;
    for (Episode e; std::getline(in, line); e = {})
        if (parse(line, &e)) all_.push_back(e);
        else ++bad;
    if (bad) log("the history has " + std::to_string(bad) + " lines that cannot be read: left out");
}

bool History::same(const Episode& e, const Fault& f) {
    // By whichever way the car says it, a code is one fault; ours are never the car's. Two units may have the same code.
    const bool units = e.origin == Origin::Car && f.origin == Origin::Car;
    return e.code == f.code && (e.origin == Origin::Unit) == (f.origin == Origin::Unit) && (!units || e.by == f.by);
}

bool History::look(std::vector<Fault>& faults, const std::function<bool(const Episode&)>& gone, int64_t now, const std::string& car, std::optional<float> outside) {
    bool changed = false;
    for (auto& e : all_) e.seen = false;
    for (auto& f : faults) {
        if (f.status == Status::Stored) continue;  // it was before we looked: nobody here knows when
        auto e = std::find_if(all_.rbegin(), all_.rend(), [&](const auto& one) { return same(one, f); });
        if (e != all_.rend() && e->over && now && e->went && now >= e->went && now - e->went <= Again) {
            e->over = false;
            e->went = 0;
            changed = true;
        } else if (e == all_.rend() || e->over) {
            all_.push_back({clean(f.code), f.origin, clean(f.by), now, 0, false, true, car, outside});
            f.since = now;
            changed = true;
            continue;
        }
        // A signal said it first, and now the unit's own service does: from here on it is the service that knows when it is gone. Not the
        // other way: a signal that has no codes does not end what a silent service has said.
        if (e->origin == Origin::Signal && f.origin == Origin::Car) {
            e->origin = f.origin;
            e->by = clean(f.by);
            changed = true;
        }
        e->seen = true;
        f.since = e->came;
    }
    for (auto& e : all_)
        if (!e.seen && !e.over && gone(e)) {
            e.over = true;
            e.went = now;
            changed = true;
        }
    while (all_.size() > Most) {
        all_.erase(all_.begin());
        since_ = all_.front().came;
        changed = true;
    }
    if (changed || unwritten_) unwritten_ = !write();
    return !unwritten_;
}

bool History::write() const {
    if (file_.empty()) return true;
    std::string text = std::string(Head) + '\t' + std::to_string(since_) + '\n';
    for (const auto& e : all_)
        text += e.code + '\t' + std::to_string(int(e.origin)) + '\t' + e.by + '\t' + std::to_string(e.came) + '\t' + std::to_string(e.went) + '\t' +
                std::to_string(int(e.over)) + '\t' + e.car + '\t' + (e.outside ? std::to_string(int(*e.outside * 10 + (*e.outside < 0 ? -.5f : .5f))) : "") + '\n';
    // The old one stays whole until the new one is on the disk: the car's power goes when it likes.
    const auto next = file_ + ".new";
    const int fd = ::open(next.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0640);
    if (fd < 0) return false;
    bool good = ::write(fd, text.data(), text.size()) == ssize_t(text.size()) && ::fsync(fd) == 0;
    good = ::close(fd) == 0 && good;
    return good && std::rename(next.c_str(), file_.c_str()) == 0;
}

}  // namespace diag
