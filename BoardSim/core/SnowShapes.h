// The small shapes a heavy snowfall and the wind leave behind: tree wells, wind scoops with a drift
// behind them, and pillows over buried boulders. Standard C++17, no engine dependency.
//
// They only raise or lower the surface of the snow. Whatever they do to a ride, such as holding a
// slow rider in a well, follows from that shape and the soft snow lying in it.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace board {

struct ShapeTuning {
    // Branches catch the snow, so little of a big fall reaches the trunk. A light fall shows no well.
    double wellFrom = 0.21, wellFull = 0.36;  // soft snow around the tree, m, where wells begin and are deepest
    double well = 1.25;                       // depth of a well beside a middling tree, m
    // Where wind reaches, it fills the well, digs on the side it comes from and drops the snow behind.
    double scoop = 0.38, drift = 0.34;        // m
    double windX = 0.55, windY = 0.835;       // the way it blows, downhill and to the right
    double steepest = 1.35;                   // that any of these sides may stand, rise over run
};

class SnowShapes {
public:
    ShapeTuning tune;

    void clear() { tiles_.clear(); nx_ = ny_ = 0; count_ = {}; }
    // Room for everything between two corners.
    void cover(double x0, double y0, double x1, double y1) {
        clear();
        x0_ = x0;
        y0_ = y0;
        nx_ = int((x1 - x0) / tile) + 1;
        ny_ = int((y1 - y0) / tile) + 1;
        tiles_.resize(size_t(nx_) * size_t(ny_));
    }

    // A tree: how wide its branches reach, half its trunk, the soft snow around it, m, and how much
    // wind gets at it, 0 to 1.
    void tree(double x, double y, double branches, double trunk, double soft, double wind) {
        const double heavy = ease((soft - tune.wellFrom) / (tune.wellFull - tune.wellFrom));
        const double well = tune.well * std::min(1.4, 0.35 + 0.4 * branches) * heavy * (1 - wind);
        if (well > 0.06) {
            Shape s{Well, float(x), float(y), float(trunk + 0.45 * branches), float(trunk + 0.9 + 1.05 * branches), float(-well)};
            gentle(s);
            put(s, s.to);
            ++count_.wells;
        }
        const double blown = wind * std::min(1.0, soft / 0.2);
        if (blown > 0.25) {
            const double size = std::min(1.5, 0.5 + 0.35 * branches);
            put({Scoop, float(x), float(y), float(trunk + 0.1), float(trunk + 1.5 * size), float(-tune.scoop * size * blown)}, trunk + 1.5 * size);
            put({Drift, float(x), float(y), float(0.7 * size + trunk), float(6.5 * size), float(tune.drift * size * blown)}, 6.5 * size);
            ++count_.drifts;
        }
    }
    // Snow heaped round over a boulder or a stump.
    void pillow(double x, double y, double radius, double height) {
        Shape s{Pillow, float(x), float(y), float(radius * 0.3), float(radius), float(height)};
        gentle(s);
        put(s, s.to);
        ++count_.pillows;
    }

    // How far the snow lies above or below where it would without them, m.
    double at(double x, double y) const {
        const int i = int(std::floor((x - x0_) / tile)), j = int(std::floor((y - y0_) / tile));
        if (i < 0 || j < 0 || i >= nx_ || j >= ny_) return 0;
        double low = 0, high = 0;  // shapes that overlap run together and never add up
        for (const Shape& s : tiles_[size_t(i) * size_t(ny_) + size_t(j)]) {
            const double dx = x - double(s.x), dy = y - double(s.y), r2 = dx * dx + dy * dy;
            if (r2 >= double(s.to) * double(s.to)) continue;
            const double r = std::sqrt(r2);
            double h = double(s.height);
            if (s.kind == Drift) {
                const double along = dx * tune.windX + dy * tune.windY, across = -dx * tune.windY + dy * tune.windX;
                if (along <= 0) continue;
                const double wide = double(s.from) * (1 - 0.6 * along / double(s.to)), v = across / wide;
                if (v * v >= 1) continue;
                h *= ease(along / (1.2 * double(s.from))) * (1 - ease(along / double(s.to))) * (1 - v * v) * (1 - v * v);
            } else {
                h *= 1 - ease((r - double(s.from)) / double(s.to - s.from));
                if (s.kind == Scoop && r > 1e-6) h *= ease(0.75 - 0.75 * (dx * tune.windX + dy * tune.windY) / r);
            }
            low = std::min(low, h);
            high = std::max(high, h);
        }
        return low + high;
    }

    struct Count { int wells = 0, drifts = 0, pillows = 0; };
    const Count& count() const { return count_; }

private:
    enum Kind { Well, Scoop, Drift, Pillow };
    struct Shape {
        Kind kind;
        float x, y;
        float from, to;  // the change is whole inside `from` and gone at `to`
        float height;
    };
    static constexpr double tile = 8;  // m
    double x0_ = 0, y0_ = 0;
    int nx_ = 0, ny_ = 0;
    std::vector<std::vector<Shape>> tiles_;  // every shape that reaches into each tile
    Count count_;

    static double ease(double t) {
        t = std::max(0.0, std::min(1.0, t));
        return t * t * (3 - 2 * t);
    }
    // Loose snow slides from a side that is too steep, so a narrow shape is a low one.
    void gentle(Shape& s) const {
        const double most = tune.steepest * double(s.to - s.from) / 1.5;
        s.height = float(std::max(-most, std::min(most, double(s.height))));
    }
    void put(const Shape& s, double reach) {
        const auto cell = [](double v, int n) { return std::max(0, std::min(n - 1, int(std::floor(v / tile)))); };
        if (!nx_) return;
        for (int i = cell(double(s.x) - reach - x0_, nx_); i <= cell(double(s.x) + reach - x0_, nx_); ++i)
            for (int j = cell(double(s.y) - reach - y0_, ny_); j <= cell(double(s.y) + reach - y0_, ny_); ++j) tiles_[size_t(i) * size_t(ny_) + size_t(j)].push_back(s);
    }
};

}  // namespace board
