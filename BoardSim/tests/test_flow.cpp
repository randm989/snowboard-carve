// What Josh said after riding every run, 2026-12-30, as numbers:
//  - a run begins with a drop in, not on the flat;
//  - ways weave. They bend, and cross the run, and don't just go down beside it;
//  - every small kicker has a landing at least as large as itself;
//  - something to ride every few seconds.
// With names of runs: only those, and what each measures. `strict` below holds the runs that must pass.
#include "../core/Courses.h"
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

// The steepest 25 m within the first 60, degrees.
static double dropIn(const Course& c) {
    double most = 0;
    for (double x = 2; x <= 35; x += 1) most = std::max(most, std::atan((c.sample(x, c.trackCentre(x)).point.z - c.sample(x + 25, c.trackCentre(x + 25)).point.z) / std::hypot(25, c.trackCentre(x + 25) - c.trackCentre(x))) * 57.29578);
    return most;
}
struct Weave { double beside = 0, straight = 0; int over = 0; };
// How much of a way only goes along beside the run, the longest part of it that is a straight line, both 0 to 1, and how often it goes over the run.
static Weave weave(const Course& c, const Way& w) {
    Weave r;
    int n = 0, along = 0, side = 0;
    const auto head = [](auto line, double x) { return std::atan((line(x + 6) - line(x - 6)) / 12) * 57.29578; };
    const auto middle = [&](double x) { return c.trackCentre(x); };
    const auto way = [&](double x) { return w.line(x); };
    for (double x = w.x0 + 6; x < w.x1 - 6; x += 2) {
        const double off = way(x) - middle(x);
        ++n;
        along += std::fabs(off) > w.half(x) && std::fabs(head(way, x) - head(middle, x)) < 9;
        const int now = off > 4 ? 1 : off < -4 ? -1 : 0;
        if (now) { r.over += side && now != side; side = now; }
    }
    r.beside = double(along) / std::max(1, n);
    for (double a = w.x0; a < w.x1; a += 6) for (double b = w.x1; b > a + r.straight * (w.x1 - w.x0); b -= 6) {
        double out = 0;
        for (double x = a; x <= b; x += 4) out = std::max(out, std::fabs(way(x) - way(a) - (way(b) - way(a)) * (x - a) / (b - a)));
        if (out < 2.5) { r.straight = (b - a) / (w.x1 - w.x0); break; }
    }
    return r;
}

int main(int argc, char** argv) {
    const std::set<std::string> strict{"top-to-bottom", "gully", "ricochet", "boarder-cross", "frozen-river", "park", "long-way", "park-avenue", "big-park-two"};
    for (const Level& level : levels) {
        bool asked = argc < 2 && strict.count(level.key);
        for (int i = 1; i < argc; ++i) asked = asked || !std::strcmp(argv[i], level.key) || !std::strcmp(argv[i], "all");
        if (!asked || level.id == CourseId::Mountain) continue;
        const Course c(level.id);
        const double drop = dropIn(c);
        CHECK(drop >= 19, "%s: drops in at %.0f degrees", level.name, drop);
        int small = 0, bare = 0, things = 0;
        const auto lands = [&](double up, double high, double down, double top) { ++small; bare += down < up - 0.05 || top < 0.95 * high; if (down < up - 0.05 || top < 0.95 * high) std::printf("      %.1f up, %.1f high, %.1f down from %.1f\n", up, high, down, top); };
        for (const Bit& b : c.bits()) { ++things; if (b.kind == Bit::Lip && b.form != Bit::StepDown) lands(b.runUp(), b.high, b.landing().back(), b.landing().lands()); }
        for (const FlowJump& j : c.jumps()) { ++things; // where the hill itself falls away below the lip, that is the landing
            const Curve& pitch = level.layout().pitch;
            if (pitch(j.lip + 9) > pitch(j.lip - 4) + 6) ++small; else lands(j.shape.run, j.shape.high, j.shape.back(), j.shape.lands()); }
        things += int(c.tables().size() + c.quarters().size() + c.pillows().size() + c.ledges().size() + level.layout().rollers.size() + level.layout().pipes.size());
        for (const Feature& f : c.features) things += f.kind == Feature::Box || f.kind == Feature::Rail;
        CHECK(bare == 0, "%s: %d of %d small jumps have a landing smaller than the kicker", level.name, bare, small);
        std::printf("      %s: %d things, one every %.0f m\n", level.name, things, c.length / std::max(1, things));
        for (const Way& w : c.ways()) {
            if (w.carved || !w.sign) continue;  // a tree run winds by itself, and one without a sign may be anything
            bool pipe = false;
            for (const Pipe& p : level.layout().pipes) pipe |= p.x0 > w.x0 && p.x1 < w.x1;
            if (pipe) continue;  // a halfpipe is straight
            const Weave r = weave(c, w);
            CHECK((r.beside < 0.38 || r.over > 0) && r.straight < 0.5, "%s, %s: %.0f%% of it goes along beside the run, %.0f%% is one straight line, over the run %d times", level.name, w.name, 100 * r.beside, 100 * r.straight, r.over);
        }
    }
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
