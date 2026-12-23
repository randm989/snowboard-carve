// Runs every ride, hard landings and every kind of fall, and reports how far each joint went against
// how far a person's can.
// g++ -std=c++20 -O2 -IBoardSim/core -IBoardSim/tests BoardSim/tests/test_joints.cpp -o test_joints && ./test_joints
#include "RiderPose.h"
#include "rides.h"
#include <cstdio>
#include <string>
using namespace rider;

enum Phase { Riding, Landing, Falling, Tumbling, Rising, PhaseCount };
static const char* const phases[] = {"riding", "landing", "falling", "tumbling", "getting up"};
struct Worst { double least = 1e9, most = -1e9; std::string low, high; };
static Worst worst[PhaseCount][MotionCount];

static double closest = 1e9;  // a hand to the middle of a thigh, riding
static std::string closestIn;
static void look(const Animator& a, Phase phase, const std::string& where) {
    const JointAngles now = anglesOf(a.pose);
    if (phase == Riding) for (int hand : {HandL, HandR}) for (int thigh : {ThighL, ThighR}) {
        const Vec3 hip = a.pose[size_t(thigh)].pos, along = a.pose[size_t(thigh + 1)].pos - hip, at = a.pose[size_t(hand)].pos - hip;
        const double away = length(at - along * std::max(0.0, std::min(1.0, dot(at, along) / dot(along, along))));
        if (away < closest) { closest = away; closestIn = where; }
    }
    for (int m = 0; m < MotionCount; ++m) for (double v : now[size_t(m)]) {
        Worst& w = worst[phase][m];
        if (v < w.least) { w.least = v; w.low = where; }
        if (v > w.most) { w.most = v; w.high = where; }
    }
}

