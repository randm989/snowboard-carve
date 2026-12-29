// Friends on pretend machines with a pretend connection between them: how smooth they look to each other, and
// whether they all end up with the same snow. Run from the repository root.
#include "../core/Friends.h"
#include "../core/Pilot.h"
#include "../core/PretendNet.h"
#include "../core/TrailRider.h"
#include <cstdio>
#include <cstring>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
constexpr double dt = 1.0 / 120;
static std::vector<uint8_t> file;

static uint64_t digest(const std::vector<uint8_t>& b) { uint64_t h = 1469598103934665603ull; for (uint8_t v : b) h = (h ^ v) * 1099511628211ull; return h; }

// Rides the lines one after another, getting up after a fall, as a friend would.
struct Player {
    BoardSim sim;
    TrailRider guide;
    const Mountain& m;
    std::vector<int> plan;
    size_t next = 0;
    bool placed = false, over = false;
    double offset = 0;
    Input hands;
    Player(const Mountain& m_, std::vector<int> lines, double offset_) : m(m_), plan(std::move(lines)), offset(offset_) { start(0); }
    void start(double from) {
        const Trail& t = m.trails[size_t(plan[next])];
        guide.start(t, from);
        guide.offset = offset;
        const auto &a = t.points[size_t(from)], &b = t.points[size_t(from) + 6];
        const Ground g = m.sample(a.x, a.y);
        sim.reset(g.point, onPlane({b.x - a.x, b.y - a.y, 0}, g.normal), 5);
        placed = true;
    }
    // True when a ride has just ended.
    bool step() {
        placed = false;
        if (over) return false;
        hands = guide.ride(sim.s, sim.tune, dt);
        sim.step(hands, m.sample(sim.s.pos.x, sim.s.pos.y), dt);
        if (sim.s.fall != Fall::None && length(sim.s.vel) < 0.3) {
            if (guide.at + 40 < double(guide.trail->points.size())) { start(guide.at + 8); return false; }
        } else if (!guide.finished()) return false;
        if (++next < plan.size()) start(0); else over = true;
        return true;
    }
};

struct Seen { double most = 0, mean = 0, step = 0, jerk = 0, delay = 0, guessed = 0; };

// One rider watched through a connection. `naive` draws the newest packet as it comes, for comparison.
static Seen watch(const Course& c, const Weather& w, unsigned seed, bool naive) {
    BoardSim sim;
    const Ground g = c.sample(0, c.startY);
    sim.reset(g.point, onPlane({1, 0, 0}, g.normal), 2);
    Pilot pilot(c, skills::expert, seed);
    PretendNet net(w, seed);
    Voice voice;
    Friend them;
    std::vector<State> truth;
    Seen r;
    Vec3 last, lastStep, raw;
    int n = 0;
    double slow = 0;
    const double clock = 1000.7;  // their clock is not ours
    for (int k = 0; k < 120 * 45 && sim.s.fall == Fall::None && sim.s.pos.x < c.length; ++k) {
        const double now = clock + k * dt;
        const Input in = pilot(sim.s, dt);
        sim.step(in, c.sample(sim.s.pos.x, sim.s.pos.y), dt);
        truth.push_back(sim.s);
        if (const auto b = voice.step(sim.s, in, false); !b.empty()) net.send(b, now);
        for (const auto& b : net.arrived(now)) { them.receive(b.data(), b.size(), now); raw = Moment::unpack(b.data()).s.pos; }
        them.step(now, dt, &c);
        if (k < 240 || k % 2) continue;  // a frame is two steps
        const Vec3 at = naive ? raw : them.state().pos;
        const size_t then = size_t(std::max(0.0, them.seconds() * 120 - 1));
        if (then >= truth.size()) continue;
        if (!naive) { const double off = length(at - truth[then].pos); r.most = std::max(r.most, off); r.mean += off; }
        const Vec3 moved = at - last;
        if (n > 1) {
            const double fast = length(truth[then].vel) / 60;
            r.step = std::max(r.step, length(moved) / std::max(0.02, fast));  // against how far they went in that frame
            r.jerk = std::max(r.jerk, length(moved - lastStep));
        }
        lastStep = moved; last = at; ++n;
        r.guessed += them.guessing(); slow += k * dt - them.seconds();
    }
    r.mean /= std::max(1, n); r.guessed /= std::max(1, n); r.delay = slow / std::max(1, n);
    return r;
}

