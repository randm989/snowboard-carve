// Ground that moves by itself: sides of the run and waves that rise, bursts whose snow hangs in the air, and land that rolls right over.
#include "../core/Blasts.h"
#include "../core/Pilot.h"
#include <cstdio>
#include <thread>
using namespace board;

static int failed = 0;
#define CHECK(ok, ...) do { if (!(ok)) { ++failed; std::printf("FAIL  " __VA_ARGS__); std::printf("\n"); } } while (0)

struct Ride { Fall fall = Fall::None; double x = 0, air = 0, stillest = 1; int hung = 0, highest = 0; double fell = 0, seconds = 0; };
static Ride ride(const Skill& skill, unsigned seed, bool handsOff = false, double speed = 0) {
    Ride r;
    Course c(CourseId::Restless);
    Blasts blasts;
    blasts.reset(c);
    Snow snow;
    BoardSim sim;
    const Ground start = c.start();
    sim.reset(start.point, onPlane({1, 0, 0}, start.normal), 2.5);
    snow.reset(start.point);
    PilotOptions o;
    o.handsOff = handsOff;
    o.speed = speed;
    Pilot pilot(c, skill, seed, o);
    const double dt = 1 / 120.0;
    for (int k = 0; k < 120 * 240 && sim.s.fall == Fall::None && sim.s.pos.x < c.length; ++k) {
        blasts.step(c, sim.s, snow, dt);
        const Ground g = c.beneath(sim.s.pos);
        sim.step(pilot(sim.s, dt), g, c, dt);
        snow.step(sim.s, sim.tune, g, c, dt);
        r.air += sim.s.airborne ? dt : 0;
        r.seconds += dt;
        if (k % 12) continue;
        int hangs = 0;
        for (const Grain& a : snow.grains) hangs += a.hung && a.pos.z > c.bare(a.pos.x, a.pos.y) + 1;
        r.hung = std::max(r.hung, hangs);
    }
    r.fall = sim.s.fall;
    r.x = sim.s.pos.x;
    return r;
}

// Every move is over before anybody is on it, and until then it is drawn lower and never shows on the snow round the rider.
static void moves(const Course& c, const std::vector<Heave>& heaves) {
    double most = 0;
    for (double x = 0; x < c.length; x += 9) {
        c.fold.rows(x, c.trackCentre(x));
        const auto lies = [&](double u, double y) { const Vec3 p{u, y, c.bare(u, y)}; return c.fold.seen(p); };
        for (double u = x - 12; u < x + 16; u += 2) for (double off : {-12.0, 0.0, 12.0}) {
            const double y = c.trackCentre(u) + off;
            const Vec3 at = c.fold.empty() ? lies(u, y) : lies(x, c.trackCentre(x));
            const double z = c.fold.empty() ? c.bare(u, y) : c.bare(x, c.trackCentre(x));
            CHECK(std::fabs(at.z - z) < 0.35, "at %.0f m the snow at %.0f is seen %.2f m from where it is ridden", x, u, at.z - z);
        }
        for (const Heave& h : heaves) most = std::max(most, std::fabs(c.fold.moving(x)));
    }
    CHECK(heaves.empty() || most > 0.3, "nothing ever moves");
}

int main() {
    const Layout l = levels_::restless();
    const Course c(CourseId::Restless);
    moves(c, l.heaves);
    for (size_t i = 0; i < l.heaves.size(); ++i) {
        const Heave& h = l.heaves[i];
        for (double x = 0; x <= h.to + 12; x += 2) CHECK(h.up(x) == 0 && h.lean(x) == 0, "a heave that is over at %.0f m lifts the snow at %.0f", h.to, x);
        for (size_t j = 0; j < i; ++j) for (double x = 0; x < c.length; x += 2)
            CHECK((h.up(x) == 0 && h.lean(x) == 0) || (l.heaves[j].up(x) == 0 && l.heaves[j].lean(x) == 0), "two heaves lie at %.0f m", x);
    }
    // It leans as much as it says, from its low side up.
    const Course flat(CourseId::BunnyHill);
    const Folding::Lift lift = Folding::lifted(l.heaves, 225);
    CHECK(lift.at(-10, l.heaveHalf) - lift.at(10, l.heaveHalf) > 2.5 && lift.at(l.heaveHalf, l.heaveHalf) > -1e-9, "a side of the run rises by %.1f m", lift.at(-10, l.heaveHalf));
    CHECK(flat.fold.still() && !c.fold.still(), "only levels that ask for it move");
    // Right over, and nobody falls off.
    double over = 1;
    for (double x = 1000; x < 1360; x += 5) {
        const Ground g = c.sample(x, c.trackCentre(x));
        over = std::min(over, c.fold.felt(x, c.trackCentre(x)).lies({0, 0, 1}).z);
        CHECK(g.down.z < -0.999, "at %.0f m down is not toward the snow", x);
    }
    CHECK(over < -0.95, "the land never lies upside down");

    // Snow in the air stops, keeps its speed, and goes on.
    {
        Course hill(CourseId::BunnyHill);
        Snow snow;
        snow.reset({0, 0, 0});
        const Vec3 at{15, 0, hill.bare(15, 0) + 3};
        snow.sift(at, {0, 0, 0}, 1e-3);
        snow.crumb(at, {1, 0, 4}, 1e-3);
        State far_;
        far_.airborne = true;
        snow.still.of[Stillness::Place] = {{at, 4, 6, 1}};
        const Ground g = hill.start();
        for (int k = 0; k < 240; ++k) snow.step(far_, Tuning{}, g, hill, 1 / 120.0);
        CHECK(snow.grains.size() == 2 && length(snow.grains[1].pos - at) < 1e-9 && snow.grains[1].vel.z == 4 && snow.grains[1].age == 0, "snow does not hang");
        snow.still.of[Stillness::Place][0].strength = 0;
        for (int k = 0; k < 12; ++k) snow.step(far_, Tuning{}, g, hill, 1 / 120.0);
        CHECK(snow.grains[1].pos.z > at.z + 0.2, "snow that hung does not go on as it went");
    }

    struct Try { const char* name; Skill skill; bool off; double speed; int done = 0; std::vector<Ride> rides; };
    std::vector<Try> tries{{"expert", skills::expert, false, 0}, {"middling", skills::intermediate, false, 0}, {"fast expert", skills::expert, false, 15}, {"hands off", skills::expert, true, 0}};
    std::vector<std::thread> all;
    for (Try& t : tries) all.emplace_back([&t] { for (unsigned seed = 1; seed <= 6; ++seed) { t.rides.push_back(ride(t.skill, seed, t.off, t.speed)); t.done += t.rides.back().fall == Fall::None; } });
    for (auto& t : all) t.join();
    for (const Try& t : tries) {
        std::printf("%-12s %d of 6 finish; stopped at", t.name, t.done);
        for (const Ride& r : t.rides) std::printf(" %.0f%s", r.x, r.fall == Fall::None ? "" : "!");
        std::printf("; %.0f s, %.1f s in the air, up to %d grains hang\n", t.rides[0].seconds, t.rides[0].air, t.rides[0].hung);
    }
    CHECK(tries[0].done >= 5 && tries[1].done >= 3, "people can't ride it");
    CHECK(tries[3].done == 0, "it can be ridden without doing anything");
    CHECK(tries[0].rides[0].hung > 150, "only %d grains hang over the run", tries[0].rides[0].hung);
    std::printf("%d failed\n", failed);
    return failed != 0;
}
