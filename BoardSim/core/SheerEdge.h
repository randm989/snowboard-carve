// The snow is drawn with a corner every metre, and a sheer edge that runs across those at a slant comes out pleated like a curtain: in one row
// the drop falls between two corners, in the next between two others. So the corners nearest to such an edge are moved along the run onto its
// top and its foot, and the squares there are cut the way the edge runs. Standard C++17.
#pragma once
#include <cmath>
#include <vector>
#include "Layout.h"

namespace board {

class SheerEdge {
public:
    explicit SheerEdge(const std::vector<FlowJump>& jumps) {
        for (const FlowJump& j : jumps) if (j.shape.steep > 2 && std::cos(j.yaw) > 0.5) all_.push_back(j);
    }
    bool empty() const { return all_.empty(); }
    // Where the corner belongs that would stand at x, on a grid with one every metre down the run.
    double lay(double x, double y) const {
        for (const FlowJump& j : all_) {
            const double top = along(j, 0, y), nearest = std::floor(x - top + 0.5);
            if (!spans(j, top, y)) continue;
            if (nearest == 0) return top;
            if (nearest == 1) return along(j, j.shape.back() - j.shape.foot / 2, y);
        }
        return x;
    }
    // Whether the square from (x, y) to a metre on, both ways, is to be cut from that corner to the far one and not between the other two.
    bool slants(double x, double y) const {
        for (const FlowJump& j : all_) {
            const double top = along(j, 0, y + 0.5);
            if (j.yaw < 0 && std::fabs(x + 0.5 - top) < 3 && spans(j, top, y + 0.5)) return true;
        }
        return false;
    }

private:
    std::vector<FlowJump> all_;
    static double along(const FlowJump& j, double past, double y) { return j.lip + (past - (y - j.y) * std::sin(j.yaw)) / std::cos(j.yaw); }
    static bool spans(const FlowJump& j, double x, double y) { return std::fabs(j.off(x, y)) < j.half + j.side; }
};

}  // namespace board
