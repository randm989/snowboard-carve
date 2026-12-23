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
#include "Places.h"
#include "SnowShapes.h"
#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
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

struct Tree {
    float x = 0, y = 0;
    float size = 1;    // against the model
    float turn = 0;    // which way it faces, 0 to 1 of a full circle
    uint8_t kind = 0;  // 0 to 2 are common firs, 3 a small one, 4 a rare twisted pine
};

// A way down that riders have found.
struct Trail {
    struct Point { double x, y; };
    std::string name;
    bool groomed = false;
    int riders = 0;              // how many wore it in
    std::vector<Point> points;   // about a metre apart
};

class Mountain {
public:
    static constexpr double length = 3000, halfWidth = 1000;
    static constexpr double beyond = 160;      // ground past every edge, m
    static constexpr double treeRoom = 1.3;    // from a worn way to the nearest trunk
    static constexpr double treeTile = 16;     // trees are looked up by squares of this size
    static constexpr double trunk = 0.3;       // half a trunk's width, as wide as the ones in the courses

    static constexpr double groomedWash = 0.35;

    std::vector<Trail> trails;
    Wear wear;
    std::vector<Place> places;   // the lines come last
    std::vector<Quiet> quiet;
    std::vector<Thing> things;
    std::vector<Solid> solids;
    SnowShapes shapes;           // what the last snowfall and the wind left

    // The bare mountain: no trails, no trees, no wear. plan() or load() adds those.
    Mountain() {
        nx_ = int((length + 2 * beyond) / grid) + 4;
        ny_ = int((2 * halfWidth + 2 * beyond) / grid) + 4;
        base_.resize(size_t(nx_) * size_t(ny_));
        double z = 0;
        for (int i = 0; i < nx_; ++i) {
            const double x = xAt(i);
            for (int j = 0; j < ny_; ++j) base_[size_t(i) * size_t(ny_) + size_t(j)] = float(z + shape(x, yAt(j)));
            z -= std::tan(pitch(x + grid / 2) / 57.29578) * grid;
        }
        const double top = bare(0, 0);  // the start is at height 0, like every course
        for (float& h : base_) h -= float(top);
    }

