// How thick the woods are near the runs, on every level and on the open mountain. Standard C++17, no engine dependency.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace board {

// The trees that make a wood thick near the runs, on top of the scattered ones. Woods round Lake Tahoe have 340 to 620 trunks a hectare
// (Taylor and others 2014, over 10 cm thick), and ours had 100 to 180. They follow the edge of whatever run is there, wherever it is moved.
struct Thicket {
    static constexpr double step = 3.4;      // one spot is tried in each square of this size, m
    static constexpr double share = 0.58;    // how many of them get a tree in the thickest wood
    static constexpr double inTreeRuns = 1.4;  // and that many times as many round a tree run of a level. The mountain's lines get theirs from forest()
    static constexpr double full = 55, none = 90;  // m from a run: as thick as that up to here, and nothing added from there on
    static constexpr double apart = 1.9;     // between two trunks, m
    static constexpr double ahead = 20, branches = 1.9;  // how far down a tree run the track stays in sight, and how wide a tree is that would hide it
    static constexpr double beside = 10, besideCarved = 6, wedge = 20;  // m beside a side trail, less if it is a tree run, and between it and the run where it parts or comes back, that get no more
    static double near(double off) { const double t = std::max(0.0, std::min(1.0, (off - full) / (none - full))); return 1 - t * t * (3 - 2 * t); }
    static double taller(double off) { const double t = std::max(0.0, std::min(1.0, (off - 8) / 20)); return 1 + 0.4 * t * t * (3 - 2 * t); }  // further in they have grown for longer
    static double clump(double x, double y) { return 1 + 0.35 * std::sin(x / 9.1 + 1.6 * std::sin(y / 12.7)) * std::sin(y / 7.3 + 1.4 * std::sin(x / 15.1)); }

    void add(double x, double y) { at_[key(cell(x), cell(y))].push_back({x, y}); }
    bool room(double x, double y) const {
        for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j)
            if (const auto found = at_.find(key(cell(x) + i, cell(y) + j)); found != at_.end())
                for (const auto& p : found->second) if (std::hypot(p[0] - x, p[1] - y) < apart) return false;
        return true;
    }

private:
    static int cell(double v) { return int(std::floor(v / apart)); }
    static int64_t key(int i, int j) { return int64_t(i) * 1000003 + j; }
    std::unordered_map<int64_t, std::vector<std::array<double, 2>>> at_;
};

}  // namespace board
