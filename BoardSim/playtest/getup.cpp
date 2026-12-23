// Rides every level and gets up in place after every fall, as the host does: the ragdoll comes to
// rest, the rider asks to get up, and once standing a scripted learner has the controls again. Then
// it drops fallen riders at spots all over each run, half of them beside trunks and on boxes, jumps and rocks.
//   g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/playtest/getup.cpp -o getup && ./getup [rides] [drops] [level] [list]
// Level is counted from 0; -1 for all. With list, every fall that went badly gets a line, with its spot.
// "Again" is another fall within 3 s or 10 m of standing. Two others start from the same spot to compare
// with: one touches nothing for 3 s, and one is the same learner set down there pointing downhill at 2 m/s.
#include "../core/RiderPose.h"
#include "Rider.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <thread>
using namespace playtest;
using rider::Animator;
using rider::Bone;

constexpr double dt = 1.0 / 120;
static const char* const kinds[] = {"none", "washed out", "over-edged", "caught edge", "crumpled", "collided", "over the nose"};

struct Fell {
    double x = 0, y = 0;            // where they stood up, or lay if they never did
    Fall kind = Fall::None, again = Fall::None, idle = Fall::None, fresh = Fall::None;
    double rest = 0, seconds = 0;   // until asking, and until standing
    double after = 0, went = 0, fast = 0;  // seconds and metres from standing to the next fall, if it came soon, and the speed just before it
    double apart = 0;               // furthest the ride, and so the camera, was from the body, m
    double tree = 9;                // from where they stood to the nearest trunk, m
    double under = 0, sunk = 0;     // deepest a bone was below the snow at rest and on the way up, and the ride itself, m
    int bone = 0, bark = 0;         // which bone was deepest, and one that was in a trunk
    double high = 0;                // the ride above the hill once standing, m: 0.2 on a box, 6 on top of a trunk
    bool stood = false, trunk = false, box = false, broken = false, off = false, away = false;
};
struct Ride { std::vector<Fell> falls; bool done = false, stuck = false; double seconds = 0, x = 0, y = 0; };

static bool sound(const State& s, const Animator& a) {
    double sum = length(s.pos) + length(s.vel) + length(s.heading) + length(s.up);
    for (const auto& b : a.pose) sum += length(b.pos) + b.turn.w;
    return std::isfinite(sum);
}

static void step(BoardSim& b, const Input& in, const Course& c) { b.step(in, c.sample(b.s.pos.x, b.s.pos.y), c, dt); }

static void look(const State& s, const Animator& a, const Course& c, Fell& f) {
    for (int i = rider::Pelvis; i < rider::BoneCount; ++i) {
        if (i >= rider::ScarfA1 && i != rider::Board && i != rider::BoardNose && i != rider::BoardTail) continue;
        const Vec3& p = a.pose[size_t(i)].pos;
        const Vec3 at = s.pos + s.heading * p.x + cross(s.up, s.heading) * p.y + s.up * p.z;
        const double hill = c.hill(at.x, at.y), top = c.height(at.x, at.y);
        if (hill - at.z > f.under) f.under = hill - at.z, f.bone = i;
        if (top < hill + 2 && top > hill + 0.05 && top - at.z > 0.12) f.box = true;
        c.trunksNear(at.x, at.y, 1, [&](double x, double y, double half) { if (std::hypot(at.x - x, at.y - y) < half * 0.9) f.trunk = true, f.bark = i; });
    }
}

// Rides on from here. True if it falls within 3 s or 10 m.
static bool soon(BoardSim b, Rider* rider, const Course& c, Fall& kind, Fell* tell = nullptr) {
    const Vec3 from = b.s.pos;
    for (double t = 0; t < 20 && (t < 3 || (rider && length(b.s.pos - from) < 10)); t += dt) {
        const double fast = length(b.s.vel);
        step(b, rider ? rider->ride(b.s, dt) : Input{}, c);
        if (b.s.fall == Fall::None) continue;
        kind = b.s.fall;
        if (tell) tell->after = t, tell->went = length(b.s.pos - from), tell->fast = fast;
        return true;
    }
    return false;
}

