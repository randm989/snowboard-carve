// TriggerFeel: what each foot would feel through the board, as something an adaptive trigger can
// play. Standard C++17, no engine or controller dependency. It only reads the simulation.
//
// The left trigger is the board's left edge and the right trigger its right edge, whatever the stance
// and whichever end leads.
//   too much   loose for as far as the lean can carry the edge. Pressed past that, it waits a moment and then
//              quickly gives a light push back from that place on. Leaning further moves the place further down the pull, and
//              leaning the other way brings it to the top. The moment is there because a flat board is close to
//              the limit on both sides, and going onto an edge opens it up at once
//   catching   the side that is digging in pushes back all the way, without the wait
//   nose under both sides drum slowly, harder the deeper it goes
//   caught     both sides jolt with the speed that was lost, then go limp
// In the air and in a tumble there is nothing to push on, so the triggers go slack.
//
// It is a hint and never something to fight. A finger that presses against a strong push goes through when it ends, and
// that sudden squeeze is itself a fall. So it is light, equally light whatever the speed or the strain, and it fades.
//
// Where it starts is not a rule of its own. Each place along the pull is an edge angle, and the balance in
// BoardSim.h says how strained the rider would be with that much edge and the lean they have. That is at the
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
    double most = 0.25;       // the hardest a trigger ever pushes, whatever for: 2 of the PS5 controller's 8 steps
    double wallFrom = 0.35;   // strain from too much edge at which the pull pushes back; SoundFeel::warnFrom
    double wallKeep = 0.6;    // share of that below which it lets go again, so that it does not come and go
    double wallSure = 0.08;   // lean that has to be missing already, rad
    double wallDelay = 0.10;  // how long a trigger has to be pressed past the lean before anything is felt, s
    double wallRamp = 0.12;   // and from then until it is all there, s
    double wallGone = 0.40;   // how long it takes to fade once the lean can carry the edge again, s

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
            caughtFor_ = 0;
            if (jolt_ > 0.1) left = right = {TriggerForce::Chatter, jolt_, 25};
            jolt_ *= std::exp(-dt / 0.15);
            for (Past& p : past_) p = {};
            lighten();
            return;
        }
        if (pastLean) {
            // Going from one edge to the other trips for an instant too, and that is no catch.
            caughtFor_ = s.catching ? caughtFor_ + dt : 0;
            const bool caught = s.catching && (s.skid > 0.3 || caughtFor_ > 0.05);
            for (int way : {-1, 1}) wall(s, hands, under, tune, way, caught && s.slip * way > 0, dt);
        } else edges(s);
        // Snow running over a buried nose pulls at both feet at once: a slow, heavy drumming that
        // nothing else has, harder the deeper it goes.
        const double nose = noseWarning(s);
        if (nose > 0.08 && !s.catching)
            for (TriggerForce* foot : {&left, &right})
                if (foot->kind != TriggerForce::Wall && 0.25 + 0.75 * nose > foot->strength) *foot = {TriggerForce::Chatter, 0.25 + 0.75 * nose, 9 + 9 * nose};
        lighten();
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
    struct Past { double time = 0, along[TriggerForce::zones] = {}; bool on = false; };  // for how long pressed past the lean, and what is felt of it
    Past past_[2];
    double caughtFor_ = 0;

    // The feet pull against each other, so only what this one has over the other tilts the board its way.
    void wall(const State& s, const Input& hands, const Surface& under, const Tuning& tune, int way, bool caught, double dt) {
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
        const double from = past.on ? wallKeep : 1;
        const bool over = beyond > from * wallSure && strained(pull) > from * wallFrom;
        past.time = over ? past.time + dt : 0;
        past.on = caught || (over && (past.on || past.time > wallDelay));
        // It comes quickly and fades slowly at each place, also when the lean moves the start of it away from the finger.
        double worst = 0, felt = 0;
        for (int i = 0; i < TriggerForce::zones; ++i) {
            worst = std::max(worst, strained((i + 0.5) / TriggerForce::zones));
            const bool here = past.on && (caught || worst > wallFrom || pull * TriggerForce::zones < i + 1);
            past.along[i] = std::max(0.0, std::min(1.0, past.along[i] + (here ? dt / wallRamp : -dt / wallGone)));
            felt = std::max(felt, past.along[i]);
        }
        if (felt <= 0) return;
        side(way) = {TriggerForce::Wall, 1, 0};
        for (int i = 0; i < TriggerForce::zones; ++i) side(way).along[i] = past.along[i];
    }

    void lighten() { for (TriggerForce* f : {&left, &right}) f->strength *= most; }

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
