// Pushing along with the back foot when the ride has run out of speed: when it starts and when it must not, that it
// gets somebody out of a dip, up a gentle rise and round a tree, and that nobody falls when the foot is back in.
//   BoardSim/check.sh push [list]
#include "../core/Courses.h"
#include "../core/Helper.h"
#include "../core/Lost.h"
#include "../core/Mountain.h"
#include "../core/Replay.h"
#include "../core/RideLog.h"
#include "../core/RiderPose.h"
#include "../core/StickLean.h"
#include "../core/Trials.h"
#include <cstdio>
#include <fstream>
#include <functional>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static const double DT = 1.0 / 120;

// A hill given by its height, downhill along x, and trunks on it.
struct Slope {
    std::function<double(double, double)> top;
    Surface snow = surfaces::groomed;
    std::vector<Vec3> trunks;  // x, y, radius
    const Ground& resting(const Ground& g, const State&) const { return g; }  // see Course::resting
    Ground beneath(const Vec3& at) const {
        const double e = 1e-5;  // never across the edge of a ledge
        Ground g;
        g.point = {at.x, at.y, top(at.x, at.y)};
        const Vec3 n{-(top(at.x + e, at.y) - top(at.x - e, at.y)) / (2 * e), -(top(at.x, at.y + e) - top(at.x, at.y - e)) / (2 * e), 1};
        g.normal = n * (1 / length(n));
        g.surface = snow;
        return g;
    }
    double rise(const Vec3& at, const Vec3& n) const {
        for (const Vec3& t : trunks) if (std::hypot(at.x - t.x, at.y - t.y) < t.z) return 5;
        return dot(Vec3{at.x, at.y, top(at.x, at.y)} - at, n);
    }
};
static Slope even(double degrees, double sideways = 0) {
    const double a = std::tan(degrees * 0.0174533), b = std::tan(sideways * 0.0174533);
    return {[a, b](double x, double y) { return -a * x - b * y; }, surfaces::groomed, {}};
}

struct Rider {
    Slope hill;
    BoardSim sim;
    StickLean stick;
    Helper helper;
    double fastest = 0, began = -1, time = 0, climbed = 0;
    int ins = 0;       // times the foot went back in
    double yawMost = 0;

    // Standing or gliding there, with the board and the ride `turned` and `going` from straight down the hill.
    Rider(const Slope& h, double speed = 0, double turned = 0, double going = 0, double x = 0) : hill(h) {
        const Ground g = hill.beneath({x, 0, 0});
        const Vec3 nose = onPlane({std::cos(turned), std::sin(turned), 0}, g.normal);
        sim.reset(g.point, nose, 0);
        sim.s.up = g.normal;
        sim.s.vel = onPlane({std::cos(going), std::sin(going), 0}, g.normal) * speed;
        stick.reset({std::cos(going), std::sin(going), 0});
    }
    void step(const Input& hands) {
        const Ground g = hill.beneath(sim.s.pos);
        const bool walked = sim.s.walks();
        sim.tune.assist = Helper::assistOf(helper.level);
        const Input in = helper.help(hands, stick.aim(hands, sim.s, 0.185, DT), sim.s, g, sim.tune, DT);
        sim.step(in, g, hill, DT);
        time += DT;
        if (sim.s.walks() && began < 0) began = time;
        if (sim.s.walks()) fastest = std::max(fastest, length(sim.s.vel)), yawMost = std::max(yawMost, std::fabs(sim.s.yawRate));
        ins += walked && !sim.s.walks();
    }
    void run(double seconds, const Input& hands) { for (int i = 0; i < seconds * 120; ++i) step(hands); }
    bool up() const { return sim.s.fall == Fall::None; }
};
static Input push(double right = 0, double ahead = 1) { Input in; in.lean = right; in.fore = ahead; return in; }

