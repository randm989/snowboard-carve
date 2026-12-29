// Powder pillows (Layout::pillows): that it takes leaning right back to get over one, that nothing but how deep the powder lies on it
// makes that so, and that whoever does can ride down through the stack on Bottomless, from one to the next.
//   test_pillows map   the stack from above, as a table of x, how far off the line, height and depth
#include "Courses.h"
#include <cstdio>
#include <cstring>
using namespace board;

static const double DT = 1.0 / 120;
static int failed = 0;
#define CHECK(ok, ...) do { const bool good = (ok); std::printf(good ? "ok    " : "FAIL  "); std::printf(__VA_ARGS__); std::puts(""); failed += !good; } while (0)
static double clamp(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }

struct Ridden { Fall fall; double x, slowest, low, over; };
// Straight down with a flat board, keeping balance from side to side. Over deep powder the stick is back by `back`, elsewhere a little.
static Ridden ride(const Course& c, double x, double y, double speed, double back, double to) {
    BoardSim b;
    const Ground g = c.sample(x, y);
    b.reset(g.point, onPlane({1, 0, 0}, g.normal), speed);
    Input in;
    Ridden r{Fall::None, x, speed, 0, 0};
    for (int i = 0; i < 4000 && b.s.fall == Fall::None && b.s.pos.x < to; ++i) {
        const Vec3 p = b.s.pos;
        const bool on = c.snowAt(p.x, p.y).depth > 0.7, soon = c.snowAt(p.x + 3, p.y).depth > 0.7;
        in.fore += clamp((on || soon ? -back : 0) - in.fore, -4 * DT, 4 * DT);  // as quick as a thumb
        in.lean = clamp(b.s.balancedLean * b.s.travel / 0.9, -1, 1);
        b.step(in, c.sample(p.x, p.y), c, DT);
        r.slowest = std::min(r.slowest, length(b.s.vel));
        r.low = std::max(r.low, b.s.sink);
        r.over += on * DT;
    }
    r.fall = b.s.fall;
    r.x = b.s.pos.x;
    return r;
}
static Course hill(double snow) {
    Layout l;
    l.length = 300;
    l.pitch = {{0, 31}, {300, 31}};
    l.line = {{0, 0}, {300, 0}};
    l.half = {{0, 20}, {300, 20}};
    l.snow = surfaces::medium;
    l.pillows.push_back({60, 0, 1.9, 5.5, 2.8, snow, 0});
    return Course(CourseId::DeepWoods, l, 1);
}

int main(int argc, char** argv) {
    const Course woods(CourseId::DeepWoods);
    if (argc > 1 && !std::strcmp(argv[1], "map")) {
        for (double x = 570; x < 680; x += 0.5) for (double off = -20; off <= 20; off += 0.5) { const double y = woods.trackCentre(x) + off; std::printf("%.1f %.1f %.2f %.2f\n", x, off, woods.bare(x, y), woods.snowAt(x, y).depth); }
        return 0;
    }
    const Course deep = hill(1.3), bare = hill(0);
    int centred = 0, sat = 0, firm = 0, nose = 0;
    double least = 9, most = 0;
    for (int k = 0; k < 20; ++k) {
        const double v = 6 + 0.25 * k, y = 0.1 * (k % 7 - 3);
        const Ridden a = ride(deep, 50, y, v, 0, 85), b = ride(deep, 50, y, v, 0.65, 85), c = ride(bare, 50, y, v, 0, 85);
        centred += a.fall == Fall::None;
        nose += a.fall == Fall::OverNose;
        sat += b.fall == Fall::None;
        firm += c.fall == Fall::None;
        least = std::min(least, b.over);
        most = std::max(most, b.over);
    }
    CHECK(centred == 0 && nose >= 18, "standing in the middle of the board, %d of 20 get over a pillow and %d go over the nose", centred, nose);
    CHECK(sat >= 18, "sitting well back, %d of 20 do", sat);
    CHECK(firm >= 18, "with no more snow on the boulder than around it, %d of 20 do without sitting back", firm);
    CHECK(least > 0.3 && most < 1.6, "it is over in %.1f to %.1f s", least, most);

    int through = 0, blind = 0, all = 0;
    double pillows = 0;
    for (double off = 4; off <= 13; off += 0.5) for (double v : {5.0, 7.0, 9.0}) {
        const Ridden b = ride(woods, 570, woods.trackCentre(570) + off, v, 0.65, 672), a = ride(woods, 570, woods.trackCentre(570) + off, v, 0, 672);
        ++all;
        through += b.fall == Fall::None;
        blind += a.fall == Fall::None;
        pillows += b.over;
        if (argc > 1) std::printf("      off %4.1f at %.0f: fall %d at %.0f, %.1f s in the deep, slowest %.1f\n", off, v, int(b.fall), b.x, b.over, b.slowest);
    }
    CHECK(through >= 0.4 * all, "down through the stack on Bottomless without steering: %d of %d sitting back, %d standing in the middle", through, all, blind);
    CHECK(blind <= all / 10, "nobody gets through it standing in the middle");
    std::printf("%d failed\n", failed);
    return failed ? 1 : 0;
}