    // Ground nobody has ridden, with what was cut into it for the places.
    double bare(double x, double y) const { return grown(x, y) + cut_.at(x, y).height; }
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
        const Wear::Mark w = wear.at(x, y);
        return bare(x, y) + w.height + shapedAt(x, y, w.packed);
    }
    // Wells, drifts and pillows. They fade out where the snow is thin or riders have packed it.
    double shapedAt(double x, double y, double packed) const {
        const double soft = packed < 1 ? depthAt(x, y) : 0;
        return soft > 0 ? shapes.at(x, y) * grow::ease(soft / 0.16) * (1 - packed) : 0;
    }

    // How firm the snow is: 0 untouched powder, 1 packed or groomed.
    double packed(double x, double y) const { return std::max(groomed(x, y), std::min(1.0, wear.at(x, y).packed)); }
    // How strongly to draw it. A groomed run is one smooth sheet, so it takes only a light wash.
    double shown(double x, double y) const { return std::max(groomedWash * groomed(x, y), std::min(1.0, wear.at(x, y).packed)); }
    double groomed(double x, double y) const { return onGrid(groomed_, x, y); }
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
    static double half(const Tree& t) { return trunk * std::max(1.0, double(t.size) * 0.7); }  // the oldest are thicker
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
        for (const Solid& s : solids) if (s.covers(x, y) && s.at(x, y) > hill(x, y)) return &s;
        return nullptr;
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

    double height(double x, double y) const {
        if (const Solid* s = solidAt(x, y)) return s->at(x, y);
        return hill(x, y) + (trunkAt(x, y) ? 6 : 0);
    }
    Surface surfaceAt(double x, double y) const {
        if (const Solid* s = solidAt(x, y)) return s->surface;
        if (trunkAt(x, y)) return surfaces::rock;
        Surface loose = surfaces::powder;
        if (const double d = depthAt(x, y); d > 0) loose = mix(loose, surfaces::deep, d / surfaces::deep.depth);
        return mix(mix(loose, surfaces::groomed, packed(x, y)), surfaces::ice(), iceAt(x, y));
    }
    Ground sample(double x, double y) const {
        if (const Solid* s = solidAt(x, y)) {
            const double k = 1 / std::sqrt(1 + s->slope * s->slope);
            return {{-s->slope * s->c * k, -s->slope * s->s * k, k}, {x, y, s->at(x, y)}, s->surface};
        }
        const double e = 0.15;  // a board spans the smallest dips
        const double dx = (hill(x + e, y) - hill(x - e, y)) / (2 * e), dy = (hill(x, y + e) - hill(x, y - e)) / (2 * e);
        const double k = 1 / std::sqrt(1 + dx * dx + dy * dy);
        return {{-dx * k, -dy * k, k}, {x, y, height(x, y)}, surfaceAt(x, y)};
    }

    // The trail nearest to a spot, how far off it is and how far along, or -1 when none is near.
    struct Near { int trail = -1, point = 0; double away = 1e9; };
    Near nearest(double x, double y, double within, bool groomedToo = false) const {
        Near best;
        best.away = within;
        const int r = int(std::ceil(within / nearSquare));
        const int cx = nearCell(x), cy = nearCell(y);
        for (int i = cx - r; i <= cx + r; ++i) {
            for (int j = cy - r; j <= cy + r; ++j) {
                const auto f = near_.find(nearKey(i, j));
                if (f == near_.end()) continue;
                for (const auto& p : f->second) {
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

    // Finds the trails, from the shape of the ground. Slow; the result is saved with the wear.
    void plan();

    std::vector<uint8_t> save() const {
        std::vector<uint8_t> out = {'M', 'T', 'N', '1'};
        Wear::put32(out, uint32_t(trails.size()));
        for (const Trail& t : trails) {
            Wear::put32(out, uint32_t(t.name.size()));
            for (char c : t.name) out.push_back(uint8_t(c));
            Wear::put32(out, uint32_t(t.groomed));
            Wear::put32(out, uint32_t(t.riders));
            Wear::put32(out, uint32_t(t.points.size()));
            for (const Trail::Point& p : t.points) {
                Wear::put32(out, uint32_t(int32_t(std::lround(p.x * 1000))));
                Wear::put32(out, uint32_t(int32_t(std::lround(p.y * 1000))));
            }
        }
        wear.save(out);
        return out;
    }
    bool load(const uint8_t* data, size_t size) {
        const uint8_t *at = data, *end = data + size;
        if (size < 8 || std::memcmp(at, "MTN1", 4) != 0) return false;
        at += 4;
        uint32_t count = 0;
        Wear::get32(at, end, count);
        trails.clear();
        for (uint32_t i = 0; i < count; ++i) {
            Trail t;
            uint32_t n = 0, flag = 0, riders = 0;
            if (!Wear::get32(at, end, n) || size_t(end - at) < n) return false;
            t.name.assign(at, at + n);
            at += n;
            if (!Wear::get32(at, end, flag) || !Wear::get32(at, end, riders) || !Wear::get32(at, end, n) || size_t(end - at) / 8 < n) return false;
            t.groomed = flag != 0;
            t.riders = int(riders);
            for (uint32_t k = 0; k < n; ++k) {
                uint32_t x = 0, y = 0;
                Wear::get32(at, end, x);
                Wear::get32(at, end, y);
                t.points.push_back({int32_t(x) / 1000.0, int32_t(y) / 1000.0});
            }
            trails.push_back(std::move(t));
        }
        if (!wear.load(at, end)) return false;
        settle();
        gatherSnow();
        shapeSnow();
        return true;
    }

private:
    static constexpr double grid = 4;  // m between heights
    static constexpr double nearSquare = 8;  // m, squares for finding trails
    static constexpr int treeOffX = int(beyond / treeTile), treeOffY = int((halfWidth + beyond) / treeTile);
    static constexpr int treeNX = int((length + 2 * beyond) / treeTile), treeNY = int((2 * halfWidth + 2 * beyond) / treeTile);
    int nx_ = 0, ny_ = 0;
    std::vector<float> base_, groomed_, deep_;
    std::vector<std::vector<Tree>> trees_;
    Wear cut_;  // the same kind of map as the wear: height cut or filled for a place, and ice in place of packed snow
    std::vector<Opening> openings_;
    std::vector<Tree> planted_;  // trees that belong to a place
    void layPlaces();
    friend class PlaceMaker;
    std::unordered_map<int64_t, std::vector<std::pair<int, int>>> near_;

    static double clampTo(double v, double lo, double hi) { return std::max(lo, std::min(hi - 1e-9, v)); }
    double xAt(int i) const { return i * grid - beyond; }
    double yAt(int j) const { return j * grid - halfWidth - beyond; }
    static int nearCell(double v) { return int(std::floor(v / nearSquare)); }
    static int64_t nearKey(int i, int j) { return int64_t(uint64_t(uint32_t(i)) << 32 | uint32_t(j)); }

    // The mountain's own steepness, degrees: a pitch below the summit, benches, and a flat to stop on.
    static double pitch(double x) {
        double p = 9.4 + 2.0 * grow::noise(x / 420, 0.5, 3);
        p -= 3.0 * grow::ease((x - 950) / 120) * (1 - grow::ease((x - 1150) / 120));   // a bench
        p -= 2.5 * grow::ease((x - 1950) / 120) * (1 - grow::ease((x - 2100) / 120));  // and another
        p += (4 - p) * grow::ease((40 - x) / 60);
        return p * (1 - grow::ease((x - (length - 130)) / 110)) - 6 * grow::ease((x - length - 30) / 80);
    }
    // Everything that makes it uneven, in metres.
    static double shape(double x, double y) {
        const double wx = x + 60 * grow::noise(x / 500, y / 500, 11), wy = y + 45 * grow::noise(x / 380, y / 380, 12);
        const double calm = grow::ease((x + 20) / 160) * (1 - 0.8 * grow::ease((x - (length - 220)) / 160));  // even near the start and finish
        double z = 20 * grow::noise(wx / 900, wy / 260, 21);  // gullies and ridges that run down the hill
        z += 7 * grow::noise(wx / 380, wy / 150, 22);
        z += 2.2 * grow::noise(wx / 130, wy / 90, 23);
        z += 0.6 * grow::noise(x / 48, y / 48, 24);
        z += 0.10 * grow::noise(x / 21, y / 21, 25);
        // Walls down both sides of the valley.
        z += 90 * grow::ease((std::fabs(y) - 780 - 60 * grow::noise(x / 300, y > 0 ? 9 : 2, 26)) / 420);
        return z * (0.12 + 0.88 * calm);
    }
    // How much forest grows at a spot, 0 to 1, before trails are cut.
    static double forest(double x, double y) {
        double f = 0.62 + 0.75 * grow::noise(x / 170, y / 120, 41) + 0.25 * grow::noise(x / 50, y / 50, 42);
        f = std::max(0.0, std::min(1.0, f));
        return f * grow::ease((x - 140 - 90 * grow::noise(y / 160, 3.3, 43)) / 260);  // the tree line
    }

    // Everything that follows from the trails: groomed snow, trees and the lookup.
    void settle() {
        near_.clear();
        for (size_t t = 0; t < trails.size(); ++t)
            for (size_t p = 0; p < trails[t].points.size(); ++p)
                near_[nearKey(nearCell(trails[t].points[p].x), nearCell(trails[t].points[p].y))].push_back({int(t), int(p)});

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
        layPlaces();
        plantTrees();
        findQuiet();
    }
public:
    static double groomedHalf(double x) { return 13 + 5 * grow::noise(x / 210, 7.7, 51) + 16 * grow::ease((90 - x) / 90) + 25 * grow::ease((x - (length - 160)) / 120); }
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
            for (size_t p = 0; p < t.points.size(); p += 2) keepOff(t.points[p].x, t.points[p].y, t.groomed ? groomedHalf(t.points[p].x) + 5 : 3.5);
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
                const double most = 0.20 + 0.32 * grow::noise(xAt(i) / 85, yAt(j) / 65, 81) + 0.12 * std::max(-1.0, std::min(1.0, hollow / 1.5));
                deep_[size_t(i) * size_t(ny_) + size_t(j)] = float((surfaces::medium.depth + std::max(0.0, std::min(0.5, most) - surfaces::medium.depth) * gathers) * stays * clear);
            }
    }

    // Wells round the trees that stand in deep snow, drifts behind those the wind reaches, and pillows
    // where boulders lie buried on steep, deep ground.
    void shapeSnow() {
        shapes.cover(-beyond, -halfWidth - beyond, length + beyond, halfWidth + beyond);
        static constexpr double branches[] = {1.7, 1.3, 2.0, 0.9, 1.9};  // of each kind of tree, m
        for (const auto& square : trees_)
            for (const Tree& t : square) {
                const double x = double(t.x), y = double(t.y), soft = depthAt(x, y);
                if (soft > 0.05) shapes.tree(x, y, branches[std::min<int>(t.kind, 4)] * double(t.size), half(t), soft, windAt(x, y));
            }
        const double step = 7;
        for (int i = int(200 / step); i < int((length - 200) / step); ++i)
            for (int j = int(-halfWidth / step); j < int(halfWidth / step); ++j) {
                const double x = (i + grow::chance(i, j, 91)) * step, y = (j + grow::chance(i, j, 92)) * step;
                if (grow::chance(i, j, 93) > 1.3 * grow::noise(x / 45, y / 45, 94) || depthAt(x, y) < 0.25) continue;  // boulders lie in fields
                const double steep = std::hypot(bare(x + 4, y) - bare(x - 4, y), bare(x, y + 4) - bare(x, y - 4)) / 8;
                const double radius = 1.3 + 1.3 * grow::chance(i, j, 95);
                if (steep < 0.17 || !clear(x, y, radius + 1.6)) continue;
                shapes.pillow(x, y, radius, radius * (0.34 + 0.16 * grow::chance(i, j, 96)));
            }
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
            bool apart = quiet.size() < 40;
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
        const auto put = [&](double x, double y, uint32_t luck) {
            const int i = treeSquare(x) + treeOffX, j = treeSquare(y) + treeOffY;
            if (i < 0 || j < 0 || i >= treeNX || j >= treeNY) return;
            for (const Opening& o : openings_) if (std::fabs(o.x - x) < o.r && std::fabs(o.y - y) < o.r && std::hypot(o.x - x, o.y - y) < o.r) return;
            if (ridden(x, y)) return;
            Tree t;
            t.x = float(x);
            t.y = float(y);
            const uint32_t pick = luck % 1000;
            t.kind = uint8_t(pick > 975 ? 4 : pick > 830 ? 3 : pick % 3);
            t.size = 0.85f + 0.4f * float((luck >> 10) & 255) / 255.0f;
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
                const double off = 3.3 + 0.8 * grow::chance(p, int(n), 62);
                const double x = c.x + rx * in * off, y = c.y + ry * in * off;
                if (clearOf(x, y, 3.0) && forest(x, y) > 0.05) put(x, y, luck);
            }
        }
        const double step = 4.6;
        for (int i = int(-beyond / step); i < int((length + beyond) / step); ++i) {
            for (int j = int(-(halfWidth + beyond) / step); j < int((halfWidth + beyond) / step); ++j) {
                const double x = (i + 0.12 + 0.76 * grow::chance(i, j, 31)) * step, y = (j + 0.12 + 0.76 * grow::chance(i, j, 32)) * step;
                double f = forest(x, y);
                if (f <= 0 || groomed(x, y) > 0.02) continue;
                const Near n = nearest(x, y, 9);
                if (n.trail >= 0) {
                    if (n.away < 3.4) continue;
                    f = std::max(f, 0.75 * grow::ease((x - 100) / 200));  // a line is a gap in thick forest, or nobody would need it
                }
                if (grow::chance(i, j, 33) < 0.68 * f) put(x, y, grow::hash(i, j, 34));
            }
        }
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
    };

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
        t.points = w.groomed ? even(spine) : weave(even(spine), w);
        m_.trails.push_back(std::move(t));
    }
    void done() { m_.settle(); }

