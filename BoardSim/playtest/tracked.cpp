// Rides every level on untouched snow and on snow that is already carved up, to see whether the trenches
// spoil a learner's run. A restart at the top wipes the snow. Going back to a saved spot does not: the
// lines of every try since then are laid again (Trails::relay). So the later laps here are those of
// somebody who keeps going back to a spot saved at the top. To save time the laps in between are ridden
// without feeling the snow, and leave their lines all the same.
//   g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/playtest/tracked.cpp -o tracked && ./tracked [rides] [level] [threads] [where]
//   ./tracked cross      a rider who does nothing, or only holds on, goes straight over one trench
// 40 rides of one level take about 5 minutes on two threads. Level is a key such as bunny-hill, or all. With `where`, falls are also counted for each 100 m.
// Whoever falls gets up 5 m further on, in the middle of the run, at 3 m/s.
#include "../core/Riders.h"
#include "Rider.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
using namespace playtest;

constexpr double dt = 1.0 / 120;
enum Snowy { Untouched, First, Fifth, Tenth, People, PeopleTracks, Conditions };
static const char* const names[] = {"untouched", "1st lap", "5th lap", "10th lap", "people", "+ their tracks"};
static const char* const falls[] = {"stuck", "washed", "over-edged", "caught", "crumpled", "collided", "nose"};

struct Run {
    double km = 0, seconds = 0, air = 0, load = 0, top = 0, gain = 0, rutted = 0, crawl = 0;  // gain: energy from nowhere, J/kg. rutted: s on a track. crawl: s under 1.5 m/s, once under way
    int kinds[7] = {}, hops = 0, knocked = 0;  // hops: jumps over 0.1 s. knocked: falls within 0.7 s of a rut's jolt
    bool bad = false, late = false;
    std::vector<double> where;
    Vec3 end;
    int count() const { int n = 0; for (int k : kinds) n += k; return n; }
};

// `trails` holds the laps before this one, and gets this one's.
// Without `felt` the board leaves lines but rides on untouched snow.
static Run ride(const Course& c, double level, unsigned seed, Snow& snow, Trails* trails, Riders* people, bool feels) {
    BoardSim b;
    Run r;
    const auto stand = [&](double x, double y, double speed) {
        const Ground g = c.sample(x, y);
        b.reset(g.point, onPlane({1, c.trackCentre(x + 1) - c.trackCentre(x), 0}, g.normal), speed);
    };
    stand(0, c.startY, 2);
    snow.reset(b.s.pos);
    if (trails) trails->relay();
    if (people) people->reset(b.s);
    if (people) trails = &people->trails;
    auto rider = std::make_unique<Rider>(Learner::at(level), c, seed);
    double low = 1e18, since = 0, resting = 0, up = 0, knock = 9;  // up: s since they last got up. low: least energy of the last second
    for (int i = 0; b.s.pos.x < c.length && !(r.late = r.seconds > 900); ++i, r.seconds += dt) {
        const State& s = b.s;
        if (people) {
            rider->others().clear();
            for (auto& p : people->people()) {
                const State& o = p->sim.s;
                const Vec3 to = o.pos - s.pos;
                if (to.x > -1 && length(to) < 30) rider->others().push_back({o.pos.x, o.pos.y, o.fall == Fall::None ? o.vel.x : 0, o.fall == Fall::None ? o.vel.y : 0, 1.5});
            }
        }
        const Ground bare = c.sample(s.pos.x, s.pos.y), g = feels ? snow.under(bare, s, b.tune, dt) : bare;
        b.step(rider->ride(s, dt), g, c, dt);
        if (feels) snow.step(s, b.tune, g, c, dt);
        if (people) {
            people->step(s, b.tune, g, snow, dt);
            people->nudge = 0, people->struck = false;  // only their tracks are of interest here
            people->events.clear();
            if (i % 2) people->draw(snow, s.pos - Vec3{2000, 0, 0}, {-1, 0, 0}, 2 * dt);  // out of sight, which is cheap
        } else if (trails) {
            trails->note(Riders::player, s, b.tune, g, true);
            if (feels && i % 2) trails->update({}, snow, daylights[0], nullptr, 2 * dt);  // the place is only for drawing
        }
        if (!std::isfinite(s.pos.x + s.pos.y + s.pos.z + length(s.vel) + s.lean + s.load + g.point.z)) { r.bad = true; break; }
        const double v = length(s.vel), energy = v * v / 2 + 9.81 * s.pos.z;
        if ((since += dt) > 1) since = 0, low = energy;
        low = std::min(low, energy);
        r.gain = std::max(r.gain, energy - low);
        r.load = std::max(r.load, s.load / 9.81);
        r.top = std::max(r.top, v);
        r.air += s.airborne * dt;
        r.hops += s.airborne && s.airTime > 0.1 && s.airTime - dt <= 0.1;
        r.rutted += std::fabs(g.rut) > 0.01 ? dt : 0;
        knock = feels && snow.jolt > 0.1 ? 0 : knock + dt;
        r.crawl += (up += dt) > 3 && v < 1.5 ? dt : 0;
        resting = v < 0.3 ? resting + dt : 0;
        if (s.fall == Fall::None && resting < 3) continue;
        ++r.kinds[int(s.fall)];
        r.knocked += knock < 0.7;
        r.where.push_back(s.pos.x);
        const double x = s.pos.x + 5;
        if (x >= c.length) { b.s.pos.x = x; break; }
        stand(x, c.trackCentre(x), 3);
        rider = std::make_unique<Rider>(Learner::at(level), c, seed + 7001u * unsigned(r.count()));
        low = 1e18, since = resting = up = 0, knock = 9;
    }
    r.km = b.s.pos.x / 1000;
    r.end = b.s.pos;
    return r;
}

