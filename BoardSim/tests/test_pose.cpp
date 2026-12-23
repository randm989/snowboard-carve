// Checks that the rider's pose holds together through real rides and every fall.
// g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_pose.cpp -o test_pose && ./test_pose
#include "../core/RiderPose.h"
#include "rides.h"
#include <cstdio>
#include <string>
using namespace rider;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    if (!ok && ++failures <= 20) std::printf("FAIL %s\n", what.c_str());
}

// Limbs keep their length, both feet stay on the board, and every number is finite.
static void holdsTogether(const Animator& a, const std::string& where) {
    const auto at = [&](int b) { return a.pose[size_t(b)].pos; };
    for (int b = 0; b < BoneCount; ++b) check(std::isfinite(length(at(b))) && std::isfinite(a.pose[size_t(b)].turn.w), where + ": " + bones[b].name + " is not a number");
    for (int b : {LowerArmL, LowerArmR, CalfL, CalfR, Spine2, Spine3, Neck, Head}) {
        const double real = length(bones[b].rest - bones[bones[b].parent].rest);
        check(std::fabs(length(at(b) - at(bones[b].parent)) - real) < 0.012, where + ": " + bones[b].name + " stretched");
    }
    for (int foot : {FootL, FootR}) {
        const Vec3 onBoard = a.pose[Board].turn.inverse() * (at(foot) - at(Board));
        const Vec3 fitted = bones[foot].rest - bones[Board].rest;
        check(std::fabs(std::fabs(onBoard.x) - std::fabs(fitted.x)) < 0.05 && std::fabs(onBoard.z - fitted.z) < 0.05, where + ": " + bones[foot].name + " came off the board");
    }
}

int main() {
    const double dt = 1.0 / 60;
    // The scripted rides, both stances. Riding, nothing may jump between frames.
    for (const board::Ride& ride : board::rides) for (bool goofy : {false, true}) {
        const board::Course course(ride.course);
        board::BoardSim sim;
        const board::Ground start = course.sample(0, ride.y);
        sim.reset(start.point, board::onPlane({1, 0, 0}, start.normal), 2);
        Animator rider(goofy);
        Vec3 head, hand;
        for (int i = 0; i < int(ride.seconds * 60); ++i) {
            const double t = i * dt, wave = t < ride.wait ? 0 : ride.period > 0 ? std::sin((t - ride.wait) * 6.283185307179586 / ride.period) : 1;
            const board::Input in{ride.lean * wave, wave > 0 ? ride.left * wave : ride.right * -wave, wave > 0 ? ride.right * wave : ride.left * -wave, ride.twist * wave};
            for (int k = 0; k < 2; ++k) sim.step(in, course.sample(sim.s.pos.x, sim.s.pos.y), dt / 2);
            rider.update(sim.s, in, sim.tune, dt);
            holdsTogether(rider, ride.name);
            if (i > 0 && sim.s.fall == board::Fall::None) {
                check(length(rider.pose[Head].pos - head) < 0.12, std::string(ride.name) + ": the head jumped");
                check(length(rider.pose[HandL].pos - hand) < 0.25, std::string(ride.name) + ": the hand jumped");
            }
            head = rider.pose[Head].pos; hand = rider.pose[HandL].pos;
        }
    }
    // Losing balance, the arms and chest go the other way, so the body shows the player which side to lean to.
    for (bool goofy : {false, true}) for (int side : {-1, 1}) for (double middle : {-0.4, 0.0, 0.4}) {
        board::State s;
        board::Tuning tune;
        s.load = tune.gravity;
        s.vel = {8, 0, 0};
        s.lean = s.balancedLean = middle;
        Animator rider(goofy);
        const auto hands = [&] { return (rider.pose[HandL].pos.y + rider.pose[HandR].pos.y) / 2; };
        for (int i = 0; i < 90; ++i) rider.update(s, {}, tune, dt);
        const double before = hands();
        s.balancedLean = middle - side * 0.3;  // the same body, with the support gone from under it
        s.strain = 1;
        double moved = 0;
        for (int i = 0; i < 60; ++i) {
            rider.update(s, {}, tune, dt);
            holdsTogether(rider, "toppling");
            if (i == 24) moved = (hands() - before) * side;
        }
        check(moved < -0.15, "toppling " + std::string(side < 0 ? "left" : "right") + " from a lean of " + std::to_string(middle) + ": the arms did not go the other way");
    }
    // Every fall, each way: ends down on the snow but not under it, then gets back up.
    const char* names[] = {"", "washed out", "over-edged", "caught edge", "crumpled", "collided"};
    for (int kind = 1; kind <= 5; ++kind) for (int side : {-1, 1}) {
        const std::string where = std::string(names[kind]) + (side < 0 ? " heels" : " toes");
        board::State s;
        board::Tuning tune;
        s.load = tune.gravity;
        s.vel = {5, 0, 0};
        Animator rider;
        for (int i = 0; i < 60; ++i) rider.update(s, {}, tune, dt);
        s.fall = board::Fall(kind);
        s.lean = 1.2 * side;
        s.vel = {};
        for (int i = 0; i < 120; ++i) {
            rider.update(s, {}, tune, dt);
            holdsTogether(rider, where);
            for (int b = Pelvis; b < ScarfA1; ++b) check(rider.pose[size_t(b)].pos.z > -0.06, where + ": " + bones[b].name + " under the snow");
        }
        check(rider.pose[Pelvis].pos.z < 0.6 && rider.pose[Head].pos.z < 1.1, where + ": still standing");
        for (int i = 0; i < 180; ++i) { rider.update(s, {}, tune, dt, true); holdsTogether(rider, where + " getting up"); }
        check(rider.pose[Head].pos.z > 1.3, where + ": did not get up");
    }
    std::printf(failures ? "%d pose checks failed\n" : "All pose checks passed\n", failures);
    return failures != 0;
}
