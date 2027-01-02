// The black run off the peak over the bowl (core/Peak.h). Run from the repository root: it reads BoardSim/data/mountain.bin.
//   test_peak [file]     another mountain
#include "Courses.h"
#include "Slipper.h"
#include "TrailMap.h"
#include <cstdio>
#include <thread>
using namespace board;

static const double DT = 1.0 / 120;
static int failed = 0;
#define CHECK(c, ...) do { const bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static const char* falls[] = {"stuck", "washed out", "over-edged", "caught an edge", "crumpled", "hit something", "went over the nose"};

// The run as a course would have it: x down the face and y to its right.
struct Face {
    const Mountain& m;
    std::vector<double> middle;  // for every metre down
    explicit Face(const Mountain& mountain, const Trail& t) : m(mountain) {
        for (const Trail::Point& p : t.points) { const double u = peak::uOf(p.x, p.y), v = peak::vOf(p.x, p.y); while (double(middle.size()) <= u) middle.push_back(v); }
    }
    double length() const { return double(middle.size()) - 1; }
    double trackCentre(double u) const { return middle[size_t(std::max(0.0, std::min(length(), u)))]; }
    double pitchAt(double u) const { const double v = trackCentre(u); return std::atan((m.broad(peak::xAt(u - 4, v), peak::yAt(u - 4, v)) - m.broad(peak::xAt(u + 4, v), peak::yAt(u + 4, v))) / 8) * 57.29578; }
    Surface surfaceAt(double u, double v) const { return m.surfaceAt(peak::xAt(u, v), peak::yAt(u, v)); }
    static Vec3 turned(const Vec3& a) { return {(a.x + a.y) * peak::c, (a.y - a.x) * peak::c, a.z}; }
    static State seen(State s) {
        const Vec3 at = s.pos;
        s.vel = turned(s.vel); s.heading = turned(s.heading); s.up = turned(s.up);
        s.pos = {peak::uOf(at.x, at.y), peak::vOf(at.x, at.y), at.z};
        return s;
    }
};

struct Run { double u = 0, v = 0, t = 0, top = 0, air = 0; Fall fall = Fall::None; bool done = false; };

static Run careful(const Face& c, unsigned k) {
    unsigned n = k * 2654435761u + 5u;
    const auto vary = [&] { n = n * 1664525u + 1013904223u; return double(n >> 8) / 8388608.0 - 1; };
    vary();
    const double side = k % 2 ? -1 : 1, u0 = 8, v0 = c.trackCentre(u0) + 2 * vary();
    Slipper<Face> rider{c, side, 3.1 + 0.6 * vary(), 0.55 + 0.1 * vary(), 0.4 + 0.2 * vary(), size_t(24 + 6 * vary()), n, 11.5, {}, {}};
    BoardSim b;
    const Ground g = c.m.sample(peak::xAt(u0, v0), peak::yAt(u0, v0));
    b.reset(g.point, onPlane({peak::c * (0.9 - side), peak::c * (0.9 + side), 0}, g.normal), 1.5);
    Run r;
    for (; r.t < 400 && b.s.fall == Fall::None; r.t += DT) {
        const State s = Face::seen(b.s);
        r.u = s.pos.x; r.v = s.pos.y;
        if (r.u > c.length() - 4) { r.done = true; break; }
        b.step(rider(s), c.m.sample(b.s.pos.x, b.s.pos.y), c.m, DT);
        r.top = std::max(r.top, length(b.s.vel));
        r.air += b.s.airborne ? DT : 0;
    }
    r.fall = b.s.fall;
    return r;
}

