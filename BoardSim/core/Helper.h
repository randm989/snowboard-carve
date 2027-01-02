// Helper: does the part of the riding that a player has chosen not to do. Standard C++17, no engine dependency.
//
// There are three levels of control (Josh, 2026-12-24):
//     Beginner  the player twists the board, with either stick. Lean and edges look after themselves.
//     Medium    the player twists and leans, side to side and forward and back, and presses either foot. Edges look after themselves.
//     Expert    the player does all of it. Only a twist stops where the board lies across, see SideHold.h.
//
// It only ever moves the sticks and triggers that a player has, so the ride is the same for everybody and a tree, a
// fall from too high or a landing on the side still ends it. The edge follows the turn that is asked for and never the
// lean, or in Medium nobody could lose their balance. It always sets the edge that a slide leaves behind, so it doesn't catch one.
//
//     helper.reset();                                              when a ride starts
//     in = helper.help(asked, in, sim.s, ground, sim.tune, dt);   each step, after StickLean::aim, with what it was given
#pragma once
#include "BoardSim.h"
#include "SideHold.h"
#include "TailWhip.h"

namespace board {

class Helper {
public:
    enum Level { Beginner, Medium, Expert, LevelCount };
    static const char* nameOf(int level) { static const char* const names[] = {"Beginner", "Medium", "Expert"}; return names[level]; }

    int level = Expert;
    bool holds = true;  // a stick to the side holds the board across, and rolled on brings the other end round; see Trials.h
    bool whips = true;  // weight on the front foot lifts the tail over from side to side; see Trials.h
    bool leans() const { return level >= Medium; }   // the player does
    bool edges() const { return level >= Expert; }

    // For Tuning::assist: help with the lean for a moment after a change of slope or a hard landing. The wider balance
    // that comes with it is for everybody, so a really bad landing can still go wrong.
    static double assistOf(int level) { static const double all[] = {1.0, 0.8, 0.0}; return all[level]; }

    void reset() { spins_ = false; edge_ = lean_ = 0; side_.reset(); tail_.reset(); }

