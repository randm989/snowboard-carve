// An avalanche: where its front is, how it moves and what it is made of. Standard C++17, no engine dependency.
//
// It is only a line across the hill that comes down it, further ahead in the woods on both sides than on the run, so that a
// rider with the front behind them still sees it. It touches nothing: Missions.h moves it and says when it has caught
// somebody, Life.h draws it, and Ambience.h and Blasts.h let it be heard and felt.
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
    double crack = -1e9;  // where the snow broke, for the line it leaves behind
    bool watched = false; // somebody looks up the hill at it, so all of it has to be drawn

    void loose(double x) { *this = {}; on = true; front = crack = x; }

    // How far down it has come `aside` metres from the middle of a run half as wide as `half`.
    double at(double aside, double half) const {
        const double out = std::fabs(aside) - half, t = std::max(0.0, std::min(1.0, (out - 1) / 9));
        return front + arms * t * t * (3 - 2 * t);
    }
    // The same with the ragged edge that it is drawn with.
    double edge(double aside, double half) const { return at(aside, half) + 2.2 * std::sin(0.31 * aside + 0.9 * clock) + 1.3 * std::sin(0.83 * aside - 1.7 * clock); }

    void step(double dt) {
        if (!on) return;
        clock += dt;
        front += speed * dt;
        const double to = speed > 1.5 ? 1 : 0.12;
        power += (to - power) * (1 - std::exp(-dt / (to > power ? 1.2 : 4.0)));
    }
    // How much of it reaches somebody at x: heard from afar, and felt from close by. 0 to 1.
    double near(double x) const { return on ? power * (0.3 + 0.7 * std::max(0.0, std::min(1.0, 1 - (x - front) / 75))) : 0; }

    // One ball of the cloud. They rise at the front, roll back over the top and are gone, over and over.
    struct Ball { double x, aside, high, radius; int look; };
    // Everything to draw, with how high it is over the snow. `wide` is how far it reaches to each side of the run, and nothing
    // further up the hill than `from` is wanted.
    template <class Half, class Use> void balls(double wide, double from, Half half, Use use) const {
        if (!on || power < 0.02) return;
        const auto luck = [](int i, int k) { const double v = std::sin(i * 127.1 + k * 311.7) * 43758.5453; return v - std::floor(v); };
        const double apart = 3.4;
        const int n = int(wide / apart);
        for (int c = -n; c <= n; ++c) for (int row = 0; row < 4; ++row) {
            const int id = c * 4 + row + 4000;
            const double rate = row < 2 ? 0.75 + 0.4 * luck(id, 1) : 0.3 + 0.15 * luck(id, 1);
            const double turn = clock * rate * (0.35 + 0.65 * power) + luck(id, 2), age = turn - std::floor(turn);
            const int again = int(std::floor(turn)) & 1023;
            const double aside = c * apart + 2.6 * (luck(id, 3 + again) - 0.5);
            const double x = edge(aside, half(aside));
            // The two rows in front boil up from the snow, the others are the bulk behind them.
            const double swell = std::sin(3.14159265 * std::min(1.0, 0.12 + 0.95 * age));
            const double back = row < 2 ? 0.5 + 5.5 * age + 2 * row : 7.5 + 6.5 * (row - 2) + 3 * age;
            const double high = (row < 2 ? 0.4 + 4.6 * age : 3.0 + 2.6 * (row - 2) + 2.4 * age) * (0.35 + 0.65 * power);
            const double size = (row < 2 ? 1.1 + 1.9 * luck(id, 5 + again) : 3.6 + 1.6 * luck(id, 5 + again)) * (row < 2 ? 0.45 + 0.75 * swell : 0.7 + 0.35 * swell) * (0.3 + 0.7 * power);
            if (x - back < from) continue;
            use(Ball{x - back, aside, high, size, 1 + (id * 7 + again) % 90});
        }
    }
};

}  // namespace board
