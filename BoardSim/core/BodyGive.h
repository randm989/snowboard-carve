// BodyGive: the rider's body as weights on springs, so that what the snow does to the board is seen
// to travel up through them. Standard C++17, no engine dependency. It reads the ride and never
// changes it.
//
// The legs give and push back, the back folds a moment later, the head after that, and the arms are
// loose and last to settle. It is driven by the push of the snow in board::State: a landing in deep
// snow spreads the same speed over a longer time, so the same springs make it soft.
#pragma once
#include "BoardSim.h"

namespace rider {

using board::Vec3;

struct GiveTuning {
    double legs = 2.3, legsDamping = 0.42;  // swings a second, and how soon they stop
    double back = 1.9, backDamping = 0.36;
    double neck = 2.6, neckDamping = 0.32;
    double arms = 1.7, armsDamping = 0.27;
    double fold = 2.0;    // rad/s^2 of folding forward for each m/s^2 more than standing
    double nod = 2.6;     // the same for the head
    double sway = 3.0;    // and for being pushed along the board
    double rattle = 420;  // m/s^2 at the feet for each m that the board's ends are knocked up
    double most = 60;     // m/s^2, no harder hit than this is passed on
};

class BodyGive {
public:
    GiveTuning tune;
    // Added to the pose, in the rider's own axes: X toward the left foot, Y the toes, Z up.
    Vec3 hips, left, right;
    double hipsSide = 0, chestForward = 0, chestSide = 0, headForward = 0, headSide = 0;

    // `gravity` and `pace` are those of the Tuning. `face` is -1 for a goofy rider. `nose` and `tail` are how far the board's ends are bent up, m.
    void step(const board::State& s, double gravity, double pace, double face, double nose, double tail, double dt) {
        if (dt <= 0) return;
        if (!begun_) { before_ = s.vel; begun_ = true; }
        // What pushes on the feet. Along the snow only changes count: a steady turn is leaned into already.
        const Vec3 change = (s.vel - before_) * (1 / (dt * pace * pace)), across = board::cross(s.up, s.heading);
        before_ = s.vel;
        const Vec3 flat{board::dot(change, s.heading) * face, board::dot(change, across) * face, 0};
        const double ease = 1 - std::exp(-dt / 0.25);
        steady_ = steady_ + (flat - steady_) * ease;
        ends_ += ((nose + tail) / 2 - ends_) * ease;
        Vec3 push = flat - steady_;
        push.x = clamp(push.x, 12);
        push.y = clamp(push.y, 12);
        push.z = std::min(tune.most, s.load - gravity * s.up.z);
        if (s.airborne) push = push * 0.35;  // nothing under the feet: the body floats up a little
        else push.z += clamp(tune.rattle * ((nose + tail) / 2 - ends_), 8);
        const double rock = s.airborne ? 0 : (nose - tail) * face * 40;

        const int steps = 1 + int(dt * 120);
        const double h = dt / steps;
        for (int i = 0; i < steps; ++i) {
            // Each part is thrown the other way from the push, and pulls on the next one up.
            const Vec3 hipsPull = spring(hips, hipsSpeed_, push * -1.5, tune.legs, tune.legsDamping, h);
            spring(hipsSide, hipsSideSpeed_, rock, tune.legs * 1.6, tune.legsDamping, h);
            const Vec3 chest = push + hipsPull;  // what is left after the legs have taken their share
            const double folding = spring(chestForward, chestForwardSpeed_, tune.fold * chest.z - tune.sway * push.y, tune.back, tune.backDamping, h);
            const double swaying = spring(chestSide, chestSideSpeed_, tune.sway * push.x - rock * 0.5, tune.back, tune.backDamping, h);
            spring(headForward, headForwardSpeed_, tune.nod * chest.z - 0.5 * folding, tune.neck, tune.neckDamping, h);
            spring(headSide, headSideSpeed_, -0.5 * swaying, tune.neck, tune.neckDamping, h);
            spring(left, leftSpeed_, chest * -1.0, tune.arms, tune.armsDamping, h);
            spring(right, rightSpeed_, chest * -0.9, tune.arms * 1.12, tune.armsDamping, h);  // never quite together
        }
        hold(hips.x, hipsSpeed_.x, -0.08, 0.08);
        hold(hips.y, hipsSpeed_.y, -0.08, 0.08);
        hold(hips.z, hipsSpeed_.z, -0.26, 0.06);
        hold(hipsSide, hipsSideSpeed_, -0.12, 0.12);
        hold(chestForward, chestForwardSpeed_, -0.22, 0.55);
        hold(chestSide, chestSideSpeed_, -0.25, 0.25);
        hold(headForward, headForwardSpeed_, -0.30, 0.45);
        hold(headSide, headSideSpeed_, -0.25, 0.25);
        for (Vec3* hand : {&left, &right}) {
            Vec3& speed = hand == &left ? leftSpeed_ : rightSpeed_;
            hold(hand->x, speed.x, -0.10, 0.10);
            hold(hand->y, speed.y, -0.08, 0.12);
            hold(hand->z, speed.z, -0.20, 0.24);
        }
    }

private:
    Vec3 hipsSpeed_, leftSpeed_, rightSpeed_, before_, steady_;
    double hipsSideSpeed_ = 0, chestForwardSpeed_ = 0, chestSideSpeed_ = 0, headForwardSpeed_ = 0, headSideSpeed_ = 0, ends_ = 0;
    bool begun_ = false;

    static double clamp(double v, double most) { return std::max(-most, std::min(most, v)); }
    // Moves one part and gives back how it sped up, which is what the next part feels.
    template <class T> static T spring(T& at, T& speed, const T& push, double swings, double damping, double h) {
        const double w = 6.283185307 * swings;
        const T pull = at * (-w * w) + speed * (-2 * damping * w), total = pull + push;
        speed = speed + total * h;
        at = at + speed * h;
        return total;
    }
    // A joint that has come to its end stops there.
    static void hold(double& at, double& speed, double least, double most) {
        if (at < least) { at = least; speed = std::max(0.0, speed); }
        if (at > most) { at = most; speed = std::min(0.0, speed); }
    }
};

}  // namespace rider
