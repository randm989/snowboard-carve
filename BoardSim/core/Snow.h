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
    double bodySink = 0.12;       // deepest a falling body digs in below where it lies, m
    double packed = 0.5;          // share of the pressed snow that packs down where it is
    double repose = 0.84;         // steepest a loose heap stands, rise over run
    double carveThrow = 0.35;     // share of pushed snow a fast, clean carve throws
    double shoveThrow = 0.65;     // share thrown by anything driven fast into the snow, across it or down
    double comb = 0.35;           // how unevenly a skidding edge scrapes, share of its depth
    double fastest = 7;           // a skid or a carve never pushes snow aside faster than this, m/s
    double airDrag = 1.6;         // slowing of flying grains, 1/s
    double mistDrag = 5, mistFall = 0.5;  // fine snow stops sooner, and hangs: 1/s, m/s
};

// A clump of flying snow.
struct Grain {
    Vec3 pos, vel;
    double volume = 0;  // m^3
    double age = 0;     // s
    uint32_t id = 0;    // steady for its whole flight, to pick a shape by
    bool mist() const { return id % 5 == 0; }  // too fine to fall like the rest; spray.hlsl draws the same ones soft
};

// A round part of whatever is tumbling in the snow.
struct Limb {
    Vec3 pos;
    double radius = 0;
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
    static constexpr int maxGrains = 1500;

    SnowTuning tune;
    std::vector<Cell> cells = std::vector<Cell>(size_t(size) * size);
    std::vector<Grain> grains;
    double sink = 0;  // how deep the board is, m

    // Where the snow went, in m^3. The heights add up to thrown and lost minus packed.
    double packedVolume = 0, lostVolume = 0;
    double addedVolume = 0;  // fell in from outside, off a tree

    // Changed cells since the last clearDirty, as wrapped rows (along y), first to last.
    // Empty when dirtyFrom > dirtyTo.
    int dirtyFrom = size, dirtyTo = -1;
    void clearDirty() { dirtyFrom = size; dirtyTo = -1; }

    void reset(const Vec3& at) {
        cells.assign(cells.size(), Cell{});
        grains.clear();
        before_ = {};
        limbs_.clear();
        airborne_ = false;
        sink = sink_ = deep_ = loft_ = drive_ = packedVolume = lostVolume = addedVolume = 0;
        centreX_ = index(at.x);
        centreY_ = index(at.y);
        dirtyFrom = 0;
        dirtyTo = size - 1;
    }

    // How far down a body lies in soft snow, m. It spreads its weight wider than a board does.
    static double lying(const Surface& on) { return 0.5 * on.depth; }

    static int index(double v) { return int(std::floor(v / cell)); }
    static int wrap(int i) { return i & (size - 1); }
    const Cell& at(int ix, int iy) const { return cells[size_t(wrap(iy)) * size + size_t(wrap(ix))]; }
    double heightAt(double x, double y) const { return inside(index(x), index(y)) ? at(index(x), index(y)).height : 0; }

    // Call after each BoardSim step, with the same ground and time step.
    void step(const State& s, const Tuning& ride, const Ground& ground, const Course& course, double dt) {
        follow(s.pos);
        // A board that leaves the snow comes up out of it over a moment. The ride has already moved a
        // board that was in deep snow down to where it lay. A fallen rider stays in deep snow, and settles.
        if (s.airborne && !airborne_) sink = std::max(0.0, sink - deep_);
        airborne_ = s.airborne;
        deep_ = s.sink;
        const double rests = s.fall != Fall::None && !s.airborne ? lying(ground.surface) : 0;
        sink = ground.surface.loose > 0 ? rests + (sink - rests) * std::exp(-dt / (rests > 0 ? 0.25 : 0.08)) : 0;
        // How fast the board is being driven down into the snow. The legs take that up over the
        // same moment that the physics gives them.
        drive_ = s.airborne ? 0 : std::max(-dot(before_, s.up), drive_ * std::exp(-dt / ride.absorbTime));
        before_ = s.vel;
        // Everything the ground pushes back with, sideways as well as up.
        const double load = std::hypot(std::max(0.0, s.load), s.sideForce * ride.gravity);
        if (s.fall == Fall::None) limbs_.clear();
        if (s.fall == Fall::None && !s.airborne && s.load > 0 && ground.surface.loose > 0)
            sink = press(s, cross(s.up, s.heading), 2 * ride.halfWidth, load, ground, sink_ > 0 ? s.pos - from_ : Vec3{});
        sink_ = sink;
        from_ = s.pos;
        fly(course, dt);
    }

