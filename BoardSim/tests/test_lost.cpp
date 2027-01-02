// Cliffs that nobody comes back from and gaps across a run (Lost.h): whoever goes over is noticed at once and starts again on the
// run, nobody on the snow is ever taken for lost, and every gap can be jumped at an ordinary speed, also after starting again.
#include "../core/Lost.h"
#include "../core/Pilot.h"
#include "some_levels.h"
#include <cstdio>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
constexpr double dt = 1.0 / 120;

static BoardSim put(const Course& c, const LessonStart& from) {
    const Ground at = c.sample(from.x, from.y);
    BoardSim b;
    b.reset(at.point, onPlane(from.heading, at.normal), from.speed);
    return b;
}
static LessonStart onLine(const Course& c, double x, double speed) {
    LessonStart s;
    s.x = x; s.y = c.trackCentre(x); s.speed = speed;
    s.heading = {1, c.trackCentre(x + 1) - s.y, 0};
    return s;
}

int main() {
    int levelsWith = 0;
    for (const Level& level : someLevels()) {
        if (level.id == CourseId::Mountain) continue;
        const Course c(level.id);
        bool edge = !c.notches().empty();
        for (const Brink& b : c.brinks()) edge = edge || b.lost;
        int wrong = 0;  // spots on the snow that count as lost: only ever under an edge
        for (double x = 0; x < c.length; x += 2) for (double off = -1; off <= 1; off += 0.25) {
            const double y = c.trackCentre(x) + off * c.trackHalf(x);
            bool cut = false;
            for (const Brink& b : c.brinks()) cut = cut || (b.lost && b.off < -1 && x > b.x0 && x < b.x1);  // the floor is meant to be gone there, beside a wall
            for (const Notch& n : c.notches()) cut = cut || c.cuts(n, x, y) > 0;
            for (const Crack& k : c.cracks()) cut = cut || c.cracked(k, x, y) > 0;
            wrong += !cut && c.under(x, y, c.hill(x, y)) > 0.5;
        }
        CHECK(wrong == 0, "%s: %d spots on the run that count as over the edge", level.name, wrong);
        if (!edge) continue;
        ++levelsWith;

        // Into every crack: noticed, and put back where the next one is still a good way off.
        for (const Crack& k : c.cracks()) {
            LessonStart from = onLine(c, k.x - 12, 6);
            from.y += k.off;
            BoardSim s = put(c, from);
            Lost lost;
            bool due = false;
            for (double t = 0; t < 12 && !due; t += dt) { s.step({}, c.sample(s.s.pos.x, s.s.pos.y), c, dt); due = lost.step(s.s, c, dt); }
            const LessonStart to = lost.back(c);
            const double off = to.y - c.trackCentre(to.x);
            CHECK(due && to.x < k.x && to.x > k.x - 130 && !c.crackAhead(to.x - 3, to.x + 20, off, 2), "%s: into the crack at %.0f m, back at %.0f m, %.0f m beside the middle", level.name, k.x, to.x, off);
        }

        // Straight over the cliff, at a walk and flat out.
        for (const Brink& b : c.brinks()) if (b.lost) for (double part : {0.02, 0.5, 0.98}) for (double speed : {3.0, 9.0, 18.0}) {
            const double x = b.full + (b.last - b.full) * part;
            LessonStart from = onLine(c, x, speed);
            from.y += b.side * (c.trackHalf(x) + b.off - 1.5);
            from.heading = {0.3, double(b.side), 0};
            BoardSim s = put(c, from);
            Lost lost;
            double went = -1, t = 0;
            bool due = false;
            for (; t < 12 && !due; t += dt) { s.step({}, c.sample(s.s.pos.x, s.s.pos.y), c, dt); due = lost.step(s.s, c, dt); if (went < 0 && lost.on()) went = t; }
            const LessonStart to = lost.back(c);
            const bool back = due && went < (speed < 5 ? 3 : 1.6) && c.under(s.s.pos.x, s.s.pos.y, s.s.pos.z) > 5 && std::fabs(to.y - c.trackCentre(to.x)) < 1 && to.x < x + 5 && to.x > x - 130;
            CHECK(back, "%s: over the cliff at %.0f m and %.0f m/s, lost after %.1f s, back after %.1f at %.0f m, %.0f m down", level.name, x, speed, went, t, to.x, c.under(s.s.pos.x, s.s.pos.y, s.s.pos.z));
        }

        // The jumps of the long park are for riders with some speed, and a lane leads round every one. Those too slow for one stop on its way up.
        const bool round = level.id == CourseId::ParkAvenue || level.id == CourseId::OnceMore || level.id == CourseId::Folding;  // on the second nobody gets round, but they can push on over the lip
        // The gaps, let run straight at them from every speed.
        for (const Notch& n : c.notches()) {
            double flies = level.rating == Rating::DoubleBlack ? 65 : 26, straight = 0;  // fast riders fly far there, and their landing counts too
            // Nobody here steers, so it ends where the run begins to turn.
            while (straight < 100 && std::fabs(c.trackCentre(n.x + straight) - c.trackCentre(n.x)) < 1.5) ++straight;
            flies = std::min(flies, straight);
            if (level.rating == Rating::DoubleBlack) CHECK(straight > n.gap + 14, "%s: past the gap at %.0f m there is room to land, %.0f m before the run has turned away", level.name, n.x, straight - n.gap);
            double least = 99, most = 0;
            for (double v = 1; v <= 28; v += 0.5) {  // the way up to a lip takes up to 2 m/s off
                BoardSim s = put(c, onLine(c, n.x - 13, v));
                Lost lost;
                double lip = 0;
                for (double t = 0; t < 12 && !lost.on() && s.s.fall == Fall::None && s.s.pos.x < n.x + flies; t += dt) { s.step({}, c.sample(s.s.pos.x, s.s.pos.y), c, dt); lost.step(s.s, c, dt); if (s.s.pos.x < n.x) lip = length(s.s.vel); }
                if (s.s.pos.x >= n.x + flies && s.s.fall == Fall::None) { least = std::min(least, lip); most = std::max(most, lip); }
            }
            CHECK(least < (round ? 15.5 : 10.5) && most > (round ? 20 : 24), "%s: the gap at %.0f m is cleared from %.1f to %.1f m/s", level.name, n.x, least, most);
            // Flat out, and with a hop let go anywhere near the lip, legs have to hold as well.
            if (level.rating == Rating::DoubleBlack) {
                double hardest = 0, quick = 0;
                int up = 0, all = 0;
                for (double v : {28.0, 33.0, 38.0}) for (double early = 0; early <= 10; ++early, ++all) {
                    BoardSim s = put(c, onLine(c, n.x - 25, v));
                    for (double t = 0; t < 8 && s.s.fall == Fall::None && s.s.pos.x < n.x + straight; t += dt) {
                        Input in;
                        in.jump = s.s.pos.x > n.x - 14 && s.s.pos.x < n.x - early;
                        s.step(in, c.sample(s.s.pos.x, s.s.pos.y), c, dt);
                        if (s.s.pos.x < n.x) quick = std::max(quick, length(s.s.vel)); else hardest = std::max(hardest, s.s.load / 9.81);
                    }
                    up += s.s.fall == Fall::None;
                }
                CHECK(up >= all - 1 && quick > 35, "%s: the gap at %.0f m with a hop, up to %.0f m/s at the lip: %d of %d stay up, %.1f g at most", level.name, n.x, quick, up, all, hardest);
            }
            // Starting again above it, whoever missed it has the speed.
            Lost lost;
            BoardSim over = put(c, onLine(c, n.x - 5, 1));
            bool due = false;
            for (double t = 0; t < 30 && !due; t += dt) { over.step({}, c.sample(over.s.pos.x, over.s.pos.y), c, dt); due = lost.step(over.s, c, dt); }
            CHECK(due || round, "%s: too slow for the gap at %.0f m, and lost", level.name, n.x);
            for (const Skill& k : {skills::beginner, skills::intermediate, skills::expert}) {
                if ((round && k.speed < 7) || (level.rating == Rating::DoubleBlack && k.speed < 10)) continue;  // a double black is for those who can
                int well = 0, across = 0;
                double lip = 0;
                for (unsigned seed = 1; seed <= 24; ++seed) {
                    BoardSim s = put(c, lost.back(c));
                    Pilot pilot(c, k, seed);
                    Lost again;
                    double v = 0;
                    for (double t = 0; t < 40 && s.s.fall == Fall::None && !again.on() && s.s.pos.x < n.x + 40; t += dt) { s.step(pilot(s.s, dt), c.sample(s.s.pos.x, s.s.pos.y), c, dt); again.step(s.s, c, dt); if (s.s.pos.x < n.x) v = length(s.s.vel); }
                    lip += v / 24;
                    across += s.s.pos.x > n.x + n.gap + 1.5 && !again.on();
                    well += s.s.pos.x >= n.x + 40;
                }
                CHECK(across >= (k.speed < 7 ? 16 : 22) && well >= (k.speed < 7 ? 15 : 21), "%s: started again above the gap at %.0f m, %d of 24 %s riders are over it and %d ride on, %.1f m/s at the lip", level.name, n.x, across, k.name, well, lip);
            }
        }
    }
    CHECK(levelsWith > 0, "%d levels with an edge to fall from", levelsWith);
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
