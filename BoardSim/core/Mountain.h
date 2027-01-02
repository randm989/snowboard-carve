// One continuous mountain to explore: ground, forest, groomed runs and worn tree lines.
// Standard C++17, no engine dependency. x runs downhill and y to the right, in metres.
//
// The ground is a smooth height grid. On top of it lies the wear: snow that riders have packed
// down, scraped out of the trench and pushed up on the outside of their turns. Wear is only a
// change of height and a share of packed snow, so a worn line feels different through the same
// physics as everything else. Wear::press is the one way to make it: the scripted riders who wore
// the lines in, the player, and later friends all go through it.
#pragma once
#include "BoardSim.h"
#include "Bits.h"
#include "Lift.h"
#include "Peak.h"
#include "Places.h"
#include "SnowShapes.h"
#include "Thicket.h"
#include "TreeRun.h"
#include <array>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace board {

// Repeatable noise from whole numbers only, so that every machine grows the same mountain.
namespace grow {
inline uint32_t hash(int x, int y, uint32_t seed) {
    uint32_t h = seed * 0x9E3779B1u ^ uint32_t(x) * 0x85EBCA77u ^ uint32_t(y) * 0xC2B2AE3Du;
    h = (h ^ (h >> 15)) * 0x2C1B3C6Du;
    h = (h ^ (h >> 12)) * 0x297A2D39u;
    return h ^ (h >> 15);
}
inline double chance(int x, int y, uint32_t seed) { return double(hash(x, y, seed) >> 8) / 16777216.0; }
// Smooth, about -1 to 1, with hills about one unit across.
inline double noise(double x, double y, uint32_t seed) {
    const double fx = std::floor(x), fy = std::floor(y), u = x - fx, v = y - fy;
    const int ix = int(fx), iy = int(fy);
    const auto corner = [&](int i, int j) {
        static constexpr double ways[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {.70710678, .70710678}, {-.70710678, .70710678}, {.70710678, -.70710678}, {-.70710678, -.70710678}};
        const double* w = ways[hash(ix + i, iy + j, seed) & 7];
        return w[0] * (u - i) + w[1] * (v - j);
    };
    const double su = u * u * u * (u * (u * 6 - 15) + 10), sv = v * v * v * (v * (v * 6 - 15) + 10);
    const double a = corner(0, 0), b = corner(1, 0), c = corner(0, 1), d = corner(1, 1);
    return 1.6 * ((a + (b - a) * su) * (1 - sv) + (c + (d - c) * su) * sv);
}
inline double ease(double t) {
    t = std::max(0.0, std::min(1.0, t));
    return t * t * (3 - 2 * t);
}
// Weights of four neighbours for a curve with no steps in height, slope or bend.
inline void spline(double t, double w[4]) {
    const double s = 1 - t;
    w[0] = s * s * s / 6;
    w[1] = (3 * t * t * t - 6 * t * t + 4) / 6;
    w[2] = (3 * s * s * s - 6 * s * s + 4) / 6;
    w[3] = t * t * t / 6;
}
// Does work(0) to work(count - 1), whose order must not matter. A host with threads can set its own way
// of sharing it out before the mountain is made, which cuts the wait at the start.
inline std::function<void(int count, const std::function<void(int)>& work)>& spread() {
    static std::function<void(int, const std::function<void(int)>&)> way = [](int count, const std::function<void(int)>& work) { for (int i = 0; i < count; ++i) work(i); };
    return way;
}
}  // namespace grow

struct WearTuning {
    double powder = 0.32;     // loose snow lying on the mountain, m
    double settle = 0.55;     // how much lower it lies once fully packed, as a share of that
    double pack = 0.16;       // share of what is still loose that one pass packs
    double push = 0.022;      // snow moved to the outside of a turn by one pass, m per g of side force
    double scrape = 0.012;    // and by a skid, m per pass
    double plane = 0.60;      // share of a bump or hollow that one pass of the board levels
    double deepest = 0.45;    // m
    double highest = 0.50;
    double repose = 0.30;     // steepest a packed bank stands, rise over run
};

// One moment of a ride, as far as the snow is concerned. Small enough to keep, or to send to friends.
struct Pass {
    double x = 0, y = 0;    // where the board was
    double vx = 0, vy = 0;  // and how fast it went, m/s
    double push = 0;        // side force, g
    double skid = 0;
    double moved = 0;       // m since the last one
};

// What riders have done to the snow. Only ground that has been ridden takes up any room.
class Wear {
public:
    static constexpr double cell = 0.5;  // m
    static constexpr int side = 16;      // cells across a tile
    static constexpr double tileSize = cell * side;
    struct Tile {
        std::array<float, side * side> height{};  // m, against untouched snow
        std::array<float, side * side> packed{};  // 0 to 1
    };
    struct Mark { double height = 0, packed = 0; };

    WearTuning tune;

    Mark at(double x, double y) const {
        if (tiles_.empty()) return {};
        const double gx = x / cell - 0.5, gy = y / cell - 0.5;
        const int ix = int(std::floor(gx)), iy = int(std::floor(gy));
        // Nearly every spot on the mountain is untouched, so look for tiles before cells.
        const Tile* t[2][2];
        const int ax = floorDiv(ix - 1), bx = floorDiv(ix + 2), ay = floorDiv(iy - 1), by = floorDiv(iy + 2);
        t[0][0] = find(ax, ay);
        t[0][1] = by == ay ? t[0][0] : find(ax, by);
        t[1][0] = bx == ax ? t[0][0] : find(bx, ay);
        t[1][1] = bx == ax ? t[0][1] : by == ay ? t[1][0] : find(bx, by);
        Mark m;
        if (!t[0][0] && !t[0][1] && !t[1][0] && !t[1][1]) return m;
        double wx[4], wy[4];
        grow::spline(gx - ix, wx);
        grow::spline(gy - iy, wy);
        for (int j = 0; j < 4; ++j) {
            for (int i = 0; i < 4; ++i) {
                const int cx = ix - 1 + i, cy = iy - 1 + j;
                const Tile* tile = t[floorDiv(cx) != ax][floorDiv(cy) != ay];
                if (!tile) continue;
                const size_t k = slot(cx, cy);
                const double w = wx[i] * wy[j];
                m.height += w * double(tile->height[k]);
                m.packed += w * double(tile->packed[k]);
            }
        }
        return m;
    }

    // Whether a ride touches the snow at this moment, and how. `moved` is the distance since the last one.
    static bool touches(const State& s, double moved, Pass& out) {
        if (s.airborne || s.fall != Fall::None || moved <= 0 || std::hypot(s.vel.x, s.vel.y) < 0.3) return false;
        out = {s.pos.x, s.pos.y, s.vel.x, s.vel.y, s.push, s.skid, moved};
        return true;
    }
    // Presses the snow for one moment of a ride. Call it with the ride's state every 0.2 m or so.
    void press(const State& s, double moved) {
        Pass p;
        if (touches(s, moved, p)) press(p);
    }
    void press(const Pass& s) {
        const double speed = std::hypot(s.vx, s.vy);
        const double fx = s.vx / speed, fy = s.vy / speed;  // along the track, and to its right
        const double rx = -fy, ry = fx;
        const double share = s.moved / 0.5;  // the footprint is half a metre long, so a pass adds up to one
        // The board pushes snow the way it presses: away from the centre of the turn.
        const double outward = s.push < 0 ? 1 : -1;  // ground pushes left, so snow goes right
        const double shift = std::min(0.06, tune.push * std::fabs(s.push) + tune.scrape * s.skid * std::min(1.0, speed / 5)) * share;
        for (int i = -2; i <= 2; ++i) {
            const double v = i * 0.5, x = s.x + rx * v, y = s.y + ry * v;
            const double w = (i == 0 ? 0.4 : i == 1 || i == -1 ? 0.3 : 0.1) * 0.75 * share;
            // The stiff board rides over hollows and shaves bumps along its length.
            const double here = at(x, y).height;
            const double level = (at(x + fx * 1.4, y + fy * 1.4).height + at(x - fx * 1.4, y - fy * 1.4).height + at(x + fx * 0.7, y + fy * 0.7).height + at(x - fx * 0.7, y - fy * 0.7).height) / 4;
            add(x, y, (level - here) * tune.plane * w, 0);
            pack(x, y, tune.pack * w);
            add(x, y, -shift * w, 0);
        }
        // It lands beside the track and builds the bank.
        for (double v : {1.2, 1.7, 2.2, 2.7}) add(s.x + rx * outward * v, s.y + ry * outward * v, shift * 0.25, 0.02 * share);
    }

    // Lets banks slump to what snow can stand, and rounds off single bumps. For after many passes.
    void slump(int rounds) { slump(rounds, keys()); }
    void slump(int rounds, const std::vector<int64_t>& where) {
        const double limit = tune.repose * cell;
        for (int n = 0; n < rounds; ++n) {
            for (int64_t key : where) {
                const int tx = int(key >> 32), ty = int(int32_t(key & 0xffffffff));
                for (int j = 0; j < side; ++j) {
                    for (int i = 0; i < side; ++i) {
                        const int cx = tx * side + i, cy = ty * side + j;
                        for (int k = 0; k < 2; ++k) {
                            const int nx = cx + (k == 0), ny = cy + (k == 1);
                            const double d = height(cx, cy) - height(nx, ny);
                            if (std::fabs(d) <= limit) continue;
                            const double move = (std::fabs(d) - limit) / 2 * (d > 0 ? 1 : -1);
                            cellAt(cx, cy, true)->height[slot(cx, cy)] -= float(move);
                            cellAt(nx, ny, true)->height[slot(nx, ny)] += float(move);
                        }
                    }
                }
            }
        }
    }

    size_t tileCount() const { return tiles_.size(); }
    std::vector<int64_t> keys() const {  // in a steady order, whatever the machine
        std::vector<int64_t> list;
        for (const auto& t : tiles_) list.push_back(t.first);
        std::sort(list.begin(), list.end());
        return list;
    }
    const Tile* tile(int64_t key) const { const auto f = tiles_.find(key); return f == tiles_.end() ? nullptr : &f->second; }
    Tile& tile(int64_t key) { ++changes_; return tiles_[key]; }
    static int64_t key(int tx, int ty) { return int64_t(uint64_t(uint32_t(tx)) << 32 | uint32_t(ty)); }
    static size_t slot(int cx, int cy) { return size_t((cy & (side - 1)) * side + (cx & (side - 1))); }  // of a cell in its tile
    static int tileOf(double v) { return int(std::floor(v / tileSize)); }
    // Changes whenever snow in the tile does, so drawing knows what to redo.
    uint32_t changes() const { return changes_; }

    // Two bytes a cell: 4 mm steps of height, and packed in 255ths.
    void save(std::vector<uint8_t>& out) const {
        std::vector<int64_t> used;
        for (int64_t key : keys()) {
            bool any = false;
            const Tile& t = tiles_.at(key);
            for (int i = 0; i < side * side; ++i) any = any || std::fabs(t.height[size_t(i)]) >= 0.002f || t.packed[size_t(i)] * 255 >= 0.5f;
            if (any) used.push_back(key);
        }
        put32(out, uint32_t(used.size()));
        for (int64_t key : used) {
            put32(out, uint32_t(key >> 32));
            put32(out, uint32_t(key & 0xffffffff));
            const Tile& t = tiles_.at(key);
            for (float h : t.height) out.push_back(uint8_t(int8_t(std::lround(std::max(-127.0, std::min(127.0, double(h) / 0.004))))));
            for (float p : t.packed) out.push_back(uint8_t(std::lround(std::max(0.0, std::min(1.0, double(p))) * 255)));
        }
    }
    bool load(const uint8_t*& at, const uint8_t* end) {
        tiles_.clear();
        uint32_t count = 0;
        if (!get32(at, end, count) || size_t(end - at) / (8 + 2 * side * side) < count) return false;
        for (uint32_t n = 0; n < count; ++n) {
            uint32_t hi = 0, lo = 0;
            get32(at, end, hi);
            get32(at, end, lo);
            Tile& t = tiles_[int64_t(uint64_t(hi) << 32 | lo)];
            for (float& h : t.height) h = float(int8_t(*at++)) * 0.004f;
            for (float& p : t.packed) p = float(*at++) / 255.0f;
        }
        ++changes_;
        return true;
    }
    static void put32(std::vector<uint8_t>& out, uint32_t v) { for (int i = 0; i < 4; ++i) out.push_back(uint8_t(v >> (8 * i))); }
    static bool get32(const uint8_t*& at, const uint8_t* end, uint32_t& v) {
        if (end - at < 4) return false;
        v = uint32_t(at[0]) | uint32_t(at[1]) << 8 | uint32_t(at[2]) << 16 | uint32_t(at[3]) << 24;
        at += 4;
        return true;
    }

private:
    std::unordered_map<int64_t, Tile> tiles_;
    uint32_t changes_ = 0;

    static int floorDiv(int c) { return c >> 4; }
    const Tile* find(int tx, int ty) const { const auto f = tiles_.find(key(tx, ty)); return f == tiles_.end() ? nullptr : &f->second; }
    Tile* cellAt(int cx, int cy, bool make) {
        const int64_t k = key(floorDiv(cx), floorDiv(cy));
        if (make) return &tiles_[k];
        const auto f = tiles_.find(k);
        return f == tiles_.end() ? nullptr : &f->second;
    }
    double height(int cx, int cy) const {
        const Tile* t = find(floorDiv(cx), floorDiv(cy));
        return t ? double(t->height[slot(cx, cy)]) : 0;
    }
    template <class F> void around(double x, double y, F change) {
        const double gx = x / cell - 0.5, gy = y / cell - 0.5;
        const int ix = int(std::floor(gx)), iy = int(std::floor(gy));
        const double u = gx - ix, v = gy - iy;
        for (int k = 0; k < 4; ++k) {
            const int cx = ix + (k & 1), cy = iy + (k >> 1);
            const double w = ((k & 1) ? u : 1 - u) * ((k >> 1) ? v : 1 - v);
            Tile* t = cellAt(cx, cy, true);
            change(t->height[slot(cx, cy)], t->packed[slot(cx, cy)], w);
        }
        ++changes_;
    }
    void add(double x, double y, double dh, double dp) {
        around(x, y, [&](float& h, float& p, double w) {
            h = float(std::max(-tune.deepest, std::min(tune.highest, double(h) + dh * w)));
            p = float(std::min(1.0, double(p) + dp * w));
        });
    }
    void pack(double x, double y, double amount) {
        around(x, y, [&](float& h, float& p, double w) {
            const double more = (1 - double(p)) * amount * w;
            p = float(double(p) + more);
            h = float(std::max(-tune.deepest, double(h) - more * tune.powder * tune.settle));
        });
    }
};

}  // namespace board
#include "Areas.h"
namespace board {

struct Tree {
    float x = 0, y = 0;
    float size = 1;    // against the model
    float turn = 0;    // which way it faces, 0 to 1 of a full circle
    uint8_t kind = 0;  // 0 to 2 are common firs, 3 a small one, 4 a rare twisted pine, 5 a burnt trunk, 6 a birch
};

// The tree runs, the groomed run each lies beside, on which side (1 is right, seen from above), about where it begins and how long it is.
namespace glades {
struct Of { const char *name, *run; double side, x, span; unsigned luck = 5; };  // `luck` deals the turns: try another where riders fall
inline constexpr Of all[] = {
    // Where a lift runs along the right of a run, they lie on its left.
    {"First Tracks", "Long Way Home", -1, 420, 760}, {"The Trapline", "The Long Quiet", -1, 900, 860}, {"Old Growth", "Long Way Home", -1, 1300, 840},
    {"The Creek", "East Ridge", 1, 700, 800}, {"Needle Thread", "East Ridge", -1, 1700, 720}, {"Cathedral", "Slow Sunday", -1, 1450, 900, 2}, {"Slipstream", "Slow Sunday", -1, 420, 740},
    {"Paperbark", "Homeward", -1, 3500, 800}, {"Rim Walk", "Homeward", -1, 4700, 860}, {"The Cradle", "Every Last Birch", -1, 3500, 880}, {"Hopscotch", "Every Last Birch", 1, 4700, 780, 3},
    {"Old Church Road", "The Far Acre", -1, 3500, 860}, {"Headland", "Last Light", -1, 4900, 800}, {"Lamplighter", "Last Light", -1, 3900, 640},
};
inline bool has(const std::string& name) {
    for (const Of& g : all) if (name == g.name) return true;
    return false;
}
inline bool road(const std::string& name) { return name == "The Smuggler" || name == "The Long Quiet" || name == "Every Last Birch" || name == "The Far Acre"; }
}  // namespace glades

// A way down that riders have found.
struct Trail {
    struct Point { double x, y; bool operator==(const Point& o) const { return x == o.x && y == o.y; } };
    std::string name;
    bool groomed = false;
    int riders = 0;              // how many wore it in
    std::vector<Point> points;   // about a metre apart
};

class Mountain {
public:
    static constexpr double length = 6000, halfWidth = 3000;
    static constexpr double shelf = 3000;      // where the upper mountain ends on a broad shelf and the lower one, areas/, begins
    static constexpr double beyond = 160;      // ground past every edge, m
    static constexpr double treeRoom = 1.3;    // from a worn way to the nearest trunk
    static constexpr double treeTile = 16;     // trees are looked up by squares of this size
    static constexpr double trunk = 0.3;       // half a trunk's width, as wide as the ones in the courses

    static constexpr double groomedWash = 0.35;

    std::vector<Trail> trails;
    std::vector<Trail> cuts;     // the ways out of the tree runs, back to the groomed run beside them. Worked out from the trails on loading
    std::vector<Trail> former;   // lines nobody rides any more. No track and no gap in the trees, but the places beside them are still there
    Wear wear;
    std::vector<Place> places;   // the lines come last
    std::vector<Quiet> quiet;
    std::vector<Thing> things;
    std::vector<Solid> solids;
    Bits bits;                   // small things along the groomed runs, see `breakUp`
    std::vector<Lift> lifts;     // beside the groomed runs, two after each other on each
    std::vector<Shed> sheds;
    // Where groomed runs part or meet: wide and nearly level, with something tall beside it to meet at. Worked out from the runs on loading.
    struct Line { std::string run; double at; int side; };  // small things in a row down one side of a groomed run, and how far down it they begin
    std::vector<Line> lines;
    struct Junction { double x, y, fx, fy, wide; };  // its middle, straight down the run there, and how far it is groomed around that
    std::vector<Junction> junctions;
    // The blank sign at each of them: where the words over it float, and the groomed runs that lead on, from left to right.
    struct Onward { int trail; double fx, fy; };  // and which way it goes from there
    struct Guide { double x, y, z; std::vector<Onward> runs; };
    std::vector<Guide> guides;
    // Groomed ways from one groomed run to the next, so that somebody halfway down can stay or switch. No runs of their own: they have no name
    // and are worked out from the trails on loading. `from` and `to` are trails, and the points are about 1 m apart.
    struct Link { int from, to; std::vector<Trail::Point> points; };
    static constexpr double linkHalf = 6;
    std::vector<Link> links;
    bool onLink(double x, double y, double room) const {
        for (const Link& l : links) if (l.from != l.to) for (size_t i = 0; i < l.points.size(); i += 3) if (std::hypot(l.points[i].x - x, l.points[i].y - y) < room) return true;
        return false;
    }
    SnowShapes shapes;           // what the last snowfall and the wind left

    // The bare mountain: no trails, no trees, no wear. plan() or load() adds those.
    Mountain() {
        nx_ = int((length + 2 * beyond) / grid) + 4;
        ny_ = int((2 * halfWidth + 2 * beyond) / grid) + 4;
        base_.resize(size_t(nx_) * size_t(ny_));
        std::vector<double> valley(1, 0), bowl(1, 0), giants(1, 0);  // how high the middle of each country is, row by row
        const auto next = [](std::vector<double>& z, double degrees) { z.push_back(z.back() - std::tan(degrees / 57.29578) * grid); };
        for (int i = 0; i + 1 < nx_; ++i) {
            const double x = xAt(i) + grid / 2;
            next(valley, pitch(x));
            next(bowl, bowlPitch(x));
            next(giants, giantsPitch(x));
        }
        grow::spread()(nx_, [&](int i) {
            const double x = xAt(i), z = valley[size_t(i)];
            for (int j = 0; j < ny_; ++j) {
                const double y = yAt(j), there = country(x, y);
                double h = there < 1 ? z + shape(x, y) : 0;
                if (there > 0) {
                    double other;
                    if (y < 0) {  // the headwall runs round the bowl, so the sides stay high
                        const double row = clampTo((bowlRow(x, y) + beyond) / grid, 0, nx_ - 1), part = row - std::floor(row);
                        other = bowl[size_t(row)] * (1 - part) + bowl[size_t(row) + 1] * part + bowlShape(x, y);
                    } else other = giants[size_t(i)] + giantsShape(x, y);
                    h = h * (1 - there) + other * there;
                }
                if (const double down = lower(x); down > 0) areasAt(x, y, [&](const auto& area, double share) { h += down * share * area.shape(x, y); });
                if (x > shelf && y > 0) h -= areas::Terraces::deeper(x, y);
                if (x > shelf) h += 100 * grow::ease((std::fabs(y) - 2620 - 60 * grow::noise(x / 300, y > 0 ? 6 : 4, 26)) / 380) * lower(x);
                base_[size_t(i) * size_t(ny_) + size_t(j)] = float(h);
            }
        });
        const double top = bare(0, 0);  // the start is at height 0, like every course
        for (float& h : base_) h -= float(top);
        for (int i = 0; i < nx_; ++i) for (int j = 0; j < ny_ && yAt(j) < -1800; ++j) {
            float& h = base_[size_t(i) * size_t(ny_) + size_t(j)];
            h = float(peak::raised(xAt(i), yAt(j), double(h)));
        }
    }

