// What an avalanche looks like from in front of it: one wall of rolling cloud along its whole edge, higher than the trees in the woods,
// white where it bulges and inked where it folds. It is one surface, worked out anew twelve times a second like everything that is
// drawn here, and laid out for the eye that looks at it. Life.h draws it. Standard C++17, no engine dependency.
#pragma once
#include "BoardSim.h"
#include "Slide.h"
#include <array>
#include <cstdint>
#include <vector>

namespace board {

class SlideWall {
public:
    // From the foot in front, out over it, up to the crest and down behind: how far into the snow and how high, by its height.
    static constexpr int rows = 27;
    static constexpr double shape[rows][2] = {{0.02, -0.05}, {-0.04, 0}, {-0.09, 0.05}, {-0.12, 0.1}, {-0.14, 0.155}, {-0.15, 0.21}, {-0.15, 0.27}, {-0.145, 0.33}, {-0.13, 0.39}, {-0.11, 0.45}, {-0.09, 0.51}, {-0.065, 0.57}, {-0.04, 0.63},
        {-0.01, 0.69}, {0.02, 0.75}, {0.06, 0.81}, {0.11, 0.865}, {0.17, 0.915}, {0.24, 0.955}, {0.32, 0.985}, {0.41, 1}, {0.51, 0.995}, {0.62, 0.97}, {0.75, 0.92}, {0.92, 0.83}, {1.15, 0.69}, {1.5, 0.45}};

    // How high it stands: `out` m beside the lane it leaves clear, and `behind` m behind its furthest tip.
    static double tall(const Slide& a, double out, double behind, double along, double now) {
        const double woods = ease(out / 22), uneven = 0.5 + 0.5 * std::sin(0.115 * along + 0.7 * now) * std::sin(0.047 * along - 0.31 * now + 1.3);
        return (0.25 + 0.75 * a.power) * a.power * (17 + 4 * woods) * (0.72 + 0.56 * uneven) * (0.40 + 0.60 * ease((behind + std::max(0.0, 14 - a.arms)) / 14)) * (0.34 + 0.66 * a.rolls());
    }

