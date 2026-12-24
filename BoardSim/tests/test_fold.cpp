// Land that folds: still where the rider is, never torn, back to rest before they get there, and felt as they would feel it.
#include "../core/Pilot.h"
#include <cstdio>
using namespace board;

static int failed = 0;
#define CHECK(ok, ...) do { if (!(ok)) { ++failed; std::printf("FAIL  " __VA_ARGS__); std::printf("\n"); } } while (0)
static double apart(const Vec3& a, const Vec3& b) { return length(a - b); }

int main() {
    for (const Level& l : levels) {
        if (l.id == CourseId::Folding) continue;
        const Course c(l.id);
        const Ground g = c.start();
        CHECK(c.fold.empty() && g.down.z == -1 && length(g.turns) == 0, "%s lies still", l.name);
    }

    const Course c(CourseId::Folding);
    const Folding& fold = c.fold;
    double highest = 0, furthest = 0;
    for (double x = 0; x < c.length; x += 7.3) {
        fold.rows(x);
        // Nothing near them moves.
        double moved = 0;
        for (double u = -8; u <= 12; u += 1) for (double y : {-20.0, -5.0, 0.0, 20.0}) {
            const Vec3 p{x + u, y, c.hill(x + u, y)};
            moved = std::max(moved, apart(fold.seen(p), p));
        }
        CHECK(moved < 3.0, "at %.0f m land near the rider is seen %.2f m from where it is ridden", x, moved);
        const Vec3 here{x, 3, c.hill(x, 3) + 1};
        CHECK(apart(fold.seen(here), here) < 1e-6, "at %.0f m the rider is not where they ride", x);
        // It bends, and never tears or folds through itself.
        for (double u = -150; u < 700; u += 4) for (double y : {-200.0, -60.0, 0.0, 60.0, 200.0}) {
            const auto at = [&](double a, double b) { return Vec3{a, b, c.hill(a, std::max(-62.0, std::min(62.0, b)))}; };
            const Vec3 p = at(x + u, y), q = at(x + u + 1, y), r = at(x + u, y + 1);
            const double along = apart(fold.seen(p), fold.seen(q)) / apart(p, q), across = apart(fold.seen(p), fold.seen(r)) / apart(p, r);
            CHECK(along > 0.05 && along < 12 && across > 0.6 && across < 1.6, "from %.0f m the land at %.0f, %.0f is pulled %.2f and %.2f times as long", x, x + u, y, along, across);
        }
        // How the picture changes while they ride a metre: far things rush, close ones don't.
        std::vector<Vec3> before;
        for (double u : {20.0, 40.0, 300.0, 500.0}) before.push_back(fold.seen({x + u, 0, c.hill(x + u, 0)}));
        fold.rows(x + 1);
        int i = 0;
        for (double u : {20.0, 40.0, 300.0, 500.0}) {
            const Vec3 now = fold.seen({x + u, 0, c.hill(x + u, 0)});
            const double by = apart(now, before[size_t(i++)]);
            if (u < 50) CHECK(by < 0.8, "at %.0f m the land %.0f m ahead moves %.2f m for each one ridden", x, u, by);
            else { furthest = std::max(furthest, by); highest = std::max(highest, now.z - c.hill(x, 0)); }
        }
        // What is felt stays a lean that a person can stand on.
        const Ground g = c.sample(x, 0);
        CHECK(std::fabs(length(g.down) - 1) < 1e-9 && g.down.z < -std::cos(20 / 57.29578), "at %.0f m the snow leans too far", x);
        CHECK(length(g.turns) * 20 * 20 < 0.6 * 9.81, "at %.0f m a fast rider is thrown by %.1f m/s^2", x, length(g.turns) * 400);
    }
    CHECK(highest > 120, "the land only gets %.0f m over the rider", highest);
    CHECK(fold.lies(c.length).w > std::cos(0.5 / 57.29578), "the finish is not level");
    std::printf("highest %.0f m, moves up to %.1f m for each metre ridden\n", highest, furthest);

    // The same start gives the same ride, and stopping stops the world.
    const std::vector<float> once(fold.rows(400), fold.rows(400) + Folding::count * 12), twice(fold.rows(400), fold.rows(400) + Folding::count * 12);
    CHECK(once == twice, "the land depends on more than where the rider is");

    std::printf("%d failed\n", failed);
    return failed != 0;
}