// From the moment of the fall until standing.
static Fell getUp(BoardSim& b, Animator& body, const Course& c, double skill, unsigned seed) {
    Fell f;
    f.kind = b.s.fall;
    double calm = 0;
    for (int i = 0; f.seconds < 40 && b.s.fall != Fall::None; ++i, f.seconds += dt) {
        step(b, {}, c);
        if (i % 2 == 0) {
            body.update(b.s, {}, b.tune, 2 * dt, false, &c);
            const bool crawling = b.s.rising && !body.ragdoll().awake;
            body.holdBack(b.s, 2 * dt);
            if (b.s.rising && i % 8 == 0) look(b.s, body, c, f);
            if (!crawling && body.ragdoll().awake) f.apart = std::max(f.apart, length(body.ragdoll().middle() - b.s.pos));
            if (crawling) f.sunk = std::max(f.sunk, c.height(b.s.pos.x, b.s.pos.y) - b.s.pos.z);
            if (!sound(b.s, body)) { f.broken = true; return f; }
        }
        calm = length(b.s.vel) < 0.3 ? calm + dt : 0;
        if (b.s.fall != Fall::None && !b.s.rising && ((calm > 0.5 && body.ragdoll().settled > 0.95) || f.seconds > 8)) {
            look(b.s, body, c, f);
            f.rest = f.seconds;
            b.s.rising = true;
        }
    }
    const State& s = b.s;
    f.x = s.pos.x; f.y = s.pos.y;
    f.stood = s.fall == Fall::None;
    if (!f.stood) return f;
    f.sunk = std::max(f.sunk, c.height(f.x, f.y) - s.pos.z);
    f.high = s.pos.z - c.hill(f.x, f.y);
    const double out = f.y - c.trackCentre(f.x);
    f.off = std::fabs(out) > c.trackHalf(f.x);
    f.away = f.off && s.heading.y * out > 0;
    c.trunksNear(f.x, f.y, 6, [&](double x, double y, double half) {
        f.tree = std::min(f.tree, std::hypot(f.x - x, f.y - y) - half);
        for (double r = -0.7; r < 0.75; r += 0.1) f.trunk |= std::hypot(f.x + s.heading.x * r - x, f.y + s.heading.y * r - y) < half;
    });
    soon(b, nullptr, c, f.idle);
    BoardSim fresh;
    const Ground g = c.sample(f.x, f.y);
    fresh.reset(g.point, onPlane({1, 0, 0}, g.normal), 2);
    Rider same(Learner::at(skill), c, seed);
    soon(fresh, &same, c, f.fresh);
    Rider next(Learner::at(skill), c, seed);
    soon(b, &next, c, f.again, &f);
    return f;
}

static Ride ride(const Course& c, double skill, unsigned seed) {
    BoardSim b;
    const Ground start = c.start();
    b.reset(start.point, onPlane({1, 0, 0}, start.normal), 2);
    Animator body(seed % 2);
    auto rider = std::make_unique<Rider>(Learner::at(skill), c, seed);
    Ride r;
    for (int i = 0; r.seconds < 900 && r.falls.size() < 60 && b.s.pos.x < c.length; ++i, r.seconds += dt) {
        const Input in = rider->ride(b.s, dt);
        step(b, in, c);
        if (b.s.fall == Fall::None) { if (i % 2 == 0) body.update(b.s, in, b.tune, 2 * dt, false, &c); continue; }
        const unsigned next = seed + 1000 * unsigned(r.falls.size() + 1);
        r.falls.push_back(getUp(b, body, c, skill, next));
        const Fell& f = r.falls.back();
        r.seconds += f.seconds;
        int here = 0;
        for (const Fell& o : r.falls) here += std::hypot(o.x - f.x, o.y - f.y) < 5;
        if (!f.stood || here >= 3) { if (!r.stuck) r.x = f.x, r.y = f.y; r.stuck = true; }
        if (!f.stood) return r;
        rider = std::make_unique<Rider>(Learner::at(skill), c, next);
    }
    r.done = b.s.pos.x >= c.length;
    if (!r.done && !r.stuck) r.x = b.s.pos.x, r.y = b.s.pos.y;
    return r;
}