    // place(x, aside): that spot on the snow. emit(a, b, c) takes the three corners of a triangle, each with its own way out and tone.
    struct Corner { Vec3 at, out; double tone; };
    template <class Place, class Emit> void build(const Slide& a, double half, double wide, double from, const Vec3& eye, double eyeAside, Place place, Emit emit) {
        const double now = std::floor(a.rolled * 12) / 12, rests = 1 - a.rolls(), lane = Slide::lane(half), tip = a.front + a.arms;
        // Its edge, in steps that look about equally long from here.
        line_.clear();
        const auto spot = [&](double aside) { return Point{a.edge(aside, half), aside}; };
        Point last = spot(-wide);
        double gone = 1e9;
        for (double aside = -wide; aside <= wide; aside += std::fabs(std::fabs(aside) - lane - 5.5) < 5.5 ? 0.04 : 0.2) {
            const Point p = spot(aside);
            gone += std::hypot(p.x - last.x, p.aside - last.aside);
            last = p;
            if (gone < std::max(0.75, std::min(2.8, 0.024 * std::hypot(p.x - eye.x, p.aside - eyeAside)))) continue;
            gone = 0;
            line_.push_back(p);
        }
        const int n = int(line_.size()), seen = a.watched ? rows : 23;  // whoever is below it never sees its back
        if (n < 3) return;
        points_.resize(size_t(n * rows));
        within_.assign(size_t(n), 0);
        const auto at = [&](int i, int k) -> Corner& { return points_[size_t(i * rows + k)]; };
        double along = 0;
        for (int i = 0; i < n; ++i) {
            const Point &p = line_[size_t(i)], &q = line_[size_t(std::max(0, i - 3))], &r = line_[size_t(std::min(n - 1, i + 3))];
            if (i) along += std::hypot(p.x - line_[size_t(i - 1)].x, p.aside - line_[size_t(i - 1)].aside);
            const double dx = r.x - q.x, da = r.aside - q.aside, l = std::max(1e-6, std::hypot(dx, da)), inX = -da / l, inY = dx / l;
            const double high = tall(a, std::fabs(p.aside) - lane, tip - p.x, p.aside + 0.6 * (p.x - a.front), now);
            const double big = std::max(1.6, std::min(3.4, 0.24 * high)), small = 0.45 * big, puffs = 0.90 * big;
            if (std::max({p.x, q.x, r.x}) < from) { within_[size_t(i)] = 1; continue; }  // behind whoever doesn't look back
            const Vec3 foot = place(p.x, p.aside);
            within_[size_t(i)] = (eye.x - p.x) * inX + (eyeAside - p.aside) * inY > -4;  // it has gone over whoever looks, and a shell has nothing to show from inside
            if (within_[size_t(i)]) continue;
            for (int k = 0; k < seen; ++k) {
                const double *s = shape[k], *before = shape[std::max(0, k - 1)], *after = shape[std::min(rows - 1, k + 1)];
                const double up = (after[1] - before[1]), in = (after[0] - before[0]), m = std::max(1e-6, std::hypot(up, in));
                // The folds roll up the front and back over the crest, and go down the hill with it.
                const double climbs = (k / double(rows - 1)) * 2.1 * high - (1.5 + 2.6 * a.power) * now;
                double fold1 = 0, fold2 = 0;
                const double b1 = bulge(p.aside / big, (p.x - a.front) / big, climbs / big, 1, fold1), b2 = bulge(p.aside / small, (p.x - a.front) / small, climbs / small, 2, fold2);
                const double puff = puffs * (1.25 * b1 + 0.42 * b2 - 0.8);
                // At rest it is no wall any more but a heap, with a long slope before it.
                const double deep = (s[0] + rests * (1.9 * s[1] + 0.35 * k / rows)) * high - puff * up / m, h = s[1] * high + puff * in / m + 0.3 * puff * ease(s[1] / 0.4);
                Corner& c = at(i, k);
                c.at = {foot.x + inX * deep, foot.y + inY * deep, foot.z + h};
                c.tone = (0.12 + 0.88 * ease(fold1 / 0.30)) * (0.42 + 0.36 * rests + (0.58 - 0.36 * rests) * ease((s[1] + 0.45 * (b1 - 0.5)) / 0.62)) * (0.62 + 0.38 * ease(fold2 / 0.28));
            }
        }
        for (int i = 0; i < n; ++i) for (int k = 0; k < seen && !within_[size_t(i)]; ++k) {
            const Vec3 side = at(i + 1 < n && !within_[size_t(i + 1)] ? i + 1 : i, k).at - at(i > 0 && !within_[size_t(i - 1)] ? i - 1 : i, k).at, up = at(i, std::min(seen - 1, k + 1)).at - at(i, std::max(0, k - 1)).at;
            const Vec3 out = cross(side, up);
            at(i, k).out = out * (1 / std::max(1e-9, length(out)));
        }
        const auto send = [&](const Corner& u, const Corner& v, const Corner& w) {
            const Vec3 way = cross(v.at - w.at, u.at - w.at);
            if (dot(way, u.out + v.out + w.out) >= 0) emit(u, v, w); else emit(u, w, v);
        };
        for (int i = 0; i + 1 < n; ++i) {
            if (std::max(line_[size_t(i)].x, line_[size_t(i + 1)].x) < from) continue;
            if (within_[size_t(i)] || within_[size_t(i + 1)]) continue;
            for (int k = 0; k + 1 < seen; ++k) {
                const Corner &p = at(i, k), &q = at(i + 1, k), &r = at(i, k + 1), &s = at(i + 1, k + 1);
                const Vec3 to = p.at - eye;
                if (dot(p.out, to) > 0.35 * length(to) && dot(s.out, s.at - eye) > 0.35 * length(to)) continue;  // looks away
                if ((i + k) % 2) { send(p, q, r); send(q, s, r); } else { send(p, q, s); send(p, s, r); }
            }
        }
    }

