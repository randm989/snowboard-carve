// Frozen rivers (River.h): sunk between their banks, nobody who stops on the ice stays there, and each is crossed either by a jump
// that clears it or down a ramp and over the ice.
#include "../core/Courses.h"
#include "../core/Pilot.h"
#include <cstdio>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
constexpr double dt = 1.0 / 120;

int main() {
    int rivers = 0;
    for (const Level& level : levels) {
        if (level.id == CourseId::Mountain) continue;
        const Course c(level.id);
        if (c.rivers().empty()) continue;
        ++rivers;

        // Sunk everywhere, and cut into the hill rather than heaped on it.
        double least = 9;
        int bare = 0, wet = 0;
        for (const RiverBed& r : c.rivers()) for (size_t i = 5; i + 5 < r.way().size(); i += 5) {
            const RiverNode &p = r.way()[i], &q = r.way()[i + 1];
            if (std::fabs(p.y) > c.halfWidth || p.x > c.length) continue;
            const double dx = q.x - p.x, dy = q.y - p.y, d = std::hypot(dx, dy), far = p.half + p.bank + 0.3;
            for (double s : {-1.0, 1.0}) if (p.bank < 3 && p.half > 3) least = std::min(least, c.hill(p.x - s * dy / d * far, p.y + s * dx / d * far) - c.hill(p.x, p.y));
            ++wet;
            bare += c.iceAt(p.x, p.y) < 0.5;
        }
        CHECK(least > 0.5 && bare < 0.35 * wet, "%s: where its banks are walls the lower one stands %.1f m over the ice at the least, and there is ice on %d of %d m", level.name, least, 5 * (wet - bare), 5 * wet);
        int trees = 0;
        for (const Feature& f : c.features) trees += f.kind == Feature::Trunk && c.inRiver((f.x0 + f.x1) / 2, (f.y0 + f.y1) / 2);
        CHECK(trees == 0, "%s: %d trees in it", level.name, trees);

        // A sled let go anywhere on it that the run reaches, with a sixth more friction than a board, slides on down.
        int stuck = 0, tried = 0;
        for (double x = 0; x < c.length; x += 3) for (double y = -c.halfWidth; y < c.halfWidth; y += 3) {
            if (!c.inRiver(x, y) || std::fabs(y - c.trackCentre(x)) > c.trackHalf(x) + 4) continue;
            ++tried;
            double px = x, py = y, vx = 0, vy = 0;
            for (double t = 0; t < 60 && px < x + 45; t += 0.02) {
                const Ground g = c.sample(px, py);
                const double ax = 9.81 * g.normal.x * g.normal.z, ay = 9.81 * g.normal.y * g.normal.z, drag = 1.15 * 9.81 * g.surface.glide;
                if (std::hypot(vx, vy) < 0.02 && std::hypot(ax, ay) < drag) break;
                vx += ax * 0.02; vy += ay * 0.02;
                const double keep = std::max(0.0, 1 - drag * 0.02 / std::max(1e-6, std::hypot(vx, vy)));
                vx *= keep; vy *= keep; px += vx * 0.02; py += vy * 0.02;
            }
            stuck += px < x + 45;
        }
        CHECK(stuck * 200 <= tried, "%s: from %d of %d spots nobody gets away again", level.name, stuck, tried);

        // At every jump, the way beside it: down the ramp, over the ice and out.
        for (const FlowJump& j : c.jumps()) {
            const double other = j.y < 0 ? 9 : -9;
            PilotOptions o;
            o.lane = [&](double x) { const double k = std::max(0.0, std::min(1.0, 1 - (std::fabs(x - j.lip - 8) - 12) / 45)); return c.trackCentre(x) + (other - c.trackCentre(x)) * k * k * (3 - 2 * k); };
            int over = 0;
            double ice = 0;
            for (int seed = 1; seed <= 24; ++seed) {
                const double from = j.lip - 48;
                const Ground at = c.sample(from, o.lane(from));
                BoardSim b;
                b.reset(at.point, onPlane({1, (o.lane(from + 3) - o.lane(from)) / 3, 0}, at.normal), 7);
                Pilot pilot(c, skills::intermediate, unsigned(seed), o);
                for (double t = 0; t < 60 && b.s.fall == Fall::None && b.s.pos.x < j.lip + 50; t += dt) { b.step(pilot(b.s, dt), c.sample(b.s.pos.x, b.s.pos.y), c, dt); if (c.iceAt(b.s.pos.x, b.s.pos.y) > 0.4) ice += dt / 24; }
                over += b.s.pos.x >= j.lip + 50;
            }
            CHECK(over >= 18 && ice > 0.2, "%s, beside the jump at %.0f m: %d of 24 get across, %.1f s on the ice", level.name, j.lip, over, ice);
        }
    }
    CHECK(rivers > 0, "%d with a river", rivers);
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