int main() {
    const double dt = 1.0 / 60;
    {   // What is made from angles reads back as the same angles.
        for (double side : {1.0, -1.0}) {
            const Swing s = swingOf(swung({0.9, 0.3, -0.4}, boneWay(side > 0 ? ThighL : ThighR), side), boneWay(side > 0 ? ThighL : ThighR), side);
            const Raised r = raisedOf(raised({1.2, 0.7, 0.5}, boneWay(side > 0 ? UpperArmL : UpperArmR), side), boneWay(side > 0 ? UpperArmL : UpperArmR), side);
            const Trunk t = leaningOf(leaning({0.6, -0.2, 0.4}));
            if (std::fabs(s.bend - 0.9) + std::fabs(s.out - 0.3) + std::fabs(s.turn + 0.4) + std::fabs(r.raise - 1.2) + std::fabs(r.toward - 0.7) + std::fabs(r.turn - 0.5) +
                std::fabs(t.bend - 0.6) + std::fabs(t.side + 0.2) + std::fabs(t.turn - 0.4) > 1e-6) { std::printf("FAIL angles do not read back\n"); return 1; }
        }
    }
    for (const board::Ride& ride : board::rides) for (bool goofy : {false, true}) {
        const board::Course course(ride.course);
        board::BoardSim sim;
        const board::Ground start = course.sample(0, ride.y);
        sim.reset(start.point, board::onPlane({1, 0, 0}, start.normal), 2);
        Animator rider(goofy);
        for (int i = 0; i < int(ride.seconds * 60) && sim.s.fall == board::Fall::None; ++i) {
            const double t = i * dt, wave = t < ride.wait ? 0 : ride.period > 0 ? std::sin((t - ride.wait) * 6.283185307179586 / ride.period) : 1;
            const board::Input in{ride.lean * wave, wave > 0 ? ride.left * wave : ride.right * -wave, wave > 0 ? ride.right * wave : ride.left * -wave, ride.twist * wave};
            for (int k = 0; k < 2; ++k) sim.step(in, course.sample(sim.s.pos.x, sim.s.pos.y), course, dt / 2);
            rider.update(sim.s, in, sim.tune, dt, false, &course);
            if (sim.s.fall == board::Fall::None) look(rider, Riding, ride.name);
        }
    }
    // Held hard on either edge, and landing on it from high up.
    for (bool goofy : {false, true}) for (double edge : {-0.9, -0.5, 0.0, 0.5, 0.9}) for (double skid : {0.0, 1.0}) for (double strain : {0.0, 1.0}) for (double twist : {-1.0, 0.0, 1.0})
        for (double fall : {0.0, 3.0, 8.0}) {
            board::State s;
            board::Tuning tune;
            Animator rider(goofy);
            s.vel = {9, 0, 0};
            const std::string where = "edge " + std::to_string(int(edge * 57)) + " skid " + std::to_string(int(skid)) + " strain " + std::to_string(int(strain)) + " twist " + std::to_string(int(twist)) + " fall " + std::to_string(int(fall));
            for (int i = 0; i < 110; ++i) {
                const double t = i * dt - 0.6;
                s.airborne = fall > 0 && t < 0;
                s.airTime = 0.6 + std::min(0.0, t);
                s.vel.z = s.airborne ? -fall : 0;
                s.load = s.airborne ? 0 : tune.gravity * (1 + 0.6 * std::fabs(edge)) + (t >= 0 ? fall * 10 * std::exp(-t / 0.1) : 0);
                s.edge = edge; s.lean = s.balancedLean = edge * 0.8; s.skid = skid; s.strain = strain; s.yawRate = edge;
                rider.update(s, {0, 0, 0, twist}, tune, dt);
                look(rider, fall > 0 ? Landing : Riding, where);
            }
        }
    const char* names[] = {"", "washed out", "over-edged", "caught edge", "crumpled", "collided", "over the nose"};
    for (board::CourseId id : {board::CourseId::BunnyHill, board::CourseId::BoarderCross, board::CourseId::TreeRun, board::CourseId::Park}) {
        const board::Course course(id);
        for (int kind = 1; kind <= 6; ++kind) for (int side : {-1, 1}) for (double speed : {2.0, 7.0, 13.0}) for (bool goofy : {false, true}) {
            const std::string where = std::string(names[kind]) + (side < 0 ? " heels" : " toes") + " at " + std::to_string(int(speed)) + " m/s on level " + std::to_string(int(id));
            const board::Ground start = course.sample(20, 1);
            board::BoardSim sim;
            sim.reset(start.point, board::onPlane({1, 0, 0}, start.normal), speed);
            Animator rider(goofy), other(goofy);
            other.limp = false;  // as the other riders fall, from far away
            for (int i = 0; i < 40; ++i) for (Animator* a : {&rider, &other}) a->update(sim.s, {}, sim.tune, dt, false, &course);
            sim.s.fall = board::Fall(kind);
            sim.s.lean = 0.6 * side;
            for (int i = 0; i < 360; ++i) {
                for (int k = 0; k < 2; ++k) sim.step({}, course.sample(sim.s.pos.x, sim.s.pos.y), course, dt / 2);
                for (Animator* a : {&rider, &other}) a->update(sim.s, {}, sim.tune, dt, false, &course);
                look(rider, Tumbling, where);
                look(other, Falling, where);
                rider.holdBack(sim.s, dt);
            }
            sim.s.rising = true;
            for (int i = 0; i < 800 && sim.s.rising; ++i) {
                for (int k = 0; k < 2; ++k) sim.step({}, course.sample(sim.s.pos.x, sim.s.pos.y), course, dt / 2);
                rider.update(sim.s, {}, sim.tune, dt, false, &course);
                look(rider, Rising, where);
                rider.holdBack(sim.s, dt);
            }
        }
    }

    int failures = 0;
    const double slack = 5;  // degrees, less than two people measuring the same joint differ by
    std::printf("%-30s %12s", "degrees", "a person");
    for (const char* p : phases) std::printf("%14s", p);
    std::printf("\n");
    for (int m = 0; m < MotionCount; ++m) {
        const Range& r = ranges[size_t(m)];
        std::printf("%-30s %5.0f to %3.0f", r.name, r.least, r.most);
        for (int p = 0; p < PhaseCount; ++p) std::printf("%6.0f to %4.0f", worst[p][m].least / degree, worst[p][m].most / degree);
        std::printf("\n");
    }
    for (int m = 0; m < MotionCount; ++m) for (int p = 0; p < PhaseCount; ++p) {
        const Worst& w = worst[p][m];
        const Range& r = ranges[size_t(m)];
        if (w.least / degree < r.least - slack) { ++failures; std::printf("FAIL %s, %s: %.0f in %s\n", r.name, phases[p], w.least / degree, w.low.c_str()); }
        if (w.most / degree > r.most + slack) { ++failures; std::printf("FAIL %s, %s: %.0f in %s\n", r.name, phases[p], w.most / degree, w.high.c_str()); }
    }
    std::printf("a hand comes within %.0f cm of the middle of a thigh, in %s\n", closest * 100, closestIn.c_str());
    if (closest < 0.115) { ++failures; std::printf("FAIL a hand is in a thigh\n"); }
    std::printf("%d failed\n", failures);
    return failures != 0;
}
