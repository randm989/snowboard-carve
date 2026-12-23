// LightLevel: how much work goes into shadows, and which amount suits the graphics it runs on.
// Standard C++17, no engine dependency. The first level is what a laptop with built-in graphics gets.
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>

namespace board {

struct LightLevel {
    const char* name;         // as the player reads it in Settings
    int snowSteps;            // spots the snow looks at on the way to the sun, for LowSun in snow.hlsl; 0 leaves it out
    double shadeCell;         // m, of the shadows that never move, in ShadeMap.h
    int cascades;             // live shadow maps, each covering more than the one before
    double shadowReach;       // m from the eye that things cast live shadows
    int shadowTexels;         // a side of each of those maps; 0 leaves it to the engine
    double shadowTile;        // m, the widest square of the open mountain that casts one
    bool virtualShadows;      // the engine's finer kind, in place of the maps above
    double screenPercentage;  // drawn larger than the window and shrunk, for smoother lines
    double cost;              // time a picture takes beside the first level. A guess: put measured ones here once there are some
};

inline constexpr LightLevel lightLevels[] = {
    {"Simple", 0, 0.25, 2, 60, 0, 32, false, 100, 1.0},
    {"Long shadows", 10, 0.15, 3, 140, 4096, 64, false, 100, 1.5},
    {"Finest", 18, 0.10, 4, 260, 4096, 128, true, 140, 2.6},
};
inline constexpr int lightLevelCount = int(sizeof lightLevels / sizeof *lightLevels);

// Picks a level from how long the graphics take over a picture. A change stops the game for a moment, so
// it only happens in take(), which the host calls at a restart, for a new course or behind a menu.
class LightChooser {
public:
    static constexpr double aim = 7;         // ms, the most a new level may be expected to take
    static constexpr double tooSlow = 9;     // ms, and what makes it leave the one it is on. The gap keeps it from wavering
    static constexpr double enough = 4;      // s of riding to judge by
    static constexpr double settling = 3;    // s after something was built, when pictures take longer than they will

    // Where the last visit left off.
    void start(int level) { level_ = auto_ = std::max(0, std::min(lightLevelCount - 1, level)); }
    // The player's setting: 0 is automatic, and from 1 on one of the levels.
    void choose(int setting) { setting_ = std::max(0, std::min(lightLevelCount, setting)); }
    // A course has just been put up.
    void built() { quiet_ = settling; }

    // One frame of riding, never of a menu. gpuMs is 0 where it is not known.
    void feed(double gpuMs, double dt) {
        if (quiet_ > 0) { quiet_ -= dt; return; }
        if (setting_ > 0 || !(gpuMs > 0)) return;
        // Counted by length, so that the middle one can be read off, which a few very long frames do not move.
        counts_[std::size_t(std::min(double(bins - 1), gpuMs / bin))] += 1;
        total_ += 1;
        seconds_ += dt;
        if (seconds_ < 5 * enough) return;
        for (double& c : counts_) c /= 2;  // older riding counts for less and less
        total_ /= 2; seconds_ /= 2;
    }

    // The usual time of a picture at this level, in ms, or 0 before it is known.
    double measured() const {
        if (seconds_ < enough) return 0;
        double seen = 0;
        for (int i = 0; i < bins; ++i) if ((seen += counts_[std::size_t(i)]) >= total_ / 2) return (i + 0.5) * bin;
        return bins * bin;
    }

    // Moves to the level that suits, and says if that is another one.
    bool take() {
        const int to = setting_ > 0 ? setting_ - 1 : suits();
        if (setting_ == 0) {
            if (to < auto_) barred_ = auto_;  // it was too slow, and stays so until the game is started again
            auto_ = to;
        }
        if (to == level_) return false;
        level_ = to;
        counts_.fill(0);
        total_ = seconds_ = 0;
        built();
        return true;
    }

    int level() const { return level_; }        // the one in use, from 0
    int automatic() const { return auto_; }     // what it has settled on by itself, to start from next time

private:
    static constexpr int bins = 500;
    static constexpr double bin = 0.1;  // ms
    std::array<double, std::size_t(bins)> counts_{};
    double total_ = 0, seconds_ = 0, quiet_ = settling;
    int setting_ = 0, level_ = 0, auto_ = 0, barred_ = lightLevelCount;

    int suits() const {
        const double now = measured();
        if (level_ != auto_ || now <= 0) return auto_;  // nothing to judge it by yet
        int best = 0;
        for (int i = 1; i < barred_; ++i) if (now * lightLevels[i].cost / lightLevels[level_].cost <= aim) best = i;
        return best > level_ || now > tooSlow ? best : level_;  // over tooSlow, best is always a lower one
    }
};

}  // namespace board
