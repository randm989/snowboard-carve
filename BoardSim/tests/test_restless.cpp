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

// Trees that fold: they shake first, are down in good time, and only then is anything in the way.
static void trees() {
    Course c(CourseId::Restless);
    Blasts blasts;
    blasts.reset(c);
    Snow snow;
    snow.reset(c.start().point);
    CHECK(c.snaps().size() == 4, "%d trees fold", int(c.snaps().size()));
    const double speed = 14, dt = 1 / 120.0;
    std::vector<double> shook(c.snaps().size(), -1), fell(c.snaps().size(), -1);
    double was = 0, jump = 0;
    State s;
    s.vel = {speed, 0, 0};
    const auto inCrown = [&](size_t i) { const Snap& t = c.snaps()[i]; return c.featureAt(t.x, t.y + (t.side > 0 ? 3 : -3)) >= 0; };
    for (double x = 380; x < c.length; x += speed * dt) {
        s.pos = {x, c.trackCentre(x), 0};
        blasts.step(c, s, snow, dt);
        for (size_t i = 0; i < c.snaps().size(); ++i) {
            for (const Snaps::Bent& b : blasts.snaps.bent) if (b.high > 0 && b.x == c.snaps()[i].x) {
                if (shook[i] < 0 && std::fabs(b.angle) > 0.01) shook[i] = x;
                if (i == 0) { jump = std::max(jump, std::fabs(b.angle - was)); was = b.angle; }
            }
            CHECK(c.down(i) == inCrown(i), "the crown of tree %d is there when it isn't", int(i));
            if (fell[i] < 0 && c.down(i)) fell[i] = x;
        }
    }
    for (size_t i = 0; i < c.snaps().size(); ++i) {
        const Snap& t = c.snaps()[i];
        CHECK(shook[i] > 0 && fell[i] - shook[i] > t.shake * speed * 0.8, "tree %d gives %.1f s of warning", int(i), (fell[i] - shook[i]) / speed);
        CHECK(t.x - fell[i] > 1.5 * speed, "tree %d is down %.1f s before the rider", int(i), (t.x - fell[i]) / speed);
        double z = 0;  // it lies along the snow
        for (const Snaps::Bent& b : blasts.snaps.bent) if (b.x == t.x) z = b.angle;
        CHECK(std::fabs(std::fabs(z) - 1.57) < 0.25 && z * t.side > 0, "tree %d ends at %.2f rad", int(i), z);
    }
    CHECK(jump < 0.2, "it jumps by %.2f rad", jump);
    // Nobody is ever caught under one that comes down, and with friends all of them lie from the start.
    const Snap& t = c.snaps()[0];
    blasts.reset(c);
    CHECK(!inCrown(0), "a tree that stands again is still in the way");
    s.pos = {t.x - 0.2, t.y + 3 * t.side, 0};
    s.vel = {};
    for (int k = 0; k < 600; ++k) blasts.step(c, s, snow, dt);
    CHECK(!c.down(0), "a crown lands on the rider");
    s.pos.x += 8;
    blasts.step(c, s, snow, dt);
    CHECK(c.down(0), "it is not in the way once they have left");
    blasts.reset(c, true);
    for (size_t i = 0; i < c.snaps().size(); ++i) CHECK(inCrown(i), "with friends tree %d stands", int(i));
}