    // Ground before the riders of today, with the runs carved between its trees and what was cut into it for the places.
    double bare(double x, double y) const { return grown(x, y) + cut_.at(x, y).height + carved_.at(x, y).height; }
    // The same without the runs, for ground drawn too coarsely to show them.
    double broad(double x, double y) const { return grown(x, y) + cut_.at(x, y).height; }
    // The mountain's own shape.
    double grown(double x, double y) const {
        const double gx = clampTo((x + beyond) / grid, 1, nx_ - 3), gy = clampTo((y + halfWidth + beyond) / grid, 1, ny_ - 3);
        const int ix = int(gx), iy = int(gy);
        double wx[4], wy[4], z = 0;
        grow::spline(gx - ix, wx);
        grow::spline(gy - iy, wy);
        for (int i = 0; i < 4; ++i) {
            const float* row = &base_[size_t(ix - 1 + i) * size_t(ny_) + size_t(iy - 1)];
            z += wx[i] * (wy[0] * double(row[0]) + wy[1] * double(row[1]) + wy[2] * double(row[2]) + wy[3] * double(row[3]));
        }
        return z;
    }
    double hill(double x, double y) const {
        const Wear::Mark w = wear.at(x, y), run = carved_.at(x, y);
        return grown(x, y) + cut_.at(x, y).height + run.height + w.height + shapedAt(x, y, std::max(w.packed, run.packed)) + (bits.empty() ? 0 : bits.height(x, y));
    }
    // Wells, drifts and pillows. They fade out where the snow is thin or riders have packed it.
    double shapedAt(double x, double y, double packed) const {
        const double soft = packed < 1 ? depthAt(x, y) : 0;
        return soft > 0 ? shapes.at(x, y) * grow::ease(soft / 0.16) * (1 - packed) : 0;
    }

    // What a groomed run is like: what lies along it, and what the lines on it are made of. No two are the same.
    struct Nature {
        const char* run;
        BitMix mix;                          // rock, log, lip, knuckle, hip, hump, rolls, beam, size, ledge, spine, bowl, pillows, stump
        std::array<Bit::Kind, 4> line;       // one after another down one side
        std::array<double, 4> high;
        double apart;                        // m from one to the next
        bool swings = false;                 // now at one side and now at the other, instead of all at one
    };
    static const Nature& natureOf(const std::string& run) {
        static const Nature all[] = {
            {"Long Way Home", {0.3, 0.3, 0.9, 0.7, 0.8, 1.6, 1.6, 0, 1, 0, 0.3, 1.4, 0.4, 0}, {Bit::Rolls, Bit::Hump, Bit::Rolls, Bit::Lip}, {0.34, 0.8, 0.36, 1.05}, 36},       // long and round, all of it
            {"East Ridge", {0.5, 0, 2.0, 0.9, 0.5, 0.3, 0, 0, 1, 1.2, 1.4, 0, 0, 0}, {Bit::Lip, Bit::Spine, Bit::Lip, Bit::Ledge}, {1.1, 0.95, 1.2, 0.9}, 34},                   // what the wind leaves on a ridge
            {"Slow Sunday", {0.3, 0.2, 0.5, 0.5, 1.8, 1.0, 0.6, 0, 1, 0, 0, 1.6, 0.4, 0}, {Bit::Hip, Bit::Hip, Bit::Hip, Bit::Hip}, {0.9, 1.0, 1.1, 1.2}, 42, true},             // from bank to bank
            {"The Smuggler", {2.0, 0.6, 0.6, 0.5, 0.5, 0.2, 0, 0, 1, 1.6, 0.4, 0, 1.2, 0}, {Bit::Rock, Bit::Ledge, Bit::Rock, Bit::Ledge}, {0.7, 0.75, 0.85, 1.0}, 32},          // rock under thin snow
            {"The Long Quiet", {0.2, 0.2, 0.4, 0.5, 0.6, 1.4, 0.5, 0, 1, 0, 1.6, 0.6, 1.8, 0}, {Bit::Pillows, Bit::Spine, Bit::Pillows, Bit::Spine}, {0.65, 0.9, 0.8, 1.0}, 38},  // deep and soft
            {"Homeward", {0.3, 0.4, 2.2, 1.0, 1.2, 0.4, 0.8, 0, 1, 0.3, 0, 0.6, 0, 0}, {Bit::Lip, Bit::Lip, Bit::Lip, Bit::Lip}, {1.0, 1.1, 1.2, 1.25}, 36},                       // jump after jump
            {"Every Last Birch", {0.2, 2.4, 0.5, 0.5, 0.5, 0.4, 0.3, 0, 1, 0, 0, 0.4, 0.2, 1.8}, {Bit::Log, Bit::Stump, Bit::Log, Bit::Log}, {0.4, 0.5, 0.45, 0.5}, 30},          // what was felled
            {"Last Light", {0.4, 0.3, 0.7, 1.4, 0.4, 0.4, 0.8, 0, 1, 2.2, 0, 0.3, 0.3, 0.4}, {Bit::Ledge, Bit::Ledge, Bit::Ledge, Bit::Ledge}, {0.6, 0.75, 0.9, 1.05}, 30},      // steps, as the old fields have them
            {"The Far Acre", {0.3, 0.9, 0.7, 0.4, 1.4, 1.2, 0.4, 0, 1, 0.4, 0.8, 1.0, 0.3, 1.0}, {Bit::Hump, Bit::Hip, Bit::Hump, Bit::Lip}, {0.8, 1.1, 0.9, 1.1}, 38},          // drifts over whatever a farm left lying
        };
        static const Nature any{"", {1, 1.1, 1.3, 0.7, 1.0, 0.6, 0.5, 0}, {Bit::Lip, Bit::Hump, Bit::Lip, Bit::Rolls}, {1.05, 0.8, 1.15, 0.34}, 36};
        for (const Nature& n : all) if (run == n.run) return n;
        return any;
    }
    // Puts small things along the groomed runs, as Layout::breakUp does. Never where a worn line comes in or goes out. About every 330 m four of
    // them stand in a row down one side, each a little bigger than the one before, with the other side left smooth: ride the line or don't.
    void breakUp() {
        bits = {};
        lines.clear();
        for (size_t t = 0; t < trails.size(); ++t) {
            if (!trails[t].groomed) continue;
            const std::vector<Trail::Point>& p = trails[t].points;
            const Nature& like = natureOf(trails[t].name);
            BitChooser choose(unsigned(t) + 72 + (trails[t].name == "Last Light" ? 3000 : trails[t].name == "The Far Acre" ? 5000 : 0), like.mix);  // dealt anew there: a ledge had come to lie right behind a lip
            int side = t % 2 ? 1 : -1;
            size_t row = 150;  // where the next line begins
            for (size_t i = 70; i + 32 < p.size(); ) {
                const auto wayAt = [&](size_t k) { return std::atan2(p[k + 4].y - p[k - 4].y, p[k + 4].x - p[k - 4].x); };
                const auto steepAt = [&](size_t k) { return (bare(p[k - 8].x, p[k - 8].y) - bare(p[k + 8].x, p[k + 8].y)) / 16; };
                if (i >= row && i + size_t(5 * like.apart) + 40 < p.size()) {
                    std::vector<Bit> line;
                    for (int n = 0, hand = side; n < 4; ++n) {
                        const size_t at = i + size_t(n * like.apart);
                        const double wide = std::min(20.0, groomedHalf(p[at].x) - 1), way = wayAt(at);
                        Bit b{like.line[size_t(n)], 0, 0, like.high[size_t(n)], 2.4, way, hand, 0};
                        double off = hand * std::min(7.5, 0.52 * wide);
                        if (b.kind == Bit::Hip) { off = hand * (wide - 0.8); b.yaw -= hand * 0.4; b.half = 2.6; }
                        if (b.kind == Bit::Ledge) b.half = 3.2;
                        if (b.kind == Bit::Rolls) b.half = 4;
                        if (b.kind == Bit::Stump) b.half = 0.5;
                        if (b.kind == Bit::Log) b.form = n == 3 ? Bit::Stack : Bit::Fallen;
                        b.x = p[at].x - off * std::sin(way); b.y = p[at].y + off * std::cos(way);
                        if (steepAt(at) > (b.kind == Bit::Lip ? 0.09 : 0.06) && free(b)) line.push_back(b);
                        if (like.swings) hand = -hand;
                    }
                    if (line.size() >= 3) {
                        for (const Bit& b : line) bits.add(b);
                        lines.push_back({trails[t].name, double(i), side});
                        side = -side;
                        i += size_t(3 * like.apart + 48);  // and then a rest
                        row = i + 190;
                        continue;
                    }
                    side = -side;
                    row = i + 12;
                }
                const double x = p[i].x, y = p[i].y, wide = std::min(20.0, groomedHalf(x) - 1), way = wayAt(i), steep = steepAt(i);
                Bit b = choose.next(x, y, wide, steep, way);
                if (steep < 0.05 || (!free(b) && !(choose.nearer(b, x, y, wide, way) && free(b)))) { i += 6; choose.turn(); continue; }
                bits.add(b);
                choose.took(b);
                i += size_t(17 * (0.75 + 0.5 * choose.random()));
            }
        }
        // Nothing to trip over where people stand and choose, or come together.
        const auto onPeak = [&](const Bit& b) { return std::any_of(trails.begin(), trails.end(), [&](const Trail& t) { return t.name == peak::name && std::any_of(t.points.begin(), t.points.end(), [&](const Trail::Point& p) { return std::hypot(p.x - b.x, p.y - b.y) < 24; }); }); };
        // Where a strand leaves or comes back nothing throws anybody, as they turn there.
        const auto atMouth = [&](const Bit& b) {
            if (b.kind != Bit::Rock && b.kind != Bit::Hip && b.kind != Bit::Ledge) return false;
            for (const Link& l : links) if (l.from == l.to) for (size_t i = 0; i < l.points.size(); i += 2) if (std::hypot(l.points[i].x - b.x, l.points[i].y - b.y) < 6) return true;
            return false;
        };
        const Bits laid = bits;
        bits = {};
        for (const Bit& b : laid.all()) if (std::none_of(junctions.begin(), junctions.end(), [&](const Junction& j) { return std::hypot(b.x - j.x, b.y - j.y) < j.wide + 14; }) && !onPeak(b) && !onLink(b.x, b.y, linkHalf + 6 + b.side()) && !atMouth(b)) bits.add(b);
        // Each second strand of a run has a row of its own, and room beside each.
        int strand = 0;
        for (const Link& l : links) if (l.from == l.to) {
            struct Set { Bit::Kind kind; double at, off, high, half; };
            static constexpr Set rows[3][3] = {{{Bit::Lip, 0.34, -1.4, 0.9, 2.4}, {Bit::Lip, 0.52, 1.6, 1.1, 2.4}, {Bit::Rolls, 0.71, 0, 0.6, 3.5}},
                                               {{Bit::Rolls, 0.33, 0, 0.6, 3.5}, {Bit::Ledge, 0.52, -1, 1.1, 3.2}, {Bit::Spine, 0.72, 1.2, 0.8, 1.6}},
                                               {{Bit::Spine, 0.32, -1.2, 0.8, 1.6}, {Bit::Lip, 0.52, 1.4, 1.1, 2.4}, {Bit::Lip, 0.7, -1.4, 1.2, 2.4}}};
            for (const Set& s : rows[strand++ % 3]) {
                const size_t k = size_t(s.at * double(l.points.size()));
                const double way = std::atan2(l.points[k + 6].y - l.points[k - 6].y, l.points[k + 6].x - l.points[k - 6].x);
                Bit b{s.kind, l.points[k].x - s.off * std::sin(way), l.points[k].y + s.off * std::cos(way), s.high, s.half, way, s.off > 0 ? 1 : -1, 0};
                bits.add(b);
            }
        }
        // Two bands of rock on the face of the peak: right of the first, left of the second, or off them. Between the two stand the teeth, see PlaceMaker::cornice.
        // Further down the ground itself does it, see peak::folds. Above the last drop there are three ways: on the left a ledge at the end of the sharp rib,
        // on the right behind a fin of rock two small steps, and between them nothing but steep snow.
        if (std::any_of(trails.begin(), trails.end(), [](const Trail& t) { return t.name == peak::name; })) {
            for (auto [u, v, high, half, form] : {std::array{812.0, -44.0, 1.8, 8.0, 0.0}, {811, 49, 0.9, 7, 0}, {841, 50, 1.0, 7, 0}, {296.0, -30.0, 1.9, 13.0, 0.0}, {303, -7, 1.4, 8, 2}, {468, 34, 1.7, 13, 0}, {461, 60, 2.1, 11, 1}}) {
                Bit b{Bit::Ledge, peak::xAt(u, v), peak::yAt(u, v)};
                b.high = high; b.half = half; b.yaw = peak::way; b.form = int(form);
                bits.add(b);
            }
        }
    }
    // Whether nothing else is close to where that would lie.
    bool free(const Bit& b) const {
        for (double a = -b.before() - 6; a <= b.after() + 10; a += 2) for (double off : {-b.side(), 0.0, b.side()}) {
            double x, y;
            b.spot(a, off, x, y);
            if (nearest(x, y, 6).trail >= 0 || !clear(x, y, 1.2)) return false;
        }
        for (const Lift& l : lifts) {  // a chair hangs low where the hill comes up under it, and people need room at both ends
            const double up = (b.x - l.bx) * l.ux + (b.y - l.by) * l.uy, out = std::fabs((b.x - l.bx) * l.rx + (b.y - l.by) * l.ry);
            if (up < -40 || up > l.length + 40 || out > b.side() + 6) continue;
            if (up < 25 || up > l.length - 25) return false;
            for (double a = -b.before(); a <= b.after(); a += 0.5) for (double off = -b.side(); off <= b.side(); off += 0.5) {
                double x, y;
                b.spot(a, off, x, y);
                if (std::fabs(std::fabs((x - l.bx) * l.rx + (y - l.by) * l.ry) - Lift::apart / 2) < 1.3 && b.at(a, off) > 0.12) return false;
            }
        }
        for (const Solid& o : solids) if (std::hypot(o.x - b.x, o.y - b.y) < 45) {  // whoever rides over a hut needs the run up and the room to land
            double a, off;
            b.place(o.x, o.y, a, off);
            if (a > -30 - b.before() && a < b.after() + 26 && std::fabs(off) < b.side() + (a > 0 ? 9 : 2.5)) return false;
        }
        const auto joins = [&](const Trail::Point& p) { return std::hypot(p.x - b.x, p.y - b.y) < 34; };
        for (const Trail& t : cuts) if (joins(t.points.back())) return false;
        for (const Trail& t : trails) if (!t.groomed && (joins(t.points.front()) || joins(t.points.back()))) return false;
        for (const Bit& o : bits.all()) if (std::hypot(o.x - b.x, o.y - b.y) < o.before() + b.after() + 12) return false;
        return true;
    }

    // How firm the snow is: 0 untouched powder, 1 packed or groomed.
    double packed(double x, double y) const { return std::max(groomed(x, y), worn(x, y)); }
    // The same without the groomed runs: what riders have packed.
    double worn(double x, double y) const { return std::max(0.0, std::min(1.0, std::max(wear.at(x, y).packed, carved_.at(x, y).packed))); }
    // How strongly to draw it. A groomed run is one smooth sheet, so it takes only a light wash.
    double shown(double x, double y) const { return std::max(groomedWash * groomed(x, y), worn(x, y) * (1 - between(banks_, x, y))); }
    double groomed(double x, double y) const { return onGrid(groomed_, x, y); }
    double cutUp(double x, double y) const { return onGrid(cutUp_, x, y); }  // the rough, slow snow inside some bends of a groomed run, see `cutUpBends`
    // How much soft snow has gathered at a spot, m, before anybody packs it. None while the first
    // riders are still wearing the lines in.
    double depthAt(double x, double y) const { return onGrid(deep_, x, y); }
    double onGrid(const std::vector<float>& map, double x, double y) const {
        if (map.empty()) return 0;
        const double gx = clampTo((x + beyond) / grid, 0, nx_ - 2), gy = clampTo((y + halfWidth + beyond) / grid, 0, ny_ - 2);
        const int ix = int(gx), iy = int(gy);
        const double u = gx - ix, v = gy - iy;
        const float* a = &map[size_t(ix) * size_t(ny_) + size_t(iy)];
        const float* b = a + ny_;
        return (double(a[0]) * (1 - v) + double(a[1]) * v) * (1 - u) + (double(b[0]) * (1 - v) + double(b[1]) * v) * u;
    }

    const std::vector<Tree>& treesIn(int tx, int ty) const {  // the square from tx * treeTile, ty * treeTile
        static const std::vector<Tree> none;
        const int i = tx + treeOffX, j = ty + treeOffY;
        if (i < 0 || j < 0 || i >= treeNX || j >= treeNY || trees_.empty()) return none;
        return trees_[size_t(i) * treeNY + size_t(j)];
    }
    static int treeSquare(double v) { return int(std::floor(v / treeTile)); }
    static double half(const Tree& t) { return (t.kind > 4 ? 0.2 : trunk) * std::max(1.0, double(t.size) * 0.7); }  // the oldest are thicker
    const Tree* trunkAt(double x, double y) const {
        const double wide = 2 * trunk;
        for (int tx = treeSquare(x - wide); tx <= treeSquare(x + wide); ++tx)
            for (int ty = treeSquare(y - wide); ty <= treeSquare(y + wide); ++ty)
                for (const Tree& t : treesIn(tx, ty))
                    if (std::fabs(x - double(t.x)) < half(t) && std::fabs(y - double(t.y)) < half(t)) return &t;
        return nullptr;
    }
    template <class Visit>
    void trunksNear(double x, double y, double reach, const Visit& visit) const {
        for (int tx = treeSquare(x - reach); tx <= treeSquare(x + reach); ++tx)
            for (int ty = treeSquare(y - reach); ty <= treeSquare(y + reach); ++ty)
                for (const Tree& t : treesIn(tx, ty))
                    if (std::hypot(double(t.x) - x, double(t.y) - y) < reach) visit(double(t.x), double(t.y), half(t));
    }
    // Whether nothing solid is within `room` metres of a spot.
    bool clear(double x, double y, double room) const {
        const double reach = room + 1;
        for (int i = treeSquare(x - reach); i <= treeSquare(x + reach); ++i)
            for (int j = treeSquare(y - reach); j <= treeSquare(y + reach); ++j)
                for (const Tree& t : treesIn(i, j)) if (std::hypot(double(t.x) - x, double(t.y) - y) < room + half(t)) return false;
        if (solidAt(x, y)) return false;
        for (int i = 0; i < 8; ++i) if (solidAt(x + room * std::cos(i * 0.785398), y + room * std::sin(i * 0.785398))) return false;
        return true;
    }
    size_t treeCount() const { size_t n = 0; for (const auto& t : trees_) n += t.size(); return n; }

    // The thing that stands out of the snow at a spot, if any.
    const Solid* solidAt(double x, double y) const {
        const Solid* top = nullptr;
        const auto look = [&](const Solid& s) { if (s.covers(x, y) && (!top || s.at(x, y) > top->at(x, y))) top = &s; };
        if (solidsIn_.empty()) for (const Solid& s : solids) look(s);  // while the places are still being laid out
        else if (const int i = treeSquare(x) + treeOffX, j = treeSquare(y) + treeOffY; i >= 0 && j >= 0 && i < treeNX && j < treeNY)
            for (int n = solidsIn_[size_t(i) * size_t(treeNY) + size_t(j)]; n >= 0; n = solidList_[size_t(n)].second) look(solids[size_t(solidList_[size_t(n)].first)]);
        return top && top->at(x, y) > hill(x, y) ? top : nullptr;
    }
    // How icy the ground is, 0 to 1.
    double iceAt(double x, double y) const { return std::max(0.0, std::min(1.0, cut_.at(x, y).packed)); }
    // Call this wherever the rider goes. Returns the place that has just been found, or -1.
    int visit(double x, double y) {
        const int line = nearest(x, y, 4).trail;
        for (size_t i = 0; i < places.size(); ++i) {
            Place& p = places[i];
            if (p.found || (p.trail >= 0 ? p.trail != line : std::hypot(p.x - x, p.y - y) >= p.near)) continue;
            p.found = true;
            return int(i);
        }
        return -1;
    }
    // For finds from an earlier day.
    void remember(const std::string& name) { for (Place& p : places) if (p.name == name) p.found = true; }
    void forgetFinds() { for (Place& p : places) p.found = false; }
    // Its name, and how many of its sort are found.
    // Where a ride can start: the top, the groomed runs, the way into the bowl, and the lines found so far.
    struct Drop { std::string name; int trail, point; };  // the trail is -1 for the top
    static constexpr double dropSpeed = 5 * ridePace;
    static bool leadsIn(const std::string& line) {
        bool is = false;
        eachArea([&](const auto& area) { is = is || line == area.wayIn; });
        return is;
    }
    std::vector<Drop> drops() const {
        std::vector<Drop> all = {{"The top", -1, 0}};
        for (size_t i = 1; i < trails.size(); ++i) if (trails[i].groomed && !leadsIn(trails[i].name)) all.push_back({trails[i].name, int(i), 0});  // the first run begins at the top
        for (size_t i = 0; i < trails.size(); ++i) if (trails[i].name == "Big Empty") all.push_back({"The bowl", int(i), 0});
        for (size_t i = 0; i < trails.size(); ++i) if (trails[i].name == peak::name) all.push_back({peak::name, int(i), 0});  // it stands over everything, so it is no secret
        eachArea([&](const auto& area) {  // the way into each lower area is its first line
            for (size_t i = 0; i < trails.size(); ++i) if (trails[i].name == area.wayIn) all.push_back({area.name, int(i), 0});
        });
        for (const Place& p : places) if (p.trail >= 0 && p.found && p.name != peak::name) all.push_back({p.name, p.trail, 0});
        return all;
    }
    // The start itself, and the way it faces.
    void dropAt(int trail, int point, Vec3& at, Vec3& way) const {
        const std::vector<Trail::Point>& p = trails[size_t(trail)].points;
        const size_t a = size_t(std::max(0, std::min(int(p.size()) - 7, point)));
        at = {p[a].x, p[a].y, 0};
        way = {p[a + 6].x - p[a].x, p[a + 6].y - p[a].y, 0};
    }
    std::string tell(int place) const {
        const Place& it = places[size_t(place)];
        int have = 0, all = 0;
        for (const Place& p : places) if ((p.trail >= 0) == (it.trail >= 0)) { ++all; have += p.found; }
        return it.name + ", " + std::to_string(have) + " of " + std::to_string(all) + (it.trail >= 0 ? " lines" : " places");
    }

