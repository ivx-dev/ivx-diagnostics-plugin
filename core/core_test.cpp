// The plugin's own thinking: the table of codes, what the car's signals mean, the picture of all sources, and the history.
#include "Picture.h"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (false)
using namespace diag;

namespace {

std::string content(const std::string& path) {
    std::ifstream file(path);
    return {std::istreambuf_iterator<char>(file), {}};
}
void put(const std::string& path, const std::string& text) { std::ofstream(path) << text; }
Read nothing() { return Read(rows().size()); }
size_t at(std::string_view path) {
    const auto all = rows();
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].path == path) return i;
    CHECK(!"no such row");
    return 0;
}
ivx::vehicle::Reading value(float v) {
    ivx::vehicle::Reading r{};
    r.value = v;
    return r;
}
Answer heard(std::vector<Fault> faults = {}) { return {Heard::Yes, true, std::move(faults), 0}; }
Fault fault(const char* code, const char* by, Status s = Status::Present) { return {code, Origin::Unknown, by, s}; }
using V = Picture::Verdict;

void codes(const std::string& standin) {
    std::vector<std::string> wrong;
    const auto made = Codes::read(content(standin), &wrong);
    CHECK(wrong.empty() && made.size() == 4);
    CHECK(made.find("X0101") && made.find("X0101")->drive == Drive::Stop && made.find("X0101-13") == made.find("X0101"));
    CHECK(!made.find("X0101A") && !made.find("X01") && !made.find(""));
    CHECK(made.find("X0404")->drive == Drive::Unknown && made.find("X0404")->weight == Weight::Unknown);

    const auto some = Codes::read(R"({"form":1,"car":"c","codes":{"A1":{"title":"right"},"A2":{"words":"no title"},"A3":{"title":"t","drive":"yes"},
        "A4":{"title":"t","colour":"red"},"A5":{"title":5},"A6":{"title":"t","weight":0},"A7-1":{"title":"its own"},"A7":{"title":"t"}}})", &wrong);
    CHECK(wrong.size() == 5 && some.size() == 3 && some.find("A1") && !some.find("A3") && !some.find("A6"));  // the right ones count all the same
    CHECK(some.find("A7-1")->title == "its own" && some.find("A7-2")->title == "t");
    wrong.clear();
    CHECK(Codes::read(R"({"form":1,"car":"c","codes":{"A1":{"title":")" + std::string(80, 'x') + R"("}}})", &wrong).size() == 0 && wrong.size() == 1);
    CHECK(made.worn("PadWear") == 90.f && !some.worn("PadWear"));
    wrong.clear();
    CHECK(!Codes::read(R"({"form":1,"car":"c","worn":{"PadWear":0,"Tyre":3,"ClutchWear":"much"},"codes":{}})", &wrong).worn("ClutchWear") && wrong.size() == 3);
    for (const char* bad : {"", "[]", "{", R"({"form":3,"car":"c","codes":{}})", R"({"form":1,"car":"c"})", R"({"form":1,"codes":{}})"}) {
        wrong.clear();
        CHECK(Codes::read(bad, &wrong).size() == 0 && !wrong.empty());
    }
    std::puts("PASS the table: what is right counts, what is wrong is told by its code, and nothing is guessed");
}

