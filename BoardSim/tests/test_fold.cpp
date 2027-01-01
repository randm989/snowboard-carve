// Land that changes its shape: slowly, for good, never torn, and settled by the time it is ridden.
#include "../core/Pilot.h"
#include <cstdio>
using namespace board;

static int failed = 0;
#define CHECK(ok, ...) do { if (!(ok)) { ++failed; std::printf("FAIL  " __VA_ARGS__); std::printf("\n"); } } while (0)
static double apart(const Vec3& a, const Vec3& b) { return length(a - b); }

int main() {
    for (const Level& l : levels) {
        if (l.id == CourseId::Folding || l.id == CourseId::Restless || l.id == CourseId::Groundswell || l.id == CourseId::Lopsided || l.id == CourseId::OldTracks || l.id == CourseId::ValleyRoad || l.id == CourseId::NightTrail) continue;
        const Course c(l.id);
        const Ground g = c.start();
        CHECK(c.fold.empty() && g.down.z == -1 && length(g.turns) == 0, "%s lies still", l.name);
    }

    const Course c(CourseId::Folding);
    const Folding& fold = c.fold;
    const auto on = [&](double x, double y) { return Vec3{x, y, c.hill(x, y)}; };
    const std::vector<Fold> moves = levels_::folding().folds;
    double highest = 0, fastest = 0;
    for (double x = 0; x < c.length; x += 7.3) {
        for (double y : {0.0, 12.0}) {
            fold.rows(x, y);
            const Vec3 here = on(x, y);
            CHECK(apart(fold.seen(here), here) < 0.35, "at %.0f m, %.0f across, the rider is seen %.2f m from where they ride", x, y, apart(fold.seen(here), here));
        }
        fold.rows(x, 0);
        // It bends and never tears.
        for (double u = -500; u < 900; u += 7) for (double y : {-50.0, -20.0, 0.0, 20.0, 50.0}) {
            const Vec3 p = on(x + u, y), q = on(x + u + 1, y), r = on(x + u, y + 1);
            const double along = apart(fold.seen(p), fold.seen(q)) / apart(p, q), across = apart(fold.seen(p), fold.seen(r)) / apart(p, r);
            CHECK(along > 0.2 && along < 2.5 && across > 0.6 && across < 1.6, "from %.0f m the land at %.0f, %.0f is pulled %.2f and %.2f times as long", x, x + u, y, along, across);
        }
        // How far things go while they ride a metre: slow for its size far off, and as good as still close by.
        std::vector<Vec3> before;
        const double ahead[] = {40, 80, 300, 600};
        // Measured in the world, whichever way up the rider is in it.
        const auto off = [&](double from, double u) { return fold.felt(std::min(from, moves.back().to - 2), 0).lies(fold.seen(on(x + u, 0)) - on(from, 0)); };
        for (double u : ahead) before.push_back(off(x, u));
        const Vec3 rode = fold.felt(std::min(x + 0.5, moves.back().to - 2), 0).lies(on(x + 1, 0) - on(x, 0));
        fold.rows(x + 1, 0);
        for (int i = 0; i < 4; ++i) {
            const Vec3 now = fold.seen(on(x + ahead[i], 0));
            const double by = apart(off(x + 1, ahead[i]) + rode, before[size_t(i)]);
            const bool jump = std::any_of(c.jumps().begin(), c.jumps().end(), [&](const FlowJump& j) { return x + ahead[i] > j.lip - 12 && x + ahead[i] < j.lip + 14; });  // it is a different spot of it each time
            if (ahead[i] < 50 && !jump) CHECK(by < 0.35, "at %.0f m the land %.0f m ahead moves %.2f m for each one ridden", x, ahead[i], by);
            fastest = std::max(fastest, by);
            highest = std::max(highest, now.z - c.hill(x, 0));
        }
        // What is felt is a slope a person can stand on, and a fast rider is not thrown.
        const Ground g = c.sample(x, 0);
        CHECK(std::fabs(length(g.down) - 1) < 1e-6 && g.down.z < -std::cos(20 / 57.29578), "at %.0f m the snow leans too far", x);
        CHECK(length(g.turns) * 20 * 20 < 1.2 * 9.81, "at %.0f m a fast rider is pressed or thrown by %.1f m/s^2", x, length(g.turns) * 400);
    }
    CHECK(highest > 300, "the land only gets %.0f m over the rider", highest);
    CHECK(fastest < 7, "the land moves %.1f m for each metre ridden, which looks quick", fastest);
    // Nobody is on land that has yet to settle, and none of it goes back.
    for (const Fold& f : moves) {
        for (double x = 0; x <= f.to; x += 5) CHECK(std::fabs(f.rise(x)) + std::fabs(f.bank(x)) + std::fabs(f.turn(x)) + std::fabs(f.curl(x)) < 1e-9, "a move that settles at %.0f m bends the land at %.0f m", f.to, x);
        CHECK(fold.moving(f.from - 1) == 0 && fold.moving((f.from + f.to) / 2) > 0.7 && fold.moving(f.to) < 0.1, "a move at %.0f m does not start and stop", f.from);
    }
    CHECK(fold.begun(0) == 0 && fold.begun(c.length) == int(moves.size()), "moves begin %d times", fold.begun(c.length));
    // Up a side of the canyon, down is still down.
    const Ground side = c.sample(2300, 14);
    CHECK(side.down.y < -0.3, "the wall of the canyon pulls by %.2f", side.down.y);
    // Before the ride goes up there, the land hangs low over it, upside down and clear of the trees, and nobody on it falls off.
    fold.rows(1060, 0);
    for (double x = 1560; x < 1620; x += 10) {
        const Vec3 foot = fold.seen(on(x, 0)), head = fold.seen(on(x, 0) + Vec3{0, 0, 2});
        const double above = foot.z - c.hill(foot.x, 0);
        CHECK(foot.x < 1110 && above > 14 && above < 25 && head.z < foot.z - 1.9, "the ceiling at %.0f m hangs %.1f m over %.0f m", x, above, foot.x);
        CHECK(c.sample(x, 0).down.z < -0.95, "someone at %.0f m would fall off the ceiling", x);
    }
    std::printf("highest %.0f m, moves up to %.1f m for each metre ridden\n", highest, fastest);

    // Wherever the ride has turned over, none of the land it came from or is going to comes near, and in the end it is right side up.
    for (CourseId id : {CourseId::Folding, CourseId::ValleyRoad}) {
        const Course over(id);
        const auto lies = [&](double x, double y) { return Vec3{x, y, over.hill(x, y)}; };
        for (double x = 300; x < over.length; x += 10) {
            const double y = over.trackCentre(x);
            over.fold.rows(x, y);
            double near = 1e9, at = 0;
            for (double u = x - 900; u < x + 1000; u += 5) for (double off = -50; off <= 50; off += 10) {
                if (std::fabs(u - x) < 70) continue;
                const double away = apart(over.fold.seen(lies(u, over.trackCentre(std::max(0.0, u)) + off)), lies(x, y));
                if (away < near) { near = away; at = u; }
            }
            CHECK(near > 14, "course %d: at %.0f m the land from %.0f m is %.1f m away", int(id), x, at, near);
        }
        const Vec3 up = over.fold.felt(over.length - 5, 0).lies({0, 0, 1});
        CHECK(up.z > 0.99, "course %d ends on its side, %.2f", int(id), up.z);
    }

    // The same start gives the same ride, and stopping stops the world.
    const auto sent = [&] { const float* at = fold.rows(400, 2); return std::vector<float>(at, at + Folding::count * Folding::numbers); };
    const std::vector<float> once = sent(), twice = sent();
    CHECK(once == twice, "the land depends on more than where the rider is");

    std::printf("%d failed\n", failed);
    return failed != 0;
}