// The same rider in every condition. The laps in between are other tries by the same kind of rider.
static std::vector<Run> laps(const Course& c, double skill, unsigned seed, Snow& snow) {
    std::vector<Run> out(Conditions);
    Trails before;
    out[Untouched] = ride(c, skill, seed, snow, nullptr, nullptr, false);
    for (unsigned lap = 1; lap <= 10; ++lap) {
        if (lap == 1 || lap == 5 || lap == 10) { Trails now = before; out[lap == 1 ? First : lap == 5 ? Fifth : Tenth] = ride(c, skill, seed, snow, &now, nullptr, true); }
        if (lap < 10) ride(c, skill, 1000 + seed * 10 + lap, snow, &before, nullptr, false);
    }
    for (Snowy k : {People, PeopleTracks}) {
        Riders people(c);
        for (unsigned skip = 0; skip < seed % 7; ++skip) people.reset(BoardSim{}.s);  // somebody else each time
        out[k] = ride(c, skill, seed, snow, nullptr, &people, k == PeopleTracks);
    }
    return out;
}

// Straight over one trench, or along it when `turn` is small, with nobody steering.
static void cross() {
    auto snow = std::make_unique<Snow>();
    struct Place { const char* name; CourseId id; double depth; } places[] = {{"groomed", CourseId::BunnyHill, 0}, {"soft", CourseId::Powder, 0.3}};
    std::printf("Falls within 12 m of 16 rides each, 'nobody' with no input at all, 'holding on' braced with a stick 0.1 off centre, first to one side and then the other.\n");
    for (const Place& p : places) {
        const Course c(p.id);
        double at = 60;
        while (c.surfaceAt(at, c.trackCentre(at)).depth < p.depth) at += 5;
        for (bool braced : {false, true}) for (double speed : {8.0, 10.0, 12.0}) {
            std::printf("%-8s %-10s %2.0f m/s", p.name, braced ? "holding on" : "nobody", speed);
            for (double deep : {0.0, 0.05, 0.10, 0.15, 0.30}) for (double turn : {1.57, 0.8, 0.3, 0.1}) {
                if (deep == 0 && turn < 1.5) continue;
                int down = 0;
                double lean = 0, load = 0, air = 0;
                for (int i = 0; i < 16; ++i) {
                    BoardSim b;
                    const double y = c.trackCentre(at) + 0.05 * (i % 8), x = at + 0.07 * i, wide = deep > 0.12 ? 0.26 : 0.13;
                    const Ground start = c.sample(x, y);
                    snow->reset(start.point);
                    const Vec3 way{std::cos(turn), std::sin(turn), 0}, mid{at + 6, c.trackCentre(at) + 0.2, 0};
                    if (deep > 0) for (double a = -12; a < 12; a += Trails::step) snow->groove(mid + way * a, mid + way * (a + Trails::step), wide, deep, 1);
                    b.reset(start.point, onPlane({1, 0, 0}, start.normal), speed);
                    for (int k = 0; k < 600 && b.s.pos.x < x + 18 && b.s.fall == Fall::None; ++k) {
                        const Ground bare = c.sample(b.s.pos.x, b.s.pos.y), g = snow->under(bare, b.s, b.tune, dt);
                        b.step({braced ? (k / 12 % 2 ? 0.1 : -0.1) : 0, 0, 0, 0, foreFor(b.s, bare.surface)}, g, c, dt);
                        snow->step(b.s, b.tune, g, c, dt);
                        lean = std::max(lean, std::fabs(b.s.lean));
                        if (k > 30) load = std::max(load, b.s.load / 9.81);
                        air = std::max(air, b.s.airborne ? b.s.airTime : 0);
                    }
                    down += b.s.fall != Fall::None;
                }
                if (deep == 0) std::printf("  fresh %d (lean %.2f, %.1f g)\n", down, lean, load);
                else std::printf("%s%2.0f cm at %2.0f deg: %2d (lean %.2f, %.1f g, air %.2f s)%s", turn > 1.5 ? "    " : "   ", deep * 100, turn * 57.3, down, lean, load, air, turn < 0.2 ? "\n" : "");
            }
        }
    }
}