int main() {
    trees();
    {   // What is seen where it lies may be left out when it is out of sight, and nothing else may.
        const Course hill(CourseId::Restless), folds(CourseId::Folding);
        CHECK(hill.fold.keepsAway() && !folds.fold.keepsAway(), "only a roll keeps far land far");
        const Course track(CourseId::NightTrail);
        CHECK(hill.fold.onlyCurls() && track.fold.onlyCurls() && !track.fold.keepsAway() && !folds.fold.onlyCurls(), "sides that roll up leave it far down the hill");
        int resting = 0;
        for (double x = 0; x < hill.length; x += 25) {
            const double y0 = hill.trackCentre(x);
            hill.fold.rows(x, y0);
            for (double u = 0; u < hill.length; u += 40) {
                double off = 0;
                for (double v = u; v <= u + 40; v += 8) for (double y : {-60.0, 0.0, 60.0}) { const Vec3 p{v, y, hill.bare(v, y)}; off = std::max(off, length(hill.fold.seen(p) - p)); }
                if (hill.fold.bent(u, u + 40)) continue;
                ++resting;
                CHECK(off < 0.2, "from %.0f m the snow at %.0f is seen %.2f m from where it lies", x, u, off);
            }
            if (x < 100) CHECK(!hill.fold.bent(900, 940), "land that never moves counts as bent");
            for (double u = x + 60; u < x + 700; u += 80) for (double y : {-300.0, -40.0, 40.0, 300.0}) {
                const Vec3 p{u, y, hill.bare(u, 0)}, me{x, y0, hill.bare(x, y0)};
                CHECK(std::fabs(length(hill.fold.seen(p) - me) / length(p - me) - 1) < 0.12, "from %.0f m a tree at %.0f, %.0f is drawn %.0f m off and lies %.0f m off", x, u, y, length(hill.fold.seen(p) - me), length(p - me));
            }
        }
        CHECK(resting > 800, "only %d pieces lie still", resting);
        // Land that lies tilted without turning any further is seen on edge, and ends in a straight line against the sky.
        for (double x = 0; x < hill.length; x += 5) {
            hill.fold.rows(x, hill.trackCentre(x));
            for (int i = Folding::behind + 1; i + 2 < Folding::count; ++i) {
                const double a = hill.fold.row(i).roll, b = hill.fold.row(i + 2).roll;
                CHECK(std::fabs(b - a) > 1e-3 || std::fabs(std::sin(a / 2)) < 0.05, "from %.0f m the land %.0f m ahead lies tilted, by %.0f degrees", x, (i - Folding::behind) * Folding::step, a * 57.3);
            }
        }
    }
    const Layout l = levels_::restless();
    const Course c(CourseId::Restless);
    moves(c, l.heaves);
    for (size_t i = 0; i < l.heaves.size(); ++i) {
        const Heave& h = l.heaves[i];
        for (double x = 0; x <= h.to + 12; x += 2) CHECK(h.up(x) == 0 && h.lean(x) == 0 && h.wall(x) == 0, "a heave that is over at %.0f m lifts the snow at %.0f", h.to, x);
        for (size_t j = 0; j < i; ++j) for (double x = 0; x < c.length; x += 2)
        {
            const auto lies = [&](const Heave& a) { return a.up(x) == 0 && a.lean(x) == 0 && a.wall(x) == 0; };
            CHECK(lies(h) || lies(l.heaves[j]), "two heaves lie at %.0f m", x);
        }
    }
    // One side stands up like a wall, and the rest of the run stays as it was.
    const Course flat(CourseId::BunnyHill);
    const Folding::Lift lift = Folding::lifted(l.heaves, 225);
    const double lip = lift.at(-l.heaveHalf, l.heaveHalf), face = lift.at(-l.heaveHalf + 0.1, l.heaveHalf) - lift.at(-l.heaveHalf + 1.1, l.heaveHalf);
    CHECK(lip > 8 && face > 2.7 && lift.at(5, l.heaveHalf) == 0 && lift.at(-4, l.heaveHalf) == 0, "a side of the run stands up %.1f m, its face %.1f m for each one across, above a flat floor", lip, face);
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
        // Where time runs backwards it climbs instead, more of it leaves the ground, and none is made or lost.
        snow.reset({0, 0, 0});
        snow.crumb(at, {1, 0, 4}, 1e-3);
        const double had = snow.heapedVolume() + snow.flyingVolume() + snow.packedVolume + snow.lostVolume - snow.addedVolume;
        snow.still.of[Stillness::Place] = {{at, 20, 30, 1, false, 0.7}};
        far_.pos = at;
        for (int k = 0; k < 120; ++k) snow.step(far_, Tuning{}, g, hill, 1 / 120.0);
        int up = 0;
        for (const Grain& it : snow.grains) up += it.vel.z > 0.05;
        CHECK(snow.grains.size() > 60 && up > int(snow.grains.size()) * 8 / 10, "%d of %zu grains rise", up, snow.grains.size());
        for (int k = 0; k < 2400; ++k) snow.step(far_, Tuning{}, g, hill, 1 / 120.0);
        CHECK(snow.grains.size() > 200 && snow.grains.size() < size_t(Snow::maxGrains), "%zu grains after a while", snow.grains.size());
        snow.still.of[Stillness::Place][0].strength = 0;
        for (int k = 0; k < 600; ++k) snow.step(far_, Tuning{}, g, hill, 1 / 120.0);
        CHECK(snow.grains.size() < 40, "%zu grains have not come down again", snow.grains.size());
        CHECK(std::fabs(snow.heapedVolume() + snow.flyingVolume() + snow.packedVolume + snow.lostVolume - snow.addedVolume - had) < 1e-5, "snow is made or lost by rising");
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
