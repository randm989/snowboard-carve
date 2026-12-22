// Snow that gives way under the board. Standard C++17, no engine dependency.
//
// It reads the ride and never changes it: BoardSim decides what happens to the rider, and this
// works out what the same forces do to the ground. The snow is a grid of heights around the
// rider. The board sinks until the snow under it carries the load, so harder and more tilted
// means deeper. What it presses out is partly packed down, partly pushed to the side, and partly
// thrown as grains that fall back and lie where they land. No snow is made or lost on the way.
#pragma once
#include "Courses.h"
#include <cstdint>
#include <vector>

namespace board {

struct SnowTuning {
    double riderMass = 80;        // kg, with the board
    double strength = 266000;     // how fast groomed snow stiffens as it is pressed, N/m^2 per m
    double boardLength = 1.24;    // touching the snow, m
    double bodyLength = 1.5, bodyWidth = 0.5;  // a rider lying in the snow, m
    double packed = 0.5;          // share of the pressed snow that packs down where it is
    double repose = 0.84;         // steepest a loose heap stands, rise over run
    double carveThrow = 0.15;     // share of pushed snow a fast, clean carve throws
    double skidThrow = 0.6;       // share a fast skid throws
    double airDrag = 1.6;         // slowing of flying grains, 1/s
};

// A clump of flying snow.
struct Grain {
    Vec3 pos, vel;
    double volume = 0;  // m^3
    double age = 0;     // s
    uint32_t id = 0;    // steady for its whole flight, to pick a shape by
};

class Snow {
public:
    // Laid out to be handed to a two-channel float texture as it is.
    struct Cell {
        float height = 0;  // above or below the untouched snow, m
        float worn = 0;    // 0 untouched, 1 fully packed or churned
    };
    static constexpr int size = 1024;         // cells each way; the grid wraps round as the rider moves
    static constexpr double cell = 0.04;      // m
    static constexpr int maxGrains = 700;

    SnowTuning tune;
    std::vector<Cell> cells = std::vector<Cell>(size_t(size) * size);
    std::vector<Grain> grains;
    double sink = 0;  // how deep the board is, m

    // Where the snow went, in m^3. The heights add up to thrown and lost minus packed.
    double packedVolume = 0, lostVolume = 0;

    // Changed cells since the last clearDirty, as wrapped rows (along y), first to last.
    // Empty when dirtyFrom > dirtyTo.
    int dirtyFrom = size, dirtyTo = -1;
    void clearDirty() { dirtyFrom = size; dirtyTo = -1; }

    void reset(const Vec3& at) {
        cells.assign(cells.size(), Cell{});
        grains.clear();
        sink = loft_ = packedVolume = lostVolume = 0;
        centreX_ = index(at.x);
        centreY_ = index(at.y);
        dirtyFrom = 0;
        dirtyTo = size - 1;
    }

    static int index(double v) { return int(std::floor(v / cell)); }
    static int wrap(int i) { return i & (size - 1); }
    const Cell& at(int ix, int iy) const { return cells[size_t(wrap(iy)) * size + size_t(wrap(ix))]; }
    double heightAt(double x, double y) const { return inside(index(x), index(y)) ? at(index(x), index(y)).height : 0; }

    // Call after each BoardSim step, with the same ground and time step.
    void step(const State& s, const Tuning& ride, const Ground& ground, const Course& course, double dt) {
        follow(s.pos);
        sink = 0;
        // Everything the ground pushes back with, sideways as well as up.
        const double load = std::hypot(std::max(0.0, s.load), s.sideForce * ride.gravity);
        if (!s.airborne && s.load > 0 && ground.surface.loose > 0) {
            const Vec3 right = cross(s.up, s.heading);
            if (s.fall == Fall::None) {
                sink = press(s, right, s.heading, tune.boardLength, 2 * ride.halfWidth, s.edge, load, ground);
            } else if (length(s.vel) > 0.05) {
                const double side = s.lean < 0 ? -1 : 1;
                State body = s;
                body.pos = s.pos + right * (side * tune.bodyLength / 2);
                press(body, right, s.heading, tune.bodyWidth, tune.bodyLength, 0, load, ground);
            }
        }
        fly(course, dt);
    }

private:
    int centreX_ = 0, centreY_ = 0;
    double loft_ = 0;  // snow thrown but not yet split into grains
    uint32_t seed_ = 7;

