// A frozen river sunk into a hill: where its bed lies, how high, and where the ice is. A level gives it as nodes in
// Layout::rivers and Courses.h cuts it out of everything else, so a jump beside it ends at its bank.
// The bed is laid level from bank to bank more than the hill is, which makes the bank toward the top the high one.
// Standard C++17, no engine dependency. All lengths in metres.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace board {

// A place that the middle of the river passes. Everything eases from one to the next.
struct RiverNode {
    double x, y;
    double half = 4.5;   // half the width of the ice
    double bank = 2.4;   // how far each bank reaches out from there: short is a cut bank, long a ramp that can be ridden
    double deep = 1.4;   // how far the ice in the middle lies below the hill
};

class RiverBed {
public:
    static constexpr double level = 0.5;  // how much of the hill's slope the bed leaves out from bank to bank. With all of it, whoever stopped on the ice would stay there

    struct Spot { double out = 1e9, half = 0, bank = 1, deep = 0, x = 0; };  // m from the middle, the river there, and how far down the hill that middle is

    explicit RiverBed(const std::vector<RiverNode>& n) {
        for (size_t i = 0; i + 1 < n.size(); ++i) {
            const RiverNode &a = n[i ? i - 1 : 0], &b = n[i], &c = n[i + 1], &d = n[std::min(n.size() - 1, i + 2)];
            const int parts = std::max(1, int(std::ceil(std::hypot(c.x - b.x, c.y - b.y))));
            for (int k = 0; k < parts; ++k) {
                const double t = double(k) / parts, e = t * t * (3 - 2 * t);
                const auto mid = [&](double RiverNode::*m) { return 0.5 * (2 * b.*m + (c.*m - a.*m) * t + (2 * a.*m - 5 * b.*m + 4 * c.*m - d.*m) * t * t + (3 * b.*m - a.*m - 3 * c.*m + d.*m) * t * t * t); };
                const auto eased = [&](double RiverNode::*m) { return b.*m + (c.*m - b.*m) * e; };
                way_.push_back({mid(&RiverNode::x), mid(&RiverNode::y), eased(&RiverNode::half), eased(&RiverNode::bank), eased(&RiverNode::deep)});
            }
        }
        if (!n.empty()) way_.push_back(n.back());
        // Which pieces reach into each square of the hill.
        x0_ = y0_ = 1e9;
        double x1 = -1e9, y1 = -1e9;
        for (const RiverNode& p : way_) { const double r = p.half + p.bank + cell; x0_ = std::min(x0_, p.x - r); y0_ = std::min(y0_, p.y - r); x1 = std::max(x1, p.x + r); y1 = std::max(y1, p.y + r); }
        if (way_.size() < 2) return;
        nx_ = int((x1 - x0_) / cell) + 1;
        ny_ = int((y1 - y0_) / cell) + 1;
        near_.resize(size_t(nx_) * size_t(ny_));
        for (size_t i = 0; i + 1 < way_.size(); ++i) {
            const RiverNode &a = way_[i], &b = way_[i + 1];
            const double r = std::max(a.half + a.bank, b.half + b.bank) + 1;
            for (int u = int((std::min(a.x, b.x) - r - x0_) / cell); u <= int((std::max(a.x, b.x) + r - x0_) / cell); ++u)
                for (int v = int((std::min(a.y, b.y) - r - y0_) / cell); v <= int((std::max(a.y, b.y) + r - y0_) / cell); ++v)
                    near_[size_t(u) * size_t(ny_) + size_t(v)].push_back(int(i));
        }
    }

    Spot at(double x, double y) const {
        Spot best;
        if (near_.empty() || x < x0_ || y < y0_) return best;
        const int u = int((x - x0_) / cell), v = int((y - y0_) / cell);
        if (u >= nx_ || v >= ny_) return best;
        double least = 1e18, t = 0;
        int on = -1;
        for (int i : near_[size_t(u) * size_t(ny_) + size_t(v)]) {
            const RiverNode &a = way_[size_t(i)], &b = way_[size_t(i) + 1];
            const double dx = b.x - a.x, dy = b.y - a.y, k = std::max(0.0, std::min(1.0, ((x - a.x) * dx + (y - a.y) * dy) / std::max(1e-9, dx * dx + dy * dy)));
            const double ex = a.x + k * dx - x, ey = a.y + k * dy - y, d = ex * ex + ey * ey;
            if (d < least) { least = d; on = i; t = k; }
        }
        if (on < 0) return best;
        const RiverNode &a = way_[size_t(on)], &b = way_[size_t(on) + 1];
        return {std::sqrt(least), a.half + (b.half - a.half) * t, a.bank + (b.bank - a.bank) * t, a.deep + (b.deep - a.deep) * t, a.x + (b.x - a.x) * t};
    }
    // How far the river and not the hill decides the ground there, 0 to 1, and how icy it is. Some snow always sticks to it.
    static double sunk(const Spot& s) { return 1 - ease((s.out - s.half) / s.bank); }
    static double ice(const Spot& s) { return 0.75 - 0.75 * ease((s.out - s.half + 0.4) / 1.2); }

    const std::vector<RiverNode>& way() const { return way_; }  // its middle, metre by metre

private:
    static constexpr double cell = 8;
    static double ease(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
    std::vector<RiverNode> way_;
    std::vector<std::vector<int>> near_;  // pieces by square
    double x0_ = 0, y0_ = 0;
    int nx_ = 0, ny_ = 0;
};

}  // namespace board