// A friend in a track lies in it, wherever the hill is, and a ghost of that ride lies on the snow.
static void inTracks() {
    const Course c(CourseId::BunnyHill);
    Moment m;
    m.s.pos = {60, 0, c.height(60, 0) - 0.3};
    m.s.rut = -0.3;
    const Moment got = Moment::unpack(m.pack().data());
    Moment live = got, ghost = got;
    live.settle(c, true);
    ghost.settle(c, false);
    CHECK(std::fabs(got.s.rut + 0.3) < 0.011 && std::fabs(got.s.pos.z - m.s.pos.z) < 0.006, "how deep a track is comes across: %.2f m", got.s.rut);
    CHECK(std::fabs(live.s.pos.z - m.s.pos.z) < 0.02 && std::fabs(ghost.s.pos.z - c.height(60, 0)) < 0.001, "a friend lies in the track, and a ghost on the snow");
    m.s.pos.z = -1200;
    m.s.rut = 0.12;
    CHECK(std::fabs(Moment::unpack(m.pack().data()).s.pos.z + 1200) < 0.006, "also far down a big mountain");
    bool kept = true;
    for (int board = 0; board < Boards::Count; ++board)
        for (double y : {-2900.0, -0.004, 0.0, 41.27, 2900.0}) {
            m.s.board = board; m.s.pos.y = y;
            const State back = Moment::unpack(m.pack().data()).s;
            kept = kept && back.board == board && std::fabs(back.pos.y - y) < 0.006;
        }
    CHECK(kept, "which board they ride comes across, on either side of the hill");
    static_assert(Boards::Count <= 4, "a fifth board needs more room in Moment");
    m.s.board = 0; m.s.pos.y = -41.27;
    const Moment::Bytes b = m.pack();
    CHECK((b[7] | b[8] << 8 | b[9] << 16) == (-4127 & 0xffffff), "and a ride from before there were any reads as the first board");
}

// A flip, told in packets: upside down it stays upside down, and between two packets it turns the short way.
static void inFlips() {
    double worst = 0, between = 0;
    const auto at = [](double turned, double yaw, uint32_t tick) {
        Moment m; m.tick = tick; m.s.airborne = true; m.s.pos = {120, -35.5, 8}; m.s.vel = {12, 0, 1};
        const Vec3 ahead{std::cos(yaw), std::sin(yaw), 0}, up{0, 0, 1};
        m.s.up = up * std::cos(turned) + ahead * std::sin(turned); m.s.heading = ahead * std::cos(turned) - up * std::sin(turned);
        return m;
    };
    const auto off = [](const State& a, const State& b) { return std::max(std::acos(std::min(1.0, dot(a.up, b.up))), std::acos(std::min(1.0, dot(a.heading, b.heading)))) * 57.3; };
    bool there = true;
    for (int i = 0; i < 72; ++i) {
        const Moment one = at(i * 0.0873, 0.4, 0), two = at(i * 0.0873 + 0.35, 0.4, 8), half = at(i * 0.0873 + 0.175, 0.4, 4);
        const Moment a = Moment::unpack(one.pack().data()), b = Moment::unpack(two.pack().data());
        worst = std::max(worst, off(a.s, one.s)); between = std::max(between, off(Moment::between(a, b, 4).s, half.s));
        there = there && std::fabs(a.s.pos.y + 35.5) < 0.01;
    }
    CHECK(worst < 13 && between < 13 && there, "a friend's flip is drawn within %.0f degrees, and %.0f between packets", worst, between);
}

