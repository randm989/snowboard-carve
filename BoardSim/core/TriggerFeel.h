// TriggerFeel: what each foot would feel through the board, as something an adaptive trigger can
// play. Standard C++17, no engine or controller dependency. It only reads the simulation.
//
// The left trigger is the board's left edge and the right trigger its right edge, whatever the stance
// and whichever end leads.
//   too much   loose for as far as the lean can carry the edge. Pressed past that, it waits a moment and then
//              quickly turns firm from that place on. Leaning further moves the place further down the pull, and
//              leaning the other way brings it to the top. The moment is there because a flat board is close to
//              the limit on both sides, and going onto an edge opens it up at once
//   catching   the side that is digging in goes hard at once, pressed or not
//   nose under both sides drum slowly, harder the deeper it goes
//   caught     both sides jolt with the speed that was lost, then go limp
// In the air and in a tumble there is nothing to push on, so the triggers are slack.
//
// Where it turns firm is not a rule of its own. Each place along the pull is an edge angle, and the balance in
// BoardSim.h says how strained the rider would be with that much edge and the lean they have. It starts at the
// strain where the "biting" sound does (SoundFeel.h), so hand and ear agree.
//
// With pastLean off it is as it was before: holding an edge pushes back, harder the more it carries, and
// scrubbing chatters, faster the faster the board slides. See Trials.h.
#pragma once
#include "BoardSim.h"

namespace board {

struct TriggerForce {
    enum Kind { Slack, Push, Chatter, Wall } kind = Slack;
    static constexpr int zones = 10;  // places along the pull that can differ, as many as the PS5 controller has
    double strength = 0;    // 0..1
    double hertz = 0;       // for Chatter
    double along[zones] = {};  // for Wall: share of the strength in each, from the top of the pull down
};

class TriggerFeel {
public:
    TriggerForce left, right;

    bool pastLean = true;     // see above
    double wallFrom = 0.35;   // strain from too much edge at which the pull turns firm; SoundFeel::warnFrom
    double wallFull = 0.7;    // strain at which it is as firm as it gets
    double wallMost = 0.9;    // how firm that is, leaving the rest for a catch
    double wallSure = 0.08;   // lean that has to be missing already, rad
    double wallDelay = 0.10;  // how long a trigger has to be pressed past the lean before anything is felt, s
    double wallRamp = 0.12;   // and from then until it is all there, s
    double wallGone = 0.05;   // how fast it lets go once the lean can carry the edge again, s

    // Only for the way it was before.
    double halfway = 0.3;     // side force that feels half as firm as holding ever gets, g
    double holdLimit = 0.85;  // the most holding can push back
    double looseAt = 0.25;    // how much of the grip is scraping before it chatters
    double ridge = 0.1;       // spacing of the ridges a sliding edge jumps over, m

    void reset() { const bool past = pastLean; *this = TriggerFeel{}; pastLean = past; }

    // `hands` is where the triggers are, and `under` what the board is on.
    void update(const State& s, const Input& hands, const Surface& under, const Tuning& tune, double dt) {
        left = right = {};
        const bool up = s.fall == Fall::None;
        if (!up && wasUp_) jolt_ = std::min(1.0, 0.4 + std::fabs(s.catchImpulse) / 4);
        wasUp_ = up;
        if (!up) {
            if (jolt_ > 0.1) left = right = {TriggerForce::Chatter, jolt_, 25};
            jolt_ *= std::exp(-dt / 0.15);
            for (Past& p : past_) p = {};
            return;
        }
        if (pastLean) {
            wall(s, hands, under, tune, -1, dt);
            wall(s, hands, under, tune, 1, dt);
            // Going from one edge to the other trips for an instant too, and that is no catch.
            caughtFor_ = s.catching ? caughtFor_ + dt : 0;
            if (s.catching && (s.skid > 0.3 || caughtFor_ > 0.05)) side(s.slip) = {TriggerForce::Push, 1, 0};
        } else edges(s);
        // Snow running over a buried nose pulls at both feet at once: a slow, heavy drumming that
        // nothing else has, harder the deeper it goes.
        const double nose = noseWarning(s);
        if (nose > 0.08 && !s.catching)
            for (TriggerForce* foot : {&left, &right})
                if (0.25 + 0.75 * nose > foot->strength) *foot = {TriggerForce::Chatter, 0.25 + 0.75 * nose, 9 + 9 * nose};
    }