    // The heavy snow under the cloud, for whoever it has reached: it comes from behind them, rolls over them and on down the hill.
    template <class Place, class Emit> void flood(const Slide& a, double half, double x0, double aside0, Place place, Emit emit) {
        constexpr int long_ = 41, across = 38;
        constexpr double cell = 0.72;
        const double now = std::floor(a.clock * 12) / 12;
        points_.resize(size_t((long_ + 1) * (across + 1)));
        const auto at = [&](int i, int k) -> Corner& { return points_[size_t(i * (across + 1) + k)]; };
        const double first = (std::floor(x0 / cell) - 16) * cell, left = (std::floor(aside0 / cell) - across / 2) * cell;
        for (int i = 0; i <= long_; ++i) for (int k = 0; k <= across; ++k) {
            const double aside = left + k * cell, lead = a.at(aside, half) + 0.8 * std::sin(1.1 * aside + 2 * now) + 0.5 * std::sin(2.7 * aside - 3 * now) + 1.5, x = std::min(lead, first + i * cell);
            double f1 = 0, f2 = 0;
            const double u = x - 0.75 * (a.front - x0) - 5 * now, b1 = bulge(u / 1.9, aside / 1.9, 1.3 * now, 3, f1), b2 = bulge(u / 0.8, aside / 0.8, 1.7 * now, 4, f2);
            const double deep = std::sqrt(std::max(0.0, std::min(1.0, (lead - x) / 3.5)));
            Corner& c = at(i, k);
            c.at = place(x, aside) + Vec3{0, 0, deep * (0.55 + 1.35 * b1 + 0.35 * b2) - 0.03};
            c.tone = (0.16 + 0.84 * ease(f1 / 0.32)) * (0.70 + 0.30 * ease(f2 / 0.3)) * (0.55 + 0.45 * deep);
        }
        for (int i = 0; i <= long_; ++i) for (int k = 0; k <= across; ++k) {
            const Vec3 n = cross(at(std::min(long_, i + 1), k).at - at(std::max(0, i - 1), k).at, at(i, std::min(across, k + 1)).at - at(i, std::max(0, k - 1)).at);
            at(i, k).out = length(n) > 1e-6 ? n * ((n.z < 0 ? -1 : 1) / length(n)) : Vec3{0, 0, 1};
        }
        for (int i = 0; i < long_; ++i) for (int k = 0; k < across; ++k) {
            const Corner &p = at(i, k), &q = at(i + 1, k), &v = at(i, k + 1), &w = at(i + 1, k + 1);
            if (q.at.x - p.at.x < 1e-3 && w.at.x - v.at.x < 1e-3) continue;  // past its edge
            const auto send = [&](const Corner& e, const Corner& f, const Corner& g) { if (cross(f.at - g.at, e.at - g.at).z >= 0) emit(e, f, g); else emit(e, g, f); };
            send(p, q, w); send(p, w, v);
        }
    }

    static double ease(double t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }

private:
    struct Point { double x, aside; };
    std::vector<Point> line_;
    std::vector<Corner> points_;
    std::vector<char> within_;

    // Round heads packed against each other, as clouds are painted: 1 in the middle of one, 0 in the fold between them.
    static double bulge(double x, double y, double z, std::uint32_t kind, double& fold) {
        const int cx = int(std::floor(x - 0.5)), cy = int(std::floor(y - 0.5)), cz = int(std::floor(z - 0.5));  // the eight nearest are enough
        double least = 9, next = 9;
        for (int i = 0; i <= 1; ++i) for (int j = 0; j <= 1; ++j) for (int k = 0; k <= 1; ++k) {
            std::uint32_t h = std::uint32_t(cx + i) * 73856093u ^ std::uint32_t(cy + j) * 19349663u ^ std::uint32_t(cz + k) * 83492791u ^ kind * 2654435761u;
            h ^= h >> 13; h *= 1274126177u; h ^= h >> 16;
            const double u = cx + i + 0.15 + 0.7 * ((h & 1023) / 1023.0) - x, v = cy + j + 0.15 + 0.7 * ((h >> 10 & 1023) / 1023.0) - y, w = cz + k + 0.15 + 0.7 * ((h >> 20 & 1023) / 1023.0) - z;
            const double d = u * u + v * v + w * w;
            if (d < least) next = least, least = d; else if (d < next) next = d;
        }
        fold = std::sqrt(next) - std::sqrt(least);  // 0 right between two of them
        return std::sqrt(std::max(0.0, 1 - 0.95 * least));
    }
};

}  // namespace board
