// The rider's hands: dragged on the snow in a carve, and holding the board in the air.
#include "../core/Replay.h"
#include "../core/RiderSnow.h"
#include "../core/Trials.h"
#include <cstdio>
using namespace board;

static int failed = 0;
#define CHECK(ok, ...) do { const bool good = (ok); std::printf(good ? "pass  " : "FAIL  "); std::printf(__VA_ARGS__); std::puts(""); failed += !good; } while (0)
static constexpr double DT = 1.0 / 120;
enum Out { Neither, Low, High };

// Three seconds on an even slope with one edge and one lean held. side 1 is to the right.
static BoardSim carve(double lean, double trigger, int side, Out out, const Tuning& tune = {}, double speed = 11, bool backward = false) {
    BoardSim b;
    b.tune = tune;
    b.reset({}, {1, 0, 0}, backward ? -speed : speed);
    Ground g;
    const double steep = 12 * 3.14159265 / 180;
    g.normal = {std::sin(steep) * (backward ? -1 : 1), 0, std::cos(steep)};
    for (int i = 0; i < 360 && b.s.fall == Fall::None; ++i) {
        const double k = std::min(1.0, i / 48.0);
        g.point = {b.s.pos.x, b.s.pos.y, -b.s.pos.x * g.normal.x / g.normal.z};
        Input in;
        in.lean = side * lean * k;
        (side * b.s.travel > 0 ? in.right : in.left) = trigger * k;
        in.handRight = out != Neither && (out == Low) == (side > 0);
        in.handLeft = out != Neither && !in.handRight;
        b.step(in, g, DT);
    }
    return b;
}
static double furthest(double trigger, int side, Out out, const Tuning& tune = {}, bool backward = false) {
    double most = 0;
    for (double l = 0; l < 1.005; l += 0.02) if (carve(l, trigger, side, out, tune, 11, backward).s.fall == Fall::None) most = l;
    return most;
}

