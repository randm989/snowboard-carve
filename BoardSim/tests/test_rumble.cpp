// That the controller hits once for a track or for land on the move, and does not buzz.
//   BoardSim/check.sh rumble
#include "../core/Ambience.h"
#include "../core/Pilot.h"
#include "../core/Rumble.h"
#include "../core/Snow.h"
#include <cstdio>
#include <memory>
using namespace board;
static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

struct Told { int hits = 0; double on = 0, longest = 0, most = 0, secs = 0; };
// What of it is not the rider's own balance, picture by picture.
struct Hand {
    Rumble rumble; Told told; double run = 0;
    void feel(const State& s, double jolt, double shaking, double dt) {
        rumble.update(s, jolt, shaking, 0, dt);
        const bool on = rumble.heavy > 0.7 * noseWarning(s) + 1e-9 && !s.catching;
        told.hits += on && run == 0;
        run = on ? run + dt : 0;
        told.on += on ? dt : 0; told.longest = std::max(told.longest, run); told.secs += dt;
        if (on) told.most = std::max(told.most, rumble.heavy);
    }
};
// Straight down the bunny hill, over what `lay` has put in the snow.
template <class Lay> static Told over(double speed, double secs, Lay lay) {
    const Course c(CourseId::BunnyHill);
    auto snow = std::make_unique<Snow>();
    BoardSim b; Hand hand;
    Ground g = c.sample(20, 0);
    snow->reset(g.point);
    lay(*snow);
    b.reset(g.point, onPlane({1, 0, 0}, g.normal), speed * ridePace);
    for (int i = 0; i < int(secs * 120); ++i) {
        g = snow->under(c.sample(b.s.pos.x, b.s.pos.y), b.s, b.tune, 1.0 / 120);
        b.step({0.01, 0, 0, 0}, g, c, 1.0 / 120);
        snow->step(b.s, b.tune, g, c, 1.0 / 120);
        if (i % 2) hand.feel(b.s, snow->jolt, 0, 1.0 / 60);
    }
    return hand.told;
}
static void lay(Snow& s, double x, double turn, double deep) {
    const Vec3 way{std::cos(turn), std::sin(turn), 0};
    for (double a = -14; a < 14; a += 0.45) s.groove(Vec3{x, 0, 0} + way * a, Vec3{x, 0, 0} + way * (a + 0.45), 0.3, deep, 1);
}

int main() {
    const auto fresh = over(8, 2, [](Snow&) {});
    CHECK(fresh.hits == 0, "nothing on smooth snow");
    for (double speed : {5.0, 8.0, 12.0}) {
        const auto one = over(speed, 2, [](Snow& s) { lay(s, 27, 1.2, 0.12); });
        CHECK(one.hits == 1 && one.longest < 0.08, "a deep track at %.0f m/s is %d blip, %.0f ms long, %.2f strong", speed * ridePace, one.hits, one.longest * 1000, one.most);
    }
    const auto many = over(8, 3, [](Snow& s) { for (int i = 0; i < 12; ++i) lay(s, 27 + i, 1.2, 0.12); });
    CHECK(many.hits >= 1 && many.hits <= 2 && many.longest < 0.08, "twelve tracks a metre apart are %d, not a buzz", many.hits);
    const auto along = over(8, 3, [](Snow& s) { lay(s, 38, 0.06, 0.12); });
    CHECK(along.hits <= 3 && along.longest < 0.08, "riding along a track is %d", along.hits);

    // The first minute of The Fold.
    const Course c(CourseId::Folding);
    Scenery scenery(c);
    Ambience air(c, scenery);
    SoundFeel sound;
    BoardSim b; Hand hand;
    Pilot p(c, skills::expert, 3);
    Ground g = c.start();
    b.reset(g.point, onPlane({1, 0, 0}, g.normal), 3 * ridePace);
    double shook = 0;
    for (int i = 0; i < 60 * 120 && b.s.fall == Fall::None; ++i) {
        b.step(p(b.s, 1.0 / 120), c.sample(b.s.pos.x, b.s.pos.y), c, 1.0 / 120);
        if (i % 2 == 0) continue;
        air.update(b.s, sound, i / 120.0, false, 1.0 / 60);
        shook += air.shaking > 0.1 ? 1.0 / 60 : 0;
        hand.feel(b.s, 0, air.shaking, 1.0 / 60);
    }
    CHECK(b.s.fall == Fall::None, "the rider stayed up on The Fold");
    CHECK(shook > 10 && hand.told.hits >= 1 && hand.told.on < 0.03 * shook && hand.told.longest < 0.2, "The Fold moves for %.0f s of %.0f, and is felt %d times, %.1f s in all", shook, hand.told.secs, hand.told.hits, hand.told.on);

    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