void pictures(const Codes& table) {
    auto p = picture(table, {}, {}, {});
    CHECK(p.verdict == V::NotKnown && p.faults.empty() && p.car == Heard::No && p.signals == Heard::No);
    CHECK(say(p) == "I cannot tell: I have not heard from the car's control units, nor from the car's own signals or this screen's own software.");
    p = picture(table, {}, heard(), nothing());
    CHECK(p.verdict == V::NotKnown && p.unit == Heard::Yes);  // that our own unit is well says nothing of the car
    p = picture(table, {Heard::Partly, true, {}, 0}, {}, nothing());
    CHECK(p.verdict == V::NotKnown && p.car == Heard::Partly);
    CHECK(say(p) == "I cannot tell: not every control unit of the car has answered me yet, and I have not heard from the car's own signals or this screen's own software.");
    p = picture(table, heard(), {}, nothing());
    CHECK(p.verdict == V::NothingReported);
    p = picture(table, heard({fault("X0202", "brakes", Status::Stored)}), {}, nothing());
    CHECK(p.verdict == V::NothingReported && p.faults.size() == 1);  // remembered only
    CHECK(say(p).rfind("The car has reported only faults to me that it remembers from before, but", 0) == 0);
    p = picture(table, {Heard::Yes, true, {}, 2}, {}, nothing());
    CHECK(p.verdict == V::SomethingWrong && p.more == 2);
    CHECK(say(p).empty());  // there is something to tell
    p = picture(table, heard(), heard({fault("nina", "supervisor")}), nothing());
    CHECK(p.verdict == V::NothingReported && p.faults.size() == 1 && p.faults[0].origin == Origin::Unit && !p.faults[0].entry);
    CHECK(say(p) == "The car has reported no fault to me, but I have not heard from the car's own signals.");  // ours is no fault of the car

    auto read = nothing();
    read[at("Vehicle.Body.Lights.Brake.IsDefect")] = value(1);
    read[at("Vehicle.Chassis.Axle.Row1.Wheel.Left.Brake.PadWear")] = value(89);
    read[at("Vehicle.Powertrain.CombustionEngine.EngineOil.Level")] = value(3);  // HIGH
    read[at(Outside)] = value(-7.5);
    p = picture(table, {}, {}, read);
    CHECK(p.verdict == V::SomethingWrong && p.signals == Heard::Partly && p.outside == -7.5f && p.faults.size() == 1);  // the service is not needed for a yes
    CHECK(p.faults[0].code == "Body.Lights.Brake.IsDefect" && p.faults[0].entry->place == "rear" && ofSignal(p.faults[0].code) == p.faults[0].entry);
    read[at("Vehicle.Body.Lights.Brake.IsDefect")] = value(0);
    CHECK(picture(table, {}, {}, read).verdict == V::NotKnown);
    CHECK(say(picture(table, heard(), heard(), read)) == "The car has reported no fault to me.");
    read[at("Vehicle.Chassis.Axle.Row1.Wheel.Left.Brake.PadWear")] = value(90);
    read[at("Vehicle.Powertrain.CombustionEngine.EngineOil.Level")] = value(1);  // LOW
    p = picture(table, heard({fault("Z9999", "gearbox"), fault("X0303", "climate"), fault("X0101", "brakes", Status::Stored), fault("X0202", "brakes")}), heard({fault("a", "b")}), read);
    std::string order;
    for (const auto& f : p.faults) order += f.code.substr(f.code.rfind('.') + 1) + " ";
    CHECK(order == "Level PadWear X0202 Z9999 X0303 X0101 a ");  // now, parked, not known, note; remembered; not the car's
    CHECK(!p.faults[3].entry);

    CHECK(picture(Codes{}, {}, {}, read).faults.size() == 1);  // nobody has said how much wear is too much: the oil alone

    // A car whose codes come by KUKSA alone: an empty list is heard, one that is not there is not.
    auto kuksa = nothing();
    CHECK(picture(table, {}, {}, kuksa).verdict == V::NotKnown);
    kuksa[at("Vehicle.Diagnostics.DTCList")] = ivx::vehicle::Reading{};
    CHECK(picture(table, {}, {}, kuksa).verdict == V::NothingReported && picture(table, {}, {}, kuksa).car == Heard::Yes);
    kuksa[at("Vehicle.Diagnostics.DTCList")]->list = {"X0202-13", "X0303"};
    p = picture(table, {}, {}, kuksa);
    CHECK(p.verdict == V::SomethingWrong && p.faults.size() == 2 && p.faults[0].entry && p.faults[0].status == Status::Present);
    CHECK(picture(table, heard({fault("X0202", "brakes")}), {}, kuksa).faults.size() == 2);        // the service does not say how it fails
    CHECK(picture(table, heard({fault("X0202-31", "brakes")}), {}, kuksa).faults.size() == 3);     // and this one fails in another way

    // The same code by both ways is one fault; what the car counts beyond the list is said.
    ivx::vehicle::Reading list{};
    list.list = {"X0202", "X0303", "X0303"};
    auto both = nothing();
    both[at("Vehicle.Diagnostics.DTCList")] = list;
    both[at(Count)] = value(4);
    p = picture(table, heard({fault("X0202", "brakes")}), {}, both);
    CHECK(p.faults.size() == 2 && p.more == 2 && p.faults[1].origin == Origin::Signal && p.faults[1].entry);
    both[at(Count)] = value(1);
    CHECK(picture(table, heard({fault("X0202", "brakes")}), {}, both).more == 0);

    for (const auto& one : signals()) {
        CHECK(one.row.path.substr(0, 8) == "Vehicle." && !one.row.settable);  // it sets nothing
        CHECK(one.row.path.find("IsWarning") == one.row.path.npos && one.row.path.find("VehicleIdentification") == one.row.path.npos);
        if (one.wrong) CHECK(!one.says.title.empty() && one.says.title.size() < 80 && one.says.words.size() < 400 && one.says.drive != Drive::Unknown && codeOf(one.row.path).size() < 64);
    }
    std::puts("PASS the picture: not asked is not known and never well; the worst first; ours are not the car's; no number of the car is read");
}