int main() {
    for (const int side : {1, -1}) for (const bool backward : {false, true}) {
        const double bare = furthest(0.1, side, Neither, {}, backward), low = furthest(0.1, side, Low, {}, backward), high = furthest(0.1, side, High, {}, backward);
        CHECK(low > bare + 0.1 && low < bare + 0.35 && high == bare, "%s%s: the low hand holds a lean of %.2f, against %.2f without and %.2f with the other", side > 0 ? "right" : "left", backward ? ", riding switch" : "", low, bare, high);
    }
    {
        const State a = carve(0.65, 0.3, 1, Neither).s, b = carve(0.65, 0.3, 1, Low).s;
        CHECK(b.handDown > 0.9 && b.lean > a.lean && b.strain < a.strain + 0.02, "on it they lean further, %.2f against %.2f, with no more strain, %.2f against %.2f", b.lean, a.lean, b.strain, a.strain);
        CHECK(length(b.vel) < length(a.vel) && length(b.vel) > 0.85 * length(a.vel), "and it slows them a little, %.1f m/s against %.1f", length(b.vel), length(a.vel));
        // It pushes up, so it is no help against an edge that throws the rider the other way.
        const State c = carve(0.05, 1, 1, Low).s, d = carve(0.05, 1, 1, Neither).s;
        CHECK(c.fall != Fall::None && c.fall == d.fall, "too much edge still throws them");
        Trials off;
        off.on[Trials::Hands] = false;
        Tuning t;
        off.ride(t);
        const State e = carve(0.65, 0.3, 1, Low, t).s;
        CHECK(length(e.pos - a.pos) == 0 && e.handRight == 0, "switched off, the ride is what it was");
    }
    // The body: whoever rides, whichever way, the hand gets to the snow and to the board, and moves there without a jerk.
    for (const bool goofy : {false, true}) for (const int travel : {1, -1}) for (const int side : {1, -1}) {
        const Tuning tune;
        rider::Animator body(goofy);
        State s;
        s.vel = {9.0 * travel, 0, 0}; s.travel = travel; s.load = 13; s.braced = 1;
        s.lean = s.leanTarget = s.balancedLean = 0.68 * side; s.edge = 0.6 * side; s.sideForce = 0.8 * side;
        const bool right = side * travel > 0;
        const int hand = right ? rider::HandR : rider::HandL;
        Vec3 was;
        double jerk = 0;
        for (int i = 0; i < 240; ++i) {
            if (i == 60) (right ? s.handRight : s.handLeft) = 1;
            s.handDown = BoardSim::handOn(s, tune);
            body.update(s, {}, tune, 1.0 / 60);
            const Vec3 now = body.pose[size_t(hand)].pos;
            if (i > 40) jerk = std::max(jerk, length(now - was));
            was = now;
        }
        const double low = body.fingers(right).z, trails = body.trailing(right), other = body.trailing(!right);
        CHECK(low < 0.06 && low > -0.05 && trails > 0.9 && other == 0 && was.y * side > 0.5, "%s, %s, leaning %s: the %s hand is on the snow, fingers at %.2f m", goofy ? "goofy" : "regular", travel > 0 ? "nose first" : "switch", side > 0 ? "right" : "left", right ? "right" : "left", low);
        CHECK(jerk < 0.16, "  and got there in steps of at most %.2f m", jerk);

        // The body comes upright over the lip, as it does in a ride, and the hand stays out for it.
        s.airborne = true;
        s.load = s.handDown = 0;
        jerk = 0;
        for (int i = 0; i < 50; ++i) {
            const double left = std::max(0.0, 1 - i / 15.0);
            s.airTime = i / 60.0;
            s.lean = s.leanTarget = s.balancedLean = 0.68 * side * left; s.edge = 0.6 * side * left; s.sideForce = 0;
            body.update(s, {}, tune, 1.0 / 60);
            const Vec3 now = body.pose[size_t(hand)].pos;
            jerk = std::max(jerk, length(now - was));
            was = now;
        }
        const double off = length(was - Vec3{0, 0.14 * side, 0.02});
        CHECK(off < 0.20 && was.y * side > 0.05 && body.trailing(right) < 0.05, "  in the air it holds the %s edge, %.2f m from the middle of it", side > 0 ? "right" : "left", off);
        CHECK(jerk < 0.20, "  and got there in steps of at most %.2f m", jerk);
    }
    // Losing it with a hand down, the fall takes the arm over, before and after the rider goes down.
    {
        BoardSim sim;
        rider::Animator body;
        const Course c(CourseId::BunnyHill, 1);
        const Ground from = c.sample(40, c.startY);
        sim.reset(from.point, onPlane({1, 0, 0}, from.normal), 6);
        double held = 0, atFall = -1, after = 0;
        for (int i = 0, down = 0; i < 1200 && down < 60; ++i) {
            Input in;
            in.lean = std::min(1.0, i / 60.0); in.right = i < 90 ? 0.4 : 0; in.handRight = true;
            sim.step(in, c.sample(sim.s.pos.x, sim.s.pos.y), c, DT);
            if (i % 2) body.update(sim.s, in, sim.tune, 2 * DT, false, &c);
            if (sim.s.fall == Fall::None) held = std::max(held, body.trailing(true));
            else { if (atFall < 0) atFall = body.trailing(true); ++down; after = body.trailing(true); }
        }
        CHECK(held > 0.8 && atFall >= 0 && atFall < 0.6 && after < 0.02, "a fall lets go of the snow: %.2f at most, %.2f as they go down, %.2f half a second later", held, atFall, after);
    }
    // The snow: a thin line beside the board's, and a few grains.
    {
        const Course c(CourseId::BunnyHill, 1);
        double worn[2] = {}, grains[2] = {}, line = 0;
        for (const int out : {0, 1}) {
            BoardSim sim;
            Snow snow;
            rider::Animator body;
            const Ground from = c.sample(40, c.startY);
            const Vec3 along = onPlane({1, 0, 0}, from.normal);
            sim.reset(from.point, along * (1 / length(along)), 9);
            snow.reset(from.point);
            for (int i = 0; i < 170 && sim.s.fall == Fall::None; ++i) {
                Input in;
                const double k = std::min(1.0, i / 50.0);
                in.lean = 0.7 * k; in.right = 0.5 * k; in.handRight = out;
                const Ground g = snow.under(c.sample(sim.s.pos.x, sim.s.pos.y), sim.s, sim.tune, DT);
                sim.step(in, g, c, DT);
                snow.step(sim.s, sim.tune, g, c, DT);
                if (i % 2) { body.update(sim.s, in, sim.tune, 2 * DT, false, &c); rider::tumble(body, sim.s, c, snow, 2 * DT); }
                grains[out] = std::max(grains[out], double(snow.grains.size()));
            }
            CHECK(sim.s.fall == Fall::None, "a carve on real snow %s", out ? "with a hand down" : "without");
            for (const Snow::Cell& cell : snow.cells) { worn[out] += cell.worn > 0.3; }
            const Vec3 right = cross(sim.s.up, sim.s.heading), tip = body.fingers(1), at = sim.s.pos + sim.s.heading * tip.x + right * tip.y;
            for (double x = -0.2; x < 0.2; x += 0.02) for (double y = -0.2; y < 0.2; y += 0.02) line = std::min(line, out ? snow.heightAt(at.x + x, at.y + y) : 0.0);
        }
        CHECK(line < -0.015 && line > -0.08, "the hand leaves a line %.3f m deep", -line);
        CHECK(worn[1] > worn[0] * 1.03 && worn[1] < worn[0] * 1.6 && grains[1] < grains[0] * 1.6, "small beside what the board does: %.0f cells against %.0f, up to %.0f grains against %.0f", worn[1], worn[0], grains[1], grains[0]);
    }
    // Friends and ghosts see it, and a ride from before there were hands has none.
    {
        bool same = true, none = true;
        for (const double x : {-900.25, -0.01, 0.0, 0.01, 3500.5, 20000.0}) for (int out = 0; out < 4; ++out) {
            Moment m;
            m.s.pos = {x, -12.5, 3};
            m.s.handLeft = out & 1; m.s.handRight = out >> 1;
            const Moment back = Moment::unpack(m.pack().data());
            same = same && std::fabs(back.s.pos.x - x) < 0.006 && std::fabs(back.s.pos.y + 12.5) < 0.006 && back.s.handLeft == m.s.handLeft && back.s.handRight == m.s.handRight;
            Moment::Bytes old = m.pack();
            uint8_t* p = old.data() + 4;
            Moment::put(p, Moment::whole(x * 100, 0x7fffff), 3);
            const Moment then = Moment::unpack(old.data());
            none = none && then.s.handLeft == 0 && then.s.handRight == 0 && std::fabs(then.s.pos.x - x) < 0.006;
        }
        CHECK(same, "both hands go into a moment and come out again");
        CHECK(none, "an older ride is read as before, with none");
    }
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
