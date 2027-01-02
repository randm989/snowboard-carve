// A whole copy of the game without a picture, for tests that ride many of them together: a mountain and
// snow of its own, a scripted player and the session. And the air between them, which delays, loses,
// repeats and shuffles what they send.
#pragma once
#include "../core/Pilot.h"
#include "../core/PretendNet.h"
#include "../core/Together.h"
#include "../core/TrailRider.h"
#include <array>
#include <chrono>
#include <deque>
#include <map>
#include <memory>

constexpr double dt = 1.0 / 120;
static std::vector<uint8_t> file;  // the mountain
constexpr int mountain = int(board::CourseId::Mountain) + 1, bunny = 1;
using namespace board;

inline bool readMountain() {
    FILE* f = std::fopen("BoardSim/data/mountain.bin", "rb");
    file.resize(1 << 25);
    file.resize(f ? std::fread(file.data(), 1, file.size(), f) : 0);
    if (f) std::fclose(f);
    return theMountain().load(file.data(), file.size());
}

// Everybody's packets, by address.
struct Air {
    double now = 0;
    Weather weather;
    unsigned luck = 0;  // another one gives other delays and losses
    std::map<std::pair<uint64_t, uint64_t>, std::unique_ptr<PretendNet>> ways;
    std::map<uint64_t, bool> cut;  // unplugged
    std::vector<uint64_t> all;
    void send(uint64_t from, uint64_t to, const Bytes& b) {
        if (cut[from] || cut[to]) return;
        auto& w = ways[{from, to}];
        if (!w) w = std::make_unique<PretendNet>(weather, uint32_t(from * 31 + to + luck * 1000));
        w->send(b, now);
    }
};
struct AirLink : Link {
    Air& air;
    uint64_t me;
    std::deque<std::pair<uint64_t, Bytes>> in;
    long bytes = 0;
    size_t longest = 0;
    AirLink(Air& a, uint64_t m) : air(a), me(m) { a.all.push_back(m); }
    void send(uint64_t to, const Bytes& b) override {
        bytes += long(b.size()); longest = std::max(longest, b.size());
        if (to == everybody) { for (uint64_t t : air.all) if (t != me) air.send(me, t, b); } else air.send(me, to, b);
    }
    bool receive(uint64_t& from, Bytes& b) override {
        for (auto& w : air.ways) if (w.first.second == me) for (Bytes& p : w.second->arrived(air.now)) in.push_back({w.first.first, std::move(p)});
        if (in.empty()) return false;
        from = in.front().first; b = std::move(in.front().second);
        in.pop_front();
        return true;
    }
};

// One copy of the game: a mountain and tracks of its own, a scripted player, and the session.
struct Machine {
    Mountain m;
    Tracks tracks;
    Together with;
    BoardSim sim;
    TrailRider guide;
    std::unique_ptr<Course> course;
    std::unique_ptr<Pilot> pilot;
    std::unique_ptr<Riders> riders;
    std::unique_ptr<Snow> snow = std::make_unique<Snow>();
    OldTracks old;                   // the game has one set of these, and here are many games
    rider::Animator body;            // it gets the rider up after a fall
    double down = 0;                 // s since the fall
    double stuck = 0;                // s that they have stood still, say against a rock, which a player would walk round
    bool climbs = false;             // gets up in place, instead of starting again
    int fell = 0, stood = 0;         // how often each happened
    double felt = 0;                 // m of ride in which a track in the snow moved the board
    int number = 0, rides = 0, most = 3;
    unsigned turn = 0;
    size_t line = 0, firstLine = 0;  // of the two they ride in turns
    double jolt = 0, offset = 0, quiet = 0;
    std::map<int, Vec3> seen, went;
    std::map<int, std::array<double, 3>> steps;  // how much each of the last steps differed from the one before
    std::map<int, bool> struck;
    bool resting = false, paused = false, watching = false;  // watching: a scene holds the ride
    double pressing = 0;  // ms, the longest
    double shifted = 0;   // m, the most that other people's snow moved the ground within 30 m of a player who rode
    double longest = 1e9, ridden = 0;  // s that a ride may take, and what this one has