    // Trunks per 100 square metres, within r metres.
    double treesNear(double x, double y, double r) const {
        int n = 0;
        for (int i = treeSquare(x - r); i <= treeSquare(x + r); ++i)
            for (int j = treeSquare(y - r); j <= treeSquare(y + r); ++j)
                for (const Tree& t : treesIn(i, j)) n += std::hypot(double(t.x) - x, double(t.y) - y) < r;
        return n / (3.14159265 * r * r) * 100;
    }
    Terrain terrainAt(double x, double y) const {
        const auto part = [](double v) { return std::max(0.0, std::min(1.0, v)); };
        Terrain t;
        t.groomed = groomed(x, y);
        const double e = 8;
        t.pitch = std::hypot(bare(x + e, y) - bare(x - e, y), bare(x, y + e) - bare(x, y - e)) / (2 * e);
        t.trees = treesNear(x, y, 12);
        const Near n = nearest(x, y, t.groomed > 0.5 ? 40 : 4, t.groomed > 0.5);
        t.trail = n.trail;
        const double steep = part((t.pitch - 0.15) / 0.35), thick = part(t.trees / 2.5);
        t.hard = part(0.1 + 0.55 * steep + (1 - t.groomed) * (0.25 + 0.25 * thick));
        const double ends = 1 - 0.4 * part(std::min(x, length - x) / 500);  // people gather at the top and the bottom
        t.crowd = part(t.groomed * (1 - 0.7 * steep) * ends);
        if (t.groomed < 0.5) t.crowd = std::max(t.crowd, n.trail >= 0 ? 0.12 * trails[size_t(n.trail)].riders / 70.0 : 0.01);
        return t;
    }

    double rise(const Vec3& at, const Vec3&) const { return height(at.x, at.y) - at.z; }  // see Course::rise
    double height(double x, double y) const {
        if (const Solid* s = solidAt(x, y)) return s->at(x, y);
        return hill(x, y) + (trunkAt(x, y) ? 6 : 0);
    }
    double firmAt(double x, double y) const { return surfaces::firmness(surfaceAt(x, y)); }  // see Course::firmAt
    Surface surfaceAt(double x, double y) const {
        if (const Solid* s = solidAt(x, y)) return s->surface;
        if (trunkAt(x, y)) return surfaces::rock;
        if (const Bit* b = bits.hard(x, y)) return b->wooden() ? surfaces::wood : surfaces::rock;
        Surface loose = surfaces::powder;
        if (const double d = std::max(depthAt(x, y), surfaces::untouched.depth * held(x, y)); d > 0) loose = mix(loose, surfaces::deep, d / surfaces::deep.depth);
        const double ice = iceAt(x, y), rough = cutUp(x, y), cut = std::min(1.0, rough);
        const Surface snow = rough > 1 ? mix(loose, mix(surfaces::chopped, surfaces::churned, rough - 1), packed(x, y)) : mix(loose, mix(surfaces::groomed, surfaces::chopped, std::max({cellOf(chopped_, x, y), cut, areas::Terraces::braked(x, y)})), packed(x, y));
        if (const double hard = -cut_.at(x, y).packed; hard > 0) return mix(snow, surfaces::scraped(), std::min(1.0, hard));
        return mix(mix(snow, surfaces::firm, std::min(1.0, 2 * ice)), surfaces::ice(), ice);  // half iced over is hard snow, never powder
    }
    Ground beneath(const Vec3& at) const { return sample(at.x, at.y); }  // see Course::beneath
    const Ground& resting(const Ground& g, const State&) const { return g; }  // see Course::resting; there is no metal up here
    Ground sample(double x, double y) const {
        if (const Solid* s = solidAt(x, y)) {
            const double k = 1 / std::sqrt(1 + s->slope * s->slope);
            return {{-s->slope * s->c * k, -s->slope * s->s * k, k}, {x, y, s->at(x, y)}, s->surface};
        }
        const double e = 0.15;  // a board spans the smallest dips
        const double dx = (hill(x + e, y) - hill(x - e, y)) / (2 * e), dy = (hill(x, y + e) - hill(x, y - e)) / (2 * e);
        const double k = 1 / std::sqrt(1 + dx * dx + dy * dy);
        return {{-dx * k, -dy * k, k}, {x, y, height(x, y)}, surfaces::lying(surfaceAt(x, y), k)};
    }

    // The trail nearest to a spot, how far off it is and how far along, or -1 when none is near.
    struct Near { int trail = -1, point = 0; double away = 1e9; };
    Near nearest(double x, double y, double within, bool groomedToo = false) const {
        Near best;
        best.away = within;
        const int r = int(std::ceil(within / nearSquare));
        const int cx = int(std::floor((x + beyond) / nearSquare)), cy = int(std::floor((y + halfWidth + beyond) / nearSquare));
        if (near_.empty()) { best.away = 1e9; return best; }
        for (int i = std::max(0, cx - r); i <= std::min(nearNX - 1, cx + r); ++i) {
            for (int j = std::max(0, cy - r); j <= std::min(nearNY - 1, cy + r); ++j) {
                const size_t cell = size_t(i) * size_t(nearNY) + size_t(j);
                for (int k = nearFrom_[cell]; k < nearFrom_[cell + 1]; ++k) {
                    const auto& p = near_[size_t(k)];
                    const Trail& t = trails[size_t(p.first)];
                    if (t.groomed && !groomedToo) continue;
                    const double d = std::hypot(t.points[size_t(p.second)].x - x, t.points[size_t(p.second)].y - y);
                    if (d < best.away) best = {p.first, p.second, d};
                }
            }
        }
        if (best.trail < 0) best.away = 1e9;
        return best;
    }

    // Where a line leaves a groomed run and where its kicker stands, in points. The kicker sends the rider back onto the run.
    struct Ends { int in = 0, lip = 0; };
    Ends endsOf(const std::vector<Trail::Point>& p) const {
        const int n = int(p.size());
        const auto on = [&](int i) { return onRun(p[size_t(i)].x, p[size_t(i)].y); };
        Ends e;
        while (e.in < n / 3 && on(e.in)) ++e.in;
        e.lip = n - 1;
        if (!on(n - 1)) e.lip = n - 28;  // it ends in the open
        else while (e.lip > n / 2 && on(e.lip)) --e.lip;
        return e;
    }
    // What goes up and down along a line: a jump, a drop, a gap or some humps on each of its longer straights, where it is carved and
    // not too steep to land, and hollows in the bends between.
    // A tree run winds all the way down, but nobody can turn in the air. So about every 50 m, where it is nearly straight already, it is made straight for
    // as long as the longest flight.
    struct AsFound { std::vector<Trail::Point> found, made; };
    std::unordered_map<std::string, AsFound> asFound_;  // the lines as they are in the file, for saving it again
    void roomToLand() {
        asFound_.clear();
        const int back = 7, on = 18, blend = 16;
        for (Trail& t : trails) {
            if (t.groomed || !glades::has(t.name)) continue;
            const int n = int(t.points.size());
            asFound_[t.name].found = t.points;
            for (int i = 38, last = 0; i < n - 94; ++i) {
                if (i - last < 48) continue;
                Trail best;
                double least = 1e9;
                int at = i;
                for (int k = i; k < std::min(n - 94, i + 16); ++k) {
                    double mx = 0, my = 0, xx = 0, xu = 0, yu = 0;
                    for (int j = -back; j <= on; ++j) { mx += t.points[size_t(k + j)].x; my += t.points[size_t(k + j)].y; }
                    const double m = back + on + 1, middle = (on - back) / 2.0;
                    mx /= m; my /= m;
                    for (int j = -back; j <= on; ++j) { const double u = j - middle; xx += u * u; xu += u * (t.points[size_t(k + j)].x - mx); yu += u * (t.points[size_t(k + j)].y - my); }
                    Trail now;
                    for (int j = -back - blend - 6; j <= on + blend + 6; ++j) {
                        const Trail::Point& p = t.points[size_t(k + j)];
                        const double w = grow::ease((j + back + blend) / double(blend)) * grow::ease((on + blend - j) / double(blend)), u = j - middle;
                        now.points.push_back({p.x + w * (mx + xu / xx * u - p.x), p.y + w * (my + yu / xx * u - p.y)});
                    }
                    double sharp = 0;
                    for (int j = 3; j < int(now.points.size()) - 3; ++j) sharp = std::max(sharp, std::fabs(bend(now, j, 5)));
                    if (sharp < least) { least = sharp; best = std::move(now); at = k; }
                }
                if (least > 0.10) continue;
                std::copy(best.points.begin(), best.points.end(), t.points.begin() + (at - back - blend - 6));
                last = at;
                i = at;
            }
            asFound_[t.name].made = t.points;
        }
    }
    std::vector<Piece> piecesOf(const Trail& t, const std::vector<double>& share, int lip) const {
        static constexpr Piece::Kind kinds[] = {Piece::Drop, Piece::Table, Piece::Gap, Piece::Up, Piece::Kick};
        std::vector<Piece> pieces;
        const uint32_t seed = luckOf(t);
        int last = 14, before = -1, earlier = -1;
        const auto dips = [&](int from, int to) {
            if (glades::has(t.name)) return;  // big turns need nothing else under the board
            for (int i = from; i < to - 16; i += 22) if (share[size_t(i)] > 0.9) pieces.push_back({Piece::Dip, double(i), 0.6 + 0.35 * grow::chance(i, 3, seed)});
        };
        // Whether the line runs straight enough from `back` m before i to `on` m past it.
        const auto straight = [&](int i, int back, int on, double most) {
            for (int j = i - back; j <= i + on; ++j) if (share[size_t(j)] < 0.9 || std::fabs(bend(t, j, 5)) > most) return false;
            return true;
        };
        for (int i = 32; i < lip - 52; ++i) {
            if (i - last < 24) continue;
            const Trail::Point &a = t.points[size_t(i)], &b = t.points[size_t(i + 20)];
            const double grade = (broad(a.x, a.y) - broad(b.x, b.y)) / 20;
            const bool jump = i - last > 42 && grade > 0.075 && grade < 0.32 && straight(i, 1, 12, 0.022) && straight(i, 6, 17, 0.075);
            // Humps lie where there is no room to land.
            const bool humps = !jump && i - last > 56 && grade > 0.06 && grade < 0.25 && straight(i, 4, 12, 0.03);
            if (!jump && !humps) continue;
            dips(last + 40, i);
            if (humps) { pieces.push_back({Piece::Humps, double(i), 0.7 + 0.35 * grow::chance(i, 2, seed)}); last = i - 16; continue; }
            int pick = int(5 * grow::chance(i, 1, seed));
            while (pick == before || pick == earlier) pick = (pick + 1) % 5;
            earlier = before;
            before = pick;
            pieces.push_back({kinds[pick], double(i), 0.85 + 0.3 * grow::chance(i, 2, seed)});
            last = i;
        }
        dips(last + 40, lip - 30);
        return pieces;
    }
    static uint32_t luckOf(const Trail& t) { return grow::hash(int(t.points.front().x), int(t.points.size()), 97); }
    // How far each spot of a line runs as a carved tree run, 0 to 1: among trees and off the groomed runs.
    double carvedAt(double x, double y) const { return carved_.at(x, y).packed; }
    // Snow the first riders wore in where a run has been carved since is no longer there.
    void clearCarved() {
        for (int64_t key : wear.keys()) {
            if (!std::as_const(carved_).tile(key)) continue;
            Wear::Tile& t = wear.tile(key);
            const int tx = int(key >> 32), ty = int(int32_t(key & 0xffffffff));
            for (int j = 0; j < Wear::side; ++j)
                for (int i = 0; i < Wear::side; ++i) {
                    const float keep = float(1 - held((tx * Wear::side + i + 0.5) * Wear::cell, (ty * Wear::side + j + 0.5) * Wear::cell));
                    t.height[Wear::slot(i, j)] *= keep;
                    t.packed[Wear::slot(i, j)] *= keep;
                }
        }
    }
    TreeRunShape runShape;
    double runSpeed = 8;  // that the banks are built for on an ordinary slope, m/s

    // Finds the trails, from the shape of the ground. Slow; the result is saved with the wear.
    void plan();
    void planBeyond();
    void trim();  // only those in the country beyond the ridges, for a mountain that has the others
    void turnGlades();  // only the tree runs again, and every groomed run stays as it lies
    void planGlades();  // the tree runs beside the groomed ones, and the groomed runs that some of them need
    void relaySmuggler();
    void bendRuns();
    static std::vector<Trail::Point> peakLine();  // from peak::line, which has to fit the rocks there
    void planPeak();    // the black run off the peak in place of a line of the bowl, and the end of East Ridge, so that it joins at a shallow angle
    void planSides();   // and the short runs beside the groomed ones, once everything else stands
    void planLower();   // only the runs below the shelf, for a mountain that has the upper trails
    template <class Area> void planArea(const Area& area);  // and then the lines of one area there
    void forgetLower();  // back to the upper trails and their snow

    // Most of a file is snow nobody has touched, so runs of 0 are kept as a 0 and how many more follow.
    static std::vector<uint8_t> squeezed(const std::vector<uint8_t>& plain) {
        std::vector<uint8_t> out = {'M', 'T', 'N', '2'};
        for (size_t i = 4; i < plain.size(); ++i) {
            out.push_back(plain[i]);
            if (plain[i]) continue;
            uint8_t more = 0;
            while (more < 255 && i + 1 < plain.size() && plain[i + 1] == 0) { ++more; ++i; }
            out.push_back(more);
        }
        return out;
    }
    static std::vector<uint8_t> unpacked(const uint8_t* data, size_t size) {
        std::vector<uint8_t> out = {'M', 'T', 'N', '1'};
        for (size_t i = 4; i < size; ++i) {
            out.push_back(data[i]);
            if (data[i] == 0 && i + 1 < size) out.insert(out.end(), data[++i], uint8_t(0));
        }
        return out;
    }

    std::vector<uint8_t> save() const {
        std::vector<uint8_t> out = {'M', 'T', 'N', '1'};
        Wear::put32(out, uint32_t(trails.size() + former.size()));
        for (size_t i = 0; i < trails.size() + former.size(); ++i) {
            const bool gone = i >= trails.size();
            const Trail& t = gone ? former[i - trails.size()] : trails[i];
            Wear::put32(out, uint32_t(t.name.size()));
            for (char c : t.name) out.push_back(uint8_t(c));
            Wear::put32(out, uint32_t(t.groomed) + (gone ? 2 : 0));
            Wear::put32(out, uint32_t(t.riders));
            Wear::put32(out, uint32_t(t.points.size()));
            const auto as = asFound_.find(t.name);
            for (const Trail::Point& p : !gone && as != asFound_.end() && as->second.made == t.points ? as->second.found : t.points) {
                Wear::put32(out, uint32_t(int32_t(std::lround(p.x * 1000))));
                Wear::put32(out, uint32_t(int32_t(std::lround(p.y * 1000))));
            }
        }
        wear.save(out);
        return squeezed(out);
    }
    bool load(const uint8_t* data, size_t size) {
        if (size > 8 && std::memcmp(data, "MTN2", 4) == 0) {
            const std::vector<uint8_t> plain = unpacked(data, size);
            return load(plain.data(), plain.size());
        }
        const uint8_t *at = data, *end = data + size;
        if (size < 8 || std::memcmp(at, "MTN1", 4) != 0) return false;
        at += 4;
        uint32_t count = 0;
        Wear::get32(at, end, count);
        trails.clear();
        former.clear();
        bits = {};
        for (uint32_t i = 0; i < count; ++i) {
            Trail t;
            uint32_t n = 0, flag = 0, riders = 0;
            if (!Wear::get32(at, end, n) || size_t(end - at) < n) return false;
            t.name.assign(at, at + n);
            at += n;
            if (!Wear::get32(at, end, flag) || !Wear::get32(at, end, riders) || !Wear::get32(at, end, n) || size_t(end - at) / 8 < n) return false;
            t.groomed = flag & 1;
            t.riders = int(riders);
            for (uint32_t k = 0; k < n; ++k) {
                uint32_t x = 0, y = 0;
                Wear::get32(at, end, x);
                Wear::get32(at, end, y);
                t.points.push_back({int32_t(x) / 1000.0, int32_t(y) / 1000.0});
            }
            if (t.name == peak::name) t.points = peakLine();  // not as the file has it: the rocks are laid anew each time, and the way has to lead past them
            (flag & 2 ? former : trails).push_back(std::move(t));
        }
        if (!wear.load(at, end)) return false;
        roomToLand();
        settle();
        gatherSnow();
        shapeSnow();
        breakUp();
        return true;
    }

private:
    static constexpr double grid = 4;  // m between heights
    static constexpr double nearSquare = 8;  // m, squares for finding trails
    static constexpr int treeOffX = int(beyond / treeTile), treeOffY = int((halfWidth + beyond) / treeTile);
    static constexpr int treeNX = int((length + 2 * beyond) / treeTile), treeNY = int((2 * halfWidth + 2 * beyond) / treeTile);
    int nx_ = 0, ny_ = 0;
    std::vector<float> base_, groomed_, deep_, cutUp_;
    std::vector<std::vector<Tree>> trees_;
    Wear cut_;  // the same kind of map as the wear: height cut or filled for a place, and ice in place of packed snow, or below 0 snow one step short of ice
    Wear carved_;  // and again: the runs carved between the trees, worked out from the trails on loading
    using Cells = std::unordered_map<int64_t, std::array<float, Wear::side * Wear::side>>;  // a number for each cell, by tile
    Cells held_;  // how far a run decides the ground in a cell
    Cells chopped_;  // and how cut up its snow is, which keeps the steeper ones slow; see surfaces::chopped
    Cells banks_;  // and how much lighter it looks there, see TreeRunShape::brightens
    double held(double x, double y) const { return cellOf(held_, x, y); }
    static double cellOf(const Cells& of, double x, double y) {
        const int cx = int(std::floor(x / Wear::cell)), cy = int(std::floor(y / Wear::cell));
        const auto f = of.find(Wear::key(cx >> 4, cy >> 4));
        return f == of.end() ? 0 : double(f->second[Wear::slot(cx, cy)]);
    }
    // The same without steps from one cell to the next.
    static double between(const Cells& of, double x, double y) {
        const double c = Wear::cell, u = x / c - 0.5, v = y / c - 0.5, i = std::floor(u), j = std::floor(v), a = u - i, b = v - j, x0 = (i + 0.5) * c, y0 = (j + 0.5) * c;
        return (cellOf(of, x0, y0) * (1 - a) + cellOf(of, x0 + c, y0) * a) * (1 - b) + (cellOf(of, x0, y0 + c) * (1 - a) + cellOf(of, x0 + c, y0 + c) * a) * b;
    }
    bool onRun(double x, double y) const {
        for (const Trail& t : trails) {
            if (!t.groomed || x < t.points.front().x - 2 || x > t.points.back().x + 2) continue;
            const double half = groomedHalf(x) + 1.5;
            const auto near = std::lower_bound(t.points.begin(), t.points.end(), x - half, [](const Trail::Point& p, double v) { return p.x < v; });
            for (auto p = near; p != t.points.end() && p->x < x + half; p += std::min<std::ptrdiff_t>(2, t.points.end() - p)) if (std::hypot(p->x - x, p->y - y) < half) return true;
        }
        return false;
    }
    void carveRuns();
    void findCuts();
    void findJunctions();
    void findLinks();
    void scourPeak();
    void openForks();
    std::vector<std::vector<Piece>> pieces_;  // of each trail
    void layRocks();
    void openLandings();
    std::vector<Opening> openings_;
    struct View { Trail::Point from, to; };
    std::vector<View> forkViews_;  // from the line above each way out into its mouth
    std::vector<int> solidsIn_;                       // for each square of trees, the first of its solids in the list below, or -1
    std::vector<std::pair<int, int>> solidList_;      // a solid, and where the next in the same square is
    void sortSolids() {
        solidsIn_.assign(size_t(treeNX) * size_t(treeNY), -1);
        solidList_.clear();
        for (size_t n = solids.size(); n-- > 0;) {
            const Solid& s = solids[n];
            const double wide = std::fabs(s.c) * s.halfLong + std::fabs(s.s) * s.halfWide, across = std::fabs(s.s) * s.halfLong + std::fabs(s.c) * s.halfWide;
            for (int i = std::max(0, treeSquare(s.x - wide) + treeOffX); i <= std::min(treeNX - 1, treeSquare(s.x + wide) + treeOffX); ++i)
                for (int j = std::max(0, treeSquare(s.y - across) + treeOffY); j <= std::min(treeNY - 1, treeSquare(s.y + across) + treeOffY); ++j) {
                    int& first = solidsIn_[size_t(i) * size_t(treeNY) + size_t(j)];
                    solidList_.push_back({int(n), first});
                    first = int(solidList_.size()) - 1;
                }
        }
    }
    std::vector<Tree> planted_;  // trees that belong to a place
    void layPlaces();
    friend class PlaceMaker;
    // Every point of every trail, sorted by the square it lies in, and where each square's points begin.
    std::vector<std::pair<int, int>> near_;
    std::vector<int> nearFrom_;
    static constexpr int nearNX = int((length + 2 * beyond) / nearSquare) + 1, nearNY = int((2 * halfWidth + 2 * beyond) / nearSquare) + 1;

    static double clampTo(double v, double lo, double hi) { return std::max(lo, std::min(hi - 1e-9, v)); }
    double xAt(int i) const { return i * grid - beyond; }
    double yAt(int j) const { return j * grid - halfWidth - beyond; }
    

    // Below the shelf every part of the mountain goes on down at the same pitch, and the areas give it its shape.
    static double lower(double x) { return grow::ease((x - shelf - 40) / 260); }
    static double onward(double x, double upper) {
        double p = upper + (3.4 - upper) * grow::ease((x - (shelf - 130)) / 110);
        const double low = 8.9 + 1.2 * grow::noise(x / 390, 4.5, 9);
        p += 13 * grow::ease((x - 8) / 14) * (1 - grow::ease((x - 52) / 30));  // the summit is a small round top, and off it goes
        const double edge = 20 * grow::ease((x - shelf - 4) / 12) * (1 - grow::ease((x - shelf - 44) / 24));  // the shelf breaks away, so that every run below begins with a drop
        return (p + edge + (low - p) * grow::ease((x - shelf - 50) / 150)) * (1 - grow::ease((x - (length - 130)) / 110)) - 6 * grow::ease((x - length - 30) / 80);
    }
    // Calls use(area, share) for the area or two that a spot below the shelf belongs to. Each is 1500 m wide.
    template <class F> static void areasAt(double x, double y, const F& use) {
        const double t = (y + 70 * grow::noise(x / 420, 5.5, 28) + halfWidth) / areas::width;
        const int i = int(std::max(0.0, std::min(3.0, std::floor(t))));
        const double in = t - i, other = in < 0.5 ? (i > 0 ? 0.5 - 0.5 * grow::ease(in / 0.08) : 0) : (i < 3 ? 0.5 - 0.5 * grow::ease((1 - in) / 0.08) : 0);
        const int beside = in < 0.5 ? i - 1 : i + 1;
        int n = 0;
        eachArea([&](const auto& area) { if (n == i) use(area, 1 - other); else if (n == beside && other > 0) use(area, other); ++n; });
    }
public:
    template <class F> static void eachArea(const F& use) { use(areas::Burn{}); use(areas::Birches{}); use(areas::Gorge{}); use(areas::Terraces{}); }
private:

