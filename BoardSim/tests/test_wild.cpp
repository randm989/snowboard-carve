// The woods and the ground of a run differ from the smooth shapes its numbers give (Layout::wild). Checks that they do so as
// much as on real runs, and that this never stops anybody.
#include "../core/Courses.h"
#include <cstdio>
using namespace board;

static int failed = 0;
static void check(bool ok, const char* what, const char* where, double value) {
    if (!ok) ++failed;
    std::printf("%s  %s: %s (%.2f)\n", ok ? "pass" : "FAIL", where, what, value);
}

int main() {
    for (const Level& level : levels) {
        const Layout l = level.layout();
        if (l.wild.edge <= 0) continue;
        const Course c(level.id);
        // Both edges of the woods wander, each in its own way.
        double sum[2] = {}, sq[2] = {}, both = 0;
        int n = 0;
        for (double x = 30; x < l.length - 30; x += 2, ++n) {
            const double a = l.cove(x, -1), b = l.cove(x, 1);
            sum[0] += a; sum[1] += b; sq[0] += a * a; sq[1] += b * b; both += a * b;
        }
        const double ma = sum[0] / n, mb = sum[1] / n, sa = std::sqrt(sq[0] / n - ma * ma), sb = std::sqrt(sq[1] / n - mb * mb);
        const double alike = (both / n - ma * mb) / (sa * sb);
        check(std::min(sa, sb) > 0.15 * l.wild.edge, "the edges of the woods are uneven", level.name, std::min(sa, sb));
        check(alike < 0.5, "one side does not follow the other", level.name, alike);
        // No way past an island is blocked.
        double tight = 99;
        std::vector<Vec3> on, off;  // the trees of islands, and the woods across from them
        for (const Feature& f : c.features) if (f.kind == Feature::Trunk) {
            const double x = (f.x0 + f.x1) / 2, y = (f.y0 + f.y1) / 2, out = std::fabs(y - l.line(x)) - l.half(x);
            for (const Island& i : l.islands) if (out > 1.5 && x > i.x - 20 && x < i.x + i.length + 20 && (y > l.line(x)) == (i.side > 0)) (l.islandAt(x, out, i.side) > 0 ? on : off).push_back({x, y, 0});
        }
        for (const Vec3& a : on) for (const Vec3& b : off) tight = std::min(tight, std::hypot(a.x - b.x, a.y - b.y));
        if (!l.islands.empty()) check(tight > 3, "there is room on the far side of the islands, m", level.name, tight);
        if (l.wild.across == 0 && l.wild.along == 0) continue;
        // The swells and ribs alone never make the run go uphill: what they take from its fall stays under it.
        double worst = 9;
        const double end = level.id == CourseId::NightTrail ? 2225 : l.length - 20;  // there its clearing begins, where everybody stops
        for (double x = 20; x < end; x += 1) for (double k : {-0.7, 0.0, 0.7}) {
            const double y = l.line(x) + k * l.half(x), fall = std::tan(l.pitch(x) / 57.29578);
            worst = std::min(worst, fall - (c.natural(x + 1, y) - c.natural(x - 1, y)) / 2);
        }
        check(worst > 0.015, "it falls everywhere, m per m", level.name, worst);
    }
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