void histories(const Codes& table) {
    const auto file = std::string(std::getenv("TEST_TMPDIR")) + "/history";
    std::string said;
    const auto log = [&](const std::string& words) { said = words; };
    const auto step = [&](History& h, const Answer& car, const Read& read, int64_t now, const char* state = "driving") {
        auto p = picture(table, car, {}, read);
        CHECK(h.look(p.faults, p.gone, now, state, p.outside));
        addLastHeard(p, h, table);
        return p;
    };
    auto cold = nothing();
    cold[at(Outside)] = value(-3.25);
    {
        History h(file, 1000, log);
        CHECK(h.all().empty() && h.since() == 1000);
        CHECK(step(h, heard({fault("X0202", "brakes")}), cold, 1100).faults[0].since == 1100);
        auto silent = step(h, {}, {}, 1200);  // nothing has ended
        CHECK(silent.verdict == V::NotKnown && silent.faults.size() == 1 && silent.faults[0].status == Status::LastHeard && silent.faults[0].entry && silent.faults[0].since == 1100);
        CHECK(h.all().size() == 1 && !h.all()[0].over && !h.all()[0].seen);
        step(h, {Heard::Partly, true, {}, 0}, {}, 1210);
        step(h, {Heard::Yes, true, {}, 1}, {}, 1220);  // one that it does not name: it may be this one
        CHECK(!h.all()[0].over);
    }
    {
        History h(file, 5000, log);  // the car was off
        CHECK(h.since() == 1000 && h.all().size() == 1 && h.all()[0].came == 1100 && h.all()[0].car == "driving" && std::abs(*h.all()[0].outside + 3.3f) < .01f && !h.all()[0].seen);
        CHECK(step(h, heard({fault("X0202", "brakes")}), {}, 5100).faults[0].since == 1100 && h.all().size() == 1 && h.all()[0].seen);
        step(h, heard(), {}, 5200);
        CHECK(h.all()[0].over && h.all()[0].went == 5200);
        step(h, heard({fault("X0202", "brakes")}), {}, 5230);  // a loose contact
        CHECK(h.all().size() == 1 && !h.all()[0].over);
        step(h, heard(), {}, 5300);
        step(h, heard({fault("X0202", "brakes")}), {}, 5400, "parked");
        CHECK(h.all().size() == 2 && h.all()[1].car == "parked" && !h.all()[1].outside);
        step(h, heard({fault("X0202", "brakes"), fault("X0202", "gearbox")}), {}, 5500);  // another unit
        CHECK(h.all().size() == 3);
        step(h, heard({fault("X0101", "brakes", Status::Stored)}), {}, 5600);
        CHECK(h.all().size() == 3 && h.all()[1].over && h.all()[2].over);
        step(h, heard({fault("X\t1", "a\nb")}), {}, 0);  // no clock
        CHECK(h.all().size() == 4 && h.all()[3].came == 0 && h.all()[3].code == "X 1");
    }
    {
        History h(file, 6000, log);
        CHECK(h.all().size() == 4 && h.all()[3].by == "a b" && said.empty());
    }
    {
        put(file, content(file) + "half a li");
        History h(file, 6000, log);
        CHECK(h.all().size() == 4 && said.find("1 lines") != said.npos);
        put(file, "something else\n");
        History other(file, 7000, log);
        CHECK(other.all().empty() && other.since() == 7000 && content(file + ".unread") == "something else\n");
    }
    // The list of codes said it, then the service did, and the list is silent now: the service ends it. Not so if the service is silent.
    {
        History h("", 1, log);
        auto read = nothing();
        ivx::vehicle::Reading list{};
        list.list = {"X0101"};
        read[at("Vehicle.Diagnostics.DTCList")] = list;
        step(h, heard(), read, 10);
        step(h, heard({fault("X0101", "brakes")}), nothing(), 20);
        CHECK(h.all().size() == 1 && h.all()[0].origin == Origin::Car && h.all()[0].came == 10);
        CHECK(step(h, heard(), nothing(), 30).verdict == V::NothingReported && h.all()[0].over && h.all()[0].went == 30);
        step(h, heard({fault("X0101", "brakes")}), nothing(), 40);
        list.list = {};
        read[at("Vehicle.Diagnostics.DTCList")] = list;
        CHECK(step(h, {}, read, 50).faults.size() == 1 && !h.all()[0].over);
    }
    // A signal ends its own fault, when it is read and says so.
    {
        History h("", 1, log);
        auto read = nothing();
        const auto lamp = at("Vehicle.Body.Lights.Brake.IsDefect");
        read[lamp] = value(1);
        step(h, {}, read, 10);
        read[lamp].reset();
        auto p = step(h, heard(), read, 20);  // the service knows nothing of lamps
        CHECK(!h.all()[0].over && p.verdict == V::NotKnown && p.faults.size() == 1 && p.faults[0].status == Status::LastHeard);
        read[lamp] = value(0);
        p = step(h, heard(), read, 30);
        CHECK(h.all()[0].over && h.all()[0].went == 30 && p.verdict == V::NothingReported && p.faults.empty());
        for (int i = 0; i < 300; ++i) {
            read[lamp] = value(float(i % 2 == 0));
            step(h, {}, read, 1000 + i * 100);
        }
        CHECK(h.all().size() <= History::Most);
    }
    {
        History h("/proc/no/history", 1, log);
        auto p = picture(table, heard({fault("X0202", "brakes")}), {}, {});
        CHECK(!h.look(p.faults, p.gone, 10, "", {}) && h.all().size() == 1);  // told, and kept in memory
    }
    std::puts("PASS the history: silence ends nothing, a crash loses nothing, a broken file is put aside, and it does not grow for ever");
}