    // The mountain's own steepness, degrees: a pitch below the summit, benches, and a flat to stop on.
    static double pitch(double x) {
        double p = 9.4 + 2.0 * grow::noise(x / 420, 0.5, 3);
        p -= 3.0 * grow::ease((x - 950) / 120) * (1 - grow::ease((x - 1150) / 120));   // a bench
        p -= 2.5 * grow::ease((x - 1950) / 120) * (1 - grow::ease((x - 2100) / 120));  // and another
        p += (4 - p) * grow::ease((40 - x) / 60);
        return onward(x, p);
    }
    // Everything that makes it uneven, in metres.
    static double shape(double x, double y) {
        if (lower(x) >= 1) return 0;
        const double wx = x + 60 * grow::noise(x / 500, y / 500, 11), wy = y + 45 * grow::noise(x / 380, y / 380, 12);
        const double calm = grow::ease((x + 20) / 160) * (1 - 0.8 * grow::ease((x - (shelf - 220)) / 160));  // even near the start and finish
        double z = 20 * grow::noise(wx / 900, wy / 260, 21);  // gullies and ridges that run down the hill
        z += 7 * grow::noise(wx / 380, wy / 150, 22);
        z += 2.2 * grow::noise(wx / 130, wy / 90, 23);
        z += 0.6 * grow::noise(x / 48, y / 48, 24);
        z += 0.10 * grow::noise(x / 21, y / 21, 25);
        // Walls down both sides of the valley.
        z += wall(x, y);
        return z * (0.12 + 0.88 * calm) * (1 - lower(x));
    }
    // They are ridges, with other country behind them and a pass through each.
    static double wall(double x, double y) {
        const double out = std::fabs(y), up = out - 780 - 60 * grow::noise(x / 300, y > 0 ? 9 : 2, 26);
        if (up <= 0) return 0;
        const double pass = 1.08 * grow::ease((190 - std::fabs(x - 1600 - 1.15 * (out - 780))) / 130);
        return 90 * grow::ease(up / 420) * (1 - pass);
    }
    // How far a spot belongs to the country beyond the ridge on its side, 0 to 1.
    static double country(double x, double y) { return grow::ease((std::fabs(y) - 1085 - 80 * grow::noise(x / 350, y > 0 ? 3 : 8, 27)) / 520); }
    static double evenAt(double x) { return 0.12 + 0.88 * grow::ease((x + 20) / 160) * (1 - 0.8 * grow::ease((x - (shelf - 220)) / 160)) * (1 - lower(x)); }

    // To the left lies a great open bowl, shaped as a glacier leaves one: a steep round headwall cut by
    // chutes, a cornice where the wind blows snow over its rim, wide slopes with lips to drop off, and a
    // canyon between two moraines, the ridges of rubble that the ice pushed aside.
    static constexpr double bowlMiddle = -2150;
    static double bowlPitch(double x) {
        double p = 9.6 + 1.4 * grow::noise(x / 400, 1.5, 5) + 4.2 * grow::ease((x - 330) / 160) * (1 - grow::ease((x - 760) / 260));
        p += (4 - p) * grow::ease((40 - x) / 60);
        return onward(x, p);
    }
    static double bowlRow(double x, double y) {
        const double off = y - bowlMiddle;
        return x - 330 * (1 - std::exp(-off * off / 360000)) * grow::ease((x - 40) / 300) * (1 - grow::ease((x - 1500) / 1100));
    }
    static double canyon(double x) { return bowlMiddle + 130 * std::sin((x - 1450) / 215) * grow::ease((x - 1450) / 300) * (1 - grow::ease((x - 2500) / 300)); }
    static double chuteAt(double y) { return 0.5 - 0.5 * std::cos((y - bowlMiddle) / 310 * 6.2831853); }
    // The Big Empty: nothing stands on it, so the ground has to be the ride. Folds lie slantwise across the hill and lean the board now left, now right, and every
    // 110 to 170 m the snow has broken away: it eases off, and then falls steeply for some twenty metres. A break is tall in one spot and runs out to nothing
    // in another, so that there is always a big way, a small one and one round it.
    static double emptyMiddle(double x) { return -1835 - 135 * grow::ease((x - 1080) / 300) + 125 * grow::ease((x - 1520) / 220); }
    static double wild(double x, double y) {
        const double off = y - emptyMiddle(x), beside = grow::ease((165 - std::fabs(off)) / 60), in = grow::ease((x - 260) / 70) * (1 - grow::ease((x - 1760) / 100)) * beside;
        if (beside <= 0 || x < 260 || x > 2150) return 0;
        const double vale = -20 * beside * std::min((x - 260) / 1300, 1.0) * (1 - grow::ease((x - 1600) / 550));  // it all lies in a shallow vale that gets deeper on the way, or there would be too little fall for so many drops
        const double down = x * 0.94 + off * 0.34, across = off * 0.94 - x * 0.34;
        double z = 4.6 * grow::noise(down / 150, across / 40, 81) + 0.45 * grow::noise(x / 34, off / 24, 82);
        static constexpr double foot = 31;  // how long the steep part takes to run out: a rider at 20 m/s is pressed down, not folded over the nose
        static constexpr double breaks[] = {330, 452, 600, 716, 868, 1010, 1130, 1284, 1420, 1566, 1690}, tall[] = {1, 1, 1, 1, 1, 1, 1, 0.45, 1, 1, 0.5};
        for (int i = 0; i < 11; ++i) {
            const double edge = breaks[i] + 34 * grow::noise(off / 62, i * 3.7, 83) + 9 * grow::noise(off / 17, i * 5.3, 84), a = x - edge, before = i ? breaks[i] - breaks[i - 1] - foot : 70;
            if (a < -before || a > foot) continue;
            const double high = tall[i] * (0.8 + 5.4 * grow::ease(0.5 + 1.5 * grow::noise(off / 44, i * 2.9 + 0.4, 85)));
            const double fall = std::max(0.0, std::min(1.0, a / foot));
            z += high * (std::min(1.0, (a + before) / before) - (1 - (1 - fall) * (1 - fall)));
        }
        return in * z + vale;
    }
    static double bowlShape(double x, double y) {
        if (lower(x) >= 1) return 0;
        const double wx = x + 70 * grow::noise(x / 500, y / 500, 11), wy = y + 60 * grow::noise(x / 420, y / 420, 12);
        double z = 9 * grow::noise(wx / 620, wy / 400, 61) + 2.6 * grow::noise(wx / 170, wy / 150, 62) + 0.5 * grow::noise(x / 48, y / 48, 24) + 0.08 * grow::noise(x / 21, y / 21, 25);
        // Lips: the slope eases off for some thirty metres and then falls away.
        const double along = (wx + 45 * grow::noise(x / 200, y / 90, 63)) / 118, t = along - std::floor(along), where = grow::ease(1.8 * grow::noise(x / 260, y / 170, 64) + 0.25);
        z += 2.3 * where * (1 - peak::runout(peak::uOf(x, y), peak::vOf(x, y))) * (0.4 + 0.6 * std::max(chuteAt(y), grow::ease((x - 750) / 200))) * (grow::ease(t / 0.8) - grow::ease((t - 0.84) / 0.13)) * grow::ease((x - 300) / 200) * (1 - grow::ease((x - 1500) / 300));
        // Steep chutes cut into the headwall, with a spur left between them for each worn line.
        const double row = bowlRow(x, y), chute = chuteAt(y);
        z -= 20 * chute * grow::ease((row - 370) / 130) * (1 - grow::ease((row - 640) / 700));
        z += 2.8 * chute * (grow::ease((row - 316) / 36) - grow::ease((row - 356) / 8)) * grow::ease((520 - std::fabs(y - bowlMiddle)) / 120);
        const double off = std::fabs(y - canyon(x)), crest = std::max(0.0, 1 - std::fabs(off - 165 - 30 * grow::noise(x / 260, y > canyon(x) ? 2 : 7, 65)) / 34);
        z += 8 * crest * crest * (1.6 - 0.6 * crest) * grow::ease((x - 1500) / 220) * (1 - grow::ease((x - 2150) / 350));
        z -= 15 * (1 - grow::ease((off - 6) / 34)) * grow::ease((x - 1420) / 260) * (1 - grow::ease((x - 2480) / 320));
        z += 100 * grow::ease((-y - 2620 - 60 * grow::noise(x / 300, 4, 26)) / 380);
return (z + wild(x, y)) * evenAt(x);
    }

    // To the right a forest of giants stands on long rolling ground.
    static double giantsPitch(double x) {
        double p = 9.7 + 1.6 * grow::noise(x / 380, 2.5, 7) + 0.6 * std::sin(x / 130);
        p += (4 - p) * grow::ease((40 - x) / 60);
        return onward(x, p);
    }
    static double giantsShape(double x, double y) {
        if (lower(x) >= 1) return 0;
        const double wx = x + 60 * grow::noise(x / 500, y / 500, 11), wy = y + 45 * grow::noise(x / 380, y / 380, 12);
        double z = 14 * grow::noise(wx / 800, wy / 230, 71) + 6 * grow::noise(wx / 330, wy / 130, 72) + 2 * grow::noise(wx / 120, wy / 85, 73);
        z += 0.6 * grow::noise(x / 48, y / 48, 24) + 0.10 * grow::noise(x / 21, y / 21, 25);
        z += 100 * grow::ease((y - 2620 - 60 * grow::noise(x / 300, 6, 26)) / 380);
        z -= 2.4 * slidden(x, y);
        return z * evenAt(x);
    }

    // Where avalanches come down from the ridges into the giants, 0 to 1: open strips straight down the
    // hill, widening to a fan where they stop.
    static double slidden(double x, double y) {
        if (y < 1150 || y > 2950) return 0;
        double most = 0;
        for (int i = 0; i < 6; ++i) {
            const bool outer = i % 2 != 0;  // from the far side of the forest
            const double x0 = 330 + 390 * i + 90 * grow::chance(i, 1, 46), y0 = outer ? 2860 : 1230, long_ = 420 + 160 * grow::chance(i, 2, 46);
            const double c = 0.72, s = outer ? -0.69 : 0.69, dx = x - x0, dy = y - y0, along = dx * c + dy * s;
            if (along < 0 || along > long_) continue;
            const double off = std::fabs(dy * c - dx * s - 14 * std::sin(along / 95 + i)), half = 13 + 20 * grow::ease((along - 0.55 * long_) / (0.45 * long_));
            most = std::max(most, grow::ease((half + 6 - off) / 12) * grow::ease(along / 40) * grow::ease((long_ - along) / 40));
        }
        return most;
    }

    // How much forest grows at a spot, 0 to 1, before trails are cut.
    static double lowForest(double x, double y) {
        double f = 0;
        areasAt(x, y, [&](const auto& area, double share) { f += share * area.forest(x, y); });
        return f;
    }
    static double forest(double x, double y) {
        if (x > shelf + 160) return std::max(0.0, std::min(1.0, lowForest(x, y)));
        double f = 0.62 + 0.75 * grow::noise(x / 170, y / 120, 41) + 0.25 * grow::noise(x / 50, y / 50, 42);
        const double there = country(x, y);
        if (y > 0) f += there * (0.86 + 0.3 * grow::noise(x / 210, y / 210, 44) - f);
        else f -= there * (0.25 + 0.75 * (1 - grow::ease((x - 1350 - 160 * grow::noise(y / 210, 5.1, 45)) / 700)));  // the bowl is bare down to the canyon
        if (y > 0) f *= 1 - slidden(x, y);
        else if (there > 0) {  // at the edge of the open, wind and drifts let the forest grow only in ribbons
            const double ribbon = std::sin((y + 26 * grow::noise(x / 130, y / 300, 47)) / 4.6), edge = there * (1 - grow::ease((x - 1900) / 350));
            f *= 1 - edge * grow::ease((0.55 - ribbon) / 0.5);
            f += edge * 0.5 * grow::ease((ribbon - 0.4) / 0.4) * grow::ease((x - 1330 - 160 * grow::noise(y / 210, 5.1, 45)) / 160) * grow::ease(1.2 * grow::noise(x / 75, y / 40, 48) + 0.6);
        }
        if (x > shelf - 40) {
            const double low = lowForest(x, y);
            f += (low - f) * grow::ease((x - shelf + 40) / 200);
        }
        f = std::max(0.0, std::min(1.0, f));
        return f * grow::ease((x - 140 - 90 * grow::noise(y / 160, 3.3, 43)) / 260);  // the tree line
    }
    // Trees grow taller and stand further apart among the giants.
    static double giant(double x, double y) { return y > 0 ? country(x, y) * (1 - lower(x)) : 0; }

    // Everybody cuts the corners, so the snow on the inside of a groomed run's bends is rough and slow: on most of them, here only along the edge and there up to the
    // middle, and every fifth is clean. So the shortest way down is no quicker than following the run. None where runs meet or part.
    void cutUpBends() {
        cutUp_.assign(base_.size(), 0);
        for (size_t n = 0; n < trails.size(); ++n) {
            const Trail& t = trails[n];
            if (!t.groomed || t.points.size() < 200) continue;
            const int last = int(t.points.size()) - 1;
            const auto at = [&](int i) { return t.points[size_t(std::max(0, std::min(last, i)))]; };
            const auto turns = [&](int i) {  // 1/m, above 0 to the right as it is ridden
                double k = 0;
                for (int d = -6; d <= 6; d += 3) { const Trail::Point a = at(i + d - 9), b = at(i + d), c = at(i + d + 9); k += std::remainder(std::atan2(c.y - b.y, c.x - b.x) - std::atan2(b.y - a.y, b.x - a.x), 6.28318530718) / 9 / 5; }
                return k;
            };
            int bend = int(n), hand = 0, began = 0;
            for (int i = 60; i < last - 60; i += 2) {
                const double k = turns(i);
                if (std::fabs(k) < bendLeast) { if (hand && i - began > 400) hand = 0; continue; }
                const int to = k > 0 ? 1 : -1;
                if (to != hand) hand = to, began = i, ++bend;
                const Trail::Point p = at(i);
                if (bend % 5 == 2 || std::any_of(junctions.begin(), junctions.end(), [&](const Junction& j) { return std::hypot(p.x - j.x, p.y - j.y) < j.wide + 30; }) || onLink(p.x, p.y, linkHalf + 22)) continue;
                const double half = groomedHalf(p.x), from = (bend % 5 == 0 || bend % 5 == 3 ? 0.3 : 0.5) * half, full = grow::ease((std::fabs(k) - bendLeast) / (0.6 * bendLeast));
                const Trail::Point up = at(i - 15), down = at(i + 15);
                const double steep = (grown(up.x, up.y) - grown(down.x, down.y)) / std::max(1.0, std::hypot(down.x - up.x, down.y - up.y)), most = (0.76 * steep - surfaces::groomed.glide) / (surfaces::chopped.glide - surfaces::groomed.glide);  // never so slow that anybody is left standing in it
                if (most <= 0.2) continue;
                const double way = std::atan2(at(i + 4).y - at(i - 4).y, at(i + 4).x - at(i - 4).x);
                for (double out = from; out < half + 1; out += 2) {
                    const double x = p.x - to * out * std::sin(way), y = p.y + to * out * std::cos(way);
                    const int ci = int(std::lround((x + beyond) / grid)), cj = int(std::lround((y + halfWidth + beyond) / grid));
                    if (ci >= 0 && cj >= 0 && ci < nx_ && cj < ny_) { float& c = cutUp_[size_t(ci) * size_t(ny_) + size_t(cj)]; c = std::max(c, float(std::min(most, full * (1 + 0.5 * grow::ease((out - from) / (0.3 * half)))))); }
                }
            }
        }
    }
    static constexpr double bendLeast = 0.005;
    // The groomed runs lie a little aslant, now down to the left and now to the right, as the snowcats leave a run that crosses a hillside. The green liked best so far,
    // Homeward, does so all the way. A board that nobody steers slides off to that side, so somebody has to hold an edge, and some bends lean in and some lean out.
    void lean() {
        if (leant_.empty()) leant_ = base_; else base_ = leant_;  // from the ground as it was, however often this is worked out
        std::vector<float> by(base_.size(), 0), away(base_.size(), 1e9f);
        for (size_t n = 0; n < trails.size(); ++n) {
            const Trail& t = trails[n];
            if (!t.groomed || t.points.size() < 200) continue;
            const int last = int(t.points.size()) - 1;
            for (int i = 4; i < last - 4; i += 2) {
                const Trail::Point p = t.points[size_t(i)], a = t.points[size_t(i - 4)], b = t.points[size_t(i + 4)];
                const double way = std::atan2(b.y - a.y, b.x - a.x), half = groomedHalf(p.x), reach = half + 12;
                // The other way round on Last Light, where it would put riders off at a step.
                double most = (t.name == "Last Light" ? -0.05 : 0.05) * grow::ease((i - 50) / 60.0) * grow::ease((last - 50 - i) / 60.0);
                if (t.name == "Last Light") most *= grow::ease((std::fabs(p.x - 4555) - 55) / 40);  // people step off a lift there
                for (const Junction& j : junctions) most *= grow::ease((std::hypot(p.x - j.x, p.y - j.y) - j.wide - 10) / 40);
                if (most != 0) for (const Link& l : links) for (size_t k = 0; k < l.points.size(); k += 6) most *= grow::ease((std::hypot(p.x - l.points[k].x, p.y - l.points[k].y) - linkHalf - 8) / 25);
                const double tilt = most * std::max(-1.0, std::min(1.0, 1.5 * std::sin(i / 24.0 + 1.9 * double(n) + 0.9 * std::sin(i / 97.0))));
                for (int ci = std::max(0, int((p.x - reach + beyond) / grid)); ci <= std::min(nx_ - 1, int((p.x + reach + beyond) / grid) + 1); ++ci)
                    for (int cj = std::max(0, int((p.y - reach + halfWidth + beyond) / grid)); cj <= std::min(ny_ - 1, int((p.y + reach + halfWidth + beyond) / grid) + 1); ++cj) {
                        const double x = xAt(ci) - p.x, y = yAt(cj) - p.y, d = std::hypot(x, y), side = y * std::cos(way) - x * std::sin(way);
                        const size_t k = size_t(ci) * size_t(ny_) + size_t(cj);
                        if (d >= reach || d >= double(away[k])) continue;
                        away[k] = float(d);
                        by[k] = float(-tilt * std::max(-half, std::min(half, side)) * (1 - grow::ease((d - half) / 12)));
                    }
            }
        }
        for (size_t k = 0; k < base_.size(); ++k) base_[k] += by[k];
    }
    std::vector<float> leant_;  // the ground before that

