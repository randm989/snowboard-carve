// A scripted player for the campaign's class, for tests and films: any difficulty, either stance, steady or shaky.
#pragma once
#include "Helper.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <string>

namespace board {

// What a player does about the move that is on, from the ride 0.15 s ago.
struct Pupil {
    static constexpr double dt = 1.0 / 120;
    int level; bool goofy; std::mt19937 rng; double shaky;
    double v[4] = {}, wobble[4] = {};
    double hand(int i, double want) {
        std::normal_distribution<double> n;
        wobble[i] += -wobble[i] * dt / 0.4 + shaky * std::sqrt(2 * dt / 0.4) * n(rng);
        want = std::clamp(want + (std::fabs(want) > 0.02 ? wobble[i] : 0), -1.0, 1.0);
        return v[i] += std::clamp(want - v[i], -4 * dt, 4 * dt);
    }
    // On a run where something is taught on the way: `hands` as they would ride it anyway, with what the move that is on asks for.
    // `with` is School::way().
    Input along(Input hands, const State& s, const std::string& key, double with) {
        on_ = key == was_ ? on_ + dt : 0;
        was_ = key;
        if (key.empty()) return hands;
        const double side = with * s.travel;
        if (key == "crouch" || key == "hop-again") { hands.jump = key == "crouch" || std::fmod(on_, 2.0) < 0.6; hands.twist = 0; }
        if (key == "front" || key.rfind("flick", 0) == 0) hands.feet = 1;
        if (key.rfind("flick", 0) == 0 && on_ > 0.35) {
            hands.twist = with;
            if (level == Helper::Expert) { (side > 0 ? hands.right : hands.left) = 0.35; (side > 0 ? hands.left : hands.right) = 0; }
            hands.lean = 0.25 * with;
        }
        if (key == "back" || key == "float") hands.fore = -0.6;
        return hands;
    }
    std::string was_;
    double on_ = 0;
    Input play(const State& s, const std::string& key, double way = 0) {  // `way` is School::way()
        const double heel = goofy ? 1 : -1, side = way && !key.empty() ? way : key == "toes" || key == "lean" ? (level == Helper::Expert ? -heel : heel) : key == "toe-turn" || key == "turn-back" ? -heel : heel;
        const double angle = std::atan2(side * s.heading.y * s.travel, s.heading.x * s.travel), speed = length(s.vel) / ridePace, balanced = s.balancedLean * side / 0.9;
        double edge = 0, lean = 0, twist = 0;
        const bool carve = key == "toe-turn" || key == "heel-turn", stop = key == "stop" || key == "brake" || key == "twist";
        if (level == Helper::Expert) {
            if (key == "toes" || key == "heels") edge = 0.35;
            else if (key == "lean" || carve) {
                const double tilt = std::pow(0.35, 1.3) * 1.05, pull = std::min(speed * speed * std::tan(tilt) / 9 / 9.81, 1.7 * std::sin(tilt) + 0.1);
                lean = (0.5 * std::atan(pull) / 0.9 + 0.5 * balanced);
                edge = s.lean * side > -0.02 ? 0.35 : 0.1;
            } else if (stop) {
                const double e = 1.45 - angle - 0.3 * s.yawRate * side;
                edge = angle < 0.95 ? 0.25 : 0.5;
                lean = angle < 0.95 ? 0.25 : std::max(0.12, 0.3 * balanced + 0.2);
                twist = std::fabs(e) < 0.08 ? 0 : std::clamp(e * 2.5, -1.0, 1.0);
            } else {  // back to pointing down the hill, on a light uphill edge
                const double off = std::atan2(s.heading.y * s.travel, s.heading.x * s.travel), toward = off > 0 ? 1 : -1;
                if (std::fabs(off) > 0.15) { const double hill = dot(cross(s.up, s.heading), {0, 0, 1}) > 0 ? 1 : -1; edge = 0.16 * hill * side; lean = s.balancedLean / 0.9 * side; twist = -toward * side * std::clamp(std::fabs(off), 0.0, 0.5); }
                else lean = s.balancedLean / 0.9 * side;
            }
        } else {
            if (key == "steer" || key == "turn" || key == "turn-back" || key == "lean") twist = 0.4;
            else if (stop) twist = 1;
            else twist = std::clamp(-angle * 1.5, -0.5, 0.5);
            if (level == Helper::Medium) lean = key == "lean" ? std::max(0.25, balanced) : balanced;
        }
        const double feet = hand(0, edge * side), body = hand(1, lean * side * s.travel), turn = hand(2, twist * side);
        return {body, std::max(0.0, -feet), std::max(0.0, feet), turn, 0};
    }
};

}