    // How strained the rider would be with the board tilted this far onto one side (way: -1 left, 1 right), by having
    // more edge than their lean can carry. 0 while the lean is enough. The sums are those of BoardSim::advance.
    static double tooMuch(const State& s, const Surface& under, const Tuning& tune, double way, double tilt) {
        const double load = std::max(s.load, 1.0), slip = s.slip / tune.pace, along = dot(s.vel, s.heading) / tune.pace;
        const double cut = std::min(1.0, under.hold), hold = std::tanh(std::fabs(slip) / tune.slipScale);
        // The body on its way to where the stick is counts as there: the edge takes as long to bite.
        const double lean = std::max(s.lean * way, s.leanTarget * way);
        const double perch = tune.halfWidth * std::min(1.0, tilt / 0.06) * (1 - cut);
        // The edge on the far side of a slide holds. At once it pushes with the slide there is, and then the turn that it
        // makes, and the hill below, ask for as much as it can give.
        const double grip = under.scrape + under.hold * BoardSim::edgeHolds(tune, tilt, s.skid, length(s.vel));
        const Vec3 right = cross(s.up, s.heading);
        const double uphill = tune.gravity * dot(onPlane({0, 0, 1}, s.up), right) * way;
        const double turn = along * along * std::tan(tilt) / BoardSim::radius(tune, length(s.vel) / tune.pace) * (1 - s.skid) + uphill;
        const double now = slip * way < 0 ? grip * load * hold : 0;
        const double push = std::max(now, std::min(grip * load, turn));
        const double footing = std::min(1.0, std::max(0.0, 1 - tilt / (tune.hardTilt + tune.softTilt * cut)) + grip / tune.balance);
        const double limit = footing * tune.balance * (1 + tune.cradle * s.sink) * tune.gravity;
        return std::max(0.0, (push * std::cos(lean) - load * (std::sin(lean) - perch)) / std::max(limit, 1e-6));
    }

private:
    struct Past { double time = 0, firm = 0, along[TriggerForce::zones] = {}; };  // for how long pressed past the lean, and what is felt of it
    Past past_[2];
    double caughtFor_ = 0;

    // The feet pull against each other, so only what this one has over the other tilts the board its way.
    void wall(const State& s, const Input& hands, const Surface& under, const Tuning& tune, int way, double dt) {
        Past& past = past_[way > 0];
        const double pull = std::max(0.0, std::min(1.0, way > 0 ? hands.right : hands.left));
        const double other = std::pow(std::max(0.0, std::min(1.0, way > 0 ? hands.left : hands.right)), tune.triggerCurve);
        // How far past the lean the ground is already pushing this edge. Foreseeing it is not enough by itself: going
        // onto an edge, the push takes as long to build as the body takes to lean into it.
        const double beyond = s.edge * way > 0.03 ? (s.balancedLean - s.lean) * way : 0;
        const auto strained = [&](double at) {
            const double tilt = (std::pow(at, tune.triggerCurve) - other) * tune.maxEdge;
            if (s.airborne || tilt <= 0) return 0.0;
            return std::max(tooMuch(s, under, tune, way, tilt), beyond > 0 && tilt >= s.edge * way ? s.strain : 0.0);
        };
        if (beyond > wallSure && strained(pull) > wallFrom) {
            past.time += dt;
            if (past.time > wallDelay) past.firm = std::min(1.0, past.firm + dt / wallRamp);
        } else {
            past.time = 0;
            past.firm *= std::exp(-dt / wallGone);
        }
        double worst = 0;
        for (int i = 0; i < TriggerForce::zones; ++i) {
            worst = std::max(worst, strained((i + 0.5) / TriggerForce::zones));
            const double want = std::max(0.0, std::min(1.0, (worst - wallFrom) / (wallFull - wallFrom)));
            if (want > 0 || past.time > 0) past.along[i] += (want - past.along[i]) * (1 - std::exp(-dt / 0.03));  // so that it does not rattle; it lets go as it was
        }
        if (s.airborne || past.firm < 0.05) return;
        side(way) = {TriggerForce::Wall, wallMost * past.firm, 0};
        for (int i = 0; i < TriggerForce::zones; ++i) side(way).along[i] = past.along[i];
    }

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
