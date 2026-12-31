// How long a ride has taken. On most runs it counts from the top, and rests while the rider lies in the snow. On a race
// (Level::race) it waits at 0 until they cross the start line, and then nothing stops it but the finish.
// Standard C++17, no engine dependency.
//
// A host keeps one beside its rider:
//     clock.reset();                          at the top, or wherever else a ride begins
//     clock.step(course, state, dt);          after each step, or once a frame. Not up in the lift
//     clock.returned(course, state, time);    back at a saved spot, `time` into the ride
#pragma once
#include "Courses.h"
#include <cmath>
#include <cstdio>
#include <string>

namespace board {

struct RideClock {
    double time = 0, finish = 0;  // s. `finish` is 0 until the line is crossed

    void reset() { *this = {}; }
    void returned(const Course& c, const State& s, double then) {
        time = then;
        was_ = s.pos.x;
        if (s.pos.x <= c.length) finish = 0;
    }
    // Without `ends` nothing comes of the finish line, as in a mission.
    void step(const Course& c, const State& s, double dt, bool ends = true) {
        const double x = s.pos.x, line = c.startLine(), moved = x - was_;
        // How much of this step was ridden past a line, so that times are good to a hundredth of a second.
        const auto past = [&](double at) { return moved > 0 && moved < 5 && was_ <= at ? (x - at) / moved : 1.0; };
        if (line > 0) {
            if (x <= line) time = finish = 0;  // also for somebody who climbs back up to it
            else time += dt * past(line);
        } else if (s.fall == Fall::None || s.rising) time += dt;
        if (ends && finish == 0 && x > c.length && (line > 0 || s.fall == Fall::None || s.rising)) finish = line > 0 && moved > 0 && moved < 5 ? time - dt * past(c.length) : time;
        was_ = x;
    }

    // As a race shows it, 1:08.42.
    static std::string told(double seconds) {
        const long all = std::lround(seconds * 100);
        char t[32];
        std::snprintf(t, sizeof t, "%ld:%02ld.%02ld", all / 6000, all / 100 % 60, all % 100);
        return t;
    }

private:
    double was_ = 0;
};

}  // namespace board