int main() {
    inTracks();
    inFlips();
    FILE* f = std::fopen("BoardSim/data/mountain.bin", "rb");
    file.resize(1 << 25);
    file.resize(f ? std::fread(file.data(), 1, file.size(), f) : 0);
    if (f) std::fclose(f);
    theMountain().load(file.data(), file.size());

    std::printf("A friend seen through a connection:\n");
    const Course cross(CourseId::BoarderCross), park(CourseId::Park);
    for (const Weather& w : weathers) for (const Course* c : {&cross, &park}) {
        Seen all, plain;
        for (unsigned seed = 1; seed <= 12; ++seed) {
            const Seen a = watch(*c, w, seed, false), b = watch(*c, w, seed, true);
            all.most = std::max(all.most, a.most); all.mean += a.mean / 12; all.step = std::max(all.step, a.step); all.jerk = std::max(all.jerk, a.jerk); all.delay += a.delay / 12; all.guessed += a.guessed / 12;
            plain.jerk = std::max(plain.jerk, b.jerk);
        }
        std::printf("      %-11s %-13s drawn %3.0f ms late, off their line by %4.1f cm (most %3.0f), worst jolt in a frame %4.1f cm (%3.0f if drawn as it comes), guessed %.1f%%\n",
                    w.name, levels[c == &park ? 8 : 6].key, all.delay * 1000, all.mean * 100, all.most * 100, all.jerk * 100, plain.jerk * 100, all.guessed * 100);
        const bool bad = w.loss > 0.05;  // dropping off the side of a box is 0.18 m at once, for a friend too
        CHECK(all.jerk < (bad ? 0.20 : 0.17) && all.most < (bad ? 1.5 : 0.6), "%s stays smooth", w.name);
    }

    // Silence, then back.
    {
        Friend them;
        Voice v;
        State s;
        s.vel = {8, 0, 0};
        double now = 5, most = 0;
        Vec3 last;
        for (int k = 0; k < 120 * 20; ++k, now += dt) {
            s.pos.x += 8 * dt;
            const auto b = v.step(s, {}, false);
            const bool quiet = k > 600 && k < 660;
            if (!b.empty() && !quiet) them.receive(b.data(), b.size(), now);
            them.step(now, dt);
            if (k > 100) most = std::max(most, length(them.state().pos - last));
            last = them.state().pos;
        }
        CHECK(most < 0.15, "half a second of silence shows as a glide, %.2f m at most in a step", most);
        for (int k = 0; k < 120 * 6; ++k, now += dt) them.step(now, dt);
        CHECK(!them.here(), "a friend who is gone fades away");
        uint32_t luck = 9;
        for (int k = 0; k < 20000; ++k) { uint8_t b[64]; for (uint8_t& x : b) { luck = luck * 1664525u + 1013904223u; x = uint8_t(luck >> 24); } them.receive(b, k % 65, now += 0.01); them.step(now, 0.01); }
        CHECK(std::isfinite(them.state().pos.x + them.state().heading.x), "nonsense from the network does no harm");
    }

    // Four machines, each with its own mountain. One hosts, and one joins half way through.
    std::vector<int> lines;
    for (size_t i = 0; i < theMountain().trails.size(); ++i) if (!theMountain().trails[i].groomed) lines.push_back(int(i));
    for (const Weather& w : {weathers[1], weathers[3]}) {
        struct Machine {
            Mountain m;
            Tracks tracks;
            SharedSnow snow;
            std::unique_ptr<Player> me;
            std::unique_ptr<PretendNet> up, down;  // to and from the host
            bool in = true, asked = false;
            explicit Machine(uint8_t id) : snow(id) { m.load(file.data(), file.size()); }
        };
        std::vector<std::unique_ptr<Machine>> all;
        for (int i = 0; i < 4; ++i) {
            all.push_back(std::make_unique<Machine>(uint8_t(i)));
            Machine& a = *all.back();
            // Everybody rides some of the same lines, so the order matters.
            a.me = std::make_unique<Player>(a.m, std::vector<int>{lines[0], lines[size_t(i) % 2], lines[1]}, 0.3 * i - 0.4);
            a.up = std::make_unique<PretendNet>(w, 10u + unsigned(i));
            a.down = std::make_unique<PretendNet>(w, 20u + unsigned(i));
            a.in = i < 3;
        }
        // Each has marks of their own from before, and only the host's count.
        for (auto& a : all) { std::vector<Pass> old; for (int k = 0; k < 200; ++k) old.push_back({600 + k * 0.4, 20.0 * a->me->offset, 6, 0, 0.3, 0.1, 0.4}); a->tracks.press(a->m, old); }
        all[0]->snow.host = true;
        for (size_t i = 1; i < 4; ++i) all[i]->snow.join();
        std::vector<int> guests;           // who the host sends to, in the order they get their welcome
        std::vector<int> asking;
        const auto ask = [&](int i) { all[size_t(i)]->asked = true; asking.push_back(i); all[0]->snow.invite(); };
        ask(1); ask(2);
        double now = 0;
        int k = 0, under = 0;
        for (; k < 120 * 900; ++k) {
            now = k * dt;
            if (k == 120 * 60) { all[3]->in = true; ask(3); }
            bool busy = false;
            for (int i = 0; i < 4; ++i) {
                Machine& a = *all[size_t(i)];
                if (!a.in) continue;
                Player& p = *a.me;
                if (!p.over) {
                    if (p.step()) a.snow.finish(); else a.snow.note(p.sim.s);
                    busy = true;
                }
                if (i) for (const auto& b : a.down->arrived(now)) a.snow.receive(b);
                else for (size_t g = 1; g < 4; ++g) for (const auto& b : all[g]->up->arrived(now)) a.snow.receive(b);
                if (i) { for (const auto& b : a.snow.out) a.up->sendSurely(b, now); a.snow.out.clear(); }
                if (k % 2 == 0) {
                    const double before = a.m.hill(p.sim.s.pos.x, p.sim.s.pos.y);
                    a.snow.press(a.m, a.tracks, p.sim.s.pos, !p.over);
                    if (i == 0) {
                        for (int g : guests) for (const auto& b : a.snow.out) all[size_t(g)]->down->sendSurely(b, now);
                        a.snow.out.clear();
                        // Each welcome begins with the snow, and brings one more into the circle.
                        for (const auto& b : a.snow.welcome) { if (b[0] == 4) { guests.push_back(asking.front()); asking.erase(asking.begin()); } all[size_t(guests.back())]->down->sendSurely(b, now); }
                        a.snow.welcome.clear();
                    }
                    if (!p.over && a.snow.pressed() > 0 && k > 1200) under += std::fabs(a.m.hill(p.sim.s.pos.x, p.sim.s.pos.y) - before) > 0.003;
                }
                busy = busy || a.snow.waiting() || !a.up->quiet() || !a.down->quiet();
            }
            if (!busy && k > 120 * 70) break;
        }
        const auto snow = [&](int i) { return all[size_t(i)]->tracks.save(all[size_t(i)]->m); };
        const auto exact = [&](int i) {  // every cell to the last bit
            uint64_t h = 7;
            static const Wear::Tile untouched{};  // what a tile that was never made is worth
            const Wear& a = all[0]->m.wear; const Wear& b = all[size_t(i)]->m.wear;
            for (int64_t key : a.keys()) { const Wear::Tile* t = b.tile(key); if (std::memcmp(t ? t : &untouched, a.tile(key), sizeof *t)) ++h; }
            return h == 7;
        };
        long bytes = 0;
        for (auto& a : all) bytes += a->up->bytes;
        std::printf("      %s: %.0f s, %u things pressed in order, %zu KB of snow, riders sent %ld KB\n", w.name, now, all[0]->snow.pressed(), snow(0).size() / 1024, bytes / 1024);
        CHECK(all[0]->snow.pressed() == 15, "all twelve rides and three welcomes were pressed (%u)", all[0]->snow.pressed());
        for (int i = 1; i < 4; ++i) CHECK(digest(snow(i)) == digest(snow(0)) && exact(i), "machine %d has the host's snow to the last bit%s", i, i == 3 ? ", though it joined a minute late" : "");
        CHECK(under == 0, "nobody's ground moved under them");
    }
    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    return failed != 0;
}