// Straight down from one spot, keeping only its balance and never an edge.
static Run straight(const Face& c, double u, double v, double speed, double until) {
    BoardSim b;
    const Ground g = c.m.sample(peak::xAt(u, v), peak::yAt(u, v));
    b.reset(g.point, onPlane({peak::c, peak::c, 0}, g.normal), speed);
    Run r;
    for (; r.t < 60 && b.s.fall == Fall::None && r.u < until; r.t += DT) {
        Input in;
        in.lean = std::max(-1.0, std::min(1.0, b.s.balancedLean * b.s.travel / 0.9));
        in.fore = foreFor(b.s, c.m.surfaceAt(b.s.pos.x, b.s.pos.y));
        b.step(in, c.m.sample(b.s.pos.x, b.s.pos.y), c.m, DT);
        r.u = peak::uOf(b.s.pos.x, b.s.pos.y); r.v = peak::vOf(b.s.pos.x, b.s.pos.y);
        r.top = std::max(r.top, length(b.s.vel));
        r.air += b.s.airborne ? DT : 0;
    }
    r.fall = b.s.fall;
    r.done = r.fall == Fall::None && r.u >= until;
    return r;
}

int main(int argc, char** argv) {
    std::vector<uint8_t> data(1 << 25);
    FILE* f = std::fopen(argc > 1 ? argv[1] : "BoardSim/data/mountain.bin", "rb");
    data.resize(f ? std::fread(data.data(), 1, data.size(), f) : 0);
    if (f) std::fclose(f);
    Mountain& m = theMountain();
    if (!m.load(data.data(), data.size())) { std::printf("no mountain\n"); return 1; }
    const auto it = std::find_if(m.trails.begin(), m.trails.end(), [](const Trail& t) { return t.name == peak::name; });
    if (it == m.trails.end()) { std::printf("no peak\n"); return 1; }
    const Face c(m, *it);
    const auto grade = TrailMap(m).grade(m, int(it - m.trails.begin()));
    CHECK(grade == TrailMap::Grade::Hard, "it is signed black (%d)", int(grade));

    const int starts = 40;
    std::vector<Run> runs(static_cast<size_t>(starts));
    std::vector<std::thread> crew;
    for (int w = 0; w < 4; ++w) crew.emplace_back([&, w] { for (int k = w; k < starts; k += 4) runs[size_t(k)] = careful(c, unsigned(k)); });
    for (std::thread& t : crew) t.join();
    int down = 0;
    double time = 0;
    for (const Run& r : runs) { down += r.done; if (r.done) time += r.t; else std::printf("      %-18s u %4.0f, %5.1f off the middle, pitch %.0f\n", falls[int(r.fall)], r.u, r.v - c.trackCentre(r.u), c.pitchAt(r.u)); }
    // A black has no easy way: who only side-slips gets down the upper half, and is stopped by the first band of rock.
    int half = 0;
    for (const Run& r : runs) half += r.u > peak::bands[0].u - 15;
    CHECK(half >= 0.7 * starts && down <= 0.1 * starts, "side-slipping, %d of %d get to the first band of rock and %d to the bottom, in %.0f s", half, starts, down, time / std::max(1, down));
    // The worn way leads through the gaps in all of them, with room to both sides.
    int blocked = 0;
    for (const Trail::Point& p : it->points) for (double aside : {-2.0, -1.0, 0.0, 1.0, 2.0}) blocked += m.solidAt(p.x - aside * peak::c, p.y + aside * peak::c) != nullptr;
    CHECK(blocked == 0, "%d spots on the worn way where rock stands", blocked);

    int lazy = 0;
    for (double v : {-6.0, -4.0, -2.0, 0.0, 2.0, 4.0, 6.0}) for (double speed : {2.0, 5.0}) lazy += straight(c, 10, v, speed, c.length() - 10).done;
    CHECK(lazy <= 3, "%d of 14 who never use an edge get down", lazy);

    for (double v : {-34.0, -22.0, -8.0, 4.0, 17.0, 32.0}) {  // over the cornice, from its tallest part to where it has broken away
        int landed = 0;
        std::printf("      cornice at v %3.0f, %.1f m:", v, peak::hang(v));
        for (double speed : {4.0, 6.0, 8.0, 10.0}) {
            const Run r = straight(c, peak::edge(v) - 14, v, speed, 185);
            landed += r.done;
            std::printf("  %.0f m/s %s (%.1f s of air)", speed, r.done ? "landed" : falls[int(r.fall)], r.air);
        }
        std::printf("\n");
        CHECK(landed >= 3, "and it can be landed, %d of 4", landed);
    }
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
