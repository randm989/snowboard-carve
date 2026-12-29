// Rides every mission with scripted players of different skill, and checks that they can be won, can be lost and leave nobody
// stuck. Run from the repository root.
//   test_missions                 all of it
//   test_missions <key> [rides]   one mission, with what happened in each ride
#include "../core/Missions.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <thread>
#include <atomic>
using namespace board;

static std::atomic<int> failed{0};
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++failed; std::printf("%s  ", ok_ ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static const double DT = 1.0 / 120;
static const char* const why[] = {"-", "late", "fell", "lost", "got away", "beaten", "rode past"};

struct Player { const char* name; double skill, speed; bool idle = false; };
struct Outcome { bool passed = false; int stars = 0, falls = 0, theirs = 0; double time = 0, whole = 1; Setback setback = Setback::None; bool over = false; };

// A player as a skill from 0 to 1, the way Riders makes one.
static Skill skillOf(double k, double speed) {
    const auto mix = [](double a, double b, double t) { return a + (b - a) * t; };
    return {"player", mix(0.27, 0.12, k), mix(0.055, 0.010, k), mix(3, 6, k), mix(0.5, 0.85, k), mix(0.34, 0.8, k), speed, mix(1.35, 1.1, k), mix(1.1, 2, k), 2};
}

static Outcome ride(const Mission& m, const Player& who, unsigned seed) {
    Missions missions;
    missions.play(m);
    const LessonStart from = missions.start();
    const Course c(from.course);
    BoardSim me;
    Ground g = c.sample(from.x, from.y + 0.3 * (int(seed % 5) - 2));
    me.reset(g.point, onPlane(from.heading, g.normal), from.speed);
    Snow snow;
    snow.reset(g.point);
    Riders riders(c);
    for (unsigned i = 0; i < seed % 7; ++i) riders.reset(me.s, false);
    riders.reset(me.s, !missions.crowd());
    missions.begin(riders, c, me.s);

    const bool woods = c.mountain != nullptr;
    PilotOptions o;
    double aim = 0, aimed = 0;  // toward somebody to be caught: their y, and how much
    if (m.meet >= 0) o.lane = [&](double x) { return c.trackCentre(x) + aimed * (aim - c.trackCentre(me.s.pos.x)); };
    double speed = who.speed;
    std::unique_ptr<Pilot> pilot;
    TrailRider guide;
    size_t leg = 0;
    std::vector<const Trail*> legs;
    if (woods) {
        const auto line = [](const char* name) { for (const Trail& t : theMountain().trails) if (t.name == name) return &t; return (const Trail*)nullptr; };
        legs = {line(m.from.line)};
        for (const auto& t : m.tracks) if (line(t.line) != legs.back()) legs.push_back(line(t.line));
        guide.start(*legs[0], m.from.at);
        guide.offset = 0.15 * (int(seed % 5) - 2);
        guide.boldness = speed / 8.5;
    } else pilot = std::make_unique<Pilot>(c, skillOf(who.skill, speed), seed, o);

    Outcome r;
    std::map<int, bool> lying;
    double down = 0;
    for (int i = 0; i < 240 * 120 && missions.running(); ++i) {
        const State& s = me.s;
        // Whoever leads or follows watches the other one, as a player would.
        if (m.tie.who >= 0 && m.meet < 0) if (const auto* p = riders.person(missions.idOf(m.tie.who))) {
            const double gap = std::hypot(p->sim.s.pos.x - s.pos.x, p->sim.s.pos.y - s.pos.y);
            const bool leads = m.cast[size_t(m.tie.who)].does == Cast::Follows;
            const double want = leads ? std::max(2.5, 5.5 - 0.25 * (gap - 14)) : std::min(who.speed * 1.2, 7 + 0.15 * (gap - 14));
            if (woods) guide.boldness = std::max(0.3, std::min(speed, want) / 8.5); else pilot->skill().speed = std::min(speed, want);
        }
        if (m.meet >= 0 && !woods) if (const auto* p = riders.person(missions.idOf(m.meet))) {
            const double gap = p->sim.s.pos.x - s.pos.x;
            aim = p->sim.s.pos.y;
            aimed = gap < 30 ? 1 : 0;
            pilot->skill().speed = gap > 25 ? speed : std::max(2.5, std::min(speed, length(p->sim.s.vel) / ridePace + 0.12 * gap));
        }
        const Ground under = c.sample(s.pos.x, s.pos.y);
        if (s.fall == Fall::None) {
            if (woods && leg + 1 < legs.size() && std::hypot(legs[leg + 1]->points[8].x - s.pos.x, legs[leg + 1]->points[8].y - s.pos.y) < 12) guide.start(*legs[++leg], 4);
            me.step(who.idle ? Input{} : woods ? guide.ride(s, me.tune, DT) : (*pilot)(s, DT), under, c, DT);
        } else {  // about as long as getting up takes
            if (down == 0) ++r.falls;
            if ((down += DT) > 8) { down = 0; me.reset(s.pos, onPlane({1, 0, 0}, under.normal), 1); if (!woods) pilot = std::make_unique<Pilot>(c, skillOf(who.skill, speed), seed + 50 + unsigned(r.falls), o); }
        }
        riders.step(me.s, me.tune, under, snow, DT);
        me.s.leanRate += riders.nudge;
        riders.nudge = 0;
        if (riders.struck) { riders.struck = false; if (me.s.fall == Fall::None) { me.s.fall = Fall::Collided; me.s.vel = me.s.vel * 0.5; } }
        for (const auto& e : riders.events) for (size_t k = 0; k < m.cast.size(); ++k) r.theirs += e.what == Riders::Event::Fell && e.who == missions.idOf(int(k));
        riders.events.clear();
        missions.update(me.s, riders, c, DT);
    }
    r.over = !missions.running();
    r.passed = missions.view().passed;
    r.setback = missions.view().setback;
    r.stars = missions.view().stars;
    r.time = missions.view().time;
    r.whole = missions.view().whole;
    return r;
}

int main(int argc, char** argv) {
    static std::vector<uint8_t> file(1 << 25);
    if (FILE* f = std::fopen("BoardSim/data/mountain.bin", "rb")) { file.resize(std::fread(file.data(), 1, file.size(), f)); std::fclose(f); }
    theMountain().load(file.data(), file.size());
    const std::string only = argc > 1 ? argv[1] : "";
    const int rides = argc > 2 ? std::atoi(argv[2]) : 12;
    static const Player players[] = {{"careful", 0.5, 6}, {"middling", 0.7, 9}, {"good", 1, 12}, {"idle", 1, 12, true}};
    for (const Mission& m : missions()) {
        if (m.school || m.outing || m.avalanche.head > 0) continue;  // learned and not won: test_school. Ridden together: test_outing. Outrun: test_slide
        if (!only.empty() && only != m.key) continue;
        std::vector<Outcome> all(size_t(rides) * 4);
        std::atomic<int> next{0};
        std::vector<std::thread> hands;
        for (unsigned t = 0; t < std::max(1u, std::thread::hardware_concurrency()); ++t) hands.emplace_back([&] { for (int i; (i = next++) < rides * 4;) all[size_t(i)] = ride(m, players[i / rides], unsigned(i % rides) + 1); });
        for (auto& t : hands) t.join();
        int won[4] = {};
        for (int p = 0; p < 4; ++p) {
            std::map<std::string, int> ends;
            double time = 0, whole = 0, falls = 0, theirs = 0, stars = 0;
            int stuck = 0;
            for (int i = 0; i < rides; ++i) {
                const Outcome& r = all[size_t(p * rides + i)];
                won[p] += r.passed; stuck += !r.over;
                ++ends[r.passed ? "won" : r.over ? why[int(r.setback)] : "never ended"];
                if (r.passed) { time += r.time; whole += r.whole; stars += r.stars; }
                falls += r.falls; theirs += r.theirs;
                if (argc > 1) std::printf("    %-9s %-11s %6.1f s  %d stars, fell %d, they fell %d, %.0f%% left\n", players[p].name, r.passed ? "won" : why[int(r.setback)], r.time, r.stars, r.falls, r.theirs, 100 * r.whole);
            }
            std::string how;
            for (const auto& e : ends) how += e.first + " " + std::to_string(e.second) + "  ";
            std::printf("      %-13s %-9s %-40s %5.1f s  stars %.1f  left %3.0f%%  falls %.1f, theirs %.1f\n", m.key, players[p].name, how.c_str(), time / std::max(1, won[p]), stars / std::max(1, won[p]), 100 * whole / std::max(1, won[p]), falls / rides, theirs / rides);
            if (p < 3) CHECK(stuck == 0, "%s ends for a %s rider", m.title, players[p].name);
        }
        CHECK(std::max(won[1], won[2]) * 2 >= rides, "%s can be won: %d and %d of %d", m.title, won[1], won[2], rides);
        if (m.first) CHECK(won[1] * 2 <= rides && won[2] * 2 >= rides, "%s is a real race: a middling rider wins %d of %d, a good one %d", m.title, won[1], rides, won[2]);
        CHECK(won[3] == 0, "%s is not won by doing nothing: %d of %d", m.title, won[3], rides);
    }
    if (only.empty()) {
        // A mission is only data, so one that asks for several things at once needs no code: soup, against a clock, ahead of a
        // rival, with somebody on the way who must not get out of sight.
        Mission m;
        m.key = "mixed"; m.title = "Mixed"; m.course = CourseId::CatTrack;
        m.falls = 0; m.fragile = "tea"; m.seconds = 70; m.fine = 40; m.first = true;
        m.cast = {{"A", Cast::Rides, {2, 3}, 0.7, 6, 0, 1}, {"B", Cast::Leads, {16}, 0.8, 6, 1, 2}};
        m.tie = {0, 80, 0, 6};
        int won = 0;
        for (unsigned i = 1; i <= 24; ++i) { const Outcome r = ride(m, {"good", 1, 12}, i); won += r.passed; }
        CHECK(won >= 8, "a mission made up of several others works: %d of 24", won);
        // And the same ones elsewhere.
        const auto elsewhere = [&](Mission n, CourseId where, const char* what) {
            n.course = where;
            int over = 0, good = 0;
            for (unsigned i = 1; i <= 10; ++i) { const Outcome r = ride(n, {"middling", 0.8, 10}, i); over += r.over; good += r.passed; }
            CHECK(over == 10 && good > 0, "%s works on %s: won %d of 10", what, levelOf(where).name, good);
        };
        Mission chase = missions_::wrongBoard();
        chase.to = {};
        elsewhere(chase, CourseId::LongCarve, "a chase");
        elsewhere(missions_::hotSoup(), CourseId::TopToBottom, "a delivery");
        elsewhere(missions_::loserBuys(), CourseId::Gully, "a race");
        Mission led = missions_::firstDay();
        led.to = {};
        elsewhere(led, CourseId::LongCarve, "leading somebody");

        // Trying again starts clean, and leaving leaves nothing behind.
        Missions two;
        two.choose(0);
        const Course c(two.start().course);
        Riders riders(c);
        State s;
        s.pos = c.sample(12, 0).point;
        for (int i = 0; i < 2; ++i) { riders.reset(s, !two.crowd()); two.begin(riders, c, s); }
        CHECK(riders.people().size() == two.mission().cast.size() && two.view().time == 0 && two.running(), "trying again brings nobody twice");
        two.leave();
        CHECK(!two.running() && two.current() < 0 && !two.chosen(), "a mission can be left");
        std::map<std::string, int> keys;
        bool told = true;
        for (const Mission& n : missions()) { ++keys[n.key]; told = told && *n.before && *n.goal && *n.after && *n.lost && *n.who; }
        CHECK(keys.size() == missions().size() && told, "every mission has a key of its own and all its words");
    }
    std::printf(failed ? "%d failed\n" : "All good\n", int(failed));
    return failed != 0;
}