    // After a fall it is the body that meets the snow. Call once a frame with the same parts in
    // the same order, where they are in the world. Whatever is under the surface digs in, and
    // throws snow by how fast it got there.
    void tumble(const std::vector<Limb>& limbs, const Course& course, double dt) {
        if (limbs_.size() == limbs.size() && dt > 0)
            for (size_t i = 0; i < limbs.size(); ++i) {
                // All the way from where it was, or a sliding body leaves a row of dots.
                const Vec3 gone = limbs[i].pos - limbs_[i].pos;
                const int parts = std::max(1, std::min(24, int(std::ceil(length(gone) / (0.6 * limbs[i].radius)))));
                for (int k = parts - 1; k >= 0; --k) dig({limbs[i].pos - gone * (double(k) / parts), limbs[i].radius}, gone * (1 / dt), course);
            }
        limbs_ = limbs;
    }

    // ---------- for whatever else touches the snow ----------
    // A lump of snow lands at `at`, on the surface: it dents what is there, breaks up in the dent and
    // throws a little out.
    void land(const Vec3& at, double radius, const Vec3& vel, double volume, const Course& course) {
        addedVolume += volume;
        const double loose = course.surfaceAt(at.x, at.y).loose, speed = length(vel);
        const double deep = std::min(tune.bodySink, (0.3 * radius + 0.008 * speed) * loose);
        const double wide = radius * 1.45;
        if (loose > 0) dig({at + Vec3{0, 0, wide - deep}, wide}, vel, course);
        const int crumbs = 5 + int(radius * 90), lying = loose > 0 ? 10 : 0;
        const double each = volume / (crumbs + lying * 0.5);
        for (int i = 0; i < lying; ++i) {
            const double turn = random(0, 6.2832), away = radius * 1.8 * std::sqrt(random());
            drop(at.x + std::cos(turn) * away, at.y + std::sin(turn) * away, each * 0.5);
        }
        for (int i = 0; i < crumbs; ++i) {
            const double turn = random(0, 6.2832), out = random(0.3, 1.0) * (0.5 + 0.16 * speed);
            const Vec3 way{std::cos(turn), std::sin(turn), 0};
            add(at + way * (radius * 0.6) + Vec3{0, 0, 0.03}, way * out + Vec3{vel.x, vel.y, 0} * 0.4 + Vec3{0, 0, random(0.5, 1.0) * (0.5 + 0.14 * speed)}, each);
        }
    }

    // A lump that rolled to a stop stays lying there.
    void rest(double x, double y, double radius, double volume) {
        addedVolume += volume;
        for (int i = 0; i < 24; ++i) {
            const double turn = random(0, 6.2832), away = radius * std::sqrt(random());
            drop(x + std::cos(turn) * away, y + std::sin(turn) * away, volume / 24);
        }
    }

    // A foot, or anything else that presses straight down and leaves: an oval lying along yaw.
    // Pressing the same print again changes nothing.
    void print(double x, double y, double yaw, double halfLong, double halfWide, double depth, const Course& course) {
        const double loose = course.surfaceAt(x, y).loose, c = std::cos(yaw), s = std::sin(yaw);
        if (loose <= 0) return;
        const double r = std::max(halfLong, halfWide) + cell / 2;
        for (int iy = index(y - r); iy <= index(y + r); ++iy) {
            for (int ix = index(x - r); ix <= index(x + r); ++ix) {
                const double dx = (ix + 0.5) * cell - x, dy = (iy + 0.5) * cell - y;
                const double u = (dx * c + dy * s) / halfLong, v = (dy * c - dx * s) / halfWide;
                if (!inside(ix, iy)) continue;
                const double base = -depth * std::min(1.0, loose) * clamp(1.6 - (u * u + v * v), 0, 1);
                const double over = at(ix, iy).height - base;
                if (base >= 0 || over <= 0) continue;
                Cell& e = edit(ix, iy);
                e.height = float(base);
                e.worn = float(std::max(double(e.worn), std::min(1.0, -base / 0.04)));
                packedVolume += over * cell * cell;
            }
        }
    }