private:
    Mountain& m_;
    static constexpr double dx = 10, dy = 5;

    double yOn(int trail, double x) const {
        const auto& p = m_.trails[size_t(trail)].points;
        size_t i = 0;
        while (i + 1 < p.size() && p[i].x < x) ++i;
        return p[i].y;
    }

    // The cheapest way down from one place to another, ten metres at a time.
    std::vector<Trail::Point> descend(const Wish& w, double y0, double y1) const {
        const int nx = int((w.x1 - w.x0) / dx), ny = 361, ways = 5;  // y from -900 to 900
        const auto yOf = [](int j) { return (j - 180) * dy; };
        const auto index = [&](int j, int k) { return size_t(j * ways + k); };
        std::vector<double> cost(size_t(ny * ways), 1e18), next;
        std::vector<std::vector<int8_t>> back(size_t(nx) + 1, std::vector<int8_t>(size_t(ny * ways), -1));
        const int j0 = int(std::lround(y0 / dy)) + 180, j1 = int(std::lround(y1 / dy)) + 180;
        for (int k = 0; k < ways; ++k) cost[index(j0, k)] = 0;
        const size_t across = size_t(ny);
        std::vector<double> high(across), low(across), crowd(across);
        for (int j = 0; j < ny; ++j) high[size_t(j)] = m_.bare(w.x0, yOf(j));
        for (int i = 1; i <= nx; ++i) {
            const double x = w.x0 + i * dx, along = double(i) / nx;
            const double ends = std::min(1.0, std::min(i, nx - i) * dx / 120);
            for (int j = 0; j < ny; ++j) {
                low[size_t(j)] = m_.bare(x, yOf(j));
                double c = 0;
                for (const Trail& t : m_.trails) {  // keep apart from the others, except where they meet
                    const double apart = t.points.front().x <= x && t.points.back().x >= x ? std::fabs(t.points[size_t(std::min(double(t.points.size()) - 1, (x - t.points.front().x) / (t.points.back().x - t.points.front().x) * double(t.points.size())))].y - yOf(j)) : 1e9;
                    const double room = w.groomed || t.groomed ? 70 : 45;
                    if (apart < room) c += 2.0 * (1 - apart / room);
                }
                crowd[size_t(j)] = c * ends;
            }
            next.assign(size_t(ny * ways), 1e18);
            for (int j = 0; j < ny; ++j) {
                const double y = yOf(j);
                // A hollow gathers riders.
                const double left = m_.bare(x, y - 12), right = m_.bare(x, y + 12);
                const double hollow = (left + right) / 2 - low[size_t(j)], tilted = (right - left) / 24, down = (low[size_t(j)] - high[size_t(j)]) / dx;
                const double drawn = std::fabs(y - w.via) / 300 * std::sin(3.14159 * along);
                const double here = crowd[size_t(j)] - (w.groomed ? 0.05 : 0.25) * std::max(-1.0, std::min(1.5, hollow)) + 0.35 * drawn;
                for (int k = 0; k < ways; ++k) {
                    const int from = j - (k - 2);
                    if (from < 0 || from >= ny) continue;
                    const double run = std::hypot(dx, (k - 2) * dy), grade = (high[size_t(from)] - low[size_t(j)]) / run;
                    const double miss = (grade - w.grade) / 0.05;
                    // Nobody holds a line across a hillside for long: it wants to run straight down.
                    const double side = (tilted * dx - down * (k - 2) * dy) / run / 0.10;
                    const double c = here + 0.6 * miss * miss + 0.7 * side * side + (grade < 0.08 ? 150 * (0.08 - grade) : 0) + 0.06 * (k - 2) * (k - 2);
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
            if (q < 0) break;
            j -= k - 2;
            k = q;
        }
        for (int n = 0; n < (w.groomed ? 60 : 24); ++n) {
            std::vector<Trail::Point> old = path;
            for (size_t i = 1; i + 1 < path.size(); ++i) path[i].y = (old[i - 1].y + 2 * old[i].y + old[i + 1].y) / 4;
        }
        return path;
    }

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

    std::vector<Trail::Point> weave(const std::vector<Trail::Point>& spine, const Wish& w) const {
        std::vector<Trail::Point> path;
        const uint32_t seed = grow::hash(int(w.x0), int(w.via), 71);
        double phase = 0;
        const int n = int(spine.size());
        for (int i = 0; i < n; ++i) {
            const Trail::Point &a = spine[size_t(std::max(0, i - 4))], &b = spine[size_t(std::min(n - 1, i + 4))];
            const double l = std::hypot(b.x - a.x, b.y - a.y), rx = -(b.y - a.y) / l, ry = (b.x - a.x) / l;
            // Steeper ground carries more speed, so its turns are drawn out.
            const double grade = (m_.bare(a.x, a.y) - m_.bare(b.x, b.y)) / l;
            const double wave = w.wave * (1 + 0.22 * grow::noise(i / 90.0, 1.5, seed)) * (0.8 + 0.2 * std::max(0.4, std::min(1.8, grade / 0.15)));
            const double k = 6.2831853 / wave;
            phase += k;
            const double size = std::min(8.0, w.bend / (k * k)) * (1 + 0.25 * grow::noise(i / 70.0, 8.5, seed));
            const double ends = grow::ease(i / 40.0) * grow::ease((n - i) / 40.0);
            const double off = size * ends * std::sin(phase);
            path.push_back({spine[size_t(i)].x + rx * off, spine[size_t(i)].y + ry * off});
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

inline void Mountain::plan() {
    trails.clear();
    wear = Wear{};
    cut_ = Wear{};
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
    finder.done();
}

}  // namespace board

#include "MountainPlaces.h"