int main(int argc, char** argv) {
    if (argc > 1 && !std::strcmp(argv[1], "cross")) { cross(); return 0; }
    const int rides = argc > 1 ? std::atoi(argv[1]) : 40;
    const char* only = argc > 2 ? argv[2] : "all";
    const unsigned threads = argc > 3 ? unsigned(std::atoi(argv[3])) : std::max(1u, std::thread::hardware_concurrency());
    const bool detail = argc > 4;
    const double skills[] = {0.3, 0.6, 1.0};
    struct Row { const Level* level; double skill; std::vector<Run> runs[Conditions]; };
    std::vector<Row> rows;
    for (const Level& l : levels) if (l.id != CourseId::Mountain && (!std::strcmp(only, "all") || !std::strcmp(only, l.key)))
        for (double s : skills) { rows.push_back({&l, s, {}}); for (auto& r : rows.back().runs) r.resize(size_t(rides)); }
    std::atomic<size_t> next{0};
    std::vector<std::thread> crew;
    for (unsigned t = 0; t < std::max(1u, threads); ++t) crew.emplace_back([&] {
        auto snow = std::make_unique<Snow>();
        for (size_t n; (n = next++) < rows.size() * size_t(rides);) {
            Row& row = rows[n / size_t(rides)];
            const size_t i = n % size_t(rides);
            const Course c(row.level->id);
            const std::vector<Run> got = laps(c, row.skill, unsigned(i), *snow);
            for (int k = 0; k < Conditions; ++k) row.runs[k][i] = got[size_t(k)];
        }
    });
    for (std::thread& t : crew) t.join();

    std::printf("Of %d rides each. more: against the same rides on untouched snow, or with people but without their tracks, and its standard error.\n", rides);
    std::printf("  %-15s clean  falls/km   more          m/s   top  crawl%%  max g  hops/km  air%%  gain  in tracks  falls\n", "");
    for (const Row& row : rows) {
        std::printf("%s, skill %.1f\n", row.level->name, row.skill);
        for (int k = 0; k < Conditions; ++k) {
            const auto &runs = row.runs[k], &base = row.runs[k >= People ? People : Untouched];
            Run all;
            int clean = 0, same = 0, bad = 0, late = 0;
            double more = 0, square = 0, load = 0, top = 0, gain = 0;
            for (size_t i = 0; i < runs.size(); ++i) {
                const Run& r = runs[i];
                clean += r.count() == 0 && !r.bad && !r.late; bad += r.bad; late += r.late;
                same += r.end.x == base[i].end.x && r.end.y == base[i].end.y && r.seconds == base[i].seconds;
                all.km += r.km; all.seconds += r.seconds; all.air += r.air; all.crawl += r.crawl; all.hops += r.hops; all.rutted += r.rutted; all.knocked += r.knocked;
                for (int f = 0; f < 7; ++f) all.kinds[f] += r.kinds[f];
                load = std::max(load, r.load); top = std::max(top, r.top); gain = std::max(gain, r.gain);
                const double d = r.count() / r.km - base[i].count() / base[i].km;
                more += d / rides; square += d * d / rides;
            }
            std::printf("  %-15s %3.0f%%   %6.2f  %+6.2f +-%4.2f  %5.1f %5.1f   %4.1f   %4.1f   %5.1f   %4.1f  %4.1f   %3.0f%%  ", names[k], 100.0 * clean / rides, all.count() / all.km, more,
                        std::sqrt(std::max(0.0, square - more * more) / std::max(1, rides - 1)), all.km * 1000 / all.seconds, top, 100 * all.crawl / all.seconds, load, all.hops / all.km, 100 * all.air / all.seconds, gain, 100 * all.rutted / all.seconds);
            for (int f = 0; f < 7; ++f) if (all.kinds[f]) std::printf(" %s %d", falls[f], all.kinds[f]);
            if (all.knocked) std::printf(" (%d after a jolt)", all.knocked);
            if (same && k != Untouched && k != People) std::printf(" [%d the same to the last bit]", same);
            if (bad) std::printf(" NOT A NUMBER %d", bad);
            if (late) std::printf(" out of time %d", late);
            std::printf("\n");
            if (!detail) continue;
            std::vector<int> bins(size_t(Course(row.level->id).length / 100) + 1);
            for (const Run& r : runs) for (double x : r.where) ++bins[std::min(bins.size() - 1, size_t(std::max(0.0, x / 100)))];
            std::printf("      each 100 m:");
            for (int n : bins) std::printf(" %d", n);
            std::printf("\n");
        }
    }
}
