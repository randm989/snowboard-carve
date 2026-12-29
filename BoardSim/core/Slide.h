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

    // Half of what it leaves clear beside the middle for longest: on a wide run it closes in from both sides, on a narrow one it stays
    // back in the woods, so that nobody a few metres off the run is caught by what is ahead of them.
    static double lane(double) { return 14; }
    // How far down it has come `aside` metres from the middle of a run half as wide as `half`.
    double at(double aside, double half) const {
        const double out = std::fabs(aside) - lane(half), t = std::max(0.0, std::min(1.0, (out - 1) / 9));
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
    double felt(double x) const { return on ? power * (0.3 + 0.7 * std::max(0.0, std::min(1.0, 1 - (x - front) / 75))) : 0; }

    // One ball of the cloud. They rise at the front, roll back over the top and are gone, over and over.
    struct Ball { double x, aside, high, radius; int look; };
    // Everything to draw, with how high it is over the snow. `wide` is how far it reaches to each side of the run, and nothing
    // further up the hill than `from` is wanted.
    template <class Half, class Use> void balls(double wide, double from, Half half, Use use) const {
        if (!on || power < 0.02) return;
        const auto luck = [](int i, int k) { const double v = std::sin(i * 127.1 + k * 311.7) * 43758.5453; return v - std::floor(v); };
        const double apart = 2.4;
        const int n = int(wide / apart);
        for (int c = -n; c <= n; ++c) {
            const double place = c * apart, mid = lane(half(place)), x = edge(place, mid);
            const double out = std::fabs(place) - mid;  // how far beside the run
            const bool flank = out > 0 && out < 14;
            for (int row = 0; row < 5 && !flank; ++row) {
                const int id = c * 5 + row + 5000;
                const double rate = row < 2 ? 0.75 + 0.4 * luck(id, 1) : 0.3 + 0.15 * luck(id, 1);
                const double turn = clock * rate * (0.35 + 0.65 * power) + luck(id, 2), age = turn - std::floor(turn);
                const int again = int(std::floor(turn)) & 1023;
                // The two rows in front boil up from the snow, the others are the bulk behind them.
                const double swell = std::sin(3.14159265 * std::min(1.0, 0.12 + 0.95 * age));
                const double back = row < 2 ? 0.5 + 5.5 * age + 2 * row : 5.5 + 3.6 * (row - 2) + 3 * age;
                const double high = (row < 2 ? 0.3 + 3.8 * age : 2.4 + 1.6 * (row - 2) + 2.0 * age) * (0.35 + 0.65 * power);
                const double size = (row < 2 ? 0.7 + 0.8 * luck(id, 5 + again) : 1.5 + 0.9 * luck(id, 5 + again)) * (row < 2 ? 0.45 + 0.75 * swell : 0.7 + 0.35 * swell) * (0.3 + 0.7 * power);
                if (x - back < from) continue;
                use(Ball{x - back, place + 2.2 * (luck(id, 3 + again) - 0.5), high, size, 1 + (id * 7 + again) % 90});
            }
            // Where it runs ahead in the woods it is seen from the side, close by, and nothing may hang in the air. So there it is one
            // heap that leans on the snow and rolls in place: low beside the run and at its head, higher behind, each ball against the next.
            if (!flank) continue;
            const double least = std::max(from, front - 4);
            for (int k = 0; x - 0.8 - 1.9 * k > least; ++k) {
                const int id = c * 64 + k + 9000;
                const double turn = 6.2831853 * (clock * (0.35 + 0.3 * luck(id, 1)) + luck(id, 2));
                const double back = 0.8 + 1.9 * k, tall = std::min(0.42 * out, 0.4 * back), grown = 0.65 + 0.35 * std::min(1.0, back / 6);
                const double size = (1.25 + 0.03 * out + 0.45 * luck(id, 5) + 0.15 * std::sin(turn)) * grown * power;
                use(Ball{x - back + 0.9 * (luck(id, 3) - 0.5) + 0.5 * std::cos(turn), place + 1.0 * (luck(id, 4) - 0.5), (0.1 + tall + 0.35 * std::sin(turn) * grown) * power, size, 1 + (id * 7) % 90});
            }
        }
    }
};

}  // namespace board
