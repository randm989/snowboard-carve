// An avalanche: where its front is, how it moves and what it is made of. Standard C++17, no engine dependency.
//
// It is only a line across the hill that comes down it, further ahead in the woods on both sides than on the run, so that a
// rider with the front behind them still sees it. It touches nothing: Missions.h moves it and says when it has caught
// somebody, SlideWall.h and Life.h draw it, and Ambience.h and Blasts.h let it be heard and felt.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace board {

struct Slide {
    bool on = false;
    double front = 0;     // m down the hill that it has come in the middle of the run
    double speed = 0;     // m/s
    double power = 0;     // 0 to 1: how much snow is in the air. It grows after it breaks loose and settles once it stops
    double arms = 0;      // m that it is ahead of that in the woods
    double clock = 0;     // s since it broke loose
    double lies = 0;      // 0 to 1: it has come to rest and is only a heap
    double rolled = 0;    // s that it has rolled: once it lies still, so do its folds
    double crack = -1e9;  // where the snow broke, for the line it leaves behind
    bool watched = false; // somebody looks up the hill at it, so all of it has to be drawn

    void loose(double x) { *this = {}; on = true; front = crack = x; }

    // Half of what it leaves clear beside the middle for longest: on a wide run it closes in from both sides, on a narrow one it stays
    // back in the woods, so that nobody a few metres off the run is caught by what is ahead of them.
    static double lane(double) { return 14; }
    // How far down it has come `aside` metres from the middle of a run half as wide as `half`.
    double at(double aside, double half) const {
        const double out = std::fabs(aside) - lane(half), t = std::max(0.0, std::min(1.0, (out - 1) / 9));
        return front + arms * t * t * (3 - 2 * t);
    }
    // The same with the ragged edge that it is drawn with.
    double edge(double aside, double half) const { return at(aside, half) + 2.2 * std::sin(0.31 * aside + 0.9 * rolled) + 1.3 * std::sin(0.83 * aside - 1.7 * rolled); }

    double rolls() const { return 1 - lies; }  // 1 as it comes down, 0 when it has come to rest
    void step(double dt) {
        if (!on) return;
        clock += dt;
        rolled += dt * rolls();
        front += speed * dt;
        const double to = speed > 1.5 ? 1 : 0.12;
        power += (to - power) * (1 - std::exp(-dt / (to > power ? 1.2 : 4.0)));
    }
    // How much of it reaches somebody at x: heard from afar, and felt from close by. 0 to 1.
    double felt(double x) const { return on ? power * (0.3 + 0.7 * std::max(0.0, std::min(1.0, 1 - (x - front) / 75))) : 0; }
};

}  // namespace board
