// Does a mission begin the way its story feels? From where the ride starts, not from the top of the level: how steep the first
// 40 m are, and how soon somebody who points it straight is moving. test_missions can't tell, since it only sees who gets down.
#include "../core/Missions.h"
#include "../core/Pilot.h"
#include <cstdio>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++failed; std::printf("%s  ", ok_ ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

int main() {
    using Feel = Mission::Feel;
    for (const Mission& m : missions()) {
        if (m.feel == Feel::Unsaid) { CHECK(false, "%-17s doesn't say how its start should feel (Mission::feel)", m.key); continue; }
        Missions run;
        run.play(m);
        const LessonStart from = run.start();
        const Course c(from.course);
        // On the way down: along the line on the mountain, down the middle anywhere else.
        const Trail* line = nullptr;
        if (c.mountain && m.from.line) for (const Trail& t : theMountain().trails) if (t.name == m.from.line) line = &t;
        const auto down = [&](double on) {
            if (!line) return c.sample(from.x + on, c.trackCentre(from.x + on)).point;
            double gone = -m.from.at;
            for (size_t i = 1; i < line->points.size(); ++i) {
                const auto &a = line->points[i - 1], &b = line->points[i];
                gone += std::hypot(b.x - a.x, b.y - a.y);
                if (gone >= on) return c.sample(b.x, b.y).point;
            }
            return c.sample(line->points.back().x, line->points.back().y).point;
        };
        const Vec3 a = down(0), b = down(40);
        const double steep = std::atan2(a.z - b.z, std::hypot(b.x - a.x, b.y - a.y)) * 180 / 3.14159265;

        double at30 = 99, at40 = 99;
        if (!c.mountain) {
            BoardSim me;
            const Ground g = c.sample(from.x, from.y);
            // An avalanche mission sends its riders off itself, once the snow is loose: see Missions::release.
            me.reset(g.point, onPlane(from.heading, g.normal), m.avalanche.head > 0 ? 5.5 * ridePace : from.speed);
            PilotOptions o;
            o.speed = 20;
            Pilot straight(c, skills::expert, 1, o);
            for (double t = 0; t < 12 && me.s.fall == Fall::None; t += 1.0 / 120) {
                me.step(straight(me.s, 1.0 / 120), c.beneath(me.s.pos), c, 1.0 / 120);
                const double kmh = length(me.s.vel) * 3.6;
                if (kmh >= 30) at30 = std::min(at30, t);
                if (kmh >= 40) at40 = std::min(at40, t);
            }
        }
        if (m.feel == Feel::Calm) CHECK(steep <= 12, "%-17s calm:   %4.1f degrees over the first 40 m (at most 12)", m.key, steep);
        if (m.feel == Feel::Brisk) CHECK(at30 <= 3.5, "%-17s brisk:  %4.1f degrees, 30 km/h after %.1f s (at most 3.5)", m.key, steep, at30);
        if (m.feel == Feel::Urgent) CHECK(steep >= 15 && at40 <= 5, "%-17s urgent: %4.1f degrees (at least 15), 40 km/h after %.1f s (at most 5)", m.key, steep, at40);
    }
    std::printf(failed ? "%d failed\n" : "all good\n", failed);
    return failed != 0;
}