    double random() { seed_ = seed_ * 1664525u + 1013904223u; return double(seed_ >> 8) / 16777216.0; }
    double random(double lo, double hi) { return lo + (hi - lo) * random(); }
    static double clamp(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
    static double smooth(double t) { t = clamp(t, 0, 1); return t * t * (3 - 2 * t); }

    bool inside(int ix, int iy) const {
        return ix >= centreX_ - size / 2 && ix < centreX_ + size / 2 && iy >= centreY_ - size / 2 && iy < centreY_ + size / 2;
    }
    Cell& edit(int ix, int iy) {
        const int row = wrap(iy);
        dirtyFrom = std::min(dirtyFrom, row);
        dirtyTo = std::max(dirtyTo, row);
        return cells[size_t(row) * size + size_t(wrap(ix))];
    }

    // Moves the window, wiping the strip that comes round from behind.
    void follow(const Vec3& pos) {
        const int nx = index(pos.x), ny = index(pos.y);
        while (centreX_ != nx) {
            const int d = nx > centreX_ ? 1 : -1, column = d > 0 ? centreX_ + size / 2 : centreX_ - size / 2 - 1;
            for (int iy = 0; iy < size; ++iy) wipe(column, iy);
            centreX_ += d;
        }
        while (centreY_ != ny) {
            const int d = ny > centreY_ ? 1 : -1, row = d > 0 ? centreY_ + size / 2 : centreY_ - size / 2 - 1;
            for (int ix = 0; ix < size; ++ix) wipe(ix, row);
            centreY_ += d;
        }
    }
    void wipe(int ix, int iy) {
        const Cell& old = at(ix, iy);
        if (old.height == 0 && old.worn == 0) return;
        lostVolume += old.height * cell * cell;
        edit(ix, iy) = Cell{};
    }

    // Pushes a flat, tilted plate into the snow. Returns how deep its lowest edge goes.
    double press(const State& s, const Vec3& right, const Vec3& along, double len, double width, double tilt, double load, const Ground& ground) {
        const double loose = ground.surface.loose;
        const double strength = tune.strength / (loose * loose * loose * loose);
        const double force = load * tune.riderMass;
        const double slope = std::tan(std::min(std::fabs(tilt), 1.4)), side = tilt < 0 ? -1 : 1;
        // Deep enough that the pressed snow carries the load: a wedge under a tilted board, and
        // the whole base once the wedge is as wide as the board.
        double depth = std::sqrt(2 * force * slope / (strength * len));
        if (depth >= width * slope) depth = force / (strength * len * width) + width / 2 * slope;
        depth = std::min(depth, 0.30);

        const double slip = dot(s.vel, right), speed = length(s.vel);
        const double half = width / 2, reach = std::hypot(len / 2, half) + 0.05;
        const Vec3 n = ground.normal;
        double moved = 0;
        for (int iy = index(s.pos.y - reach); iy <= index(s.pos.y + reach); ++iy) {
            for (int ix = index(s.pos.x - reach); ix <= index(s.pos.x + reach); ++ix) {
                const double dx = (ix + 0.5) * cell - s.pos.x, dy = (iy + 0.5) * cell - s.pos.y;
                const Vec3 d{dx, dy, -(n.x * dx + n.y * dy) / n.z};
                const double u = dot(d, along), v = dot(d, right);
                if (std::fabs(u) > len / 2 || std::fabs(v) > half + cell / 2) continue;
                // Nose and tail curve up out of the snow.
                const double tip = std::max(0.0, std::fabs(u) - (len / 2 - 0.2)) / 0.2;
                const double base = -depth + std::max(0.0, half - v * side) * slope + 0.06 * tip * tip;
                const double over = at(ix, iy).height - base;
                if (over <= 0 || !inside(ix, iy)) continue;
                Cell& c = edit(ix, iy);
                // Snow lying loose on top is shoved along whole; untouched snow partly packs.
                const double heap = std::min(over, std::max(0.0, double(c.height)));
                const double pressed = (over - heap) * tune.packed;
                c.height = float(base);
                c.worn = float(std::min(1.0, c.worn + over / 0.04));
                packedVolume += pressed * cell * cell;
                moved += (over - pressed) * cell * cell;
            }
        }
        if (moved <= 0) return depth;

        // The base pushes snow away from the edge that is in it, and a skidding board pushes it
        // the way it slides.
        const double thrown = std::min(0.8, tune.carveThrow * smooth(speed / 10) * smooth(std::fabs(tilt) / 0.4) + tune.skidThrow * smooth(std::fabs(slip) / 4));
        const double away = std::fabs(slip) > 0.3 ? (slip < 0 ? -1 : 1) : -side;
        loft_ += moved * thrown;
        const double shoved = moved * (1 - thrown);
        const bool both = std::fabs(tilt) < 0.05 && std::fabs(slip) < 0.3;
        // Where the plate leaves the snow, on the side it is pushing toward.
        const double lip = away == side ? half : std::max(-half, half - depth / std::max(slope, 1e-6));
        const int spots = 48;
        for (int i = 0; i < spots; ++i) {
            const double u = (random() - 0.5) * len, out = random(0.0, 0.10);
            const double v = both ? (i % 2 ? 1 : -1) * (half + out) : away * (away == side ? lip + out : out - lip);
            const Vec3 p = s.pos + along * u + right * v;
            drop(p.x, p.y, shoved / spots);
        }
        settle(s.pos, reach + 0.3);
        launch(s, right, along, len, away, slip, speed, half);
        return depth;
    }

    void drop(double x, double y, double volume) {
        const int ix = index(x), iy = index(y);
        if (!inside(ix, iy)) { lostVolume += volume; return; }
        Cell& c = edit(ix, iy);
        c.height += float(volume / (cell * cell));
        c.worn = float(std::min(1.0, c.worn + volume / (cell * cell) / 0.06));
    }

    // Loose heaps slump until they are no steeper than snow can stand.
    void settle(const Vec3& pos, double reach) {
        const double limit = tune.repose * cell;
        for (int iy = index(pos.y - reach); iy < index(pos.y + reach); ++iy) {
            for (int ix = index(pos.x - reach); ix < index(pos.x + reach); ++ix) {
                for (int k = 0; k < 2; ++k) {
                    const int jx = ix + (k == 0), jy = iy + (k == 1);
                    const double diff = double(at(ix, iy).height) - at(jx, jy).height;
                    if (std::fabs(diff) <= limit) continue;
                    const bool down = diff > 0;
                    const double lying = std::max(0.0, double(down ? at(ix, iy).height : at(jx, jy).height));
                    const double shift = std::min(lying, (std::fabs(diff) - limit) / 2);
                    if (shift <= 0 || !inside(ix, iy) || !inside(jx, jy)) continue;
                    Cell &from = down ? edit(ix, iy) : edit(jx, jy), &to = down ? edit(jx, jy) : edit(ix, iy);
                    from.height -= float(shift);
                    to.height += float(shift);
                    to.worn = float(std::max(double(to.worn), std::min(double(from.worn), shift / 0.02)));
                }
            }
        }
    }

    void launch(const State& s, const Vec3& right, const Vec3& along, double len, double away, double slip, double speed, double half) {
        const double clump = 6e-6;
        int count = std::min({int(loft_ / clump), 10, maxGrains - int(grains.size())});
        if (count <= 0) return;
        const double each = loft_ / count;
        loft_ = 0;
        // Thrown the way the board pushes, a little faster than it slides, with some of its run.
        const double out = std::fabs(slip) * 1.15 + speed * 0.12;
        for (int i = 0; i < count; ++i) {
            Grain g;
            // Most of it leaves from under the back foot, where the board bears hardest.
            const double u = (random() < 0.7 ? random(-0.5, 0.0) : random(-0.5, 0.5)) * len * s.travel;
            g.pos = s.pos + along * u + right * (away * half) + s.up * 0.03;
            g.vel = right * (away * out * random(0.4, 1.1)) + s.up * (out * random(0.25, 0.95) + random(0.2, 0.7)) + s.vel * random(0.25, 0.65);
            g.volume = each;
            g.id = ++nextId_;
            grains.push_back(g);
        }
    }
    uint32_t nextId_ = 0;

    void fly(const Course& course, double dt) {
        for (size_t i = 0; i < grains.size();) {
            Grain& g = grains[i];
            g.age += dt;
            g.vel = g.vel * std::exp(-tune.airDrag * dt) + Vec3{0, 0, -9.81 * dt};
            g.pos = g.pos + g.vel * dt;
            if (g.pos.z > course.height(g.pos.x, g.pos.y) + heightAt(g.pos.x, g.pos.y)) { ++i; continue; }
            if (course.surfaceAt(g.pos.x, g.pos.y).loose > 0) drop(g.pos.x, g.pos.y, g.volume); else lostVolume += g.volume;
            g = grains.back();
            grains.pop_back();
        }
    }

public:
    double flyingVolume() const { double v = loft_; for (const Grain& g : grains) v += g.volume; return v; }
    double heapedVolume() const { double v = 0; for (const Cell& c : cells) v += double(c.height) * cell * cell; return v; }
};

}  // namespace board
