// TriggerFeel: what each foot would feel through the board, as something an adaptive trigger can
// play. Standard C++17, no engine or controller dependency. It only reads the simulation.
//
// The left trigger is the board's left edge and the right trigger its right edge. Everything
// comes from the force the ground is putting on that edge:
//   holding    the edge pushes back, harder the more it carries
//   scrubbing  the push gives way to a chatter, faster the faster the board slides
//   catching   the side that is digging in goes hard at once, pressed or not
//   nose under both sides drum slowly, harder the deeper it goes
//   caught     both sides jolt with the speed that was lost, then go limp
// In the air, on metal and in a tumble there is nothing to push on, so the triggers are slack.
#pragma once
#include "BoardSim.h"

namespace board {

struct TriggerForce {
    enum Kind { Slack, Push, Chatter } kind = Slack;
    double strength = 0;  // 0..1
    double hertz = 0;     // for Chatter
};

class TriggerFeel {
public:
    TriggerForce left, right;

    double halfway = 0.3;     // side force that feels half as firm as holding ever gets, g
    double holdLimit = 0.85;  // the most holding can push back, leaving the rest for a catch
    double looseAt = 0.25;    // how much of the grip is scraping before it chatters
    double ridge = 0.1;       // spacing of the ridges a sliding edge jumps over, m

    void reset() { left = right = {}; jolt_ = 0; wasUp_ = true; }

    void update(const State& s, double dt) {
        left = right = {};
        const bool up = s.fall == Fall::None;
        if (!up && wasUp_) jolt_ = std::min(1.0, 0.4 + std::fabs(s.catchImpulse) / 4);
        wasUp_ = up;
        if (!up) {
            if (jolt_ > 0.1) left = right = {TriggerForce::Chatter, jolt_, 25};
            jolt_ *= std::exp(-dt / 0.15);
            return;
        }
        edges(s);
        // Snow running over a buried nose pulls at both feet at once: a slow, heavy drumming that
        // nothing else has, harder the deeper it goes.
        const double nose = noseWarning(s);
        if (nose > 0.08 && !s.catching)
            for (TriggerForce* foot : {&left, &right})
                if (0.25 + 0.75 * nose > foot->strength) *foot = {TriggerForce::Chatter, 0.25 + 0.75 * nose, 9 + 9 * nose};
    }

private:
    void edges(const State& s) {
        const double force = std::fabs(s.sideForce);
        if (s.airborne || force < 0.01) return;

        if (s.catching) {
            // The ground pushes on the side that leads, whichever trigger is being held.
            side(s.slip) = {TriggerForce::Push, 1, 0};
            return;
        }
        // Snow heaped against a flat side can be felt before it catches.
        TriggerForce& pressed = side(s.slip * s.edge > 0 || std::fabs(s.edge) < 0.03 ? s.slip : s.edge);
        if (s.skid > looseAt) pressed = {TriggerForce::Chatter, std::min(1.0, 1.3 * force * s.skid), std::min(120.0, std::max(8.0, std::fabs(s.slip) / ridge))};
        else pressed = {TriggerForce::Push, holdLimit * force / (force + halfway), 0};
    }

    double jolt_ = 0;
    bool wasUp_ = true;
    TriggerForce& side(double way) { return way < 0 ? left : right; }
};

}  // namespace board