    // Someone else's board going by. It marks the same snow by the same rules as the player's, with its
    // own memory of what it was doing. Call after each of their steps. Returns how deep they are.
    struct Wake { double loft = 0, drive = 0; Vec3 before, from; bool down = false; };
    double other(Wake& w, const State& s, const Tuning& ride, const Ground& ground, double dt) {
        w.drive = s.airborne ? 0 : std::max(-dot(w.before, s.up), w.drive * std::exp(-dt / ride.absorbTime));
        w.before = s.vel;
        const Vec3 gone = w.down ? s.pos - w.from : Vec3{};  // since it last pressed, if it still does
        w.down = false;
        if (s.fall != Fall::None || s.airborne || s.load <= 0 || ground.surface.loose <= 0) return 0;
        if (!reaches(s.pos.x, s.pos.y, 1)) return 0;
        std::swap(loft_, w.loft);
        std::swap(drive_, w.drive);
        const double load = std::hypot(std::max(0.0, s.load), s.sideForce * ride.gravity);
        const double deep = press(s, cross(s.up, s.heading), 2 * ride.halfWidth, load, ground, gone);
        w.from = s.pos;
        w.down = true;
        if (loft_ > 40 * clump) loft_ = 40 * clump;  // what the air has no room for
        std::swap(loft_, w.loft);
        std::swap(drive_, w.drive);
        return deep;
    }
    // Whether a spot lies on the fine snow, with `margin` metres to its edge.
    bool reaches(double x, double y, double margin = 0) const {
        const double half = size * cell / 2 - margin;
        return std::fabs(x - centreX_ * cell) < half && std::fabs(y - centreY_ * cell) < half;
    }
    // Lays a stretch of an older track again, from a to b: wide metres across, sunk by deep.
    void groove(const Vec3& a, const Vec3& b, double wide, double deep, double worn) {
        const double dx = b.x - a.x, dy = b.y - a.y, l = std::max(1e-6, std::hypot(dx, dy)), r = wide / 2 + cell;
        for (int iy = index(std::min(a.y, b.y) - r); iy <= index(std::max(a.y, b.y) + r); ++iy)
            for (int ix = index(std::min(a.x, b.x) - r); ix <= index(std::max(a.x, b.x) + r); ++ix) {
                if (!inside(ix, iy)) continue;
                const double px = (ix + 0.5) * cell - a.x, py = (iy + 0.5) * cell - a.y, along = clamp((px * dx + py * dy) / l, 0, l);
                const double off = std::hypot(px - dx / l * along, py - dy / l * along);
                const double k = clamp((wide / 2 + cell / 2 - off) / cell, 0, 1);
                if (k <= 0) continue;
                const double base = -deep * k;
                if (at(ix, iy).height <= base && at(ix, iy).worn >= worn * k) continue;
                Cell& e = edit(ix, iy);
                if (e.height > base) { packedVolume += (e.height - base) * cell * cell; e.height = float(base); }
                e.worn = float(std::max(double(e.worn), worn * k));
            }
    }
    // A puff thrown by somebody too far off to mark the fine snow.
    void plume(const Vec3& at, const Vec3& vel, double volume) {
        if (grains.size() >= size_t(maxGrains) - 3 * spare) return;
        addedVolume += volume;
        throwGrain(at, vel, volume);
    }

