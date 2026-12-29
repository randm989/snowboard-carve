// The shadows that never move, worked out once for a stretch of ground: hills, banks and trees.
// Shared by the browser page and Unreal, which read them from a texture for the price of one lookup.
#pragma once
#include "Daylight.h"
#include <algorithm>
#include <functional>
#include <vector>

namespace board {

// Something that stands on the snow and throws a long shadow.
struct Caster {
    enum Shape { Tree, Post } shape;
    double x, y, height, radius;  // radius at the widest
    int seed;
};

// Where something meets the snow and keeps the sky's light off it, all the way round.
struct Foot { double x, y, radius; };  // radius of what stands there, m

class ShadeMap {
public:
    double x0 = 0, y0 = 0, cell = 0.25;  // the corner nearest the start, and the size of one cell, in metres
    int columns = 0, rows = 0;           // along x, and along y
    std::vector<unsigned char> light;    // 255 is full sun; row by row, x runs fastest
    std::vector<unsigned char> open;     // the same for the sky: less than 255 close round whatever stands on the snow

    // height(x, y) is the ground. The map covers x0..x1, y0..y1.
    void build(double fromX, double toX, double fromY, double toY, double size, const Daylight& day,
               const std::function<double(double, double)>& height, const std::vector<Caster>& casters, const std::vector<Foot>& feet = {}) {
        x0 = fromX; y0 = fromY; cell = size;
        columns = int(std::ceil((toX - fromX) / cell)) + 1;
        rows = int(std::ceil((toY - fromY) / cell)) + 1;
        light.assign(size_t(columns) * size_t(rows), 255);
        coarsen(height);
        shadeGround(day);
        for (const Caster& c : casters) shade(c, day);
        open.assign(light.size(), 255);
        for (const Foot& f : feet) hide(f);
    }

    // How much sun reaches a spot, 0 to 1, for whoever is riding there.
    double at(double x, double y) const {
        const double u = (x - x0) / cell, v = (y - y0) / cell;
        if (light.empty() || u < 0 || v < 0 || u > columns - 1 || v > rows - 1) return 1;
        const size_t i = size_t(std::min(columns - 2.0, u)), j = size_t(std::min(rows - 2.0, v));
        const unsigned char* p = &light[j * size_t(columns) + i];
        const double a = p[0] + (p[1] - p[0]) * (u - double(i)), b = p[columns] + (p[columns + 1] - p[columns]) * (u - double(i));
        return (a + (b - a) * (v - double(j))) / 255;
    }

private:
    static constexpr double coarse = 1;  // metres between the heights kept for the ground
    int across_ = 0, along_ = 0;
    std::vector<float> ground_;

    static double smooth(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }

    void coarsen(const std::function<double(double, double)>& height) {
        along_ = int(std::ceil((columns - 1) * cell / coarse)) + 2;
        across_ = int(std::ceil((rows - 1) * cell / coarse)) + 2;
        ground_.resize(size_t(along_) * size_t(across_));
        for (int j = 0; j < across_; ++j)
            for (int i = 0; i < along_; ++i) ground_[size_t(j) * size_t(along_) + size_t(i)] = float(height(x0 + i * coarse, y0 + j * coarse));
    }

    static double lerpIn(const std::vector<float>& from, int wide, int high, double u, double v) {
        u = std::max(0.0, std::min(wide - 1.001, u));
        v = std::max(0.0, std::min(high - 1.001, v));
        const int i = int(u), j = int(v);
        const float* p = &from[size_t(j) * size_t(wide) + size_t(i)];
        const double a = p[0] + (p[1] - p[0]) * (u - i), b = p[wide] + (p[wide + 1] - p[wide]) * (u - i);
        return a + (b - a) * (v - j);
    }
    double ground(double x, double y) const { return lerpIn(ground_, along_, across_, (x - x0) / coarse, (y - y0) / coarse); }