// Somebody falls at a spot of the run, or for odd seeds next to a trunk or on something built.
static Fell drop(const Course& c, unsigned seed) {
    std::mt19937 random(seed);
    const auto any = [&](double a, double b) { return std::uniform_real_distribution<double>(a, b)(random); };
    double x = any(5, c.length - 5), y = c.trackCentre(x) + any(-1, 1) * (c.trackHalf(x) + 6);
    if (seed % 2 && !c.features.empty()) {
        const Feature& f = c.features[size_t(any(0, double(c.features.size()) - 0.01))];
        const double room = f.kind == Feature::Trunk ? 0.8 : 0.3;
        x = any(f.x0 - room, f.x1 + room); y = any(f.y0 - room, f.y1 + room);
    }
    BoardSim b;
    while (c.height(x, y) > c.hill(x, y) + 2) x -= 0.2;
    const Ground g = c.sample(x, y);
    const double way = any(-3.14, 3.14);
    b.reset(g.point, onPlane({std::cos(way), std::sin(way), 0}, g.normal), any(0, 5));
    Animator body(seed / 2 % 2);
    for (int i = 0; i < 4; ++i) body.update(b.s, {}, b.tune, 2 * dt, false, &c);
    b.s.fall = Fall(1 + seed / 2 % 6);
    b.s.lean = seed / 4 % 2 ? 0.8 : -0.8;
    return getUp(b, body, c, 0.6, seed);
}

static void line(const char* name, const std::vector<const Fell*>& falls) {
    if (falls.empty()) { std::printf("  %-20s no falls\n", name); return; }
    std::vector<double> took, asked;
    int again = 0, idle = 0, fresh = 0, off = 0, away = 0, box = 0, trunk = 0, broken = 0, slow = 0, under = 0, sunk = 0, high = 0, apart = 0, restless = 0, kind[7] = {};
    for (const Fell* f : falls) {
        if (f->stood) took.push_back(f->seconds), asked.push_back(f->seconds - f->rest);
        again += f->again != Fall::None; ++kind[int(f->again)];
        slow += f->again == Fall::Collided && f->fast < 2;
        idle += f->idle != Fall::None; fresh += f->fresh != Fall::None;
        off += f->off; away += f->away; box += f->box; trunk += f->trunk; broken += f->broken; under += f->under > 0.12; sunk += f->sunk > 0.12; high += f->high > 0.5; apart += f->apart > 3; restless += f->rest >= 8;
    }
    std::sort(took.begin(), took.end());
    std::sort(asked.begin(), asked.end());
    const double n = double(std::max<size_t>(1, took.size()));
    std::printf("  %-20s %4zu falls, %zu never up; up in %.1f s, worst %.1f (%.1f and %.1f from asking); again %.0f%% (untouched %.0f%%, set down there %.0f%%):", name, falls.size(), falls.size() - took.size(),
                took.empty() ? 0 : took[took.size() / 2], took.empty() ? 0 : took.back(), took.empty() ? 0 : asked[asked.size() / 2], took.empty() ? 0 : asked.back(), 100 * again / n, 100 * idle / n, 100 * fresh / n);
    for (int k = 1; k < 7; ++k) if (kind[k]) std::printf(" %s %d", kinds[k], kind[k]);
    if (slow) std::printf(" (%d below 2 m/s)", slow);
    std::printf("\n  %-20s off the run %d, facing further off %d; bones under the snow %d, in a box or rock %d, in a trunk %d; ride sunk %d, stood in the air %d, body over 3 m from the ride %d, not still after 8 s %d; NaN %d\n", "", off, away, under, box, trunk, sunk, high, apart, restless, broken);
}