// The token that an image makes for it reads these signals, no more and no fewer.
void scope(const std::string& file) {
    std::set<std::string> may, want;
    std::ifstream in(file);
    for (std::string line; std::getline(in, line);)
        if (!line.empty() && line[0] != '#' && line != "group:ivx-diagnostics") may.insert(line);
    for (const auto& row : rows()) want.insert("read:" + std::string(row.path));
    CHECK(!may.empty() && may == want);
    std::puts("PASS its token reads what it reads, and nothing else");
}

void standard(const std::string& file) {
    std::vector<std::string> wrong;
    auto table = std::make_shared<Codes>(Codes::read(content(file), &wrong));
    for (const auto& one : wrong) std::printf("%s\n", one.c_str());
    CHECK(wrong.empty() && table->size() > 9000);
    const auto misfire = table->find("P0302");
    CHECK(misfire && misfire->title.find("isfire") != std::string::npos && misfire->part == "engine" && misfire->drive == Drive::Carefully);
    CHECK(misfire->lookUp.rfind("P0302 ", 0) == 0 && table->find("P0302-00") == misfire);
    // what is dangerous says stop, and a sensor of it does not; "not warm enough" is not "too hot"
    CHECK(table->find("P0524")->drive == Drive::Stop && table->find("P0217")->drive == Drive::Stop && table->find("P0AA6")->drive == Drive::Stop);
    CHECK(table->find("P0522")->drive == Drive::Carefully && table->find("P0125")->drive == Drive::Carefully && table->find("C0044")->drive == Drive::Carefully);
    CHECK(table->find("U0121")->part == "braking" && table->find("P0442")->drive == Drive::On);
    CHECK(table->failure("C0035-13") == "its wire or plug is open" && table->failure("C0035").empty() && table->failure("C0035-F0").empty());
    for (const char* code : {"P1234", "P3012", "C1234", "B2A00", "U1000", "C3000"}) CHECK(Codes::makersOwn(code) && !table->find(code));
    for (const char* code : {"P0302", "P2563", "P3400", "U3003", "X0101", "P1"}) CHECK(!Codes::makersOwn(code));

    wrong.clear();
    auto own = Codes::read(R"({"form":1,"car":"c","codes":{"P0524":{"title":"Oil","words":"It is its own.","drive":"on","weight":"note"},
        "P0442":{"title":"Cap","drive":"carefully"},"P1234":{"title":"Its maker's","drive":"on"}}})", &wrong);
    CHECK(wrong.empty() && own.find("P0524")->drive == Drive::On && !own.find("P0302"));     // the control: alone it may say so
    own = Codes::read(R"({"form":1,"car":"c","codes":{"P0524":{"title":"Oil","words":"It is its own.","drive":"on","weight":"note"},
        "P0442":{"title":"Cap","drive":"carefully"},"P1234":{"title":"Its maker's","drive":"on"}}})", &wrong);
    own.over(table);
    const auto oil = own.find("P0524");
    CHECK(oil->title == "Oil" && oil->words == "It is its own." && oil->drive == Drive::Stop && oil->weight == Weight::Now && oil->part == "lubrication");
    CHECK(own.find("P0442")->drive == Drive::Carefully && own.find("P1234")->drive == Drive::On && own.find("P0302")->title == misfire->title);
    CHECK(own.failure("P0302-13") == "its wire or plug is open");
    wrong.clear();
    const auto bad = Codes::read(R"({"form":2,"car":"c","groups":{"a":{"part":"lubrication","words":"w"},"b":{"part":"wing"}},"codes":{"P0001":["t","a"],"P0002":["t","b"],"P0003":["t"]}})", &wrong);
    CHECK(wrong.size() == 2 && bad.size() == 2 && bad.find("P0002")->part == NoSystem);     // P0003, and that b has a part which is no system
    std::puts("PASS the standard codes: explained by group, never milder in a car's own table, a maker's own stays unknown");
}