    // Snow falling from somewhere else, fine enough to hang in the air.
    void sift(const Vec3& pos, const Vec3& vel, double volume) {
        if (grains.size() >= size_t(maxGrains) - spare) return;
        addedVolume += volume;
        throwGrain(pos, vel, volume);
        grains.back().id = nextId_ += 5 - nextId_ % 5;  // a mist() one
    }
    // A puff of breath: a drop of frost that spreads and hangs like the fine snow.
    void breath(const Vec3& pos, const Vec3& vel) {
        if (grains.size() >= size_t(maxGrains) - spare) return;
        constexpr double drop = 6e-6;
        addedVolume += drop;
        throwGrain(pos, vel, drop);
        nextId_ += 15 - nextId_ % 15;
        grains.back().id = nextId_;  // spray.hlsl paints these ones as a pale wash
    }

private:
    static constexpr int spare = 200;  // left for the board
    int centreX_ = 0, centreY_ = 0;
    double loft_ = 0;   // snow thrown but not yet split into grains
    double drive_ = 0;  // m/s
    Vec3 before_;       // last velocity
    Vec3 from_;         // where the board was a step ago, and how deep
    double sink_ = 0;
    double deep_ = 0;   // how deep the ride itself had the board in soft snow a step ago
    bool airborne_ = false;
    std::vector<Limb> limbs_;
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

