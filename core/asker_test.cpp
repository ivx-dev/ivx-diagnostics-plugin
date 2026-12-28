// How often somebody is asked, by a clock that only counts: nobody waits here.
#include "Asker.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (false)
using namespace std::chrono_literals;

struct Bench {
    bool there = false;
    int asked = 0;
    std::chrono::milliseconds now = 0ms;
    std::string log;                    // y: it answers, n: it does not
    diag::Asker<int> asker{[this] { ++asked; return there ? std::optional(7) : std::nullopt; }, 1s, 30s, [this](bool yes) { log += yes ? 'y' : 'n'; }};
    diag::Asker<int>::Asked ask() { auto is = asker.ask(); now += is.again; return is; }
    int during(std::chrono::milliseconds span) {
        const int before = asked;
        for (const auto end = now + span; now < end;) ask();
        return asked - before;
    }
};

int main() {
    {
        Bench b;
        std::vector<long> waits;
        for (int i = 0; i < 8; ++i) waits.push_back(long(b.ask().again / 1s));
        CHECK((waits == std::vector<long>{1, 2, 4, 8, 16, 30, 30, 30}));
        CHECK(b.during(1h) <= 121 && b.log == "n");
        std::puts("PASS nobody there: asked ever more rarely, twice a minute in the end, and said once");
    }
    {
        Bench b;
        b.there = true;
        CHECK(b.ask().answer == 7 && b.during(60s) == 60 && b.log == "y");
        b.there = false;
        CHECK(!b.ask().answer && b.during(1h) <= 125 && b.log == "yn");
        b.there = true;
        CHECK(b.ask().again == 1s && b.during(60s) == 60 && b.log == "yny");
        b.there = false;
        CHECK(b.ask().again == 1s && b.ask().again == 2s && b.log == "ynyn");  // from the beginning
        std::puts("PASS one who answers is asked each second; who falls silent and comes back is said once each time");
    }
    {
        diag::Asker<int> plain([] { return std::optional<int>(); }, 1s, 0s);
        for (int i = 0; i < 5; ++i) CHECK(plain.ask().again == 1s);
        std::puts("PASS without a longest time it is asked evenly");
    }
}