    // `raw` is what the player's hands ask for and `aimed` the same after StickLean. A beginner has nothing else
    // to do with their hands, so what leans for others turns as well, whichever they try first.
    Input help(const Input& raw, const Input& aimed, const State& s, const Ground& ground, const Tuning& tune, double dt) {
        const Vec3 path = SideHold::path(s, ground, tune.pace), down = onPlane(ground.down, s.up);
        double turn = clamp(raw.twist + (leans() ? 0 : raw.lean), -1, 1);
        // Or on the way there: feet and body both well over the same end. Across the hill in a stop, leaning back isn't along the board.
        const bool goesUp = tune.rears > 0 && leans() && !s.airborne && !raw.jump && !side_.rolling() && raw.feet * aimed.fore > 0 && std::min(std::fabs(raw.feet), std::fabs(aimed.fore)) > 0.4;
        const bool up = (std::fabs(s.reared) > 0.1 || goesUp) && !tail_.on();
        spins_ = up || (spins_ && !s.airborne && s.fall == Fall::None && std::fabs(raw.twist) > 0.15);
        const bool butters = spins_;  // on its tail the board spins as far as they turn it, and as it comes down for as long as they still do
        if (holds && !butters) side_.follow(turn, clamp(raw.feet + (leans() ? 0 : raw.fore), -1, 1), s, path, down, dt);
        else side_.reset();
        if (whips && leans() && !raw.jump && !side_.rolling() && !butters) tail_.follow(raw.twist, raw.feet, raw.fore, s, path, tune.pace);
        else tail_.reset();
        Input in = aimed;
        if (!s.airborne) in.leads = side_.leads(turn, s, path);
        if (edges()) {
            if (tail_.on()) tail_.move(in, s, tune);
            else if (side_.end() && !s.airborne && !raw.jump && s.coil <= 0) holdSide(in, s, path, down, tune);
            return in;
        }
        in.left = in.right = 0;  // nothing of theirs to press an edge with
        if (!leans()) in.lean = in.fore = in.feet = 0;
        if (!leans()) { in.flips = {}; if (s.airborne) in.toward = {}; }
        if (!leans()) in.twist = raw.jump ? 0 : turn;  // no winding up: a spin that comes up short needs a body to save it
        if (s.fall != Fall::None) { reset(); return in; }

        // Everything is seen the way the rider is going, whichever end of the board leads, and in the ride's own time.
        const double g = tune.gravity, way = s.travel, speed = length(s.vel) / tune.pace;
        const Vec3 lead = s.heading * way, aside = cross(s.up, lead);
        const double slide = dot(s.vel, aside) / tune.pace;  // positive to the rider's right
        const double across = SideHold::angle(s, path, s.travel);  // how far the board points to the right of the way it goes
        const bool rolls = side_.rolling() && !s.airborne;
        double goes = 0;  // where the end that leads now is to point while the stick is rolled round
        if (rolls) {
            goes = std::remainder(across + side_.left(turn, s, path), 6.283185307);
            turn = std::sin(goes);  // braking for as long as the board lies across
            in.feet = 0;
        }

        // A little stick carves. From there on it turns the board across its path, up to a full stop.
        // Down for a jump the board can't be twisted, so nothing gets ready for a turn that won't come.
        const bool crouched = raw.jump || s.coil > 0;
        const double much = crouched && !s.airborne ? 0 : std::fabs(turn), side = turn < 0 ? -1 : 1;
        const double brake = smooth((much - 0.45) / 0.5);
        if (in.feet < 0 && !butters) in.feet *= 1 - 0.5 * brake;  // all on the back foot, nobody could stop the board from swinging round
        const double hold = std::min(1.0, std::max(0.0, ground.surface.hold));
        // A body goes into a turn before the board comes round, or it is thrown out of it. Who leans for themselves has to know that.
        const double body = s.lean * way, into = leans() ? 1 : clamp((body * side + 0.02) / 0.2, 0, 1) * smooth((across * side + 0.3) / 0.2);
        double goal = rolls ? goes : side * brake * SideHold::most * into;
        // Coming to a stop on a bank they would end up pointing up it, and slide back.
        if (side_.end() && !rolls && speed < 5) goal = side * std::min(goal * side, SideHold::beyond(across, side) + side_.leftOn(side, s, path, down) * side);

        // In a carve the edge is the one inside the turn, no deeper than a body can lean against.
        const double carve = std::min(std::atan(BoardSim::radius(tune, speed) * 0.6 * g / std::max(speed * speed, 1.0)), mostEdge) * smooth(much / 0.75);

        const double front = leans() ? BoardSim::overFoot(s, tune, 1) : 0, rear = leans() ? BoardSim::overFoot(s, tune, -1) : 0;
        if (s.airborne && !leans()) {
            // The board comes down along its path, whichever end is nearer to it.
            const double off = std::fabs(across) < 1.57 ? -across : std::copysign(3.14159265, across) - across;
            in.twist = clamp((s.shifty + off) / tune.airTwist, -1, 1);
        } else if (!s.airborne && !crouched) {
            const double off = std::remainder(goal - across, 6.283185307);
            static const Tuning first;
            // rad/s; a player who leans needs time for it, less over the front foot and none on a rail. A board that is slow to turn stays so.
            const bool rail = tune.railTips > 0 && length(ground.over) > 0;
            const double swing = (rail ? 3.0 : leans() ? 1.7 * (1 + front) : 2.5) * (tune.twistRate / first.twistRate);
            const double bends = speed > 1 ? s.sideForce * way * g / speed : 0;  // the path itself is turning
            const double want = clamp(3 * off, -swing, swing) * smooth(std::max(rolls ? 1 : brake, (std::fabs(off) - 0.06) / 0.15));
            in.twist = clamp(want / tune.twistRate * 1.3 + 0.3 * (want + bends * brake - s.yawRate / tune.pace) * std::min(1.0, std::fabs(want)), -1, 1);
            // The feet start a carve too, all the more on snow that leans the other way and would never let the edge in.
            // An edge hardly turns a slow board, so there they do most of it.
            const double bend = side * std::max(speed * std::tan(carve) / BoardSim::radius(tune, speed), 1.2 * smooth(much / 0.6) * (1 - smooth((speed - 2) / 5)));
            if (!rolls && much > 0.02 && across * side < 0.3) in.twist = clamp(in.twist + (1 - brake) * clamp(0.5 * turn + 1.5 * (bend - s.yawRate / tune.pace), -1, 1), -1, 1);
            in.twist *= 1 - 0.75 * front * (1 - brake);  // a tail without weight swings at a touch
        }

        if (tail_.on()) tail_.move(in, s, tune);
        if (butters && !s.airborne) in.twist = raw.twist;

        // With the weight on the tail a flat board won't be turned, so an edge starts it off.
        double edge = side * carve * (1 - brake * (1 - rear * (1 - smooth(across * side / 0.4))));
        // Turned across, it scrapes: lightly while the board comes round, then as hard as they want to brake.
        const double sideways = smooth((std::fabs(across) - 0.10) / 0.35);
        const double steep = length(down);  // to stop, the snow has to push back harder than the hill pulls
        const double stops = std::asin(clamp((steep + 0.25) / 0.77, 0.4, 0.8));
        const double scrape = std::copysign(0.16 + (stops - 0.16) * brake * smooth(std::fabs(across) / 0.9), across);
        edge += (scrape - edge) * sideways;
        if (!leans() && !s.airborne) {
            // Both are ours, so the edge pushes about as hard as the body is ready for, and catches one that goes too far.
            // Too slow for that, a flat board under them is the better footing.
            const double q = std::tan(clamp(body + falls * s.leanRate * way, -1.1, 1.1));
            const auto pushing = [&](double push) {
                const double size = std::fabs(push), cut = std::atan(BoardSim::radius(tune, speed) * g * size / std::max(speed * speed, 1.0)), slid = std::asin(clamp((size - 0.1) / 0.77, 0, 0.8));
                return std::copysign(cut + (slid - cut) * sideways, push);
            };
            const double less = pushing(q - 0.2), more = pushing(q + 0.2), most = 0.35;
            edge = clamp(edge, std::min(less, most), std::max(more, -most));
        }
        // Whatever they ask for, never the edge that a slide would trip over, and some of the other one to ride up on.
        if (std::fabs(slide) > 0.25 && edge * slide > -0.12 * std::fabs(slide)) edge = std::copysign(std::min(0.18, 0.06 + 0.12 * std::fabs(slide)), -slide);
        if (hold < 0.1) edge = 0;  // on metal or rock an edge has nothing to stand in
        if (s.airborne && std::fabs(across) < 0.15) edge = 0;
        // Coming through straight, the slide changes sides under an edge that was right a moment ago. Then the board lies flat.
        const double soon = -speed * std::sin(across + (s.yawRate / tune.pace - s.sideForce * way * g / std::max(speed, 1.0)) * 0.07);
        if (!s.airborne && edge * soon > 0 && std::fabs(soon) > 0.15) edge = 0;
        const bool unsafe = edge_ * soon > 0 && std::fabs(soon) > 0.15;
        edge_ += (edge - edge_) * (1 - std::exp(-dt / (unsafe || hold < 0.1 ? 0.03 : leans() ? 0.22 : 0.12)));
        const double press = std::pow(std::min(1.0, std::fabs(edge_) / tune.maxEdge), 1 / tune.triggerCurve);
        (edge_ * way > 0 ? in.right : in.left) = press;

        if (!leans()) {
            // The body goes to where the push from the snow and its own weight cancel out.
            double balanced = s.airborne ? 0 : s.balancedLean * way;
            if (!s.airborne && brake > 0 && across * side < 0.5 && across * side > -0.15) balanced = side * std::max(balanced * side, 0.22 * brake);  // ahead of the push that is coming
            lean_ += (balanced - lean_) * (1 - std::exp(-dt / (s.airborne ? 0.3 : 0.05)));
            const double most = std::fabs(across) > 1.75 ? 0.14 : 1;  // going backwards, a stick near its middle lets the ends swap
            in.lean = clamp(lean_ / tune.maxLean, -most, most);
            // Sitting back only holds with some way on, and past that they come forward again before they are over the tail.
            in.fore = foreFor(s, ground.surface) * std::min(1.0, speed / 6);
            in.fore = clamp(in.fore - 6 * std::min(0.0, (s.pitch - s.upright) * way + 0.16), -1, 1);
        }
        return in;
    }

private:
    static constexpr double mostEdge = 0.5;  // rad
    static constexpr double falls = 0.3;  // how far ahead of the body the edge gets under it, s: what a body on its feet takes to go over
    SideHold side_;
    TailWhip tail_;

    // The twist of a player who does everything themselves. It is all theirs until the board is nearly across, where
    // the legs stop it and keep it there. While the stick is rolled round they turn it to where the stick points.
    void holdSide(Input& in, const State& s, const Vec3& path, const Vec3& down, const Tuning& tune) const {
        const double left = side_.leftOn(in.twist, s, path, down);
        const double turns = s.yawRate / tune.pace, most = side_.rolling() ? 2.5 : tune.twistRate;
        const double want = clamp(6 * (left - 0.04 * turns), -most, most);  // rad/s
        const double needs = clamp(want / tune.twistRate * 1.3 + 0.3 * (want - turns), -1, 1);
        if (side_.rolling()) { in.twist = needs; in.feet = 0; }
        else if (std::fabs(in.twist) > 0.2) in.twist = in.twist > 0 ? std::min(in.twist, needs) : std::max(in.twist, needs);
    }

    bool spins_ = false;  // up on one end, or just down from there with the stick still turning the board
    double edge_ = 0, lean_ = 0;  // where they are now, to the rider's right

    static double clamp(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
    static double smooth(double t) { t = clamp(t, 0, 1); return t * t * (3 - 2 * t); }
};

}  // namespace board