    // Everything that follows from the trails: groomed snow, trees and the lookup.
    void settle() {
        nearFrom_.assign(size_t(nearNX) * size_t(nearNY) + 1, 0);
        const auto cell = [&](const Trail::Point& p) { return size_t(std::max(0, std::min(nearNX - 1, int((p.x + beyond) / nearSquare)))) * size_t(nearNY) + size_t(std::max(0, std::min(nearNY - 1, int((p.y + halfWidth + beyond) / nearSquare)))); };
        for (const Trail& t : trails) for (const Trail::Point& p : t.points) ++nearFrom_[cell(p) + 1];
        for (size_t i = 1; i < nearFrom_.size(); ++i) nearFrom_[i] += nearFrom_[i - 1];
        near_.resize(size_t(nearFrom_.back()));
        std::vector<int> next = nearFrom_;
        for (size_t t = 0; t < trails.size(); ++t)
            for (size_t p = 0; p < trails[t].points.size(); ++p) near_[size_t(next[cell(trails[t].points[p])]++)] = {int(t), int(p)};

        groomed_.assign(base_.size(), 0);
        for (const Trail& t : trails) {
            if (!t.groomed) continue;
            for (size_t p = 0; p < t.points.size(); p += 3) {
                const double x = t.points[p].x, y = t.points[p].y;
                const double half = groomedHalf(x);
                const int r = int(half / grid) + 2, ci = int((x + beyond) / grid), cj = int((y + halfWidth + beyond) / grid);
                for (int i = std::max(0, ci - r); i <= std::min(nx_ - 1, ci + r); ++i)
                    for (int j = std::max(0, cj - r); j <= std::min(ny_ - 1, cj + r); ++j) {
                        float& g = groomed_[size_t(i) * size_t(ny_) + size_t(j)];
                        g = std::max(g, float(1 - grow::ease((std::hypot(xAt(i) - x, yAt(j) - y) - half) / 5)));
                    }
            }
        }
        findJunctions();
        findLinks();
        lean();
        findCuts();
        carveRuns();
        cutUpBends();
        scourPeak();
        solidsIn_.clear();
        layPlaces();
        openForks();
        layRocks();
        openLandings();
        layLifts();
        for (const Trail& t : trails) {  // room to land after a kicker
            if (t.groomed || t.points.size() < 120) continue;
            const int lip = endsOf(t.points).lip;
            for (int i = lip + 2; i < std::min(int(t.points.size()), lip + 27); i += 6) openings_.push_back({t.points[size_t(i)].x, t.points[size_t(i)].y, 5.5});
            if (glades::has(t.name)) for (int i = 0; i < lip; i += 2) openings_.push_back({t.points[size_t(i)].x, t.points[size_t(i)].y, 2.3});  // dug by hand, not worn in, so its trees are cut
        }
        for (const Trail& t : cuts) for (size_t i = 0; i < t.points.size(); i += 2) openings_.push_back({t.points[i].x, t.points[i].y, 2.6 + 3.5 * std::min(1.0, double(i) / 20)});  // wider and wider, so that the run is seen from the woods
        openings_.push_back({3791, 2688.6, 4.5});  // firs on the outside of a bend that hid the lane beyond it
        sortSolids();
        plantTrees();
        findQuiet();
    }
    // Every groomed run that goes most of the way has lifts from its bottom to its top, along its edge. Their way is kept
    // clear of trees, and a post stands in the snow at every tower. The upper ones end on the summit's round top, behind the drop that
    // the runs begin with: in it nobody could stand up from the chair.
    void layLifts() {
        lifts.clear();
        struct Wish { const char* run; double from, to; int side; };  // x at the bottom and the top, and the side of the run seen from above
        for (const Wish& w : {Wish{"Long Way Home", 2925, 1530, 1}, Wish{"Long Way Home", 1440, -12, 1}, Wish{"Slow Sunday", 2925, 1530, 1}, Wish{"Slow Sunday", 1440, -12, 1},
                              Wish{"Homeward", 5925, 4530, 1}, Wish{"Homeward", 4440, 3150, 1}, Wish{"Last Light", 5925, 4530, 1}, Wish{"Last Light", 4440, 3110, 1}}) {
            const Trail* run = nullptr;
            for (const Trail& t : trails) if (t.name == w.run) run = &t;
            if (!run) continue;
            const auto level = [this](double x, double y) {  // how uneven a station would be there
                double z = 0, off = 0;
                for (int i = -2; i <= 2; ++i) for (int j = -2; j <= 2; ++j) z += bare(x + i * 5, y + j * 4) / 25;
                const double sx = (bare(x + 10, y) - bare(x - 10, y)) / 20;
                for (int i = -2; i <= 2; ++i) for (int j = -2; j <= 2; ++j) off += std::fabs(bare(x + i * 5, y + j * 4) - z - sx * i * 5);
                return off / 25;
            };
            // The flattest spot at the edge of the run near where it is wanted.
            const auto spot = [&](double x) {
                Trail::Point best{x, 0};
                double least = 1e9;
                for (double at = x - 45; at <= x + 45; at += 3) {
                    const auto p = std::lower_bound(run->points.begin(), run->points.end(), at, [](const Trail::Point& q, double v) { return q.x < v; });
                    if (p == run->points.end()) continue;
                    const double half = groomedHalf(at);
                    for (double out = half - 3; out < half + 9; out += 3) {
                        const double y = p->y + w.side * out, bad = level(at, y) + 0.002 * std::fabs(at - x) + (solidAt(at, y) ? 5 : 0);
                        if (bad < least) { least = bad; best = {at, y}; }
                    }
                }
                return best;
            };
            const Trail::Point a = spot(w.from), b = spot(w.to);
            // Where the snow at the bottom leans to one side, whoever comes in slowly slides out of the lane before a chair is there. So it is levelled across.
            const double far_ = std::hypot(b.x - a.x, b.y - a.y), ux = (b.x - a.x) / far_, uy = (b.y - a.y) / far_, lean = (bare(a.x - 6 * uy, a.y + 6 * ux) - bare(a.x + 6 * uy, a.y - 6 * ux)) / 12;
            if (std::fabs(lean) > 0.07) for (int i = int((a.x - 40) / Wear::cell); i <= int((a.x + 40) / Wear::cell); ++i) for (int j = int(std::floor((a.y - 40) / Wear::cell)); j <= int(std::floor((a.y + 40) / Wear::cell)); ++j) {
                const double dx = (i + 0.5) * Wear::cell - a.x, dy = (j + 0.5) * Wear::cell - a.y, along = dx * ux + dy * uy, aside = dy * ux - dx * uy;
                const double share = grow::ease((34 - std::fabs(along - 10)) / 14) * grow::ease((18 - std::fabs(aside)) / 12);
                if (share > 0) cut_.tile(Wear::key(i >> 4, j >> 4)).height[Wear::slot(i, j)] -= float(0.75 * share * lean * aside);
            }
            lifts.emplace_back(a.x, a.y, b.x, b.y, w.side, 6, 6, [this](double x, double y) { return hill(x, y); },
                               [this](double x, double y) {  // off the runs, and well away from any line
                                   if (solidAt(x, y)) return 0.0;
                                   double near = 6.5;
                                   for (const Trail& t : trails) if (!t.groomed) for (const Trail::Point& p : t.points) if (std::fabs(p.x - x) < near) near = std::min(near, std::hypot(p.x - x, p.y - y));
                                   for (const Trail& t : cuts) for (const Trail::Point& p : t.points) near = std::min(near, std::hypot(p.x - x, p.y - y));
                                   double middle = 1e9;  // of a groomed run: never there
                                   for (const Trail& t : trails) if (t.groomed) for (size_t i = 0; i < t.points.size(); i += 2) if (std::fabs(t.points[i].x - x) < 12) middle = std::min(middle, std::hypot(t.points[i].x - x, t.points[i].y - y));
                                   return near / 6.5 * (groomed(x, y) < 0.05 ? 1 : 0.5 - 0.3 * groomed(x, y)) * std::min(1.0, 0.1 + middle / 9);  // where a run crosses under the cable there may be no better
                               });
            const Lift& l = lifts.back();
            for (double up = -4; up < l.length + 4; up += 3) openings_.push_back({l.xAt(up, 0), l.yAt(up, 0), 6});
            for (double end : {0.0, l.length}) for (double up : {-24.0, -12.0, 0.0, 12.0}) openings_.push_back({l.xAt(end + up, 7), l.yAt(end + up, 7), 12});
            openings_.push_back({l.xAt(l.length - 36, 7), l.yAt(l.length - 36, 7), 12});  // and to ride away at the top
            for (const Lift::Tower& t : l.towers) solids.push_back({t.x, t.y, 1, 0, 0.35, 0.35, t.ground + 2.5, 0, surfaces::metal});
        }
    }
public:
    static double groomedHalf(double x) { return 9.1 + 3.5 * grow::noise(x / 210, 7.7, 51) + 11 * grow::ease((90 - x) / 90) + 17 * grow::ease((x - (shelf - 160)) / 120) * (1 - grow::ease((x - shelf - 60) / 160)) + 17 * grow::ease((x - (length - 160)) / 120); }
private:

    // Where soft snow lies. Off the groomed runs and the worn lines there is enough nearly everywhere
    // to land softly in, less where it is steep and slides off. Well away from them, in hollows and
    // on slopes that are neither flat nor steep, it gets deep enough to lose the nose in. Places
    // people look for keep clear of it, and it thickens slowly, so nobody drops into it.
    void gatherSnow() {
        std::vector<float> away(base_.size(), 99);  // from anything that is kept or worn firm, m
        const auto keepOff = [&](double x, double y, double room) {
            const double reach = room + 16;
            const int r = int(reach / grid) + 1, ci = int((x + beyond) / grid), cj = int((y + halfWidth + beyond) / grid);
            for (int i = std::max(0, ci - r); i <= std::min(nx_ - 1, ci + r); ++i)
                for (int j = std::max(0, cj - r); j <= std::min(ny_ - 1, cj + r); ++j) {
                    float& a = away[size_t(i) * size_t(ny_) + size_t(j)];
                    a = std::min(a, float(std::hypot(xAt(i) - x, yAt(j) - y) - room));
                }
        };
        for (const Trail& t : trails)
            for (size_t p = 0; p < t.points.size() && t.name != peak::name; p += 2) keepOff(t.points[p].x, t.points[p].y, t.groomed ? groomedHalf(t.points[p].x) + 5 : 3.5);
        for (const Trail& t : cuts) for (size_t p = 0; p < t.points.size(); p += 2) keepOff(t.points[p].x, t.points[p].y, 3.5);
        for (const Place& p : places)
            if (p.trail < 0) for (double up : {0.0, 9.0, 18.0, 25.0}) keepOff(p.x - up, p.y, up == 0 ? p.near : 5);
        deep_.assign(base_.size(), 0);
        for (int i = 2; i < nx_ - 2; ++i)
            for (int j = 2; j < ny_ - 2; ++j) {
                const auto z = [&](int a, int b) { return double(base_[size_t(i + a) * size_t(ny_) + size_t(j + b)]); };
                const double off = double(away[size_t(i) * size_t(ny_) + size_t(j)]), clear = grow::ease(off / 5);
                if (clear <= 0) continue;
                const double steep = std::hypot(z(2, 0) - z(-2, 0), z(0, 2) - z(0, -2)) / (4 * grid);
                const double hollow = z(2, 0) + z(-2, 0) + z(0, 2) + z(0, -2) - 4 * z(0, 0);  // m, positive in a dip
                const double stays = 1 - 0.8 * grow::ease((steep - 0.42) / 0.2), gathers = grow::ease((steep - 0.08) / 0.14) * grow::ease((off - 4) / 12);
                const double most = 0.20 + 0.32 * grow::noise(xAt(i) / 85, yAt(j) / 65, 81) + 0.12 * std::max(-1.0, std::min(1.0, hollow / 1.5)) + (yAt(j) < 0 ? 0.12 * country(xAt(i), yAt(j)) * (1 - lower(xAt(i))) : 0);
                deep_[size_t(i) * size_t(ny_) + size_t(j)] = float((surfaces::medium.depth + std::max(0.0, std::min(0.5, most) - surfaces::medium.depth) * gathers) * stays * clear);
            }
        for (int i = 0; i < nx_; ++i) for (int j = 0; j < ny_ && yAt(j) < -1800; ++j)  // what the wind took from one side of the peak lies on the other, steep as it is
            if (const double lies = peak::blown(peak::uOf(xAt(i), yAt(j)), peak::vOf(xAt(i), yAt(j))); lies >= 0) { float& deep = deep_[size_t(i) * size_t(ny_) + size_t(j)]; deep += float((lies - double(deep)) * peak::fromFace(peak::uOf(xAt(i), yAt(j)))); }
    }

    // Wells round the trees that stand in deep snow, drifts behind those the wind reaches, and pillows
    // where boulders lie buried on steep, deep ground.
    void shapeSnow() {
        shapes.cover(-beyond, -halfWidth - beyond, length + beyond, halfWidth + beyond);
        static constexpr double branches[] = {1.7, 1.3, 2.0, 0.9, 1.9, 0.3, 0.7};  // of each kind of tree, m
        struct Drift { double x, y, reach, half, soft, wind; };
        std::vector<std::vector<Drift>> drifts(static_cast<size_t>(treeNX));  // worked out side by side, laid down in order
        grow::spread()(treeNX, [&](int row) {
            for (int j = 0; j < treeNY; ++j)
                for (const Tree& t : trees_[size_t(row) * size_t(treeNY) + size_t(j)]) {
                    const double x = double(t.x), y = double(t.y), soft = depthAt(x, y);
                    if (soft > 0.05) drifts[size_t(row)].push_back({x, y, branches[std::min<int>(t.kind, 6)] * double(t.size), half(t), soft, windAt(x, y)});
                }
        });
        for (const auto& row : drifts) for (const Drift& d : row) shapes.tree(d.x, d.y, d.reach, d.half, d.soft, d.wind);
        const double step = 7;
        const int first = int(200 / step), rows = int((length - 200) / step) - first;
        std::vector<std::vector<std::array<double, 4>>> pillows(static_cast<size_t>(rows));
        grow::spread()(rows, [&](int row) {
            const int i = first + row;
            for (int j = int(-halfWidth / step); j < int(halfWidth / step); ++j) {
                const double x = (i + grow::chance(i, j, 91)) * step, y = (j + grow::chance(i, j, 92)) * step;
                if (grow::chance(i, j, 93) > 1.3 * grow::noise(x / 45, y / 45, 94) || depthAt(x, y) < 0.25 || peak::ridden(x, y)) continue;  // boulders lie in fields
                const double steep = std::hypot(bare(x + 4, y) - bare(x - 4, y), bare(x, y + 4) - bare(x, y - 4)) / 8;
                const double radius = 1.3 + 1.3 * grow::chance(i, j, 95);
                if (steep < 0.17 || !clear(x, y, radius + 1.6)) continue;
                pillows[size_t(row)].push_back({x, y, radius, radius * (0.34 + 0.16 * grow::chance(i, j, 96))});
            }
        });
        for (const auto& row : pillows) for (const auto& p : row) shapes.pillow(p[0], p[1], p[2], p[3]);
    }

public:
    // How much wind gets at a spot, 0 to 1: a lot on open ground and on ridges, little among trees and in gullies.
    double windAt(double x, double y) const {
        const double ridge = bare(x, y) - (bare(x + 24, y) + bare(x - 24, y) + bare(x, y + 24) + bare(x, y - 24)) / 4;  // m, positive on a rise
        return grow::ease((1.25 + 0.5 * std::max(-1.0, std::min(1.0, ridge)) - treesNear(x, y, 14)) / 0.8);
    }

private:
    void findQuiet() {
        quiet.clear();
        std::vector<Quiet> all;
        for (double x = 200; x < length - 200; x += 23)
            for (double y = -halfWidth + 100; y < halfWidth - 100; y += 23) {
                if (std::hypot(bare(x + 5, y) - bare(x - 5, y), bare(x, y + 5) - bare(x, y - 5)) > 3.2 || groomed(x, y) > 0) continue;
                double room = 14;
                for (int i = treeSquare(x - room); i <= treeSquare(x + 14); ++i)
                    for (int j = treeSquare(y - room); j <= treeSquare(y + 14); ++j)
                        for (const Tree& t : treesIn(i, j)) room = std::min(room, std::hypot(double(t.x) - x, double(t.y) - y));
                if (room < 5) continue;
                const double away = nearest(x, y, 110, true).away;
                if (away < 35 || away > 110) continue;
                bool taken = false;
                for (const Place& p : places) taken = taken || std::hypot(p.x - x, p.y - y) < 60;
                if (!taken) all.push_back({x, y, hill(x, y), room});
            }
        std::sort(all.begin(), all.end(), [](const Quiet& a, const Quiet& b) { return a.room != b.room ? a.room > b.room : a.x != b.x ? a.x < b.x : a.y < b.y; });
        for (const Quiet& q : all) {
            bool apart = quiet.size() < 220;
            for (const Quiet& o : quiet) apart = apart && std::hypot(o.x - q.x, o.y - q.y) > 170;
            if (apart) quiet.push_back(q);
        }
    }

    // Whether riders have worn a way close by. Where a line really goes is up to them, and a tree in
    // the middle of it would catch everybody.
    bool ridden(double x, double y) const {
        for (int i = 0; i < 8; ++i) if (wear.at(x + treeRoom * std::cos(i * 0.7854), y + treeRoom * std::sin(i * 0.7854)).packed > 0.1) return true;
        return wear.at(x, y).packed > 0.1;
    }
    void plantTrees() {
        trees_.assign(size_t(treeNX) * size_t(treeNY), {});
        constexpr int wide = 4;  // squares of trees across one of openings
        std::vector<std::vector<int>> kept(size_t(treeNX / wide + 1) * size_t(treeNY / wide + 1));
        for (size_t n = 0; n < openings_.size(); ++n) {
            const Opening& o = openings_[n];
            const auto in = [](double v, int off, int most) { return std::max(0, std::min(most, (treeSquare(v) + off) / wide)); };
            for (int i = in(o.x - o.r, treeOffX, treeNX / wide); i <= in(o.x + o.r, treeOffX, treeNX / wide); ++i)
                for (int j = in(o.y - o.r, treeOffY, treeNY / wide); j <= in(o.y + o.r, treeOffY, treeNY / wide); ++j) kept[size_t(i) * size_t(treeNY / wide + 1) + size_t(j)].push_back(int(n));
        }
        const auto put = [&](double x, double y, uint32_t luck, double taller = 1) {
            const int i = treeSquare(x) + treeOffX, j = treeSquare(y) + treeOffY;
            if (i < 0 || j < 0 || i >= treeNX || j >= treeNY) return;
            for (const int n : kept[size_t(i / wide) * size_t(treeNY / wide + 1) + size_t(j / wide)]) if (const Opening& o = openings_[size_t(n)]; std::hypot(o.x - x, o.y - y) < o.r) return;
            if (ridden(x, y)) return;
            Tree t;
            t.x = float(x);
            t.y = float(y);
            const uint32_t pick = luck % 1000;
            t.kind = uint8_t(pick > 975 ? 4 : pick > 830 ? 3 : pick % 3);
            t.size = 0.85f + 0.4f * float((luck >> 10) & 255) / 255.0f;
            if (t.kind < 3) t.size *= float(1 + 0.75 * giant(x, y));
            t.size *= float(1 - 0.5 * country(x, y) * (1 - grow::ease((x - (y > 0 ? 260 : 1450)) / 550)));  // stunted by the wind near the tree line
            if (lower(x) > grow::chance(int(luck >> 3), 5, 63)) {
                double least = grow::chance(int(luck >> 5), 6, 64);
                bool chosen = false;
                areasAt(x, y, [&](const auto& area, double share) { if (!chosen && (least -= share) < 0) { chosen = true; area.tree(x, y, luck, t.kind, t.size); } });
            }
            t.size *= float(taller);
            t.turn = float((luck >> 18) & 255) / 256.0f;
            trees_[size_t(i) * size_t(treeNY) + size_t(j)].push_back(t);
        };
        for (const Tree& t : planted_) trees_[size_t(treeSquare(double(t.x)) + treeOffX) * size_t(treeNY) + size_t(treeSquare(double(t.y)) + treeOffY)].push_back(t);
        // A tree stands inside each turn of a line, which is what the first riders were turning around.
        for (size_t n = 0; n < trails.size(); ++n) {
            const Trail& t = trails[n];
            if (t.groomed) continue;
            const int span = 6;
            double last = 0;
            for (int p = span; p + span < int(t.points.size()); ++p) {
                const double k = bend(t, p, span), before = std::fabs(bend(t, p - 1, span)), after = std::fabs(bend(t, p + 1 < int(t.points.size()) - span ? p + 1 : p, span));
                if (std::fabs(k) < 0.035 || std::fabs(k) < before || std::fabs(k) < after || p - last < 9) continue;
                last = p;
                const Trail::Point &a = t.points[size_t(p - 1)], &b = t.points[size_t(p + 1)], &c = t.points[size_t(p)];
                const double l = std::hypot(b.x - a.x, b.y - a.y), rx = -(b.y - a.y) / l, ry = (b.x - a.x) / l, in = k > 0 ? 1 : -1;
                const uint32_t luck = grow::hash(p, int(n), 61);
                const double run = carvedAt(c.x, c.y), off = 3.3 - 0.9 * run + (0.8 - 0.4 * run) * grow::chance(p, int(n), 62);
                const double x = c.x + rx * in * off, y = c.y + ry * in * off;
                if (clearOf(x, y, 2.6 - 0.5 * run) && forest(x, y) > 0.05) put(x, y, luck);
            }
        }
        // And trunks stand at arm's length along both sides of a tree run, all the way, as in Josh's film. Openings keep the landings and the ways out clear.
        for (size_t n = 0; n < trails.size(); ++n) {
            const Trail& t = trails[n];
            if (t.groomed || !glades::has(t.name)) continue;
            for (int side : {-1, 1}) for (int p = 22 + side; p + 2 < int(t.points.size()); p += 4 + int(4 * grow::chance(p, int(n), 63 + side))) {
                const Trail::Point &a = t.points[size_t(p - 1)], &b = t.points[size_t(p + 1)], &c = t.points[size_t(p)];
                if (carvedAt(c.x, c.y) < 0.6) continue;
                const bool lands = std::any_of(pieces_[n].begin(), pieces_[n].end(), [&](const Piece& j) { return j.shows() && p > j.at - 6 && p < j.at + 40; });
                const double l = std::hypot(b.x - a.x, b.y - a.y), luck = grow::chance(p, int(n), 66 + side), crest = grow::ease((-side * bend(t, std::max(6, p), 5) - 0.02) / 0.03);  // on the crest of a bank, not in its face
                const double off = side * (std::max(lands ? 3.45 : 0, 2.35 + 0.5 * crest) + 0.5 * giant(c.x, c.y) + 0.9 * luck * luck);
                const double x = c.x - (b.y - a.y) / l * off, y = c.y + (b.x - a.x) / l * off;
                bool room = forest(x, y) > 0.05 && groomed(x, y) < 0.02;
                for (int k = std::max(0, p - 40); room && k < std::min(int(t.points.size()), p + 40); ++k) room = std::hypot(t.points[size_t(k)].x - x, t.points[size_t(k)].y - y) > 2.25;  // the next turn may come back this way
                if (room && clearOf(x, y, 1.6)) put(x, y, grow::hash(p, int(n), 69 + side));
            }
        }
        const double step = 4.6;
        const int first = int(-beyond / step), rows = int((length + beyond) / step) - first;
        std::vector<std::vector<std::array<double, 2>>> seeds(static_cast<size_t>(rows));
        std::vector<std::vector<uint32_t>> lucks(static_cast<size_t>(rows));
        grow::spread()(rows, [&](int row) {
            const int i = first + row;
            for (int j = int(-(halfWidth + beyond) / step); j < int((halfWidth + beyond) / step); ++j) {
                const double x = (i + 0.12 + 0.76 * grow::chance(i, j, 31)) * step, y = (j + 0.12 + 0.76 * grow::chance(i, j, 32)) * step;
                double f = forest(x, y);
                if (f <= 0 || groomed(x, y) > 0.02) continue;
                const Near n = nearest(x, y, 9);
                double thick = 0;  // close on both sides of a carved run
                if (n.trail >= 0) {
                    const double run = carvedAt(trails[size_t(n.trail)].points[size_t(n.point)].x, trails[size_t(n.trail)].points[size_t(n.point)].y);
                    if (n.away < 3.4 - 1.2 * run) continue;  // just past the banks of a carved run
                    thick = 0.22 * run * (1 - grow::ease((n.away - 5) / 3));
                    double close = 0.75 + 0.2 * run;
                    if (x > shelf) { close = 0; areasAt(x, y, [&](const auto& area, double share) { close += share * area.beside(x, y); }); }
                    f = std::max(f, close * grow::ease((x - 100) / 200));  // a line is a gap in thick forest, or nobody would need it
                }
                if (grow::chance(i, j, 33) < (0.68 + thick) * f * (1 - 0.35 * giant(x, y))) { seeds[size_t(row)].push_back({x, y}); lucks[size_t(row)].push_back(grow::hash(i, j, 34)); }
            }
        });
        for (size_t row = 0; row < seeds.size(); ++row) for (size_t n = 0; n < seeds[row].size(); ++n) put(seeds[row][n][0], seeds[row][n][1], lucks[row][n]);
        thicken(put);
    }
    // More trees between those, near every run and line, up to what a wood has that nobody thins: see Thicket. Worked out from where
    // the runs go and how wide they are, so it follows when one of them is moved. Open country stays open.
    template <class Put>
    void thicken(const Put& put) {
        constexpr double cell = 8;
        const int nx = int((length + 2 * beyond) / cell) + 1, ny = int((2 * halfWidth + 2 * beyond) / cell) + 1;
        std::vector<float> off(size_t(nx) * size_t(ny), 1e6f);  // from the middle of each square to the edge of the nearest run
        const auto reach = [&](const std::vector<Trail::Point>& points, bool wide) {
            for (size_t p = 0; p < points.size(); p += 4) {
                const double x = points[p].x, y = points[p].y, half = wide ? groomedHalf(x) : 1.3, most = half + Thicket::none + cell;
                for (int i = std::max(0, int((x - most + beyond) / cell)); i <= std::min(nx - 1, int((x + most + beyond) / cell)); ++i)
                    for (int j = std::max(0, int((y - most + halfWidth + beyond) / cell)); j <= std::min(ny - 1, int((y + most + halfWidth + beyond) / cell)); ++j) {
                        float& least = off[size_t(i) * size_t(ny) + size_t(j)];
                        least = std::min(least, float(std::hypot((i + 0.5) * cell - beyond - x, (j + 0.5) * cell - halfWidth - beyond - y) - half));
                    }
            }
        };
        for (const Trail& t : trails) reach(t.points, t.groomed);
        const double step = Thicket::step;
        const int rows = int((length + beyond) / step), columns = int(2 * (halfWidth + beyond) / step);
        struct Seed { double x, y; uint32_t luck; double taller; };
        std::vector<std::vector<Seed>> seeds(static_cast<size_t>(rows));
        grow::spread()(rows, [&](int i) {
            for (int j = 0; j < columns; ++j) {
                const double x = (i + grow::chance(i, j, 131)) * step, y = (j + grow::chance(i, j, 132)) * step - halfWidth - beyond;
                const double back = double(off[size_t((x + beyond) / cell) * size_t(ny) + size_t((y + halfWidth + beyond) / cell)]), near = Thicket::near(back);
                if (near <= 0) continue;
                const double luck = grow::chance(i, j, 133) / (near * Thicket::share * Thicket::clump(x, y));
                if (luck >= 1 || groomed(x, y) > 0.02) continue;
                const Near n = nearest(x, y, 9);
                if (n.trail >= 0 && (n.away < 3 || inView(trails[size_t(n.trail)], n.point, x, y))) continue;
                if (luck < grow::ease((forest(x, y) - 0.10) / 0.35)) seeds[size_t(i)].push_back({x, y, grow::hash(i, j, 134), Thicket::taller(back)});
            }
        });
        Thicket stand;
        for (const auto& square : trees_) for (const Tree& t : square) if (off[size_t((double(t.x) + beyond) / cell) * size_t(ny) + size_t((double(t.y) + halfWidth + beyond) / cell)] < Thicket::none + cell) stand.add(double(t.x), double(t.y));
        for (const auto& row : seeds) for (const Seed& s : row) if (stand.room(s.x, s.y)) { stand.add(s.x, s.y); put(s.x, s.y, s.luck, s.taller); }
    }
    // Whether a tree at a spot would stand between a rider on a line and the track they are about to ride. A line is found by the gap in
    // the trees, as nothing marks it.
    static bool inView(const Trail& t, int point, double x, double y) {
        const int last = int(t.points.size()) - 1;
        for (int from = std::max(0, point - int(Thicket::ahead) + 1); from <= point; from += 3) {
            const Trail::Point &a = t.points[size_t(from)], &b = t.points[size_t(std::min(last, from + int(Thicket::ahead)))];
            const double dx = b.x - a.x, dy = b.y - a.y, l = std::hypot(dx, dy);
            if (l < 1) continue;
            const double along = ((x - a.x) * dx + (y - a.y) * dy) / l;
            if (along > 0 && along < l && std::fabs((x - a.x) * dy - (y - a.y) * dx) / l < Thicket::branches) return true;
        }
        return false;
    }
    bool clearOf(double x, double y, double away) const { return groomed(x, y) < 0.02 && nearest(x, y, away).trail < 0; }

public:
    // How sharply a trail turns at a point, 1/m, positive to the right.
    static double bend(const Trail& t, int p, int span) {
        const int last = int(t.points.size()) - 1;
        const Trail::Point &a = t.points[size_t(std::max(0, p - span))], &b = t.points[size_t(std::max(0, std::min(last, p)))], &c = t.points[size_t(std::min(last, p + span))];
        const double ux = b.x - a.x, uy = b.y - a.y, vx = c.x - b.x, vy = c.y - b.y, wx = c.x - a.x, wy = c.y - a.y;
        const double l = std::hypot(ux, uy) * std::hypot(vx, vy) * std::hypot(wx, wy);
        return l > 1e-9 ? 2 * (ux * vy - uy * vx) / l : 0;
    }

private:
    friend class TrailFinder;
};

// Finds ways down the way riders do: along ground that keeps a steady speed, through gullies and
// off the shoulders of ridges, then weaving from side to side in a rhythm that suits the slope.
class TrailFinder {
public:
    explicit TrailFinder(Mountain& m) : m_(m) {}