    // Pushes the board into the snow, all the way from where it was a step ago. Returns how deep its
    // lowest edge goes.
    double press(const State& s, const Vec3& right, double width, double load, const Ground& ground, const Vec3& gone) {
        const Vec3& along = s.heading;
        const double len = tune.boardLength, tilt = s.edge;
        const double loose = ground.surface.loose;
        const double strength = tune.strength / (loose * loose * loose * loose);
        const double force = load * tune.riderMass;
        const double slope = std::tan(std::min(std::fabs(tilt), 1.4)), side = tilt < 0 ? -1 : 1;
        // Deep enough that the pressed snow carries the load: a wedge under a tilted board, and
        // the whole base once the wedge is as wide as the board.
        double depth = std::sqrt(2 * force * slope / (strength * len));
        if (depth >= width * slope) depth = force / (strength * len * width) + width / 2 * slope;
        depth = std::min(depth, 0.30);
        if (ground.surface.depth > 0) depth = std::max(depth, s.sink);  // deep snow, where the ride itself says how far

        const double slip = dot(s.vel, right), speed = length(s.vel);
        const double half = width / 2, reach = std::hypot(len / 2, half) + 0.05;
        const double scrape = tune.comb * smooth(std::fabs(slip) / 1.5);
        const Vec3 n = ground.normal;
        // Hard snow and ice hardly give way, but an edge scratches them. A flat base only dulls them.
        const double hard = clamp((0.85 - loose) / 0.35, 0, 1), bite = clamp(std::fabs(tilt) / 0.08, 0, 1);
        // A tip that has gone under has snow over it, which only opens as the rest of the board comes through.
        const double front = len / 2 - std::min(0.25, 1.5 * s.buried);
        double moved = 0;
        // A fast skid goes several cells sideways in a step, and would leave a stair of ridges.
        const int parts = std::max(1, std::min(6, int(std::ceil(std::fabs(dot(gone, right)) / cell))));
        for (int part = parts - 1; part >= 0; --part) {
            const Vec3 mid = s.pos - gone * (double(part) / parts);
            for (int iy = index(mid.y - reach); iy <= index(mid.y + reach); ++iy) {
                for (int ix = index(mid.x - reach); ix <= index(mid.x + reach); ++ix) {
                    const double dx = (ix + 0.5) * cell - mid.x, dy = (iy + 0.5) * cell - mid.y;
                    const Vec3 d{dx, dy, -(n.x * dx + n.y * dy) / n.z};
                    const double u = dot(d, along), v = dot(d, right);
                    if (std::fabs(u) > len / 2 || u * s.travel > front || std::fabs(v) > half + cell / 2) continue;
                    // Nose and tail curve up out of the snow.
                    const double tip = std::max(0.0, std::fabs(u) - (len / 2 - 0.2)) / 0.2;
                    double base = std::min(0.0, -depth + u * s.trim) + std::max(0.0, half - v * side) * slope + 0.06 * tip * tip;
                    // The edge is not one straight blade, so a skid is combed along the way it slides.
                    if (scrape > 0) base += depth * scrape * (0.5 + 0.5 * std::sin(u * 37 + 1.7 * std::sin(u * 11)));
                    // A cell the board only half covers goes half as deep, or a thin line comes out in steps.
                    if (base < 0) base *= clamp((half + cell / 2 - std::fabs(v)) / cell, 0, 1);
                    if (hard > 0 && inside(ix, iy)) {
                        const double scratch = 0.3 + bite * (clamp(1.5 - std::fabs(half - v * side) / cell, 0, 1) - 0.3);
                        Cell& scored = edit(ix, iy);
                        scored.worn = std::max(scored.worn, float(0.6 * hard * scratch));
                    }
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
        }
        if (moved <= 0) return depth;

        // The base pushes snow away from the edge that is in it, and a skidding board pushes it
        // the way it slides. A landing squeezes it out on both sides.
        const double carving = smooth(speed / 10) * smooth(std::fabs(tilt) / 0.4);
        const double thrown = std::min(0.8, tune.carveThrow * carving + tune.shoveThrow * smooth(std::hypot(slip, drive_) / 4) + 0.5 * bow(s));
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
        const double push = std::fabs(slip) * 1.15 + speed * 0.22 * std::max(carving, bow(s));
        // The air and the clumps' own weight hold a fast spray to a fan beside the board.
        launch(s, right, away, push / std::hypot(1.0, push / tune.fastest), half, away == side ? half : lip);
        return depth;
    }

    // How much the leading tip throws up as it ploughs through deep snow, 0 to 1.
    static double bow(const State& s) { return smooth(length(s.vel) / 9) * std::max(0.4 * smooth(4 * s.sink), smooth(s.buried / 0.05)); }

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

    // out: how fast the board pushes snow sideways, m/s. lip: where that snow comes up, from the
    // middle of the board toward the edge that is in it.
    void launch(const State& s, const Vec3& right, double away, double out, double half, double lip) {
        // Fewer and bigger as the air fills up, so that it never fills and then bursts.
        const int count = std::min({int(loft_ / clump), 20, (maxGrains - int(grains.size())) / 30});
        if (count <= 0) return;
        const double each = loft_ / count, both = drive_ / (drive_ + out + 1e-9);
        loft_ = 0;
        const double lipAt = s.edge < 0 ? -lip : lip;
        for (int i = 0; i < count; ++i) {
            // Most of it leaves from under the back foot, where the board bears hardest. A
            // landing throws from the whole length.
            const bool squeezed = random() < both;
            const bool ahead = random() < bow(s);  // over the front of the board, into the rider's face
            const double u = (ahead ? random(0.35, 0.55) : !squeezed && random() < 0.7 ? random(-0.5, 0.0) : random(-0.5, 0.5)) * tune.boardLength * s.travel;
            const double way = (squeezed || ahead) && random() < 0.5 ? -away : away, push = squeezed ? drive_ * 0.8 : out;
            throwGrain(s.pos + s.heading * u + right * (squeezed || ahead ? way * half : lipAt) + s.up * 0.03,
                       right * (way * push * random(0.4, 1.1)) + s.up * (push * random(0.25, 0.95) + random(0.2, 0.7)) + s.vel * random(0.25, 0.65), each);
        }
    }

    // One round part of a falling body, moving at vel.
    void dig(const Limb& limb, Vec3 vel, const Course& course) {
        const Vec3& p = limb.pos;
        const double speed = length(vel), r = limb.radius, hill = course.hill(p.x, p.y);
        const Surface on = course.surfaceAt(p.x, p.y);
        if (p.z - r > hill + heightAt(p.x, p.y) || on.loose <= 0) return;
        const double most = tune.bodySink + lying(on);
        if (speed > 9) vel = vel * (9 / speed);  // a pose can jump, a body cannot
        const double sx = (course.hill(p.x + cell, p.y) - hill) / cell, sy = (course.hill(p.x, p.y + cell) - hill) / cell;
        double moved = 0;
        for (int iy = index(p.y - r); iy <= index(p.y + r); ++iy) {
            for (int ix = index(p.x - r); ix <= index(p.x + r); ++ix) {
                const double dx = (ix + 0.5) * cell - p.x, dy = (iy + 0.5) * cell - p.y, across = dx * dx + dy * dy;
                if (across > r * r || !inside(ix, iy)) continue;
                const double base = std::max(-most, p.z - std::sqrt(r * r - across) - (hill + sx * dx + sy * dy));
                const double over = at(ix, iy).height - base;
                if (over <= 0) continue;
                Cell& c = edit(ix, iy);
                const double pressed = (over - std::min(over, std::max(0.0, double(c.height)))) * tune.packed;
                c.height = float(base);
                c.worn = float(std::min(1.0, c.worn + over / 0.04));
                packedVolume += pressed * cell * cell;
                moved += (over - pressed) * cell * cell;
            }
        }
        if (moved <= 0) return;
        const double thrown = moved * tune.shoveThrow * smooth(speed / 4), push = std::min(speed, 9.0) * 0.5;
        const int count = std::min(int(thrown / clump), std::min(60, maxGrains - int(grains.size())));
        for (int i = 0; i < count; ++i) {
            const double turn = random(0, 6.2832);
            const Vec3 out{std::cos(turn), std::sin(turn), 0};
            throwGrain({p.x + out.x * r, p.y + out.y * r, hill + sx * out.x * r + sy * out.y * r + 0.03},
                       out * (push * random(0.2, 0.9)) + Vec3{vel.x, vel.y, 0} * random(0.3, 0.8) + Vec3{0, 0, push * random(0.3, 1.0) + 0.3}, thrown / count);
        }
        const double left = (moved - (count > 0 ? thrown : 0)) / 16;
        for (int i = 0; i < 16; ++i) { const double turn = random(0, 6.2832), away = r * random(1.0, 1.4); drop(p.x + std::cos(turn) * away, p.y + std::sin(turn) * away, left); }
        settle(p, r + 0.3);
    }

    static constexpr double clump = 1e-5;  // smallest worth drawing, m^3
    static constexpr double mistLife = 1.1;  // s; spray.hlsl has it faded away by then
    void throwGrain(const Vec3& pos, const Vec3& vel, double volume) {
        Grain g;
        g.pos = pos;
        g.vel = vel;
        g.volume = volume;
        g.id = ++nextId_;
        grains.push_back(g);
    }
    // A clump breaks up as it lands, and fine snow comes down as a dusting.
    void scatter(const Grain& g) {
        const int parts = std::max(1, std::min(40, int(g.volume / 4e-6)));
        const double wide = g.mist() ? 0.25 : 0.5 * std::cbrt(g.volume);
        for (int i = 0; i < parts; ++i) {
            const double turn = random(0, 6.2832), away = wide * std::sqrt(random());
            drop(g.pos.x + std::cos(turn) * away, g.pos.y + std::sin(turn) * away, g.volume / parts);
        }
    }
    void add(const Vec3& pos, const Vec3& vel, double volume) {
        if (grains.size() < size_t(maxGrains)) throwGrain(pos, vel, volume); else drop(pos.x, pos.y, volume);
    }
    uint32_t nextId_ = 0;

    void fly(const Course& course, double dt) {
        for (size_t i = 0; i < grains.size();) {
            Grain& g = grains[i];
            g.age += dt;
            const double drag = g.mist() ? tune.mistDrag : tune.airDrag, fall = g.mist() ? tune.mistFall * tune.mistDrag : 9.81;
            g.vel = g.vel * std::exp(-drag * dt) + Vec3{0, 0, -fall * dt};
            g.pos = g.pos + g.vel * dt;
            const double top = course.height(g.pos.x, g.pos.y) + heightAt(g.pos.x, g.pos.y);
            // Fine snow hangs just over the ground until it has faded, or it would blink out.
            if (g.mist() && g.age < mistLife) { g.pos.z = std::max(g.pos.z, top + 0.02); ++i; continue; }
            if (!g.mist() && g.pos.z > top) { ++i; continue; }
            if (course.surfaceAt(g.pos.x, g.pos.y).loose > 0) scatter(g); else lostVolume += g.volume;
            g = grains.back();
            grains.pop_back();
        }
    }

public:
    double flyingVolume() const { double v = loft_; for (const Grain& g : grains) v += g.volume; return v; }
    double heapedVolume() const { double v = 0; for (const Cell& c : cells) v += double(c.height) * cell * cell; return v; }
};

}  // namespace board