int main(int argc, char**) {
    const bool list = argc > 1;
    // ---------- when it starts ----------
    {
        Rider r(even(0));
        r.run(6, push());
        CHECK(r.sim.s.pushes && r.began < 0.5 && r.sim.s.pos.x > 9 && r.fastest > 2.4 && r.fastest < 3.9, "on the flat: the foot is out after %.2f s, 6 s take them %.1f m, up to %.1f m/s", r.began, r.sim.s.pos.x, r.fastest);
        const double x = r.sim.s.pos.x;
        r.run(12, {});
        CHECK(r.sim.s.pushes && length(r.sim.s.vel) < 0.05 && r.up(), "stick let go: they glide %.1f m on and stand there", r.sim.s.pos.x - x);
    }
    for (int k = 0; k < 7; ++k) {
        static const char* const what[] = {"standing on the flat with no hands", "standing on the flat with the stick pulled back", "standing on the flat leaning to one side",
                                           "stopped across a 10 degree hill on the heels", "the same, pushing the stick forward", "side-slipping slowly down 14 degrees, stick forward", "gliding along the flat at 3 m/s with the stick forward, for 1 s"};
        Rider r = k < 3 ? Rider(even(0)) : k == 6 ? Rider(even(0), 3) : Rider(even(k == 5 ? 14 : 10), k == 5 ? 0.4 : 0, 1.5708);
        Input in = k == 1 ? push(0, -1) : k == 2 ? push(1, 0) : k == 4 || k == 5 || k == 6 ? push() : Input{};
        if (k >= 3 && k <= 5) in.left = k == 5 ? 0.32 : 0.6;  // the uphill edge, facing right across the hill: down is to the rider's left when the nose points right
        if (k >= 3 && k <= 5) std::swap(in.left, in.right);
        if (k >= 3 && k <= 5) std::swap(in.left, in.right);
        r.run(k == 6 ? 1 : 4, in);
        CHECK(r.began < 0, "%s: nobody takes a foot out", what[k]);
    }
    {
        Trials t;
        Rider r(even(0));
        t.on[Trials::Push] = false;
        t.ride(r.sim.tune);
        r.run(3, push());
        CHECK(r.began < 0, "and with the switch off nobody ever does");
    }
    // ---------- which way ----------
    for (double turned : {0.0, 1.57, -1.57, 3.1}) {
        Rider r(even(0), 0, turned);
        r.run(5, push());
        const double off = std::atan2(r.sim.s.heading.y, r.sim.s.heading.x);
        CHECK(std::fabs(off) < 0.1 && r.sim.s.pos.x > 5 && r.yawMost < 3.2 && r.sim.s.travel == 1, "board lying %.0f degrees round: it comes round nose first and they get %.1f m ahead", turned * 57.3, r.sim.s.pos.x);
    }
    for (double side : {1.0, -1.0}) {
        Rider r(even(0));
        r.run(3, push());
        double turned = 0, was = std::atan2(r.sim.s.heading.y, r.sim.s.heading.x);
        for (int i = 0; i < 240; ++i) { r.step(push(side, 0.6)); const double now = std::atan2(r.sim.s.heading.y, r.sim.s.heading.x); turned += std::remainder(now - was, 6.283185); was = now; }
        CHECK(turned * side > 0.8 && turned * side < 6, "stick to the %s: 2 s turn them %.0f degrees", side > 0 ? "right" : "left", turned * 57.3);
    }
    // ---------- how far up ----------
    for (double degrees : {3.0, 6.0, 9.0, 12.0, 20.0}) {
        const double t = std::tan(degrees * 0.0174533);
        Rider r({[t](double x, double) { const double d = std::max(0.0, x - 4); return d < 2 ? t * d * d / 4 : t * (d - 1); }, surfaces::groomed, {}});
        r.run(12, push());
        CHECK(r.up() && r.sim.s.walks() && r.sim.s.pos.x > (degrees < 10 ? 12 : 8), "from the flat up %.0f degrees: %.1f m in 12 s", degrees, r.sim.s.pos.x);
    }
    // ---------- back onto the board ----------
    int rides = 0, stood = 0, once = 0;
    for (int level = 0; level < Helper::LevelCount; ++level)
        for (double degrees : {5.0, 8.0, 12.0, 18.0, 25.0})
            for (double turned : {0.0, 1.57, 3.1})
                for (int hands = 0; hands < 6; ++hands) {
                    const double t = std::tan(degrees * 0.0174533);
                    Slope h{[t](double x, double) { const double d = std::max(0.0, x - 8), bend = 6; return -(d < bend ? t * d * d / (2 * bend) : t * (d - bend / 2)); }, surfaces::groomed, {}};
                    Rider r(h, 0, turned);
                    r.helper.level = level;
                    double left = -1;
                    for (int i = 0; i < 120 * 14 && left < 3; ++i) {
                        // Held as it was, let go, to either side, or hard onto an edge by mistake while it was still a push.
                        const bool over = r.sim.s.pos.x > 7 && !r.sim.s.pushes;
                        Input in = push(over ? hands == 2 ? 0.7 : hands == 3 ? -0.7 : 0 : 0, over && hands == 1 ? 0.6 : 1);
                        if (left >= 0 && hands >= 4) in = {};
                        if (r.sim.s.walks() && hands == 5) in.left = 1, in.twist = 1;
                        r.step(in);
                        if (r.ins) left = left < 0 ? 0 : left + DT;
                    }
                    ++rides;
                    const bool good = r.up() && r.ins >= 1 && length(r.sim.s.vel) > 2;
                    stood += good; once += r.ins == 1;
                    if (!good && list) std::printf("      level %d, %.0f degrees, turned %.2f, hands %d: fall %d, foot in %d times, x %.1f, %.1f m/s, left %.2f\n", level, degrees, turned, hands, int(r.sim.s.fall), r.ins, r.sim.s.pos.x, length(r.sim.s.vel), left);
                }
    CHECK(stood == rides && once == rides, "over the edge of a flat onto 5 to 25 degrees: %d of %d ride on for 3 s, %d with the foot in once", stood, rides, once);
    // ---------- places people get stuck in ----------
    {
        Slope dip{[](double x, double) { return -0.12 * x + 1.1 * std::exp(-(x - 40) * (x - 40) / 60) - 0.8 * std::exp(-(x - 28) * (x - 28) / 40); }, surfaces::groomed, {}};
        Rider r(dip, 0, 0, 0, 27);
        double falls = 0;
        for (int i = 0; i < 120 * 40 && r.sim.s.pos.x < 60; ++i) { r.step(push()); falls += !r.up(); }
        CHECK(r.sim.s.pos.x >= 60 && falls == 0, "out of a dip and over the lip behind it: at %.0f m after %.0f s", r.sim.s.pos.x, r.time);
    }
    {
        Slope deep = even(3);
        deep.snow = surfaces::deep;
        Rider r(deep);
        r.run(8, push());
        CHECK(r.sim.s.pushes && r.sim.s.pos.x > 9 && r.sim.s.sink > 0.15, "in deep snow on 3 degrees, which holds a board: %.1f m in 8 s", r.sim.s.pos.x);
    }
    {
        Slope tree = even(0);
        tree.trunks = {{6, 0, 0.3}};
        Rider r(tree);
        r.run(8, push());
        CHECK(r.up() && r.sim.s.pos.x > 4 && r.sim.s.pos.x < 5.3, "into a trunk: they stop %.2f m short of it, on their feet", 5.7 - r.sim.s.pos.x);
        r.run(1.2, push(1, 0));
        r.run(4, push());
        CHECK(r.up() && std::hypot(r.sim.s.pos.x - 6, r.sim.s.pos.y) > 3, "and then away from it to the side");
    }
    {
        Slope ledge{[](double x, double) { return x < 5 ? 0.0 : -1.5 - 0.2 * (x - 5); }, surfaces::groomed, {}};
        Rider r(ledge);
        r.run(8, push());
        CHECK(r.up() && r.sim.s.pos.x > 8, "off a ledge 1.5 m high: strapped in on the way down, and on they ride");
    }
    // On every level, somebody who came to rest where the hill won't start them again gets going, whether on the run or beside it.
    for (int id = 0; id < courseCount; ++id) {
        const Course c{CourseId(id)};
        const char* name = "?";
        for (const Level& l : levels) if (int(l.id) == id) name = l.name;
        if (c.mountain || !c.paths.empty()) continue;
        int stuck = 0, out = 0, fell = 0, soon = 0, again = 0;
        double longest = 0;
        std::string where;
        for (double x = 20; x < c.length - 30; x += 5)
            for (double aside : {0.0, 0.6, -0.6, 1.3, -1.3}) {
                const double y = c.trackCentre(x) + aside * c.trackHalf(x);
                // Right at the lip of a gap the way on is into it, and then they start again above it.
                if (std::any_of(c.notches().begin(), c.notches().end(), [&](const Notch& n) { return x > n.x - 1.5 && x < n.x + 0.5; })) continue;
                BoardSim sim;
                const Ground at = c.sample(x, y);
                const Vec3 pull = onPlane(at.down, at.normal);
                if (length(pull) > sim.resists(at.surface) + 0.02 || c.rise(at.point, at.normal) > 0.2 || at.surface.hold <= 0) continue;
                bool clear = true;  // nobody comes to rest inside a trunk
                for (int k = 0; k < 8; ++k) for (double r : {0.3, 0.7, 1.0}) clear = clear && c.rise(at.point + Vec3{std::cos(k * 0.785), std::sin(k * 0.785), 0} * r, at.normal) < 0.2;
                if (!clear) continue;
                ++stuck;
                sim.reset(at.point, onPlane({0, 1, 0}, at.normal), 0);
                StickLean stick;
                stick.reset({1, 0, 0});
                double t = 0, best = x, since = 0, side = 0, rode = 0;
                bool walked = false, taken = false;
                Lost lost;  // whoever pushes on into a gap is taken out of it and starts again above, as in the game
                for (; t < 60 && !taken && sim.s.pos.x < x + 25 && sim.s.fall == Fall::None && !(sim.s.pos.x > x + 2 && !sim.s.walks() && length(sim.s.vel) > 3); t += DT) {
                    // Toward the middle of the run a little further on, and round whatever they come up against.
                    const double ahead = sim.s.pos.x + 8;
                    const Vec3 to{8, c.trackCentre(ahead) - sim.s.pos.y, 0};
                    if (sim.s.pos.x > best + 0.3) best = sim.s.pos.x, since = t, side = 0;
                    if (t - since > 3 && side == 0) side = std::fmod(t, 2) < 1 ? 1 : -1;
                    if (t - since > 6) side = -side, since = t - 3;
                    Input in = push();
                    in = stick.aim(in, sim.s, 0, DT);
                    if (length(in.toward) > 0) { const Vec3 w = side == 0 ? to : Vec3{0.2, side, 0}; in.toward = w * (1 / length(w)); }
                    if (!sim.s.walks()) in.lean = in.fore = 0;
                    sim.step(in, c.beneath(sim.s.pos), c, DT);
                    taken = lost.step(sim.s, c, DT);
                    walked = walked || sim.s.walks();
                    rode = sim.s.walks() ? 0 : rode + DT;
                }
                fell += sim.s.fall != Fall::None; soon += walked && sim.s.fall != Fall::None && rode < 1;
                const bool free = sim.s.fall == Fall::None && t < 60;
                out += free;
                again += taken;
                longest = std::max(longest, free ? t : 0);
                if (!free && where.size() < 160) { char b[60]; std::snprintf(b, sizeof b, " (%.0f, %.0f: %s)", x, y, sim.s.fall != Fall::None ? sim.s.fall == Fall::Collided ? "hit" : "fell" : "stuck"); where += b; }
            }
        if (stuck) CHECK(out + fell == stuck && soon == 0 && out >= 0.85 * stuck, "%s: %d places hold a board, from %d of them they get going, %.0f s at most, %d ride into something with no hands on it, %d within a second of clipping in, %d go into a gap and start again%s", name, stuck, out, longest, fell, soon, again, where.c_str());
    }
    // ---------- a bump ----------
    for (double speed : {2.0, 3.0, 5.0, 8.0}) for (int way : {1, -1}) {
        Slope h = even(0);
        h.trunks = {{4.0 * way, 0, 0.3}};
        Rider r(h, speed * way);
        double before = 0;
        for (int i = 0; i < 120 * 6 && r.up() && std::fabs(r.sim.s.pos.x) < 4 - 0.35 - r.sim.tune.noseReach; ++i) before = length(r.sim.s.vel), r.step({});
        r.run(0.5, {});
        CHECK(r.up() == (before < r.sim.tune.bumpSpeed), "%s into a trunk at %.1f m/s: %s", way > 0 ? "nose first" : "backwards", before, r.up() ? "it only stops them" : "they go down");
    }
    // ---------- out of the wells on the mountain ----------
    {
        std::ifstream f("BoardSim/data/mountain.bin", std::ios::binary);
        const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), {});
        Mountain& m = theMountain();
        CHECK(m.load(bytes.data(), bytes.size()), "the mountain loads");
        std::vector<Tree> wells;
        for (int i = 10; i < 180; ++i) for (int j = -60; j < 60; ++j) for (const Tree& t : m.treesIn(i, j)) if (m.shapes.at(double(t.x), double(t.y)) < -0.35) wells.push_back(t);
        int tried = 0, out = 0, hurt = 0, back = 0, twice = 0;
        double longest = 0;
        for (size_t i = 7; i < wells.size(); i += std::max<size_t>(1, wells.size() / 60)) for (int side = 0; side < 4; ++side) {
            const Vec3 tree{double(wells[i].x), double(wells[i].y), 0};
            const double gx = m.bare(tree.x - 3, tree.y) - m.bare(tree.x + 3, tree.y), gy = m.bare(tree.x, tree.y - 3) - m.bare(tree.x, tree.y + 3), l = std::hypot(gx, gy);
            const double a = std::atan2(gy, gx) + (side - 1.5) * 0.7, r = m.half(wells[i]) + 0.6;  // on the downhill half, where the way out is up the well's side
            const Vec3 away{std::cos(a), std::sin(a), 0};
            const Ground g = m.sample(tree.x + away.x * r, tree.y + away.y * r);
            BoardSim sim;
            sim.reset(g.point, onPlane({-away.y, away.x, 0}, g.normal), 0);
            sim.s.up = g.normal;
            StickLean stick;
            stick.reset(away * -1);  // the camera still faces the trunk
            Helper helper;
            double t = 0, best = 0, since = 0, turn = 0;
            bool walked = false;
            int ins = 0;
            for (; t < 25 && sim.s.fall == Fall::None && std::hypot(sim.s.pos.x - tree.x, sim.s.pos.y - tree.y) < 5; t += DT) {
                const double from = std::hypot(sim.s.pos.x - tree.x, sim.s.pos.y - tree.y);
                if (from > best + 0.2) best = from, since = t, turn = 0;
                if (t - since > 2.5) turn = turn > 0 ? -1.3 : 1.3, since = t - 0.5;  // round whatever is in the way
                const bool onBoard = ins > 0 && !sim.s.walks();
                const Vec3 to = onBoard ? Vec3{gx / l, gy / l, 0} : Vec3{std::cos(a + turn), std::sin(a + turn), 0};
                const Ground here = m.sample(sim.s.pos.x, sim.s.pos.y);
                const Vec3 up = StickLean(stick).aim(push(), sim.s, 0, 0).toward, over = StickLean(stick).aim(push(1, 0), sim.s, 0, 0).toward;
                const Input hands = push(dot(over, to), dot(up, to));
                sim.tune.assist = Helper::assistOf(helper.level);
                const Input in = helper.help(hands, stick.aim(hands, sim.s, 0.185, DT), sim.s, here, sim.tune, DT);
                const bool was = sim.s.walks();
                sim.step(in, here, m, DT);
                walked = walked || sim.s.walks();
                ins += was && !sim.s.walks();
                back += sim.s.walks() && sim.s.foot >= 1 && dot(sim.s.vel, sim.s.heading) < -0.01;
            }
            if (!walked) continue;  // the hill took them along by itself
            ++tried;
            out += sim.s.fall == Fall::None && t < 25;
            hurt += sim.s.fall != Fall::None;
            twice += ins > 1;
            longest = std::max(longest, t);
        }
        CHECK(tried > 100 && out >= 0.97 * tried && hurt <= 0.02 * tried && back == 0 && twice <= 0.03 * tried,
              "%d riders stuck in tree wells: %d get out, within %.0f s, %d fall on the way, %d strap in too soon and have to push again, none slides back", tried, out, longest, hurt, twice);
    }
    // ---------- and on through the deep snow below ----------
    {
        const Mountain& m = theMountain();
        for (const bool holds : {true, false}) {
            int rode = 0, over = 0;
            for (int i = 10; i < 180; ++i) for (int j = -60; j < 60; ++j) for (const Tree& tree : m.treesIn(i, j)) {
                const double x = double(tree.x), y = double(tree.y);
                if (m.shapes.at(x, y) > -0.35 || m.treesNear(x, y, 9) > 1.5) continue;
                const double gx = m.bare(x - 3, y) - m.bare(x + 3, y), gy = m.bare(x, y - 3) - m.bare(x, y + 3), l = std::hypot(gx, gy), r = m.half(tree) + 0.6;
                bool clear = l > 0.7 && l < 2.7;
                for (double d = 5; d < 30; d += 3) clear = clear && m.treesNear(x + gx / l * d, y + gy / l * d, 3.5) < 0.5;
                if (!clear) continue;
                const Ground g = m.sample(x + gx / l * r, y + gy / l * r);
                BoardSim sim;
                sim.reset(g.point, onPlane({gx, gy, 0}, g.normal), 0);
                sim.s.up = g.normal;
                StickLean stick;
                stick.reset({gx, gy, 0});
                Helper helper;
                double since = -1;
                for (double t = 0; t < 25 && since < 4 && sim.s.fall == Fall::None; t += DT) {
                    const Ground here = m.sample(sim.s.pos.x, sim.s.pos.y);
                    const Input hands = push(0, holds || since < 0 ? 1 : 0);
                    sim.tune.assist = Helper::assistOf(helper.level);
                    const bool was = sim.s.walks();
                    sim.step(helper.help(hands, stick.aim(hands, sim.s, 0.185, DT), sim.s, here, sim.tune, DT), here, m, DT);
                    if (since >= 0 || (was && !sim.s.walks())) since = std::max(since, 0.0) + DT;
                }
                rode += since >= 0; over += since >= 0 && sim.s.fall == Fall::OverNose;
            }
            CHECK(rode > 200 && over * 200 <= rode, "%d ride on into deep snow with the stick %s: %d go over the nose in the first 4 s", rode, holds ? "still held forward" : "let go", over);
        }
    }
    // ---------- how it looks ----------
    for (bool goofy : {false, true}) {
        using namespace rider;
        Slope h{[](double x, double) { const double d = std::max(0.0, x - 12); return -0.25 * (d < 6 ? d * d / 12 : d - 3); }, surfaces::groomed, {}};
        Rider r(h);
        Animator body(goofy);
        const Bone back = goofy ? FootL : FootR, front = goofy ? FootR : FootL, empty = goofy ? BindingL : BindingR, hand = goofy ? HandL : HandR;
        const double toes = goofy ? -1 : 1;  // the toe edge is on this side of the board
        double reached = 9, strays = 0, planted = -9, before = -9, behind = 9, leaps = 0, swaps = 0, slides = 0;
        bool under = false;
        Vec3 was, foot, spot;
        for (int i = 0; i < 60 * 9; ++i) {
            for (int k = 0; k < 2; ++k) r.step(push(0, r.sim.s.pos.x > 14 ? 0 : 1));
            body.update(r.sim.s, {}, r.sim.tune, 1.0 / 60);
            const auto at = [&](Bone b) { return body.pose[size_t(b)].pos; };
            const State& s = r.sim.s;
            const double part = s.strides - std::floor(s.strides);
            if (s.pushes && s.foot < 0.6) reached = std::min(reached, length(at(hand) - at(empty)));
            strays = std::max({strays, length(at(front) - at(front == FootL ? BindingL : BindingR)), std::fabs(length(at(empty) - at(Board)) - length(at(front) - at(Board)))});
            if (s.foot >= 1 && s.pushes && part < 0.38) {
                planted = std::max(planted, at(back).y * toes < 0.2 ? 1.0 : -1.0);
                before = std::max(before, at(back).x); behind = std::min(behind, at(back).x);
                const Vec3 world = s.pos + s.heading * at(back).x;
                if (part > 0.03 && length(spot) > 0) slides = std::max(slides, std::fabs(dot(world - spot, s.heading)));
                spot = part > 0.03 ? world : Vec3{};
            } else spot = {};
            if (i > 30) leaps = std::max(leaps, length(at(Pelvis) - was)), swaps = std::max(swaps, length(at(back) - foot));
            was = at(Pelvis); foot = at(back);
            for (Bone b : {FootL, FootR, CalfL, CalfR, HandL, HandR}) under = under || at(b).z < -0.02;
        }
        const double left = length(body.pose[back].pos - body.pose[empty].pos);
        if (list) std::printf("      hand %.2f m from the binding, bindings stray %.3f, foot %.2f to %.2f m along the board, slides %.3f a frame, hips %.3f and foot %.3f a frame at most, %.3f left at the end\n", reached, strays, before, behind, slides, leaps, swaps, left);
        CHECK(reached < 0.2 && strays < 0.03 && planted < 0 && before > 0 && behind < -0.3 && slides < 0.03 && leaps < 0.06 && swaps < 0.16 && !under && left < 0.001 && r.ins == 1 && r.up(),
              "%s: the hand goes to the back binding, which stays on the board, and the foot in front of the toe edge", goofy ? "goofy" : "regular");
    }
    // ---------- kept and sent ----------
    {
        Rider r(even(0));
        RideLog log;
        double worst = 0;
        bool told = true;
        Moment last;
        for (int i = 0; i < 480; ++i) {
            r.step(push());
            log.note(r.sim.s, {}, 0);
            Moment m;
            m.tick = uint32_t(i); m.s = r.sim.s;
            const Moment got = Moment::unpack(m.pack().data());
            told = told && got.s.pushes == r.sim.s.pushes && got.s.walks() == r.sim.s.walks() && !got.s.rising && got.s.strain == 0 && got.s.skid == 0;
            worst = std::max({worst, std::fabs(got.s.foot - r.sim.s.foot), std::fabs(std::remainder(got.s.strides - r.sim.s.strides, 1))});
            if (i % 8 == 0) {
                if (i) { const Moment mid = Moment::between(last, got, i - 4.0); const double off = std::fabs(std::remainder(mid.s.strides - log.at((i - 4) * DT).s.strides, 1)); if (got.s.foot >= 1 && last.s.foot >= 1) worst = std::max(worst, off - 0.02); }
                last = got;
            }
        }
        CHECK(told && worst < 0.03, "a friend sees the same foot, off by %.3f at most", worst);
        const RideLog::Now n = log.at(3);
        CHECK(n.s.pushes && n.s.strides > 1, "and a kept ride has it too");
    }
    std::printf("%s\n", failed ? "FAILED" : "all good");
    return failed != 0;
}