    struct Wish {
        const char* name;
        bool groomed;
        int riders;
        double x0, x1;
        int from, to;        // trails to leave and rejoin, or -1 to use y0, y1
        double y0, y1;
        double via;          // y to be drawn toward halfway
        double grade;        // steepness wanted along it, rise over run
        double wave;         // m from one turn to the next one on the same side
        double bend;         // sharpest turns, 1/m
        std::vector<Trail::Point> through = {};  // places to pass on the way
        double calm = 0.6;   // how much smaller the bends get where the run lies across the hill anyway. Below 0 they get bigger there
        int steps = 2;       // how far across it may go in ten metres downhill, in steps of five: 2 is 45 degrees, 3 is 56
    };

    // The number of a trail, for Wish::from and to, or -1.
    int trail(const char* name) const {
        for (size_t i = 0; i < m_.trails.size(); ++i) if (m_.trails[i].name == name) return int(i);
        return -1;
    }
    Trail::Point end(const char* name) const { const int i = trail(name); return i < 0 ? Trail::Point{0, 0} : m_.trails[size_t(i)].points.back(); }

    void find(const Wish& w) {
        const double y0 = w.from < 0 ? w.y0 : yOn(w.from, w.x0), y1 = w.to < 0 ? w.y1 : yOn(w.to, w.x1);
        std::vector<Trail::Point> spine;
        Wish leg = w;
        double y = y0;
        for (size_t i = 0; i <= w.through.size(); ++i) {
            const bool last = i == w.through.size();
            leg.x1 = last ? w.x1 : w.through[i].x;
            const double to = last ? y1 : w.through[i].y;
            if (!w.through.empty()) leg.via = (y + to) / 2;
            const std::vector<Trail::Point> part = descend(leg, y, to);
            spine.insert(spine.end(), part.begin() + (i ? 1 : 0), part.end());
            leg.x0 = leg.x1;
            y = to;
        }
        for (int n = 0; n < 12 && !w.through.empty(); ++n) {  // round off the joins
            const std::vector<Trail::Point> old = spine;
            for (size_t i = 1; i + 1 < spine.size(); ++i) spine[i].y = (old[i - 1].y + 2 * old[i].y + old[i + 1].y) / 4;
        }
        Trail t;
        t.name = w.name;
        t.groomed = w.groomed;
        t.riders = w.riders;
        if (w.groomed) {  // once more, along those bends as far as the ground allows
            leg = w;
            spine = descend(leg, y0, y1, winding(spine, w.calm));
        }
        t.points = w.groomed ? even(spine) : weave(even(spine), w);
        m_.trails.push_back(std::move(t));
    }
    void done() { m_.settle(); }

    // The short runs beside a groomed one: into the trees next to it, and back out over a kicker. They are only put
    // where trees are thick, the slope carries a rider all the way and nothing else is in the way.
    int beside(int run, const char* const* names, int count) {
        const double first = m_.trails[size_t(run)].points.front().x + 120, last = m_.trails[size_t(run)].points.back().x - 130;
        int made = 0;
        double x = first;
        for (int turn = 0; made < count && x < last; x += 20) {
            const double span = 250 + 150 * grow::chance(int(x), run, 101);
            if (x + span > last) break;
            for (int way : {turn, 1 - turn}) {
                const double side = way ? 1 : -1;
                std::vector<Trail::Point> spine;
                for (double u = 0; u <= span; u += 10) {
                    const double at = x + u;
                    spine.push_back({at, yOn(run, at) + side * (Mountain::groomedHalf(at) + 17) * grow::ease(u / 85) * grow::ease((span - u) / 85)});
                }
                if (!roomFor(spine, run)) continue;
                const Wish w{names[made], false, 10, x, x + span, run, run, 0, 0, side, 0, 46, 0.052};
                Trail t;
                t.name = w.name;
                t.riders = w.riders;
                t.points = weave(even(spine), w);
                m_.trails.push_back(std::move(t));
                ++made;
                turn = 1 - way;
                x += span + (last - first) / (count + 1) * 0.35;
                break;
            }
        }
        return made;
    }

    // A tree run beside a groomed one: into the trees, down among them about 25 to 45 m from its edge, and back out over a kicker.
    // It starts near `x0`, on `side` (1 is right) if there are trees enough, where the wood is thickest. False if there is no room.
    bool glade(const char* name, const char* beside, double side, double x0, double wish, unsigned luck) {
        const int run = trail(beside);
        if (run < 0) return false;
        const uint32_t seed = grow::hash(int(x0), int(wish), 113);
        const double first = m_.trails[size_t(run)].points.front().x + 90, last = m_.trails[size_t(run)].points.back().x - 130;
        std::vector<Trail::Point> best;
        double most = -1, hand = side, from = x0, span = wish;
        for (double much : {1.0, 0.85, 0.7}) for (double x = std::max(first, x0 - 700); x <= std::min(last - much * wish, x0 + 700); x += 20)
            for (double way : {side, -side}) for (double off : {31.0, 24.0, 40.0}) {
                std::vector<Trail::Point> spine;
                for (double u = 0, all = 10 * std::floor(much * wish / 10); u <= all; u += 10) {
                    const double at = x + u, out = Mountain::groomedHalf(at) + off + 11 * grow::noise(u / 110, 2.5, seed);
                    spine.push_back({at, yOn(run, at) + way * out * grow::ease(u / 90) * grow::ease((all - u) / 85)});
                }
                if (!roomFor(spine, run, true)) continue;
                double wood = (way == side ? 0.15 : 0) - 0.0002 * std::fabs(x - x0) - 0.8 * (1 - much);
                for (const Trail::Point& p : spine) wood += std::min(0.7, Mountain::forest(p.x, p.y)) / double(spine.size());
                if (wood > most) { most = wood; best = spine; hand = way; from = x; span = spine.back().x - x; }
            }
        if (best.empty()) return false;
        const Wish w{name, false, 20, from, from + span, run, run, 0, 0, hand, 0, 46, 0.052};
        Trail t;
        t.name = name;
        t.riders = w.riders;
        t.points = weave(even(best), w, luck);
        m_.trails.push_back(std::move(t));
        return true;
    }

private:
    Mountain& m_;
    static constexpr double dx = 10, dy = 5;

    bool roomFor(const std::vector<Trail::Point>& spine, int run, bool close = false) const {
        double wood = 0;
        for (size_t i = 0; i < spine.size(); ++i) {
            const Trail::Point& p = spine[i];
            if (const size_t b = close ? 4 : 2; i >= b && m_.bare(spine[i - b].x, spine[i - b].y) - m_.bare(p.x, p.y) < (close ? 0.068 : 0.075) * std::hypot(p.x - spine[i - b].x, p.y - spine[i - b].y)) return false;
            if (close && i && m_.bare(spine[i - 1].x, spine[i - 1].y) - m_.bare(p.x, p.y) < 0.25) return false;  // nowhere flat, or whoever is slow stops there
            if (i < 4 || i + 4 >= spine.size()) continue;
            wood += Mountain::forest(p.x, p.y) / double(spine.size() - 8);
            for (const Place& it : m_.places) if (it.trail < 0 && std::hypot(it.x - p.x, it.y - p.y) < (close ? 0.5 * it.near + 8 : it.near + 25)) return false;
        }
        if (wood < 0.3) return false;
        if (close) for (size_t i = 0; i + 1 < spine.size(); ++i) for (double u = 0; u < 1; u += 0.15) for (double out : {-3.0, 0.0, 3.0}) {  // no wall, pit or ditch that belongs to a place
            const double x = spine[i].x + (spine[i + 1].x - spine[i].x) * u, y = spine[i].y + (spine[i + 1].y - spine[i].y) * u + out;
            if (std::fabs(m_.cut_.at(x, y).height) > 0.25 || m_.solidAt(x, y)) return false;
        }
        for (size_t n = 0; n < m_.trails.size(); ++n) {
            const std::vector<Trail::Point>& q = m_.trails[n].points;
            if (int(n) == run || q.front().x > spine.back().x + 30 || q.back().x < spine.front().x - 30) continue;
            const double room = m_.trails[n].groomed ? Mountain::groomedHalf(spine[0].x) + 12 : 16;
            for (size_t k = 0; k < q.size(); k += 4) for (const Trail::Point& p : spine) if (std::hypot(q[k].x - p.x, q[k].y - p.y) < room) return false;
        }
        return true;
    }

    double yOn(int trail, double x) const { return yAt(m_.trails[size_t(trail)], x); }
    static double yAt(const Trail& t, double x) {
        const auto p = std::lower_bound(t.points.begin(), t.points.end(), x, [](const Trail::Point& q, double v) { return q.x < v; });
        return p == t.points.end() ? t.points.back().y : p->y;
    }

    // The cheapest way down from one place to another, ten metres at a time. It keeps near `wanted`, if there is such a way.
    std::vector<Trail::Point> descend(const Wish& w, double y0, double y1, const std::vector<Trail::Point>& wanted = {}) const {
        constexpr int mid = int((Mountain::halfWidth - 100) / dy), ny = 2 * mid + 1;
        const int most = w.steps, ways = 2 * most + 1;
        const int nx = int((w.x1 - w.x0) / dx);
        const auto yOf = [](int j) { return (j - mid) * dy; };
        const auto index = [&](int j, int k) { return size_t(j * ways + k); };
        std::vector<double> cost(size_t(ny * ways), 1e18), next;
        std::vector<std::vector<int8_t>> back(size_t(nx) + 1, std::vector<int8_t>(size_t(ny * ways), -1));
        const int j0 = int(std::lround(y0 / dy)) + mid, j1 = int(std::lround(y1 / dy)) + mid;
        for (int k = 0; k < ways; ++k) cost[index(j0, k)] = 0;
        const size_t across = size_t(ny);
        std::vector<double> high(across), low(across), crowd(across);
        std::vector<std::pair<double, double>> passing;  // where the others are at this height, and how far from them to stay
        for (int j = 0; j < ny; ++j) high[size_t(j)] = m_.bare(w.x0, yOf(j));
        for (int i = 1; i <= nx; ++i) {
            const double x = w.x0 + i * dx, along = double(i) / nx;
            const double ends = std::min(1.0, std::min(i, nx - i) * dx / 120);
            passing.clear();
            for (const Trail& t : m_.trails) if (t.points.front().x <= x && t.points.back().x >= x) passing.push_back({yAt(t, x), w.groomed || t.groomed ? 70.0 : 45.0});
            if (w.groomed) for (const Place& p : m_.places) if (p.trail < 0 && std::fabs(p.x - x) < 25) passing.push_back({p.y, 60});
            for (int j = 0; j < ny; ++j) {
                low[size_t(j)] = m_.bare(x, yOf(j));
                double c = 0;
                for (const auto& [at, room] : passing)  // keep apart from the others, except where they meet
                    if (const double apart = std::fabs(at - yOf(j)); apart < room) c += 2.0 * (1 - apart / room);
                if (w.groomed && !m_.places.empty()) for (double out : {-14.0, -7.0, 0.0, 7.0, 14.0}) if (std::fabs(m_.cut_.at(x, yOf(j) + out).height) > 0.25 || m_.solidAt(x, yOf(j) + out)) c += 3;
                crowd[size_t(j)] = c * ends;
            }
            next.assign(size_t(ny * ways), 1e18);
            for (int j = 0; j < ny; ++j) {
                const double y = yOf(j);
                // A hollow gathers riders.
                const double left = m_.bare(x, y - 12), right = m_.bare(x, y + 12);
                const double hollow = (left + right) / 2 - low[size_t(j)], tilted = (right - left) / 24, down = (low[size_t(j)] - high[size_t(j)]) / dx;
                const double drawn = std::fabs(y - w.via) / 300 * std::sin(3.14159 * along);
                const double astray = wanted.empty() ? 0 : (y - wanted[size_t(i)].y) / 18;
                const double here = crowd[size_t(j)] - (w.groomed ? 0.05 : 0.25) * std::max(-1.0, std::min(1.5, hollow)) + (wanted.empty() ? 0.35 * drawn : 0.8 * astray * astray);
                for (int k = 0; k < ways; ++k) {
                    const int from = j - (k - most);
                    if (from < 0 || from >= ny) continue;
                    const double run = std::hypot(dx, (k - most) * dy), grade = (high[size_t(from)] - low[size_t(j)]) / run;
                    const double miss = (grade - w.grade) / 0.05;
                    // Nobody holds a line across a hillside for long: it wants to run straight down.
                    const double side = (tilted * dx - down * (k - most) * dy) / run / 0.10;
                    const double c = here + 0.6 * miss * miss + (wanted.empty() ? 0.7 : 0.15) * side * side + (grade < 0.08 ? (most > 2 ? 1500 : 150) * (0.08 - grade) : 0) + 0.06 * (k - most) * (k - most);
                    for (int q = 0; q < ways; ++q) {
                        const double total = cost[index(from, q)] + c + (w.groomed ? 1.2 : 0.5) * (k - q) * (k - q);
                        if (total < next[index(j, k)]) { next[index(j, k)] = total; back[size_t(i)][index(j, k)] = int8_t(q); }
                    }
                }
            }
            cost.swap(next);
            high.swap(low);
        }
        std::vector<Trail::Point> path(size_t(nx) + 1);
        int j = j1, k = 0;
        for (int q = 1; q < ways; ++q) if (cost[index(j, q)] < cost[index(j, k)]) k = q;
        for (int i = nx; i >= 0; --i) {
            path[size_t(i)] = {w.x0 + i * dx, yOf(j)};
            if (i == 0) break;
            const int q = back[size_t(i)][index(j, k)];
            if (q < 0) { for (int n = 0; n < i; ++n) path[size_t(n)] = {w.x0 + n * dx, y0 + (yOf(j) - y0) * n / i}; break; }  // too far across the hill to ride: straight there, for want of a way
            j -= k - most;
            k = q;
        }
        for (int n = 0; n < (!wanted.empty() ? 12 : w.groomed ? 60 : 24); ++n) {
            std::vector<Trail::Point> old = path;
            for (size_t i = 1; i + 1 < path.size(); ++i) path[i].y = (old[i - 1].y + 2 * old[i].y + old[i + 1].y) / 4;
        }
        return path;
    }