int main(int argc, char** argv) {
    const int rides = argc > 1 ? std::atoi(argv[1]) : 12, drops = argc > 2 ? std::atoi(argv[2]) : 100, only = argc > 3 ? std::atoi(argv[3]) : -1;
    const bool list = argc > 4;
    const double skills[] = {0.3, 0.6, 1.0};
    struct Row { const Level* level; std::unique_ptr<Course> course; std::vector<Ride> rides; std::vector<Fell> drops; };
    std::vector<Row> rows;
    int number = 0;
    for (const Level& l : levels) if (l.id != CourseId::Mountain && (only < 0 || only == number++)) rows.push_back({&l, std::make_unique<Course>(l.id), std::vector<Ride>(size_t(rides * 3)), std::vector<Fell>(size_t(drops))});
    const size_t each = size_t(rides * 3 + drops);
    std::atomic<size_t> next{0};
    std::vector<std::thread> crew;
    for (unsigned i = 0; i < std::max(1u, std::min(2u, std::thread::hardware_concurrency())); ++i) crew.emplace_back([&] {
        for (size_t n; (n = next++) < rows.size() * each;) {
            Row& row = rows[n / each];
            const Course& c = *row.course;
            const int k = int(n % each);
            if (k < rides * 3) row.rides[size_t(k)] = ride(c, skills[k / rides], unsigned(k % rides));
            else row.drops[size_t(k - rides * 3)] = drop(c, unsigned(k - rides * 3));
        }
    });
    for (std::thread& t : crew) t.join();
    const auto tell = [&](const Fell& f, const char* who) {
        if (list && (!f.stood || f.again != Fall::None || f.idle != Fall::None || f.trunk || f.box || f.broken || f.under > 0.12 || f.sunk > 0.12 || f.high > 0.5 || f.apart > 3 || f.rest >= 8))
            std::printf("    %-6s %-13s x %6.1f y %6.1f  rest %4.1f up %4.1f %s| again %-13s %4.1f s %4.1f m %4.1f m/s, trunk %3.1f m | untouched %-11s set down %-11s | under %.2f %s sunk %.2f high %.1f apart %.1f%s%s%s%s%s\n", who, kinds[int(f.kind)], f.x, f.y, f.rest, f.seconds, f.stood ? "" : "NEVER ",
                        kinds[int(f.again)], f.after, f.went, f.fast, f.tree, kinds[int(f.idle)], kinds[int(f.fresh)], f.under, f.under > 0.12 ? rider::bones[f.bone].name : "", f.sunk, f.high, f.apart, f.trunk ? " trunk " : "", f.trunk ? rider::bones[f.bark].name : "", f.box ? " box" : "", f.away ? " away" : f.off ? " off" : "", f.broken ? " NaN" : "");
    };
    for (const Row& row : rows) {
        std::printf("%s\n", row.level->name);
        std::map<int, int> again;  // by 10 m of the run
        for (int k = 0; k < 3; ++k) {
            std::vector<const Fell*> falls;
            int done = 0, stuck = 0;
            for (int i = 0; i < rides; ++i) {
                const Ride& r = row.rides[size_t(k * rides + i)];
                done += r.done; stuck += r.stuck;
                for (const Fell& f : r.falls) { falls.push_back(&f); if (f.again != Fall::None) ++again[int(f.x / 10) * 10]; }
            }
            char name[40];
            std::snprintf(name, sizeof name, "skill %.1f, %.1f a ride", skills[k], double(falls.size()) / rides);
            line(name, falls);
            std::printf("  %-20s finished %d of %d, fell 3 times in one place or stayed down %d", "", done, rides, stuck);
            for (int i = 0; i < rides; ++i) if (const Ride& r = row.rides[size_t(k * rides + i)]; r.stuck || !r.done) std::printf(" [%.0f, %.0f%s]", r.x, r.y, r.done ? "" : " unfinished");
            std::printf("\n");
            for (const Fell* f : falls) tell(*f, "ride");
        }
        std::vector<std::pair<int, int>> worst(again.begin(), again.end());
        std::sort(worst.begin(), worst.end(), [](auto& a, auto& b) { return a.second > b.second; });
        std::printf("  again mostly at");
        for (size_t i = 0; i < worst.size() && i < 4; ++i) std::printf(" %d m (%d)", worst[i].first, worst[i].second);
        std::printf("\n");
        std::vector<const Fell*> falls;
        for (const Fell& f : row.drops) { falls.push_back(&f); }
        line("dropped", falls);
        for (const Fell& f : row.drops) tell(f, "drop");
    }
}
