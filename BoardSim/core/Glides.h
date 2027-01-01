// Glides: what a rider is doing on a box, a rail or the snow: flat along it, flat across it, or up on one end. Standard C++17, no engine dependency.
//
// The ride has no tricks in it. This only reads the state and puts a name to it, for whatever wants to know, like a run that asks for one.
//
//     glide.step(sim.s, course.beneath(sim.s).surface, dt);      each step
//     glide.kind(); glide.crooked(); glide.name();               "50-50", "crooked tail butter"
#pragma once
#include "BoardSim.h"

namespace board {

class Glide {
public:
    enum Kind { None, FiftyFifty, BoardSlide, TailButter, NoseButter };

    void step(const State& s, const Surface& under, double dt) {
        const bool rides = !s.airborne && s.fall == Fall::None && length(s.vel) > 0.5;
        const bool metal = rides && under.hold < 0.1 && under.scrape < 0.2;  // or the bark of a log, but never rock
        // Up on an end it has to come down further than it went up, so that a wobble isn't two of them.
        const double up = std::fabs(s.reared), side = across(s);
        const bool stands = rides && up > (onEnd(kind_) ? 0.08 : 0.16);
        const bool over = side > (kind_ == BoardSlide ? 0.95 : 1.1);
        Kind now = None;
        // The end that follows is the tail, in switch too. Spun round on it, it is still the same butter.
        if (stands) now = onEnd(kind_) && s.reared * stood_ > 0 ? kind_ : s.reared * s.travel > 0 ? TailButter : NoseButter;
        else if (metal) now = over ? BoardSlide : FiftyFifty;
        stood_ = stands ? s.reared : 0;
        metal_ = metal;
        crooked_ = now != None && now != BoardSlide && side > (crooked_ ? 0.20 : 0.30);
        if (now != kind_) { kind_ = now; held_ = 0; }
        else held_ += dt;
    }
    void reset() { *this = {}; }

    Kind kind() const { return kind_; }
    bool crooked() const { return crooked_; }   // the board points well off the way it goes
    bool onMetal() const { return metal_; }
    double held() const { return held_; }       // s in this one so far
    const char* name() const {
        switch (kind_) {
            case FiftyFifty: return crooked_ ? "crooked 50-50" : "50-50";
            case BoardSlide: return "boardslide";
            case TailButter: return crooked_ ? "crooked tail butter" : "tail butter";
            case NoseButter: return crooked_ ? "crooked nose butter" : "nose butter";
            default: return "";
        }
    }
    // How far the board lies off the way it goes, 0 to a quarter turn, rad.
    static double across(const State& s) {
        const Vec3 flat = onPlane(s.vel, s.up);
        return std::acos(std::min(1.0, std::fabs(dot(flat, s.heading)) / std::max(length(flat), 1e-6)));
    }

private:
    static bool onEnd(Kind k) { return k == TailButter || k == NoseButter; }
    Kind kind_ = None;
    bool crooked_ = false, metal_ = false;
    double held_ = 0, stood_ = 0;
};

}  // namespace board