    // A groomed run is laid out in long bends that take it back and forth across the hill, as real ones are, instead of
    // straight down. No two bends are alike. Where the ground already sends it across, less is added.
    static std::vector<Trail::Point> winding(const std::vector<Trail::Point>& spine, double calm) {
        const uint32_t seed = grow::hash(int(spine.front().y), int(spine.back().y), 93);
        std::vector<Trail::Point> out = spine;
        const double from = spine.front().x + 60, to = spine.back().x - 110;
        std::vector<Trail::Point> turns = {{from, 0}};  // the outermost point of each bend, and how far out it is
        double side = grow::chance(1, 1, seed) < 0.5 ? -1 : 1;
        for (int n = 0;; ++n, side = -side) {
            const double gap = (n ? 140 : 110) + 190 * std::pow(grow::chance(n, 2, seed), 1.5), x = turns.back().x + gap;
            if (x > to - 110) break;
            turns.push_back({x, side * (0.2 * gap + 12 + 26 * grow::chance(n, 3, seed))});
        }
        turns.push_back({to, 0});
        for (size_t i = 0, t = 0; i < out.size(); ++i) {
            const double x = out[i].x;
            if (x <= from || x >= to) continue;
            while (x > turns[t + 1].x) ++t;
            const Trail::Point &a = spine[i < 8 ? 0 : i - 8], &b = spine[std::min(spine.size() - 1, i + 8)];
            const double lies = std::fabs(b.y - a.y) / (b.x - a.x);
            out[i].y += (turns[t].y + (turns[t + 1].y - turns[t].y) * grow::ease((x - turns[t].x) / (turns[t + 1].x - turns[t].x))) * (1 - calm * grow::ease(lies / 0.7));
        }
        return out;
    }

public:
    // Points a metre apart along a smooth curve through the given ones.
    static std::vector<Trail::Point> even(const std::vector<Trail::Point>& p) {
        std::vector<Trail::Point> fine, out;
        const auto at = [&](int i) { return p[size_t(std::max(0, std::min(int(p.size()) - 1, i)))]; };
        for (int i = 0; i + 1 < int(p.size()); ++i)
            for (int n = 0; n < 40; ++n) {
                double w[4];
                grow::spline(n / 40.0, w);
                Trail::Point q{0, 0};
                for (int k = 0; k < 4; ++k) { q.x += w[k] * at(i - 1 + k).x; q.y += w[k] * at(i - 1 + k).y; }
                fine.push_back(q);
            }
        fine.push_back(p.back());
        out.push_back(fine.front());
        for (const Trail::Point& q : fine) if (std::hypot(q.x - out.back().x, q.y - out.back().y) >= 1) out.push_back(q);
        return out;
    }

private:
    std::vector<Trail::Point> weave(const std::vector<Trail::Point>& spine, const Wish& w, unsigned big = 0) const {  // `big`: few big turns, see Winding::big, dealt by that number
        std::vector<Trail::Point> path;
        const uint32_t seed = grow::hash(int(w.x0), int(w.via), 71);
        double wood = 0;  // among trees a run is narrow, and dodges from one to the next
        for (const Trail::Point& p : spine) wood += Mountain::forest(p.x, p.y) / double(spine.size());
        const double tight = grow::ease((wood - 0.15) / 0.2);
        const int n = int(spine.size()), lip = m_.endsOf(spine).lip;
        const auto grade = [&](int i) {
            const Trail::Point &a = spine[size_t(std::max(0, i - 6))], &b = spine[size_t(std::min(n - 1, i + 6))];
            return (m_.bare(a.x, a.y) - m_.bare(b.x, b.y)) / std::max(1.0, std::hypot(b.x - a.x, b.y - a.y));
        };
        // Steeper ground carries more speed, so its turns are drawn out.
        const auto every = [&](int i) { return (1 - 0.42 * tight) * w.wave / 2 * (1 + 0.15 * grow::noise(i / 90.0, 1.5, seed)) * (0.8 + 0.2 * std::max(0.4, std::min(1.8, grade(i) / 0.15))); };
        const auto sharp = [&](int i) { return std::min((1 + 1.3 * tight) * w.bend, (0.0090 + 0.0065 * tight) / std::max(0.05, grade(i))); };  // on a headwall only wide turns hold
        const Winding winds = big ? Winding::big(n, 6, lip - 18, grade, seed + 7919u * (big - 1)) : Winding::of(n, 6, lip - 18, every, sharp, tight > 0.5 ? 60 : 0, seed);  // straight at the kicker
        for (int i = 0; i < n; ++i) {
            const Trail::Point &a = spine[size_t(std::max(0, i - 4))], &b = spine[size_t(std::min(n - 1, i + 4))];
            const double l = std::hypot(b.x - a.x, b.y - a.y), off = winds.off[size_t(i)];
            path.push_back({spine[size_t(i)].x - (b.y - a.y) / l * off, spine[size_t(i)].y + (b.x - a.x) / l * off});
        }
        // Back to a metre apart.
        std::vector<Trail::Point> out = {path.front()};
        for (size_t i = 1; i < path.size(); ++i) {
            const Trail::Point &a = path[i - 1], &b = path[i];
            for (int q = 1; q <= 8; ++q) {
                const Trail::Point c{a.x + (b.x - a.x) * q / 8, a.y + (b.y - a.y) * q / 8};
                if (std::hypot(c.x - out.back().x, c.y - out.back().y) >= 1) out.push_back(c);
            }
        }
        return out;
    }
};

// Five places where groomed runs part or meet. The ground there is made in PlaceMaker::junctions.
inline void Mountain::findJunctions() {
    junctions.clear();
    const auto on = [&](const char* name) -> const Trail* { for (const Trail& t : trails) if (t.name == name) return &t; return nullptr; };
    const auto add = [&](const char* name, double x, double wide) {
        const Trail* t = on(name);
        if (!t) return;
        const auto at = [&](double v) { const auto p = std::lower_bound(t->points.begin(), t->points.end(), v, [](const Trail::Point& q, double w) { return q.x < w; }); return p == t->points.end() ? t->points.back() : *p; };
        const Trail::Point p = at(x), a = at(x - 25), b = at(x + 25);
        const double l = std::max(1.0, std::hypot(b.x - a.x, b.y - a.y));
        junctions.push_back({p.x, p.y, (b.x - a.x) / l, (b.y - a.y) / l, wide});
    };
    if (const Trail* t = on("East Ridge")) { add("Long Way Home", t->points.front().x + 22, 30); add("Long Way Home", t->points.back().x + 4, 32); }
    if (const Trail* t = on("The Long Quiet")) add("Slow Sunday", t->points.front().x + 6, 30);
    if (on("Homeward")) add("Long Way Home", shelf - 26, 40);
    if (on("Last Light")) add("Slow Sunday", shelf - 26, 40);
    for (const Junction& q : junctions) {
        const int r = int(q.wide / grid) + 3, ci = int((q.x + beyond) / grid), cj = int((q.y + halfWidth + beyond) / grid);
        for (int i = std::max(0, ci - r); i <= std::min(nx_ - 1, ci + r); ++i) for (int j = std::max(0, cj - r); j <= std::min(ny_ - 1, cj + r); ++j) {
            float& g = groomed_[size_t(i) * size_t(ny_) + size_t(j)];
            g = std::max(g, float(1 - grow::ease((std::hypot(xAt(i) - q.x, yAt(j) - q.y) - q.wide) / 5)));
        }
    }
}
// Where they go: from a run at x0 to another at x1. Chosen by measuring every pair of neighbours for the places where the hill between them falls 3 to 14
// degrees along the way and hardly to its side, and where no line, lift or hidden place lies on it. Real ones are 240 to 480 m long.
inline void Mountain::findLinks() {
    links.clear();
    const auto comb = [&](const Link& l) {
        for (size_t i = 0; i < l.points.size(); i += 3) {
            const Trail::Point& q = l.points[i];
            const double half = linkHalf + std::max(9 * (1 - grow::ease((double(i) - 30) / 80)), 5 * (1 - grow::ease(double(l.points.size() - 1 - i) / 70)));  // wider where it joins, and widest where it leaves, to be seen from the run
            const int r = int(half / grid) + 2, ci = int((q.x + beyond) / grid), cj = int((q.y + halfWidth + beyond) / grid);
            for (int n = std::max(0, ci - r); n <= std::min(nx_ - 1, ci + r); ++n) for (int j = std::max(0, cj - r); j <= std::min(ny_ - 1, cj + r); ++j) {
                float& g = groomed_[size_t(n) * size_t(ny_) + size_t(j)];
                g = std::max(g, float(1 - grow::ease((std::hypot(xAt(n) - q.x, yAt(j) - q.y) - half) / 5)));
            }
        }
    };
    struct Wish { const char *from, *to; double x0, x1; };
    for (const Wish& w : {Wish{"The Smuggler", "Long Way Home", 787, 1245}, Wish{"The Long Quiet", "Slow Sunday", 889, 1060}, Wish{"Last Light", "The Far Acre", 4137, 4395}, Wish{"The Far Acre", "Last Light", 5122, 5468}}) {
        const auto on = [&](const char* name) { for (size_t t = 0; t < trails.size(); ++t) if (trails[t].groomed && trails[t].name == name) return int(t); return -1; };
        Link l{on(w.from), on(w.to), {}};
        if (l.from < 0 || l.to < 0) continue;
        const auto at = [&](int t, double x) { const auto& p = trails[size_t(t)].points; const auto i = std::lower_bound(p.begin(), p.end(), x, [](const Trail::Point& q, double v) { return q.x < v; }); return i == p.end() ? p.back() : *i; };
        const auto lean = [&](int t, double x) { const Trail::Point a = at(t, x - 8), b = at(t, x + 8); return (b.y - a.y) / std::max(1.0, b.x - a.x); };
        const Trail::Point a = at(l.from, w.x0), b = at(l.to, w.x1);
        const double dx = b.x - a.x, dy = b.y - a.y, way = dy > 0 ? 1 : -1, s0 = lean(l.from, w.x0) + 0.35 * way, s1 = lean(l.to, w.x1) + 0.45 * way;
        l.points.push_back(a);
        for (double u = 0; u <= 1; u += 0.0005) {
            const double h1 = u * u * (3 - 2 * u), h2 = u * (1 - u) * (1 - u), h3 = u * u * (u - 1);
            const Trail::Point q{a.x + dx * u, a.y + dy * h1 + dx * (s0 * h2 + s1 * h3)};
            if (std::hypot(q.x - l.points.back().x, q.y - l.points.back().y) >= 1) l.points.push_back(q);
        }
        comb(l);
        links.push_back(std::move(l));
    }
    // A second strand beside a run that has no trees to dive into there: out round a stand of firs and back, now on one side, now on the other.
    struct Strand { const char* run; double x0, x1; int side; };
    for (const Strand& w : {Strand{"East Ridge", 395, 615, -1}, Strand{"East Ridge", 640, 845, 1}, Strand{"East Ridge", 880, 1105, -1}}) for (size_t t = 0; t < trails.size(); ++t) {
        if (trails[t].name != w.run) continue;
        Link l{int(t), int(t), {}};
        for (const Trail::Point& q : trails[t].points) {
            if (q.x < w.x0 || q.x > w.x1) continue;
            const double u = (q.x - w.x0) / (w.x1 - w.x0), out = std::sin(3.14159265 * u);
            const Trail::Point to{q.x, q.y + w.side * 33 * out * out};
            const int n = l.points.empty() ? 1 : std::max(1, int(std::hypot(to.x - l.points.back().x, to.y - l.points.back().y) + 0.5));
            const Trail::Point from = l.points.empty() ? to : l.points.back();
            for (int k = 1; k <= n; ++k) l.points.push_back({from.x + (to.x - from.x) * k / n, from.y + (to.y - from.y) * k / n});
        }
        if (l.points.size() < 150) continue;
        comb(l);
        links.push_back(std::move(l));
    }
}
// The wind has packed the top of the peak and the rib on its face as hard as riders pack a line.
inline void Mountain::scourPeak() {
    if (std::none_of(trails.begin(), trails.end(), [](const Trail& t) { return t.name == peak::name; })) return;
    for (int i = int(-100 / Wear::cell); i < int(700 / Wear::cell); ++i) for (int j = int((-halfWidth - 60) / Wear::cell); j < int(-2450 / Wear::cell); ++j) {
        const double x = (i + 0.5) * Wear::cell, y = (j + 0.5) * Wear::cell, hard = peak::scoured(peak::uOf(x, y), peak::vOf(x, y));
        if (hard < 0.02) continue;
        float& packed = carved_.tile(Wear::key(i >> 4, j >> 4)).packed[Wear::slot(i, j)];
        packed = std::max(packed, float(0.92 * hard));
    }
}

// The ways out of a tree run, to the groomed run it lies beside: one about every 150 m, where the line points that way anyhow.
inline void Mountain::findCuts() {
    cuts.clear();
    for (const Trail& t : trails) {
        if (t.groomed || !glades::has(t.name)) continue;
        const int n = int(t.points.size()), lip = endsOf(t.points).lip;
        const Trail* run = nullptr;
        double close = 80;
        for (const Trail& g : trails) if (g.groomed) for (size_t k = 0; k < g.points.size(); k += 5) if (const double d = std::hypot(g.points[k].x - t.points[size_t(n / 2)].x, g.points[k].y - t.points[size_t(n / 2)].y); d < close) { close = d; run = &g; }
        if (!run) continue;
        const auto middle = [&](double x) { const auto p = std::lower_bound(run->points.begin(), run->points.end(), x, [](const Trail::Point& q, double v) { return q.x < v; }); return p == run->points.end() ? run->points.back().y : p->y; };
        for (int from = 100; from + 60 < lip - 70; from += 150) {
            int best = -1;
            double most = -1e9, side = 0;
            for (int i = from; i < from + 60; ++i) {
                const Trail::Point &a = t.points[size_t(i - 2)], &p = t.points[size_t(i)], &b = t.points[size_t(i + 2)];
                const double off = p.y - middle(p.x), way = off > 0 ? 1 : -1, out = std::fabs(off) - groomedHalf(p.x);
                if (out < 10 || out > 70) continue;
                const double heads = -way * (b.y - a.y) / std::max(0.5, b.x - a.x);  // how much it points at the run
                // and how far the line has turned away from there 14 m on, so that the two part at once and it looks like a fork
                const Trail::Point& on = t.points[size_t(i + 14)];
                const double l = std::hypot(b.x - a.x, b.y - a.y), turns = way * ((b.x - a.x) * (on.y - p.y) - (b.y - a.y) * (on.x - p.x)) / l;
                const double good = std::min(turns, 6.0) + 2 * std::max(-1.0, std::min(1.0, heads));
                if (good > most) { most = good; best = i; side = way; }
            }
            if (best < 0 || most < 1.5) continue;
            const Trail::Point p = t.points[size_t(best)], &a = t.points[size_t(best - 2)], &b = t.points[size_t(best + 2)];
            const double out = std::fabs(p.y - middle(p.x)) - groomedHalf(p.x);
            Trail c;
            c.name = t.name;
            // Longer where the hill is gentle, or a rider would stop on the way.
            for (double longer : {1.0, 1.25, 1.5, 1.8}) {
                const double span = longer * std::max(34.0, 1.35 * out + 14), x1 = p.x + span;
                c.points.clear();
                const double y1 = middle(x1) + side * (groomedHalf(x1) - 5), s0 = (b.y - a.y) / std::max(0.5, b.x - a.x), s1 = (middle(x1 + 8) - middle(x1 - 8)) / 16 - side * 0.35;
                c.points.push_back(p);
                for (double u = 0; u <= 1; u += 0.002) {
                    const double h1 = u * u * (3 - 2 * u), h2 = u * (1 - u) * (1 - u), h3 = u * u * (u - 1);
                    const Trail::Point q{p.x + span * u, p.y + (y1 - p.y) * h1 + span * (s0 * h2 + s1 * h3)};
                    if (std::hypot(q.x - c.points.back().x, q.y - c.points.back().y) >= 1) c.points.push_back(q);
                }
                bool falls = true;
                for (size_t k = 12; k < c.points.size(); k += 3) falls = falls && broad(c.points[k - 12].x, c.points[k - 12].y) - broad(c.points[k].x, c.points[k].y) > 0.065 * 12;
                if (falls) break;
            }
            // One that runs along the line for long is no fork that anybody sees.
            const Trail::Point q = c.points[std::min<size_t>(26, c.points.size() - 1)];
            double parted = 1e9;
            for (const Trail::Point& o : t.points) parted = std::min(parted, std::hypot(o.x - q.x, o.y - q.y));
            if (parted < 6.2) continue;
            cuts.push_back(std::move(c));
        }
    }
}
// Where a way out parts from its tree run the wood between them is thin, so that the opening shows from up the line. Nothing marks it.
inline void Mountain::openForks() {
    forkViews_.clear();
    for (const Trail& c : cuts) {
        const Trail* t = nullptr;
        for (const Trail& all : trails) if (all.name == c.name) t = &all;
        if (!t) continue;
        const auto closest = [&](const Trail::Point& p) {
            size_t best = 0;
            double least = 1e9;
            for (size_t k = 0; k < t->points.size(); ++k) if (const double d = std::hypot(t->points[k].x - p.x, t->points[k].y - p.y); d < least) { least = d; best = k; }
            return best;
        };
        const size_t fork = closest(c.points[0]);
        for (size_t i = 6; i + 4 < c.points.size(); ++i) {
            const Trail::Point &p = c.points[i], &q = t->points[closest(p)];
            const Trail::Point s{(p.x + q.x) / 2, (p.y + q.y) / 2};
            if (std::hypot(p.x - q.x, p.y - q.y) < 6.2) continue;
            if (solidAt(s.x, s.y)) break;
            for (const size_t back : {30, 26, 22, 18, 14, 10, 6}) forkViews_.push_back({t->points[fork > back ? fork - back : 0], s});
            // Branches reach out 2 m, so trees keep further off the view than their trunks would need.
            for (const size_t back : {26, 22, 18, 12}) { const Trail::Point& eye = t->points[fork > back ? fork - back : 0]; for (int k = 0; k <= 26; ++k) openings_.push_back({eye.x + (s.x - eye.x) * k / 26, eye.y + (s.y - eye.y) * k / 26, 2.6}); }
            break;
        }
    }
}
// Boulders where a line turns and somebody might cut the corner, some of them with a second one across from it.
inline void Mountain::layRocks() {
    const auto put = [&](const Trail::Point& p, double fx, double fy, double side, double size, double turn) {
        const double steep = (bare(p.x - 6 * fx, p.y - 6 * fy) - bare(p.x + 6 * fx, p.y + 6 * fy)) / 12;  // people come faster there and swing wider
        const double out = side * (1.95 + 0.75 * size + 16 * std::max(0.0, std::min(0.1, steep - 0.08))), x = p.x - fy * out, y = p.y + fx * out;
        if (onRun(x, y) || solidAt(x, y)) return;
        for (const Trail& c : cuts) for (size_t k = 0; k < c.points.size(); k += 2) if (std::hypot(c.points[k].x - x, c.points[k].y - y) < 2.6 + size) return;
        for (const View& v : forkViews_) {  // nor between a way out and a rider who comes down to it
            const double dx = v.to.x - v.from.x, dy = v.to.y - v.from.y, l = std::hypot(dx, dy), along = ((x - v.from.x) * dx + (y - v.from.y) * dy) / l, off = std::fabs((x - v.from.x) * dy - (y - v.from.y) * dx) / l;
            if (along > 0 && along < l + 3 && off < 1.5 + size) return;
        }
        const double z = bare(x, y);
        things.push_back({Thing::RockTall, x, y, z - 0.15 * size, turn, size, 0});
        solids.push_back({x, y, fx, fy, 0.85 * size, 0.75 * size, z + 1.4 * size, 0, surfaces::rock});
        openings_.push_back({x, y, 1.3 * size + 0.4});
    };
    for (size_t n = 0; n < trails.size(); ++n) {
        const Trail& t = trails[n];
        if (t.groomed || !glades::has(t.name)) continue;
        const std::vector<Piece>& pieces = pieces_[n];
        const uint32_t seed = luckOf(t);
        const int lip = endsOf(t.points).lip;
        for (int i = 40, last = 0; i < lip - 30; ++i) {
            const double k = bend(t, i, 4);
            if (i - last < 30 || std::fabs(k) < 0.045 || std::fabs(k) < std::fabs(bend(t, i + 1, 4)) || carvedAt(t.points[size_t(i)].x, t.points[size_t(i)].y) < 0.6) continue;
            if (std::any_of(pieces.begin(), pieces.end(), [&](const Piece& p) { return p.jump() && i > p.at - 6 && i < p.at + 42; })) continue;  // nobody can dodge one before they have landed
            last = i;
            const Trail::Point &a = t.points[size_t(i - 1)], &b = t.points[size_t(i + 1)];
            const double l = std::hypot(b.x - a.x, b.y - a.y), side = k > 0 ? 1 : -1, big = 0.8 + 0.8 * grow::chance(i, 5, seed);
            put(t.points[size_t(i)], (b.x - a.x) / l, (b.y - a.y) / l, side, big, 6.28 * grow::chance(i, 6, seed));
            if (grow::chance(i, 7, seed) < 0.3) put(t.points[size_t(i)], (b.x - a.x) / l, (b.y - a.y) / l, -side * 1.35, 0.8 + 0.5 * grow::chance(i, 8, seed), 6.28 * grow::chance(i, 9, seed));
        }
    }
}

// No trunk beside a landing between trees. The gap in the wood is all that tells of one.
inline void Mountain::openLandings() {
    for (size_t n = 0; n < trails.size(); ++n) {
        const Trail& t = trails[n];
        if (t.groomed || !glades::has(t.name)) continue;
        const auto land = [&](int lip) {
            for (int i = std::max(0, lip - 4); i < std::min(int(t.points.size()), lip + 38); i += 3) openings_.push_back({t.points[size_t(i)].x, t.points[size_t(i)].y, i < lip + 24 ? 3.3 : 3.0});
        };
        for (const Piece& p : pieces_[n]) if (p.shows()) land(int(p.at));
        land(endsOf(t.points).lip);
    }
}

// Carves the lines that run between trees, as many riders and a few with shovels leave them.
inline void Mountain::carveRuns() {
    struct Cell { int64_t key; double off, height, hold, packed, chop, bright; };
    carved_ = Wear{};
    pieces_.assign(trails.size(), {});
    held_.clear();
    chopped_.clear();
    banks_.clear();
    std::vector<std::vector<Cell>> made(trails.size() + cuts.size());
    TreeRunShape widest = runShape;
    widest.bigTurns(1.0);
    grow::spread()(int(made.size()), [&](int which) {
        const bool leaves = size_t(which) >= trails.size();  // a way out: short, plain and without a kicker
        const Trail& t = leaves ? cuts[size_t(which) - trails.size()] : trails[size_t(which)];
        TreeRunShape shape = runShape;
        if (leaves || glades::has(t.name)) shape.bigTurns(1.0);
        const int n = int(t.points.size());
        if (t.groomed || t.name == peak::name || (n < 120 && !leaves)) return;  // nobody dug a kicker into the foot of the peak
        const Ends ends = leaves ? Ends{0, n + 60} : endsOf(t.points);
        std::vector<double> plain(static_cast<size_t>(n)), level(plain), share(plain), wood(plain), turn(plain);
        const auto smooth = [&](std::vector<double>& v, int r) {  // the mean over r points to each side
            std::vector<double> sum(size_t(n) + 1, 0);
            for (int i = 0; i < n; ++i) sum[size_t(i) + 1] = sum[size_t(i)] + v[size_t(i)];
            for (int i = 0; i < n; ++i) { const int q = std::min(r, std::min(i, n - 1 - i)); v[size_t(i)] = (sum[size_t(i + q) + 1] - sum[size_t(i - q)]) / (2 * q + 1); }
        };
        for (int i = 0; i < n; ++i) {
            const Trail::Point& p = t.points[size_t(i)];
            plain[size_t(i)] = grown(p.x, p.y);
            wood[size_t(i)] = forest(p.x, p.y);
            share[size_t(i)] = onRun(p.x, p.y) ? 0 : 1;
            turn[size_t(i)] = bend(t, i, 3);
        }
        level = plain;
        smooth(level, 7);
        smooth(level, 4);
        smooth(wood, 20);
        smooth(turn, 1);
        for (int i = 0; i < n; ++i) {
            const double left = ends.lip - i, kick = TreeRunShape::ease((shape.ramp + shape.into + 6 - left) / 6);
            double& c = share[size_t(i)];
            if (leaves) { c *= TreeRunShape::ease(i / 5.0) * TreeRunShape::ease((n - 1 - i) / 8.0); continue; }
            c = left < -shape.behind() ? 0 : left <= 0 ? 1 : std::max(kick, TreeRunShape::ease((wood[size_t(i)] - 0.12) / 0.2)) * (i < ends.in ? 0 : TreeRunShape::ease((i - ends.in) / 9.0)) * c;
        }
        {   // a line that crosses a groomed run leaves it flat
            std::vector<double> soft = share;
            smooth(soft, 5);
            for (int i = 0; i < std::min(n, ends.lip - 12); ++i) share[size_t(i)] = std::min(share[size_t(i)], soft[size_t(i)]);
        }
        const auto mouth = [&](double at) { return leaves ? 1.1 * TreeRunShape::ease(at / 6) : 0.0; };  // a way out is wider than the line it leaves
        const std::vector<Piece> pieces = leaves ? std::vector<Piece>{} : piecesOf(t, share, ends.lip);
        if (!leaves) pieces_[size_t(which)] = pieces;
        const double lasts = leaves || ends.lip < 12 || ends.lip + 12 >= n ? 0 : (level[size_t(ends.lip - 12)] - level[size_t(ends.lip + 12)]) / 24;
        std::vector<Cell>& out = made[size_t(which)];
        for (int i = 1; i < std::min(n - 1, ends.lip + 1 + int(shape.behind())); ++i) {
            if (share[size_t(i)] <= 0) continue;
            const Trail::Point &a = t.points[size_t(i - 1)], &p = t.points[size_t(i)], &b = t.points[size_t(i + 1)];
            const double l = std::hypot(b.x - a.x, b.y - a.y), fx = (b.x - a.x) / l, fy = (b.y - a.y) / l;
            const double reach = shape.reach + 0.8;
            for (int cx = int(std::floor((p.x - reach) / Wear::cell)); cx <= int(std::floor((p.x + reach) / Wear::cell)); ++cx)
                for (int cy = int(std::floor((p.y - reach) / Wear::cell)); cy <= int(std::floor((p.y + reach) / Wear::cell)); ++cy) {
                    const double x = (cx + 0.5) * Wear::cell - p.x, y = (cy + 0.5) * Wear::cell - p.y;
                    const double along = x * fx + y * fy, side = y * fx - x * fy;
                    if (std::fabs(along) > 0.85 || std::fabs(side) > shape.reach) continue;
                    const int q = along < 0 ? i - 1 : i;
                    const double u = along < 0 ? 1 + along : along;
                    const auto at = [&](const std::vector<double>& v) { return v[size_t(q)] * (1 - u) + v[size_t(q + 1)] * u; };
                    const double k = at(turn), left = ends.lip - i - along, kick = shape.kick(left);
                    const double grade = (level[size_t(std::max(0, i - 12))] - level[size_t(std::min(n - 1, i + 12))]) / 24;
                    const double speed = runSpeed * std::sqrt(std::max(0.5, std::min(1.5, grade / 0.14)));
                    const double slope = shape.bank(k, speed) * (1 - kick);
                    double high = shape.floorAt(left, lasts) + (leaves ? 0 : shape.startAt(i + along - ends.in));
                    double wide = shape.widens(left) + mouth(i + along);
                    for (const Piece& piece : pieces) if (const double to = piece.at - i - along; to < shape.before(piece) + 1 && to > -shape.after(piece) - 1) {
                        const int lip = int(piece.at);
                        high += shape.pieceAt(piece, to, (level[size_t(std::max(0, lip - 12))] - level[size_t(std::min(n - 1, lip + 12))]) / 24);
                        wide += shape.widens(piece, to);
                    }
                    const double stands = shape.hold(side) * share[size_t(i)], hold = stands * shape.fades(left), outward = k > 0 ? -side : side;
                    const double natural = grown(p.x + x, p.y + y);
                    out.push_back({Wear::key(cx, cy), std::fabs(side), hold * (at(level) - natural) + stands * shape.across(outward, slope, high, wide) - share[size_t(i)] * surfaces::untouched.depth * shape.trodden(outward, slope, left, wide), hold, shape.packed(outward, slope, wide) * std::min(1.0, 1.5 * share[size_t(i)]), share[size_t(i)] * TreeRunShape::ease((grade - 0.085) / 0.05), std::max(share[size_t(i)] * shape.brightens(outward, slope, wide, 2.2), shape.softens(outward, wide))});
                }
        }
        // Of the points that reach a cell, the nearest decides it.
        std::sort(out.begin(), out.end(), [](const Cell& a, const Cell& b) { return a.key != b.key ? a.key < b.key : a.off < b.off; });
        out.erase(std::unique(out.begin(), out.end(), [](const Cell& a, const Cell& b) { return a.key == b.key; }), out.end());
    });
    // Where two runs meet, the one whose middle is closer counts for more.
    Cells weight;
    int64_t in = 0;  // the tile of the cell before; they come in rows, so looking it up each time is most of the work
    Wear::Tile* tile = nullptr;
    float *holds = nullptr, *weights = nullptr, *chops = nullptr, *brights = nullptr;
    for (const std::vector<Cell>& run : made)
        for (const Cell& c : run) {
            const int cx = int(c.key >> 32), cy = int(int32_t(c.key & 0xffffffff));
            const int64_t here = Wear::key(cx >> 4, cy >> 4);
            if (!tile || here != in) {
                in = here;
                tile = &carved_.tile(here);
                holds = held_[here].data();
                weights = weight[here].data();
                chops = chopped_[here].data();
                brights = banks_[here].data();
            }
            Wear::Tile& t = *tile;
            const size_t k = Wear::slot(cx, cy);
            const double near = std::pow(std::max(0.02, 1 - c.off / widest.reach), 4), all = double(weights[k] += float(near));
            t.height[k] += float((c.height - double(t.height[k])) * near / all);
            t.packed[k] = std::max(t.packed[k], float(c.packed));
            holds[k] = std::max(holds[k], float(c.hold));
            chops[k] = std::max(chops[k], float(c.chop));
            brights[k] += float((c.bright - double(brights[k])) * near / all);
        }
}

// The lines that stay, out of all that were ever found: the best of each part of the mountain, long and short, and such
// that no place is left far from all of them. With the groomed runs and the levels, the game has fifty runs.
namespace kept {
inline constexpr const char* lines[] = {
    "First Tracks", "The Creek", "Old Growth", "Needle Thread", "The Trapline",  // the valley
    "Cathedral",                                                                 // the giants
    "Big Empty", "Spindrift", "The Narrows",                                     // the bowl
    "Cinder Way", "Backburn",                                                    // the Burn
    "Paperbark", "The Cradle", "Hopscotch",                                      // the Birches
    "Meltwater", "Rim Walk",                                                     // the Gorge
    "Old Church Road", "Headland", "Lamplighter",                                // the Terraces
};
inline bool has(const std::string& name) {
    for (const char* n : lines) if (name == n) return true;
    return false;
}
}  // namespace kept
// Lets every other line grow over, its tracks too.
inline void Mountain::trim() {
    std::vector<Trail> stay;
    for (Trail& t : trails) (t.groomed || kept::has(t.name) ? stay : former).push_back(std::move(t));
    trails = std::move(stay);
    deep_.clear();
    settle();
    Wear left;
    left.tune = wear.tune;
    for (int64_t key : wear.keys()) {
        const Wear::Tile& was = *std::as_const(wear).tile(key);
        const int tx = int(key >> 32), ty = int(int32_t(key & 0xffffffff));
        for (int i = 0; i < Wear::side; ++i) for (int j = 0; j < Wear::side; ++j) {
            const int cx = tx * Wear::side + i, cy = ty * Wear::side + j;
            const size_t k = Wear::slot(cx, cy);
            if ((was.height[k] == 0 && was.packed[k] == 0) || nearest((cx + 0.5) * Wear::cell, (cy + 0.5) * Wear::cell, 5).trail < 0) continue;
            Wear::Tile& t = left.tile(key);
            t.height[k] = was.height[k];
            t.packed[k] = was.packed[k];
        }
    }
    wear = left;
}

inline void Mountain::plan() {
    trails.clear();
    former.clear();
    wear = Wear{};
    cut_ = Wear{};
    carved_ = Wear{};
    TrailFinder finder(*this);
    // Two groomed runs from the summit, then lines through the trees between and beyond them. The
    // more riders have been down a line, the easier it is to spot.
    const TrailFinder::Wish wishes[] = {
        {"Long Way Home", true, 0, 0, 2990, -1, -1, 0, 0, -260, 0.15, 0, 0},
        {"East Ridge", true, 0, 260, 2800, 0, 0, 0, 0, 420, 0.15, 0, 0},
        {"First Tracks", false, 70, 420, 1250, 0, 0, 0, 0, -60, 0.12, 60, 0.038},
        {"The Creek", false, 60, 600, 1700, 1, 1, 0, 0, 250, 0.12, 54, 0.043},
        {"Old Growth", false, 40, 900, 2150, 0, 0, 0, 0, -480, 0.12, 52, 0.046},
        {"Needle Thread", false, 26, 1300, 2250, 0, 1, 0, 0, 80, 0.13, 46, 0.055},
        {"Fox Path", false, 18, 700, 1900, 1, 1, 0, 0, 640, 0.12, 52, 0.046},
        {"Whisper", false, 12, 1750, 2700, 1, 0, 0, 0, 260, 0.12, 50, 0.048},
        {"Lost Mitten", false, 10, 480, 1800, 0, 0, 0, 0, -680, 0.13, 54, 0.044},
        {"Back Door", false, 9, 1650, 2750, 0, 0, 0, 0, -520, 0.12, 50, 0.048},
        // Long ways round, from one place to the next.
        {"The Trapline", false, 14, 120, 2800, 0, 0, 0, 0, 0, 0.12, 54, 0.044, {{760, -330}, {1100, -530}, {1450, -600}, {1850, -480}, {2100, -430}}},
        {"Far Side", false, 11, 1130, 2420, 1, 1, 0, 0, 0, 0.12, 54, 0.044, {{1450, 640}, {1850, 600}}},
    };
    for (const auto& w : wishes) finder.find(w);
    planBeyond();
}

// Tree runs lie beside a groomed run and last two minutes at most (Josh, 2026-12-27). The first four here go through country
// that had none, so they were made groomed ones; they stand first, as others lie beside them.
inline TrailFinder::Wish smuggler() {  // over the pass, and never straight at it
    return {"The Smuggler", true, 0, 300, 2800, 0, -1, 0, -1700, 0, 0.13, 0, 0, {{900, -440}, {1300, -640}, {1600, -800}, {2070, -1190}}, -1.2, 3};
}
// Lays that one again and leaves all the others where they are.
inline void Mountain::relaySmuggler() {
    const auto named = [](const Trail& t) { return t.name == "The Smuggler"; };
    const auto old = std::find_if(trails.begin(), trails.end(), named);
    if (old == trails.end()) return;
    const size_t at = size_t(old - trails.begin());
    trails.erase(old);
    settle();
    deep_.clear();
    TrailFinder finder(*this);
    finder.find(smuggler());
    std::rotate(trails.begin() + long(at), trails.end() - 1, trails.end());
    finder.done();
}
// Parts of groomed runs that went dead straight for longest, drawn anew as one smooth curve through these places (Josh, 2026-12-30:
// runs weave down the mountain). They were searched for: never flatter than about 4.5 degrees, no bend tighter than 30 m, and clear of what is there.
namespace bends {
struct Of { const char* run; double from, to; std::vector<Trail::Point> through; };  // x where it leaves the old way and joins it again
inline std::vector<Of> all() {
    return {
        {"The Smuggler", 1500, 1950, {{1633, -883}, {1834, -909}}},  // two sweepers over the pass, and then
        {"The Smuggler", 2020, 2750, {{2076, -1164}, {2196, -1239}, {2226, -1404}, {2388, -1390}, {2437, -1590}, {2636, -1544}}},  // tight and quick, where it is steepest
        {"The Long Quiet", 465, 830, {{567, 1872}, {660, 2038}}},                                                                  // two long sweepers to begin with
    };
}
}  // namespace bends
inline void Mountain::bendRuns() {
    for (const bends::Of& bend : bends::all()) {
        const auto run = std::find_if(trails.begin(), trails.end(), [&](const Trail& t) { return t.name == bend.run; });
        if (run == trails.end()) continue;
        std::vector<Trail::Point>& p = run->points;
        const auto at = [&](double x) { return size_t(std::lower_bound(p.begin(), p.end(), x, [](const Trail::Point& q, double v) { return q.x < v; }) - p.begin()); };
        const size_t from = at(bend.from), to = at(bend.to);
        if (from < 42 || to + 42 >= p.size()) continue;
        std::vector<Trail::Point> keys{p[from - 25], p[from]};
        keys.insert(keys.end(), bend.through.begin(), bend.through.end());
        keys.push_back(p[to]);
        keys.push_back(p[to + 25]);
        std::vector<Trail::Point> way(p.begin(), p.begin() + long(from));
        for (size_t i = 1; i + 2 < keys.size(); ++i) for (int j = 0; j < 200; ++j) {
            const double t = j / 200.0;
            const auto mix = [&](double a, double b, double c, double d) { return b + 0.5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a))); };
            way.push_back({mix(keys[i - 1].x, keys[i].x, keys[i + 1].x, keys[i + 2].x), mix(keys[i - 1].y, keys[i].y, keys[i + 1].y, keys[i + 2].y)});
        }
        way.insert(way.end(), p.begin() + long(to), p.end());
        // A point for each metre, with every joint rounded off. The ends of the run stay where they are.
        std::vector<Trail::Point> evenly{way.front()};
        double spare = 0;
        for (size_t i = 1; i < way.size(); ++i) {
            const double l = std::hypot(way[i].x - way[i - 1].x, way[i].y - way[i - 1].y);
            double u = 1 - spare;
            for (; u <= l; u += 1) evenly.push_back({way[i - 1].x + (way[i].x - way[i - 1].x) * u / l, way[i - 1].y + (way[i].y - way[i - 1].y) * u / l});
            spare = l - (u - 1);
        }
        const size_t end = at(bend.to);
        const size_t first = from - 40, last = std::min(evenly.size() - 2, evenly.size() - (p.size() - end) + 40);
        for (int n = 0; n < 224; ++n) {
            const std::vector<Trail::Point> was = evenly;
            for (size_t i = first; i < last; ++i) evenly[i] = {(was[i - 1].x + 2 * was[i].x + was[i + 1].x) / 4, (was[i - 1].y + 2 * was[i].y + was[i + 1].y) / 4};
        }
        p = evenly;
    }
    settle();
    deep_.clear();
}
inline std::vector<Trail::Point> Mountain::peakLine() {
    std::vector<Trail::Point> rough;
    for (const peak::Spot& p : peak::line) rough.push_back({peak::xAt(p.u, p.v), peak::yAt(p.u, p.v)});
    return TrailFinder::even(rough);
}
inline void Mountain::planPeak() {
    const auto find = [&](const char* name) { return std::find_if(trails.begin(), trails.end(), [&](const Trail& t) { return t.name == name; }); };
    // It takes the place of the other line on that side of the bowl, and its number too, as much along the runs hangs on those.
    auto spot = find(peak::name);
    if (spot == trails.end()) {
        spot = find("Skyline");
        if (spot == trails.end()) return;
        former.push_back(*spot);
    }
    *spot = {peak::name, false, 0, peakLine()};
    if (const auto ridge = find("East Ridge"), home = find("Long Way Home"); ridge != trails.end() && home != trails.end()) {
        std::vector<Trail::Point>& p = ridge->points;
        constexpr double from = 2500, to = 2836;
        const auto keep = std::lower_bound(p.begin(), p.end(), from, [](const Trail::Point& q, double v) { return q.x < v; });
        const auto meet = std::lower_bound(home->points.begin(), home->points.end(), to, [](const Trail::Point& q, double v) { return q.x < v; });
        const Trail::Point a = *(keep - 1), b = *(keep - 7), e = *meet;
        const double span = e.x - a.x, s0 = (a.y - b.y) / (a.x - b.x), s1 = 0.12;  // the other run heads right there
        std::vector<Trail::Point> bend(p.begin(), keep);
        for (double u = 0; u <= 1; u += 0.0005) {
            const double h1 = u * u * (3 - 2 * u), h2 = u * (1 - u) * (1 - u), h3 = u * u * (u - 1);
            const Trail::Point q{a.x + span * u, a.y + (e.y - a.y) * h1 + span * (s0 * h2 + s1 * h3)};
            if (std::hypot(q.x - bend.back().x, q.y - bend.back().y) >= 1) bend.push_back(q);
        }
        p = bend;
    }
    deep_.clear();
    settle();
}
inline void Mountain::planGlades() {
    std::vector<Trail> stay;
    for (Trail& t : trails) {
        const bool had = std::any_of(former.begin(), former.end(), [&](const Trail& f) { return f.name == t.name; });
        if (!glades::has(t.name) && !glades::road(t.name)) stay.push_back(std::move(t));
        else if (!had) former.push_back(std::move(t));  // where it ran before: places are found from there
    }
    trails = std::move(stay);
    settle();
    deep_.clear();
    TrailFinder finder(*this);
    finder.find(smuggler());
    finder.find({"The Long Quiet", true, 0, 420, 2900, finder.trail("Slow Sunday"), -1, 0, 2450, 0, 0.13, 0, 0, {{1400, 2430}, {2200, 2560}}});
    finder.find({"Every Last Birch", true, 0, shelf - 10, length - 40, -1, -1, -700, -640, 0, 0.14, 0, 0, {{3800, -790}, {4230, -775}, {4900, -690}}});
    finder.find({"The Far Acre", true, 0, shelf - 10, length - 40, -1, -1, 2640, 2640, 0, 0.13, 0, 0, {{3500, 2720}, {4300, 2670}, {5100, 2690}}});
    settle();
    deep_.clear();
    bendRuns();
    for (const glades::Of& g : glades::all) if (!finder.glade(g.name, g.run, g.side, g.x, g.span, g.luck)) if (const auto old = std::find_if(former.begin(), former.end(), [&](const Trail& t) { return t.name == g.name; }); old != former.end()) trails.push_back(*old);
    finder.done();
}