    explicit Machine(double off) : offset(off) { m.load(file.data(), file.size()); }
    void go(int to) {
        number = to;
        course = std::make_unique<Course>(CourseId(to - 1));
        riders = std::make_unique<Riders>(*course);
        riders->trails.old = number == mountain ? &old : nullptr;
        seen.clear(); went.clear();
        rides = 0; line = firstLine;
        start();
    }
    void start() {
        resting = rides >= most;
        double x = 0, y = course->startY;
        Vec3 way{1, 0, 0};
        if (number == mountain) {
            std::vector<int> lines;
            for (size_t i = 0; i < m.trails.size(); ++i) if (!m.trails[i].groomed && m.trails[i].name != peak::name) lines.push_back(int(i));  // nobody here can ride the black
            const Trail& t = m.trails[size_t(lines[line++ % 2])];  // the same two for everybody
            guide.start(t, 0);
            guide.offset = offset;
            x = t.points[0].x; y = t.points[0].y; way = {t.points[6].x - x, t.points[6].y - y, 0};
        } else pilot = std::make_unique<Pilot>(*course, skills::expert, unsigned(rides + 3));
        const Ground g = ground(x, y);
        put(g, way, 5);
    }
    void put(const Ground& g, const Vec3& way, double speed) {
        sim.reset(g.point, onPlane(way, g.normal), speed);
        snow->reset(g.point);
        body.reset();
        riders->reset(sim.s, true);
        with.placed();
        ridden = down = stuck = 0;
    }
    // Next to a friend, as the reset list offers.
    bool visit(int who) {
        Vec3 at, way;
        double speed = 0;
        if (!course || !with.company.find(who, at, way, speed)) return false;
        at = with.company.beside(*course, at, way, 0);
        if (number == mountain) {  // from here they follow whichever line is closest
            double least = 1e18;
            for (const Trail& t : m.trails) for (size_t i = 0; i + 14 < t.points.size(); ++i) {
                const double d = std::hypot(t.points[i].x - at.x, t.points[i].y - at.y);
                if (d < least) { least = d; guide.start(t, double(i)); }
            }
        }
        put(ground(at.x, at.y), way, speed);
        resting = false;
        return true;
    }
    Ground ground(double x, double y) const { return number == mountain ? m.sample(x, y) : course->sample(x, y); }
    void step(double now) {
        if (with.guest() && with.stage() == Together::Joined && with.turn() != turn && with.course() > 0) {
            turn = with.turn();
            go(with.course());
            with.standing(*course);
        }
        if (watching) with.stand(sim.s, false, now);
        if (course && !resting && !paused) {
            const Input in = number == mountain ? guide.ride(sim.s, sim.tune, dt) : (*pilot)(sim.s, dt);
            const Ground g = snow->under(ground(sim.s.pos.x, sim.s.pos.y), sim.s, sim.tune, dt);
            sim.step(in, g, dt);
            with.ride(sim.s, in, false, now);
            snow->step(sim.s, sim.tune, g, *course, dt);
            riders->step(sim.s, sim.tune, g, *snow, dt);
            if (std::fabs(sim.s.rut) > 0.005) felt += length(sim.s.vel) * dt;
            const bool fallen = sim.s.fall != Fall::None;
            fell += fallen && down == 0;
            down = fallen ? down + dt : 0;
            if (climbs) {
                if (fallen && down > 1.5) sim.s.rising = true;
                body.update(sim.s, in, sim.tune, dt, false, course.get());
                body.holdBack(sim.s, dt);
                stood += fallen && sim.s.fall == Fall::None;
            }
            const bool still = fallen && (climbs ? down > 40 : length(sim.s.vel) < 0.3);
            ridden += dt;
            stuck = !fallen && length(sim.s.vel) < 0.1 ? stuck + dt : 0;
            if (still || stuck > 10 || ridden > longest || (number == mountain ? guide.finished() : sim.s.pos.x > course->length)) { ++rides; start(); }
        }
        if (course && with.together()) {
            with.company.step(now, dt, *course, *riders, *snow);
            for (const auto& f : with.company.members()) {
                const Vec3 at = f.second.ride.state().pos;
                const Vec3 moved = at - seen[f.first];
                // Hitting a tree really does stop a board dead and push it back off the trunk, just before word of the fall. So a step counts once no hit has followed it.
                std::array<double, 3>& last = steps[f.first];
                const bool hit = f.second.ride.state().fall == Fall::Collided, first = hit && !struck[f.first];
                struck[f.first] = hit;
                if (first) last = {};
                jolt = std::max(jolt, last[2]);
                last = {!first && f.second.ride.strength() > 0.05 && !f.second.ride.moved() && length(went[f.first]) > 0 ? length(moved - went[f.first]) : 0, last[0], last[1]};
                went[f.first] = f.second.ride.moved() ? Vec3{} : moved;
                seen[f.first] = at;
            }
        }
    }
    void frame(double now) {
        with.step(now);
        if (riders) riders->trails.update(sim.s.pos, *snow, daylights[0], nullptr, 2 * dt);
        const bool riding = !resting && ridden > 0.02;  // else they have just been put there, and the snow may still change
        if (!with.snowDue(sim.s.pos, riding)) return;
        const double under = m.height(sim.s.pos.x, sim.s.pos.y);
        std::vector<double> before;
        const auto around = [&](auto&& each) { for (int i = -6; i <= 6; ++i) for (int j = -6; j <= 6; ++j) each(m.height(sim.s.pos.x + 5 * i, sim.s.pos.y + 5 * j)); };
        if (riding) around([&](double h) { before.push_back(h); });
        const auto from = std::chrono::steady_clock::now();
        with.press(m, tracks, sim.s.pos, riding);
        pressing = std::max(pressing, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count());
        size_t at = 0;
        if (!riding && !resting) sim.s.pos.z += m.height(sim.s.pos.x, sim.s.pos.y) - under;
        if (riding) around([&](double h) { shifted = std::max(shifted, std::fabs(h - before[at++])); });
    }
    // Every cell, to the last bit.
    uint64_t digest() const {
        uint64_t h = 1469598103934665603ull;
        std::vector<int64_t> keys = m.wear.keys();
        std::sort(keys.begin(), keys.end());
        const auto add = [&](const void* p, size_t n) { for (size_t i = 0; i < n; ++i) h = (h ^ static_cast<const uint8_t*>(p)[i]) * 1099511628211ull; };
        const Wear::Tile bare{};
        for (int64_t k : keys) { const Wear::Tile* t = m.wear.tile(k); if (t->height == bare.height && t->packed == bare.packed) continue; add(&k, sizeof k); add(t->height.data(), sizeof t->height); add(t->packed.data(), sizeof t->packed); }
        return h;
    }
};
