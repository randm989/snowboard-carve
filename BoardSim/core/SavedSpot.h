// Going back to a spot on the hill instead of the top. Standard C++17, no engine dependency.
//
// The player can save a spot while balanced. Without one, the ride keeps spots of its own
// whenever it has been calm and then stayed up for a while, so a fall is never far from a
// place worth trying again. Going back puts everything as it was: the ride, the snow, the
// rider's pose, the clock and any lesson. It never touches the physics.
//
// How a host runs it:
//     spots.clear();                                  after choosing a course or starting from the top
//     in = spots.ease(in, dt);  then sim.step(in...)   so a return does not start with the wrong hands
//     spots.update(ride, in, ground, course, dt);     after every simulation step
//     spots.save(ride, in);                           when the player asks
//     spots.goBack(ride);                             false if there is nowhere to go back to
//     spots.line();  spots.strength();                what to show, and how strongly
#pragma once
#include "Lessons.h"
#include "RiderPose.h"
#include "Snow.h"
#include <string>
#include <utility>
#include <vector>

namespace board {

// Everything a return has to bring back, wherever the host keeps it.
struct WholeRide {
    State& state;
    Snow& snow;
    Lessons& lessons;
    rider::Animator& animator;
    double& time;
};

struct SpotTuning {
    double calmFor = 0.1;      // s of calm riding before a spot is worth keeping
    double every = 2.0;        // s between the ride's own spots
    double proven = 2.0;       // s the rider has to stay up afterwards for one to count
    int tries = 3;             // returns to one of the ride's own spots before it gives an earlier one
    int kept = 3;              // how many of them it remembers. Each takes 8 MB, nearly all of it snow
    double stuckAfter = 3.0;   // s at rest where the hill cannot start the board again
    double handOver = 0.9;     // s after a return for the saved hands to give way to the player's
};

class SavedSpots {
public:
    SpotTuning tune;
    bool pushes = true;  // the ride can be pushed along on the flat, see Trials.h

    // Forgets every spot.
    void clear() {
        chosen_ = pending_ = false;
        own_ = tries_ = returns_ = 0;
        calm_ = rested_ = down_ = noteAge_ = 0;
        since_ = tune.every;
        easing_ = 0;
        note_ = Note::None;
    }

    bool any() const { return chosen_ || own_ > 0; }
    bool chosen() const { return chosen_; }  // the player's own
    Vec3 place() const { return chosen_ ? mine_.state.pos : own_ > 0 ? spots_[size_t(own_ - 1)].state.pos : Vec3{}; }
    bool stuck() const { return rested_ > tune.stuckAfter; }
    int returns() const { return returns_; }  // since the top, so a finish time can say so

    // The player's own spot, which stays until they save another or start from the top.
    // False if they are too far off balance for it to be of any use.
    bool save(const WholeRide& now, const Input& in) {
        const State& s = now.state;
        const bool fit = s.fall == Fall::None && !s.airborne && !s.catching && s.strain < 0.6 && noseWarning(s) < 0.2;
        note_ = fit ? Note::Saved : Note::Unsteady;
        noteAge_ = 0;
        if (!fit) return false;
        keep(mine_, now, in);
        chosen_ = true;
        pending_ = false;
        own_ = 0;
        return true;
    }

    // For practicing one spot (Practice.h). The ride waits in the place of a spot that was not proven yet, while the player looks about.
    void hold(const WholeRide& now) { pending_ = false; keep(next_, now, {}); }
    void release(const WholeRide& now) { put(now, next_); }
    // The start of a practice, which every return leads back to.
    void plant(const WholeRide& now) {
        clear();
        keep(mine_, now, {});
        chosen_ = true;
        hands_ = {};
        easing_ = tune.handOver;  // the first try begins like all the others
    }

    bool goBack(const WholeRide& now) {
        if (!chosen_) {
            // A spot that keeps ending badly may be the problem, so step back past it.
            if (own_ > 0 && (tries_ >= tune.tries || (tries_ > 0 && stuck()))) { --own_; tries_ = 0; }
            if (own_ == 0) return false;
            ++tries_;
        }
        const Moment& then = chosen_ ? mine_ : spots_[size_t(own_ - 1)];
        put(now, then);
        hands_ = then.hands;
        easing_ = tune.handOver;
        pending_ = false;
        calm_ = rested_ = down_ = 0;
        since_ = 0;
        note_ = Note::None;
        ++returns_;
        return true;
    }

    // The saved hands first, then the player's. After a fall the stick is either let go or still
    // held where it went wrong, and in the middle of a turn either one is another fall.
    Input ease(const Input& live, double dt) {
        if (easing_ <= 0) return live;
        const double left = std::min(1.0, 1.6 * easing_ / tune.handOver), w = left * left * (3 - 2 * left);
        easing_ -= dt;
        const auto mix = [w](double then, double now) { return now + (then - now) * w; };
        return {mix(hands_.lean, live.lean), mix(hands_.left, live.left), mix(hands_.right, live.right), mix(hands_.twist, live.twist), mix(hands_.fore, live.fore), live.jump, mix(hands_.feet, live.feet), live.handLeft, live.handRight, live.toward, live.ahead, live.flips};
    }