inline void Mountain::turnGlades() {
    std::vector<Trail> old;
    for (const glades::Of& g : glades::all) if (const auto t = std::find_if(trails.begin(), trails.end(), [&](const Trail& q) { return q.name == g.name; }); t != trails.end()) { old.push_back(std::move(*t)); trails.erase(t); }
    settle();
    deep_.clear();
    TrailFinder finder(*this);
    for (const glades::Of& g : glades::all) {
        const auto was = std::find_if(old.begin(), old.end(), [&](const Trail& q) { return q.name == g.name; });
        if (was != old.end() && !finder.glade(g.name, g.run, g.side, g.x, g.span, g.luck)) trails.push_back(*was);
    }
    finder.done();
}

inline void Mountain::planBeyond() {
    deep_.clear();
    TrailFinder finder(*this);
    std::vector<Trail::Point> down;  // the canyon's floor
    for (double x = 1560; x < 2720; x += 80) down.push_back({x, canyon(x)});
    const TrailFinder::Wish wishes[] = {
        // The forest of giants. A wide run through it, reached over the pass or from its own top.
        {"Slow Sunday", true, 0, 0, 2990, -1, -1, 1750, 2050, 0, 0.15, 0, 0, {{700, 1880}, {1500, 1820}, {2300, 2000}}},
        {"Cathedral", false, 44, 170, 2350, 12, 12, 0, 0, 2250, 0.13, 62, 0.037},
        {"Slipstream", false, 52, 420, 1560, 12, 12, 0, 0, 1640, 0.14, 72, 0.029},
        {"Owl Light", false, 24, 1250, 2700, 12, 12, 0, 0, 1700, 0.13, 50, 0.048},
        {"Root and Branch", false, 16, 1650, 2900, 12, -1, 0, 2400, 2500, 0.13, 46, 0.054},
        {"The Long Quiet", false, 13, 420, 2900, 12, -1, 0, 2450, 0, 0.13, 56, 0.043, {{1400, 2430}, {2200, 2560}}},
        {"Over the Gap", false, 28, 300, 2800, 1, -1, 0, 1800, 0, 0.13, 70, 0.033, {{900, 540}, {1300, 640}, {1600, 800}, {2070, 1190}}},
        // The bowl: long turns in the open, then the canyon.
        {"Overhang", false, 12, 190, 1480, -1, -1, -2150, -2150, 0, 0.15, 84, 0.030, {{420, -2150}, {800, -2150}}},
        {"Big Empty", false, 8, 190, 1900, -1, -1, -1840, -1780, 0, 0.15, 92, 0.032, {{420, -1840}, {760, -1840}, {1150, -1880}, {1500, -1960}}},
        {"Skyline", false, 6, 190, 2300, -1, -1, -2460, -2470, 0, 0.15, 92, 0.029, {{420, -2460}, {760, -2460}, {1300, -2480}}},
        {"The Narrows", false, 38, 1480, 2780, 19, -1, 0, -2150, 0, 0.15, 64, 0.036, down},
        {"Low Tide", false, 15, 1850, 2950, 20, -1, 0, -1700, -1650, 0.13, 54, 0.044},
        {"The Smuggler", false, 20, 300, 2800, 0, -1, 0, -1700, 0, 0.13, 58, 0.040, {{900, -420}, {1300, -600}, {1600, -800}, {2070, -1190}}},
    };
    for (const auto& w : wishes) finder.find(w);
    finder.done();
}

namespace sides {
struct Of { const char* run; const char* names[7]; };
inline constexpr Of all[] = {
    {"Long Way Home", {"Side Door", "Quick One", "Loose Change", "Two Left Turns", "Sidestep", "The Shortcut That Isn't", "Last Call"}},
    {"East Ridge", {"Elbow Room", "Zipper", "Kid Sister", "Hem Line", "Pocket Knife", "Dog Leg", "Buttonhole"}},
    {"Slow Sunday", {"Second Helping", "Slippers", "Sunday Paper", "Nap Time", "Toast Rack", "Long Lunch", "Crumbs"}},
    {"Homeward", {"Porch Light", "One More", "Shoelace", "Cold Hands", "Back Pocket", "Dinner Bell", "Spare Key"}},
    {"Last Light", {"Match Head", "Lamplighter", "Afterglow", "Night Latch", "Moth", "Wick", "Dimmer"}},
};
inline bool has(const std::string& name) {
    for (const Of& o : all) for (const char* n : o.names) if (name == n) return true;
    return false;
}
}  // namespace sides
inline void Mountain::planSides() {
    trails.erase(std::remove_if(trails.begin(), trails.end(), [](const Trail& t) { return sides::has(t.name); }), trails.end());
    settle();
    deep_.clear();
    TrailFinder finder(*this);
    for (const sides::Of& o : sides::all) if (const int run = finder.trail(o.run); run >= 0) finder.beside(run, o.names, 7);
    finder.done();
}

inline void Mountain::forgetLower() {
    trails.erase(std::remove_if(trails.begin(), trails.end(), [](const Trail& t) { return t.points.front().x > shelf - 40 || sides::has(t.name); }), trails.end());
    Wear kept;
    for (int64_t key : wear.keys()) if (int(key >> 32) * Wear::tileSize < shelf) kept.tile(key) = *std::as_const(wear).tile(key);
    wear = kept;
    deep_.clear();
}

inline void Mountain::planLower() {
    TrailFinder finder(*this);
    // Two groomed runs carry on from the ones above, each between two areas or through one.
    finder.find({"Homeward", true, 0, shelf - 10, length - 40, -1, -1, finder.end("Long Way Home").y, 30, 0, 0.15, 0, 0, {{3700, 40}, {4500, -60}, {5300, 50}}});
    finder.find({"Last Light", true, 0, shelf - 10, length - 10, -1, -1, finder.end("Slow Sunday").y, 2150, 0, 0.15, 0, 0, {{3800, 2250}, {4700, 1950}, {5400, 2200}}});
    finder.done();
}

template <class Area> void Mountain::planArea(const Area& area) {
    deep_.clear();
    TrailFinder finder(*this);
    area.lines(finder);
    finder.done();
}

}  // namespace board

#include "MountainPlaces.h"