    // Works away from the sun one line at a time. `shadow` is the height below which a spot is dark: the
    // spot one step nearer the sun, or its own shadow, less what the sun's slope drops over the step.
    void shadeGround(const Daylight& day) {
        const Vec3 sun = day.toSun();
        const double flat = std::hypot(sun.x, sun.y);
        const double dx = sun.x / flat, dy = sun.y / flat, slope = sun.z / flat;
        const bool byX = std::fabs(dx) >= std::fabs(dy);
        const int lines = byX ? along_ : across_, wide = byX ? across_ : along_;
        const double main = byX ? dx : dy, side = (byX ? dy : dx) / std::fabs(main), drop = slope * coarse / std::fabs(main);
        const auto index = [&](int line, int k) { return byX ? size_t(k) * size_t(along_) + size_t(line) : size_t(line) * size_t(along_) + size_t(k); };
        std::vector<float> shadow(ground_.size(), -1e9f), lit(ground_.size(), 1.0f);
        for (int n = 1; n < lines; ++n) {
            const int line = main > 0 ? lines - 1 - n : n, before = main > 0 ? line + 1 : line - 1;
            for (int k = 0; k < wide; ++k) {
                const double at = std::max(0.0, std::min(wide - 1.001, k + side));
                const int a = int(at);
                const auto top = [&](int i) { const size_t s = index(before, i); return double(std::max(ground_[s], shadow[s])); };
                const size_t here = index(line, k);
                shadow[here] = float(top(a) + (top(a + 1) - top(a)) * (at - a) - drop);
                // Paler than a tree's shadow, because a rider can be inside it for a whole bank.
                lit[here] = float(1 - 0.55 * smooth((shadow[here] - ground_[here]) / 0.35 + 0.1));
            }
        }
        for (int j = 0; j < rows; ++j)
            for (int i = 0; i < columns; ++i)
                light[size_t(j) * size_t(columns) + size_t(i)] = (unsigned char)(255 * lerpIn(lit, along_, across_, i * cell / coarse, j * cell / coarse));
    }

    // Darkest under the thing itself, and gone a little way outside it.
    void hide(const Foot& f) {
        const double out = 1.45 * f.radius + 0.6, in = 0.55 * f.radius;
        const int i0 = std::max(0, int(std::ceil((f.x - out - x0) / cell))), i1 = std::min(columns - 1, int((f.x + out - x0) / cell));
        const int j0 = std::max(0, int(std::ceil((f.y - out - y0) / cell))), j1 = std::min(rows - 1, int((f.y + out - y0) / cell));
        for (int j = j0; j <= j1; ++j)
            for (int i = i0; i <= i1; ++i) {
                const double away = std::hypot(x0 + i * cell - f.x, y0 + j * cell - f.y);
                unsigned char& at = open[size_t(j) * size_t(columns) + size_t(i)];
                at = std::min(at, (unsigned char)(255 * smooth((away - in) / (out - in))));
            }
    }

    // Lays one tree's or post's shadow on the ground, following its rises and dips.
    void shade(const Caster& c, const Daylight& day) {
        const Vec3 sun = day.toSun();
        const double flat = std::hypot(sun.x, sun.y);
        const double dx = sun.x / flat, dy = sun.y / flat, slope = sun.z / flat, step = cell * 0.6;
        const double foot = ground(c.x, c.y), longest = std::min(140.0, 3 * c.height / slope);
        for (double t = 0; t < longest; t += step) {
            const double x = c.x - dx * t, y = c.y - dy * t;
            const double up = ground(x, y) + t * slope - foot;  // how high up the tree the sun's ray passes
            if (up > c.height) { if (t > c.height / slope) break; continue; }
            double wide = c.radius;
            if (c.shape == Caster::Tree) {
                const double h = std::max(0.0, up) / c.height;
                if (h < 0.08) wide = 0.14;
                else {
                    // Tiers of branches, each a little ragged.
                    const double tier = h * 7 + c.seed * 0.37, part = tier - std::floor(tier);
                    wide *= std::pow(1 - h, 0.85) * (0.62 + 0.5 * (1 - part)) + 0.02;
                }
            }
            const double soft = 0.12 + 0.009 * t;
            for (double s = -wide - soft; s <= wide + soft; s += step) {
                const int i = int((x - dy * s - x0) / cell + 0.5), j = int((y + dx * s - y0) / cell + 0.5);
                if (i < 0 || j < 0 || i >= columns || j >= rows) continue;
                unsigned char& at = light[size_t(j) * size_t(columns) + size_t(i)];
                at = std::min(at, (unsigned char)(255 * smooth((std::fabs(s) - wide) / soft + 0.5)));
            }
        }
    }
};

}  // namespace board