    void update(const WholeRide& now, const Input& in, const Ground& ground, const Course& course, double dt) {
        const State& s = now.state;
        device_ = now.lessons.device;
        noteAge_ += dt;
        since_ += dt;
        if (s.fall != Fall::None) { down_ += dt; pending_ = false; calm_ = rested_ = 0; return; }
        down_ = 0;
        const double speed = length(s.vel);
        const bool riding = now.lessons.current() < 0 && s.pos.x < course.length;  // lessons are short, and begin again by themselves

        // At rest where the hill pulls less than the snow holds, or with an end of the board against a trunk, no edge or lean gets going again.
        const Vec3& n = ground.normal;
        const bool held = riding && !s.airborne && !s.walks() && speed < 0.3 && (std::hypot(n.x, n.y) < 1.25 * ground.surface.glide * n.z || BoardSim::against(s, [&](const Vec3& at) { return course.rise(at, n); }));
        rested_ = held ? rested_ + dt : 0;

        if (chosen_ || !riding) { pending_ = false; return; }
        if (pending_ && since_ > tune.proven) {
            pending_ = false;
            if (speed > 1.5) {
                if (own_ == tune.kept) std::rotate(spots_.begin(), spots_.begin() + 1, spots_.end()); else ++own_;
                if (int(spots_.size()) < own_) spots_.resize(size_t(own_));
                std::swap(spots_[size_t(own_ - 1)], next_);
                tries_ = 0;
            }
        }
        // Calm enough to be put back with nothing pressed.
        const bool calm = !s.airborne && !s.walks() && !s.catching && speed > 1.5 && s.strain < 0.5 && noseWarning(s) < 0.1 && s.sink < 0.12 && std::fabs(s.lean) < 0.2 && std::fabs(s.edge) < 0.2
                          && std::fabs(s.leanRate) < 1.0 && std::fabs(s.yawRate) < 0.6 && s.slipAngle < 0.35 && ground.surface.hold > 0;
        calm_ = calm ? calm_ + dt : 0;
        if (!pending_ && since_ >= tune.every && calm_ > tune.calmFor) {
            keep(next_, now, in);
            pending_ = true;
            since_ = 0;
        }
    }

    // One short line, with controls in square brackets as in the lessons. Empty when there is
    // nothing to say.
    std::string line() const {
        const char* const hold = device_ == Device::Keyboard ? "Hold [R]" : device_ == Device::PlayStation ? "Hold [Circle]" : device_ == Device::Xbox ? "Hold [B]" : "Hold [A]";
        if (down_ <= 0 && note_ != Note::None && noteAge_ < noteFor) return note_ == Note::Saved ? "Spot saved" : "Get steady first, then save";
        if (down_ <= 0 && pushes && rested_ > pushFrom && rested_ < pushUntil) return "Hold [push] to push yourself along";  // GameUi knows which key or stick
        if (stuck() || down_ > 0) return std::string(hold) + (any() ? " to go back to your spot" : " to restart");
        return "";
    }
    double strength() const {
        const auto up = [](double v) { return std::max(0.0, std::min(1.0, v)); };
        if (down_ <= 0 && note_ != Note::None && noteAge_ < noteFor) return up((noteFor - noteAge_) / 0.6);
        if (down_ <= 0 && pushes && rested_ > pushFrom && rested_ < pushUntil) return up(2 * (rested_ - pushFrom));
        if (stuck()) return up(rested_ - (pushes ? pushUntil : tune.stuckAfter));
        return up((down_ - 0.6) / 0.4);  // the fall itself comes first
    }

private:
    enum class Note { None, Saved, Unsteady };
    static constexpr double noteFor = 1.8;  // s
    static constexpr double pushFrom = 1.5, pushUntil = 12;  // s at rest: how long they are told how to push, before the way back

    struct Moment {
        State state;
        Snow snow;
        Lessons lessons;
        rider::Animator animator;
        double time = 0;
        Input hands;
    };
    static void keep(Moment& m, const WholeRide& now, const Input& in) {
        m.state = now.state;
        m.snow = now.snow;
        m.lessons = now.lessons;
        m.animator = now.animator;
        m.time = now.time;
        m.hands = in;
    }

    static void put(const WholeRide& now, const Moment& then) {
        now.state = then.state;
        now.snow = then.snow;
        now.snow.dirtyFrom = 0;
        now.snow.dirtyTo = Snow::size - 1;
        now.lessons.resume(then.lessons);
        const bool goofy = now.animator.goofy;
        const double rate = now.animator.posesPerSecond;
        now.animator = then.animator;
        now.animator.goofy = goofy;
        now.animator.posesPerSecond = rate;
        now.time = then.time;
    }

    Moment mine_, next_;
    std::vector<Moment> spots_;  // the ride's own, oldest first
    bool chosen_ = false, pending_ = false;
    int own_ = 0, tries_ = 0, returns_ = 0;
    double calm_ = 0, since_ = 0, rested_ = 0, down_ = 0;
    Input hands_;
    double easing_ = 0;
    Note note_ = Note::None;
    double noteAge_ = 0;
    Device device_ = Device::Keyboard;
};

}  // namespace board