// Each fault has a system of the car, in the words of Nina's contract (codes/systems.json).
void systems(const std::string& file, const std::string& standardFile, const Codes& standin) {
    const auto contract = nlohmann::json::parse(content(file));
    const auto all = contract["systems"].get<std::set<std::string>>();
    // A part that is no system of the contract's, or a group of them: the entry counts with all that it says of driving on, as of no system.
    const auto takes = [](const std::string& part) {
        std::vector<std::string> wrong, strange;
        const auto pack = Codes::read(R"({"form":1,"car":"c","codes":{"A1":{"title":"t","weight":"now","drive":"stop","part":)" + part + R"(},"A2":{"title":"u","drive":"stop","part":)" + part + "}}}", &wrong, &strange);
        const auto one = pack.find("A1");
        CHECK(pack.size() == 2 && one && one->title == "t" && one->drive == Drive::Stop && one->weight == Weight::Now && pack.find("A2")->drive == Drive::Stop);
        if (wrong.empty()) return strange.empty() && '"' + one->part + '"' == part;
        CHECK(one->part == NoSystem && wrong.size() == 1 && wrong[0].find("A1") == std::string::npos && strange == std::vector<std::string>({"A1", "A2"}));   // said once, and no code
        return false;
    };
    for (const auto& one : all) CHECK(takes('"' + one + '"'));
    for (const auto& group : contract["groups"]) CHECK(!takes('"' + group.get<std::string>() + '"'));
    for (const char* other : {R"("brakes")", R"("other")", R"("")", R"("Braking")", "5"}) CHECK(!takes(other));
    CHECK(contract["unknown"].get<std::string>() == NoSystem);

    std::vector<std::string> wrong;
    auto table = std::make_shared<Codes>(Codes::read(content(standardFile), &wrong));
    const auto of = [](const Codes& codes, const char* code) { return systemOf(Fault{code, Origin::Car, "", Status::Present, codes.find(code)}); };
    std::set<std::string> met;
    const std::pair<const char*, const char*> some[] = {
        {"C0044", "braking"}, {"C0079", "steering"}, {"C0077", "wheels"}, {"B0001", "restraint"}, {"P0AA6", "traction_battery"}, {"P0302", "engine"}, {"P0217", "engine_cooling"},
        {"P0524", "lubrication"}, {"P0700", "transmission"}, {"P0171", "fuel_supply"}, {"P0420", "exhaust"}, {"P0562", "charging"},
        {"B0831", "lamps"}, {"P0575", "driver_assistance"}, {"B0150", "comfort_function"}, {"U0001", "vehicle_network"}, {"P0318", "vehicle_system"}, {"B1000", "vehicle_system"}, {"Z9999", "vehicle_system"}, {"", "vehicle_system"}};
    for (const auto& [code, system] : some) {
        if (of(*table, code) != system) std::fprintf(stderr, "%s is of %s\n", code, of(*table, code).c_str());
        CHECK(of(*table, code) == system);
    }
    // A word of its title makes no code of the body, the chassis or the network one of the engine or the gearbox.
    const std::pair<const char*, const char*> others[] = {
        {"B0990", "vehicle_system"}, {"B0125", "vehicle_system"}, {"B0980", "vehicle_system"}, {"B0158", "vehicle_system"}, {"B0283", "comfort_function"}, {"B0292", "comfort_function"},
        {"B0188", "comfort_function"}, {"B0226", "lamps"}, {"C0012", "braking"}, {"C0237", "braking"}, {"C0070", "vehicle_system"}, {"C05D8", "transmission"}, {"C00A6", "transmission"}, {"C0410", "driver_assistance"}, {"C0023", "lamps"}, {"B0106", "driver_assistance"}, {"C0820", "vehicle_system"},
        {"U0131", "steering"}, {"U0415", "braking"}, {"U0151", "restraint"}, {"U0452", "restraint"}, {"U0315", "vehicle_network"}, {"U0609", "vehicle_network"}, {"U0229", "vehicle_network"},
        {"U0101", "vehicle_network"}, {"U0116", "vehicle_network"}, {"U300A", "vehicle_network"}, {"U3511", "traction_battery"}, {"U3550", "fuel_supply"}};
    for (const auto& [code, system] : others) {
        if (of(*table, code) != system) std::fprintf(stderr, "%s is of %s\n", code, of(*table, code).c_str());
        CHECK(of(*table, code) == system);
    }
    // and every code of every group, by the table itself
    const auto raw = nlohmann::json::parse(content(standardFile));
    std::set<std::string> groups;
    for (const auto& [code, is] : raw["codes"].items()) {
        const auto group = is[1].get<std::string>(), system = of(*table, code.c_str());
        const std::set<std::string> may = code[0] == 'B' ? std::set<std::string>{"restraint", "lamps", "comfort_function", "driver_assistance", "vehicle_system"}
                                          : code[0] == 'C' ? std::set<std::string>{"braking", "steering", "wheels", "lamps", "driver_assistance", "transmission", "vehicle_system"}
                                          : code[0] == 'U' ? std::set<std::string>{"vehicle_network", "traction_battery", "fuel_supply", "braking", "steering", "restraint"} : all;
        CHECK(may.count(system) && !(code.substr(0, 2) == "U0" && (system == "traction_battery" || system == "fuel_supply")) && !(code.substr(0, 2) == "U3" && (system == "braking" || system == "steering" || system == "restraint")));
        CHECK(system == raw["groups"][group]["part"].get<std::string>() && all.count(system));
        groups.insert(group), met.insert(system);
    }
    CHECK(groups.size() == raw["groups"].size() && met == all);

    // The car's own signals, and the stand-in's table.
    for (const auto& one : signals()) CHECK(all.count(one.says.part));
    const auto signal = [](const char* code) { return systemOf(Fault{code, Origin::Signal, "", Status::Present, ofSignal(code)}); };
    CHECK(signal("Body.Lights.Brake.IsDefect") == "lamps" && signal("Chassis.Axle.Row1.Wheel.Left.Brake.PadWear") == "braking" && signal("ADAS.ESC.IsError") == "braking" && signal("Body.Windshield.Front.Wiping.WiperWear") == "comfort_function");
    CHECK(signal("ADAS.CruiseControl.IsError") == "driver_assistance" && signal("Powertrain.Transmission.ClutchWear") == "transmission");
    CHECK(signal("Powertrain.CombustionEngine.EngineOil.Level") == "lubrication" && signal("Powertrain.ElectricMotor.EngineCoolant.Level") == "engine_cooling");
    CHECK(signal("IsBrokenDown") == "vehicle_system" && signal("Service.IsServiceDue") == "vehicle_system");
    CHECK(of(standin, "X0101") == "braking" && of(standin, "X0202-13") == "braking" && of(standin, "X0303") == "comfort_function" && of(standin, "X0404") == "comfort_function");

    // A car's own table: its own word first, then the standard's, then none that anybody could name.
    wrong.clear();
    auto own = Codes::read(R"({"form":1,"car":"c","codes":{"P0524":{"title":"Oil"},"P0302":{"title":"Coil","part":"charging"},"P1234":{"title":"Its maker's"},
        "P1235":{"title":"Its maker's","part":"wheels"}}})", &wrong);
    own.over(table);
    CHECK(wrong.empty() && of(own, "P0524") == "lubrication" && of(own, "P0302") == "charging" && of(own, "P1234") == "vehicle_system" && of(own, "P1235") == "wheels");

    // The picture carries it through a change, and through a source that falls silent.
    auto read = nothing();
    read[at("Vehicle.Body.Lights.Brake.IsDefect")] = value(1);
    auto p = picture(own, heard({fault("P1235", "x"), fault("Z9999", "y")}), heard({fault("nina", "supervisor")}), read);
    std::map<std::string, std::string> is;
    for (const auto& f : p.faults) is[f.code] = systemOf(f);
    CHECK((is == std::map<std::string, std::string>{{"P1235", "wheels"}, {"Z9999", "vehicle_system"}, {"nina", "vehicle_system"}, {"Body.Lights.Brake.IsDefect", "lamps"}}));
    History h("", 1, [](const std::string&) {});
    h.look(p.faults, p.gone, 10, "", {});
    p = picture(own, {}, {}, nothing());
    h.look(p.faults, p.gone, 20, "", {});
    addLastHeard(p, h, own);
    is.clear();
    for (const auto& f : p.faults) if (f.status == Status::LastHeard) is[f.code] = systemOf(f);
    CHECK(is["P1235"] == "wheels" && is["Body.Lights.Brake.IsDefect"] == "lamps" && is["Z9999"] == "vehicle_system");
    std::puts("PASS the systems: each fault has one of the contract's, a code that nobody knows is of none that could be named, and a word that is no system drops no entry");
}

}  // namespace

int main(int argc, char** argv) {
    CHECK(argc == 5);
    scope(argv[2]);
    codes(argv[1]);
    std::vector<std::string> wrong;
    const auto table = Codes::read(content(argv[1]), &wrong);
    pictures(table);
    histories(table);
    standard(argv[3]);
    systems(argv[4], argv[3], table);
    return 0;
}
