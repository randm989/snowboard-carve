// Painted lines lie on the snow as it is drawn, so that none of them breaks into dashes.
#include "../core/Courses.h"
#include "../core/FeaturePaint.h"
#include "../core/Scenery.h"
#include <cstdio>
using namespace board;
static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

int main() {
    for (const Level& level : levels) {
        const Course c(level.id);
        if (c.dyes.empty() || !c.paths.empty()) continue;
        const auto hill = [&](double x, double y) { return c.hill(x, y); };
        const auto drawn = snowAsDrawn(hill, -Scenery::hillBehind, -c.halfWidth - 17, 1, 1);
        int points = 0, was = 0, under = 0;
        double low = 9, high = 0, at = 0;
        for (const Dye& d : c.dyes) for (int now = 0; now < 2; ++now) {
            const std::vector<Vec3> all = now ? dyeShape(d, drawn) : dyeShape(d, hill);
            for (size_t i = 0; i + 2 < all.size(); i += 3) {
                const Vec3 mid = (all[i] + all[i + 1] + all[i + 2]) * (1.0 / 3);
                const double over = mid.z - drawn(mid.x, mid.y);
                if (!now) { ++points; was += over < 0.015; continue; }
                under += over < 0.015;
                if (over < low) { low = over; at = mid.x; }
                high = std::max(high, over);
            }
        }
const double hid = 100.0 * was / points, hides = 100.0 * under / points;  // a wall as tall as a rider, at a cliff or a mogul, may still cut through a piece
        CHECK(hides < 0.6, "%s: %.2f%% of its lines lies too close to the snow as drawn, and told by the hill alone %.1f%% would. %.3f to %.3f m over it, lowest at x %.0f", level.name, hides, hid, low, high, at);
    }
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
