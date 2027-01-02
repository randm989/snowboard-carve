// Snow that gives way under the board. Standard C++17, no engine dependency.
//
// BoardSim decides what happens to the rider, and this works out what the same forces do to the
// ground. What was left there before is part of the ground the board rides on: see `under`. The snow is a grid of heights around the
// rider. The board sinks until the snow under it carries the load, so harder and more tilted
// means deeper. What it presses out is partly packed down, partly pushed to the side, and partly
// thrown as grains that fall back and lie where they land. No snow is made or lost on the way.
#pragma once
#include "Courses.h"
#include "Sheets.h"
#include "Stillness.h"
#include "Stones.h"
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace board {

struct SnowTuning {
    double riderMass = 80;        // kg, with the board
    double strength = 80000;      // how fast groomed snow stiffens as it is pressed, N/m^2 per m
    double boardLength = 1.24;    // touching the snow, m
    double bodySink = 0.12;       // deepest a falling body digs in below where it lies, m
    double fingers = 0.03;        // how deep a trailing hand goes, m
    double flick = 0.3;           // how much of what a body would throw up it throws, and how far
    double packed = 0.62;         // share of the pressed snow that packs down where it is
    double repose = 0.84;         // steepest a loose heap stands, rise over run
    double carveThrow = 0.35;     // share of pushed snow a fast, clean carve throws
    double shoveThrow = 0.65;     // share thrown by anything driven fast into the snow, across it or down
    double slump = 1.3;           // how far the walls of a deep track fall in, run over rise
    double lumps = 0.35;          // how lumpy what fell in and what was thrown out lie, share of the depth
    double settled = 0.15;        // how much further a board is drawn into soft snow than the ride has it, share of its depth
    double comb = 0.35;           // how unevenly a skidding edge scrapes, share of its depth
    double fastest = 7;           // a skid or a carve never pushes snow aside faster than this, m/s
    double airDrag = 1.6;         // slowing of flying grains, 1/s
    double heap = 3.5;            // how firm turned-up snow has set, against untouched snow
    double gives = 0.25;          // how far the board runs while a rut lets it down or lifts it out, m
    double crumbles = 3;          // how much further for each m of soft snow, whose walls give way
    double loosens = 1;           // and in loose snow with something firm right under it
    double skims = 0.6;           // and with all the weight on the back foot, share
    double ankles = 1000;         // how firmly the feet keep the board level across a rut, N m per rad
    double steep = 0.35;          // the most that a rut tilts the board, rise over run
    double shaved = 2200;         // specks that an edge scratches off ice at its hardest, 1/s
    double carried = 560, shedTime = 0.7;  // flecks of snow that a board brings up out of knee-deep powder, and how long most of it takes to come off, s
    double mistDrag = 5, mistFall = 0.5;  // fine snow stops sooner, and hangs: 1/s, m/s
    // For films, which show what a few hundredths of a second hide: a landing goes in over a moment instead of in one step,
    // and the dent makes room for the whole of the drawn board, with its upturned ends. The ride feels the snow otherwise.
    bool filmed = false;
    double drives = 4;            // how fast it then goes in, m/s
};

// A clump of flying snow.
struct Grain {
    Vec3 pos, vel;
    double volume = 0;  // m^3
    double age = 0;     // s
    uint32_t id = 0;    // steady for its whole flight, to pick a shape by
    Vec3 thrown;        // how it set off, m/s
    bool hung = false;  // it has hung still in the air, see Stillness.h
    bool blown = false; // thrown up by the hill itself, see Stillness::Spot::own
    // Along which it is painted. Fine snow stops at once, and keeps the way it was thrown.
    const Vec3& stroke() const { return mist() ? thrown : vel; }
    bool mist() const { return id % 5 == 0; }  // too fine to fall like the rest; spray.hlsl draws the same ones soft
    bool powder() const { return mist() && volume < 2e-6; }  // a puff of atomized snow off a board in the air, which widens as it hangs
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
    Stillness still;  // where it hangs in the air
    std::shared_ptr<const Stones> stones;  // or none, and then only the ride's own rock is bare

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
        still.reset();
        before_ = {};
        limbs_.clear();
        hands_.clear();
        airborne_ = false;
        cargo_ = {};
        onFeet_ = 1;
        met_.assign(met_.size(), Met{});
        pours_ = 0;
        rides_ = nears_ = carries_ = trodden_ = tips_ = tilts_ = climbs_ = jolt = 0;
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

    // The ground as the board meets it, tracks and all. Call before each BoardSim step and give the
    // result to it, and then to `step`.
    //
    // The board lies on whatever is under it: the bottom of a rut carries it only where it reaches,
    // and a ridge carries it alone. It settles at the height and tilt where all of that pushes back as
    // hard as untouched snow would. A long board bridges a narrow rut it crosses, drops into one it
    // runs along, and is knocked by either in proportion to speed, because the path it follows bends.
    // Untouched snow gives back exactly the ground that came in.
    Ground under(Ground g, const State& s, const Tuning& ride, double dt) {
        ++pass_;
        const Vec3 n = g.normal, gone = s.pos - metAt_;
        metAt_ = s.pos;
        const double moved = std::hypot(gone.x, gone.y), was = rides_;
        jolt *= std::exp(-dt / 0.08);
        // The weight on the snow, without the knocks. A knock comes from how the board rises and drops, so a board that also
        // rose and dropped by every knock would shake itself to a stop.
        const double weighs = s.airborne ? ride.gravity : std::max(0.3 * ride.gravity, std::hypot(s.load, s.sideForce * ride.gravity));
        carries_ = carries_ > 0 ? carries_ + (weighs - carries_) * (1 - std::exp(-dt / 0.15)) : weighs;
        const bool rutted = meet(s, ride);  // always, or on leaving a rock the board would feel its own track
        if (!felt) {
            rides_ = nears_ = tips_ = tilts_ = climbs_ = jolt = 0;
        } else if (s.fall != Fall::None || g.surface.loose <= 0 || g.apart) {  // a body fills no rut, and nothing else has any
            rides_ *= std::exp(-dt / 0.15);
            nears_ = rides_;
            tips_ = tilts_ = climbs_ = 0;
        } else {
            if (rutted || rides_ != 0 || nears_ != 0) bear(s, ride, g, rutted, std::min(moved, 1.0), dt);
            if (!rutted && std::max({std::fabs(rides_), std::fabs(nears_), std::fabs(tips_), std::fabs(tilts_)}) < 1e-4) rides_ = nears_ = tips_ = tilts_ = climbs_ = 0;
        }
        if (rides_ == 0 && tips_ == 0 && climbs_ == 0) return g;
        // The slope of the path, from how far it rose on the way here.
        const double speed = length(s.vel), rise = s.airborne || moved < 1e-4 || moved > 1 ? 0 : (rides_ - was) / std::max(moved, 0.01);
        const double before = climbs_;
        climbs_ = clamp(rise, -tune.steep, tune.steep) * smooth(speed);
        jolt = std::max(jolt, std::min(1.0, std::fabs(climbs_ - before) / dt * speed / (45 * ride.pace)));
        // Straight down on a slope. Where the snow stands upright, as half way up a loop, there is no down to it, and 3 cm would come out as metres.
        const bool wall = n.z < 0.5;
        g.rut = wall ? rides_ : rides_ / n.z;
        if (wall) g.point = g.point + n * rides_;
        else g.point.z += g.rut;
        // A rut in deep snow is snow that has been pressed already, with less of it left to sink through.
        g.surface.depth = std::max(0.0, g.surface.depth + std::min(0.0, rides_));
        const Vec3 way = speed > 0.01 ? onPlane(s.vel, n) * (1 / speed) : Vec3{}, right = cross(n, s.heading);
        const Vec3 tilted = n - way * climbs_ - right * tips_;
        g.normal = tilted * (1 / length(tilted));
        return g;
    }
    bool felt = true;  // see Trials.h
    double jolt = 0;  // how hard the last rut knocked, 0 to 1, for a controller's rumble

    // Call after each BoardSim step, with the same ground and time step.
    void step(const State& s, const Tuning& ride, const Ground& ground, const Course& course, double dt) {
        follow(s.pos);
        // A board that leaves the snow comes up out of it over a moment. The ride has already moved a
        // board that was in deep snow down to where it lay. A fallen rider stays in deep snow, and settles.
        if (s.airborne && !airborne_ && !s.hopped) sink = std::max(0.0, sink - deep_);
        airborne_ = s.airborne;
        under_ = ground.surface.depth;
        deep_ = s.sink;
        const double rests = s.fall != Fall::None && !s.airborne ? lying(ground.surface) : 0;
        sink = ground.surface.loose > 0 ? rests + (sink - rests) * std::exp(-dt / (rests > 0 ? 0.25 : 0.08)) : 0;
        // How fast the board is being driven down into the snow. The legs take that up over the
        // same moment that the physics gives them.
        drive_ = s.airborne ? 0 : std::max({-dot(before_, s.up), s.spring, drive_ * std::exp(-dt / ride.absorbTime)});
        before_ = s.vel;
        // Everything the ground pushes back with, sideways as well as up.
        const double load = std::hypot(std::max(0.0, s.load), s.sideForce * ride.gravity);
        if (s.fall == Fall::None) limbs_.clear();
        if (s.fall == Fall::None && !s.airborne && s.load > 0 && ground.surface.loose > 0 && course.keepsTracks(s.pos))
            sink = press(s, cross(s.up, s.heading), 2 * ride.halfWidth, load, ground, sink_ > 0 ? s.pos - from_ : Vec3{}, rides_, tune.filmed ? sink_ + tune.drives * dt : 1);
        // Somebody who has just got up sinks in over a moment, as their weight comes onto the board.
        if (s.fall != Fall::None) { lay_ = sink; onFeet_ = 0; }
        else if (onFeet_ < 1) { onFeet_ = std::min(1.0, onFeet_ + dt / 0.35); sink = lay_ + (sink - lay_) * smooth(onFeet_); }
        if (s.fall == Fall::None && sink_ >= 0) breakRoll(s, course);
        taps(s, ride, ground, course, dt);
        shave(s, ride, ground, drive_, dt);
        pour(dt);
        sink_ = sink;
        from_ = s.pos;
        still.mover = s.pos + s.up * 0.8;
        still.stirs = 1.6;
        shoves_ = s.vel * 0.35;
        stream(cargo_, s, ground, dt);
        fly(course, dt);
    }

    // After a fall it is the body that meets the snow. Call once a frame with the same parts in
    // the same order, where they are in the world. Whatever is under the surface digs in, and
    // throws snow by how fast it got there.
    void tumble(const std::vector<Limb>& limbs, const Course& course, double dt) { tumble(limbs, limbs_, course, dt); }
    // Somebody else's body, with its own memory of where it was.
    void tumble(const std::vector<Limb>& limbs, std::vector<Limb>& was, const Course& course, double dt) {
        if (was.size() == limbs.size() && dt > 0)
            for (size_t i = 0; i < limbs.size(); ++i) {
                // All the way from where it was, or a sliding body leaves a row of dots.
                const Vec3 gone = limbs[i].pos - was[i].pos;
                const int parts = std::max(1, std::min(24, int(std::ceil(length(gone) / (0.6 * limbs[i].radius)))));
                for (int k = parts - 1; k >= 0; --k) dig({limbs[i].pos - gone * (double(k) / parts), limbs[i].radius}, gone * (1 / dt), course);
            }
        was = limbs;
    }

    // A rider's hands trailing in the snow, left and right: where the fingers are and how thick, with a radius of 0 for one
    // that isn't in it. Each draws a line and throws up a little. Call once a frame. The player's own have their memory here.
    void comb(const std::vector<Limb>& hands, const Course& course, double dt) { comb(hands, hands_, course, dt); }
    void comb(const std::vector<Limb>& hands, std::vector<Limb>& was, const Course& course, double dt) {
        if (was.size() != hands.size()) was.assign(hands.size(), Limb{});
        for (size_t i = 0; i < hands.size() && dt > 0; ++i) {
            const Limb& hand = hands[i];
            if (hand.radius <= 0 || was[i].radius <= 0) continue;
            const Vec3 gone = hand.pos - was[i].pos;
            if (length(gone) > 3) continue;  // put somewhere else
            const int parts = std::max(1, std::min(24, int(std::ceil(length(gone) / (0.6 * hand.radius)))));
            for (int k = parts - 1; k >= 0; --k) {
                // Its depth is that of the fingers, whatever the snow does between here and the board.
                Vec3 at = hand.pos - gone * (double(k) / parts);
                at.z = course.hill(at.x, at.y) + hand.radius - tune.fingers * hand.radius / 0.07;
                dig({at, hand.radius}, gone * (1 / dt), course, tune.flick);
            }
        }
        was = hands;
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
        double z = 0;
        if ((!course.paths.empty() && course.paths.top(x, y, 1e9, z)) || course.models.about({x, y, course.bare(x, y)}, 1)) return;  // tracks are kept by x and y, and this would show on the path under the hill too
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

    // Smooths every spot of a rectangle where over(x, y): no tracks, no heaps, as before anybody came.
    template <class Over> void groom(double x0, double x1, double y0, double y1, const Over& over) {
        const int left = std::max(index(x0), centreX_ - size / 2), right = std::min(index(x1), centreX_ + size / 2 - 1);
        const int top = std::min(index(y1), centreY_ + size / 2 - 1);
        for (int iy = std::max(index(y0), centreY_ - size / 2); iy <= top; ++iy)
            for (int ix = left; ix <= right; ++ix) if (const Cell& c = at(ix, iy); (c.height != 0 || c.worn != 0) && over((ix + 0.5) * cell, (iy + 0.5) * cell)) wipe(ix, iy);
    }

    // The snow that lies on a board and comes off it in the air, as a trail that hangs where the board went by. A board that
    // leaves deep powder brings a heap of it along, one that leaves a groomed run next to nothing.
    struct Cargo { double deep = 0, left = 0, owed = 0; };
    void stream(Cargo& c, const State& s, const Ground& ground, double dt, double share = 1) {
        if (s.fall != Fall::None) { c = {}; return; }
        if (!s.airborne) {
            c.deep += (std::min(1.0, ground.surface.loose) * (ground.surface.depth + 0.03) - c.deep) * (1 - std::exp(-dt / 0.12));
            const double part = clamp(c.deep / 0.45, 0, 1);
            c.left = share * tune.carried * part * smooth(3 * part);  // a dusting off anything firm
            c.owed = 0;
            return;
        }
        // The air takes it, so a slow board keeps some of it for later, and a board that turns over throws it off sooner.
        const double off = c.left * (1 - std::exp(-dt * (clamp(length(s.vel) / 11, 0.4, 1.2) + 0.05 * length(s.flip)) / tune.shedTime));
        c.left -= off;
        const auto any = [&](double lo, double hi) { dust_ = dust_ * 1664525u + 1013904223u; return lo + (hi - lo) * double(dust_ >> 8) / 16777216.0; };
        const Vec3 right = cross(s.up, s.heading);
        for (c.owed += off; c.owed >= 1; c.owed -= 1) {
            // Off the middle and the back of the board, so it starts narrow and lies back along the way it flew.
            const Vec3 arm = s.heading * (any(-0.5, 0.12) * s.travel * tune.boardLength) + right * any(-0.12, 0.12);
            const Vec3 vel = s.vel + cross(s.flip, arm), at = s.pos + arm - s.vel * any(0, dt), loose{any(-1, 1), any(-1, 1), any(-1, 1)};
            if (any(0, 1) < 0.9) sift(at, vel * any(0.15, 0.85) + loose * 0.8, 1.5e-6);  // atomized, see Grain::powder
            else crumb(at, vel * any(0.75, 1.04) + loose * 0.7, 1.2e-6 * (1 + 5 * any(0, 1)));  // and a few crumbs that fly along for a while
        }
    }

    // Someone else's board going by. It marks the same snow by the same rules as the player's, with its
    // own memory of what it was doing. Call after each of their steps. Returns how deep they are.
    struct Wake { double loft = 0, drive = 0; Vec3 before, from; bool down = false; Cargo cargo; };
    // The hill's other riders are not knocked about by ruts, which keeps them cheap. A friend is, on their
    // own machine, and `ground.rut` says how far.
    double other(Wake& w, const State& s, const Tuning& ride, const Ground& ground, double dt) {
        w.drive = s.airborne ? 0 : std::max(-dot(w.before, s.up), w.drive * std::exp(-dt / ride.absorbTime));
        w.before = s.vel;
        if (reaches(s.pos.x, s.pos.y, 1)) stream(w.cargo, s, ground, dt, 0.35);  // the air has less room for theirs
        const Vec3 gone = w.down ? s.pos - w.from : Vec3{};  // since it last pressed, if it still does
        w.down = false;
        if (s.fall != Fall::None || s.airborne || s.load <= 0 || ground.surface.loose <= 0) return 0;
        if (!reaches(s.pos.x, s.pos.y, 1)) return 0;
        std::swap(loft_, w.loft);
        std::swap(drive_, w.drive);
        const double load = std::hypot(std::max(0.0, s.load), s.sideForce * ride.gravity);
        const double deep = press(s, cross(s.up, s.heading), 2 * ride.halfWidth, load, ground, gone, ground.rut * ground.normal.z);
        shave(s, ride, ground, drive_, dt, 0.4);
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
    // Lays a stretch of an older track again, from a to b: wide metres across, sunk by deep, with what
    // came out of it turned up along both sides.
    void groove(const Vec3& a, const Vec3& b, double wide, double deep, double worn) {
        const double broken = fallsIn(deep), rough = tune.lumps * smooth((deep - 0.05) / 0.08);
        const double bank = Snow::bank(wide), high = std::min(0.09, 0.6 * deep);
        const double dx = b.x - a.x, dy = b.y - a.y, l = std::max(1e-6, std::hypot(dx, dy)), r = wide / 2 + cell + broken * 1.6 + bank;
        for (int iy = index(std::min(a.y, b.y) - r); iy <= index(std::max(a.y, b.y) + r); ++iy)
            for (int ix = index(std::min(a.x, b.x) - r); ix <= index(std::max(a.x, b.x) + r); ++ix) {
                if (!inside(ix, iy)) continue;
                const double px = (ix + 0.5) * cell - a.x, py = (iy + 0.5) * cell - a.y, run = (px * dx + py * dy) / l, along = clamp(run, 0, l);
                const double off = std::hypot(px - dx / l * along, py - dy / l * along);
                const double lumpy = rough > 0 ? lump(ix, iy) : 0, wall = broken * (0.4 + 1.2 * lumpy);
                const double k = clamp((wide / 2 + cell / 2 + wall - off) / (cell + wall), 0, 1);
                if (k <= 0) {  // beside it, on snow that no other track has pressed
                    const double t = (off - wide / 2 - cell / 2 - wall) / bank, top = high * (1 - smooth(t)) * smooth(t * 5 + 0.3) * (rough > 0 ? 0.35 + 1.1 * lumpy : 1);
                    if (run != along || t >= 1 || at(ix, iy).height < 0 || at(ix, iy).height >= top) continue;
                    Cell& e = edit(ix, iy);
                    packedVolume -= (top - e.height) * cell * cell;
                    e.height = float(top);
                    e.worn = float(std::max(double(e.worn), std::min(1.0, top / 0.02)));
                    continue;
                }
                const double base = -deep * k * (1 - rough * lumpy);
                if (at(ix, iy).height <= base && at(ix, iy).worn >= worn * k) continue;
                Cell& e = edit(ix, iy);
                if (e.height > base) { packedVolume += (e.height - base) * cell * cell; e.height = float(base); }
                e.worn = float(std::max(double(e.worn), worn * k));
            }
    }
    // The same groove seen from its end: how high the snow stands `off` metres to one side of its middle, and how far
    // out it reaches. Trails.h draws tracks beyond the fine snow by it, so that both look alike. lumpy: 0 to 1.
    double section(double wide, double deep, double off, double lumpy) const {
        const double rough = tune.lumps * smooth((deep - 0.05) / 0.08), wall = fallsIn(deep) * (0.4 + 1.2 * lumpy);
        off = std::fabs(off);
        const double k = clamp((wide / 2 + cell / 2 + wall - off) / (cell + wall), 0, 1);
        if (k > 0) return -deep * k * (1 - rough * lumpy);
        const double t = (off - wide / 2 - cell / 2 - wall) / clamp(0.35 * wide, 0.08, 0.2);
        return t >= 1 ? 0 : std::min(0.09, 0.6 * deep) * (1 - smooth(t)) * smooth(t * 5 + 0.3) * (rough > 0 ? 0.35 + 1.1 * lumpy : 1);
    }
    double wall(double deep) const { return cell + fallsIn(deep); }  // how wide the wall is, about
    static double bank(double wide) { return clamp(0.35 * wide, 0.08, 0.2); }
    double lumpAt(double x, double y) const { return lump(index(x), index(y)); }
    // What a tap of the jump button does to the snow. A push that pays drives a fan of it out from under both edges, and the better it was timed the
    // bigger. One that costs speed stirs nothing. A stomped landing bursts all round. It is lifted from under the board.
    void taps(const State& s, const Tuning& ride, const Ground& ground, const Course& course, double dt) {
        const bool lies = s.fall == Fall::None && !s.airborne && ground.surface.loose > 0 && course.keepsTracks(s.pos);
        const double pays = lies ? std::max(0.0, s.timing() - 0.15) / 0.85 : 0, stomps = lies && s.stomp > stomp_ + 0.25 ? s.stomp : 0;
        stomp_ = s.stomp;
        fans_ += 420 * pays * dt;
        const int fan = int(fans_), burst = int(360 * stomps);
        fans_ -= fan;
        // In deep powder a push sighs out low from under the board, in small flecks. What makes the cloud there is what the board takes along: see stream.
        const double low = 1 - 0.7 * smooth((ground.surface.depth - 0.1) / 0.2);
        const auto fleck = [&] { if (low < 0.8 && grains.back().mist()) grains.back().id = ++nextId_; };
        const Vec3 right = cross(s.up, s.heading), way = s.heading * double(s.travel);
        for (int i = 0; i < fan + burst; ++i) {
            if (int(grains.size()) >= maxGrains - 200) break;
            const bool all = i >= fan;
            const double side = i % 2 ? 1 : -1, u = random(all ? -0.6 : -0.55, all ? 0.6 : 0.15) * tune.boardLength, hard = all ? 1.0 : 0.55 + 0.45 * pays, much = clump * random(3, 14);
            const Vec3 from = s.pos + way * u + right * (side * ride.halfWidth);
            if (bare(from, ground.surface)) continue;
            throwGrain(from + s.up * 0.03, right * (side * hard * random(all ? 2.5 : 0.8, all ? 8.0 : 3.6)) + s.up * (hard * (all ? 1 : low) * random(0.5, all ? 2.6 : 3.0)) + s.vel * random(0.30, 0.70), much);
            if (!all) fleck();
            drop(from.x - right.x * side * 0.05, from.y - right.y * side * 0.05, -much);
        }
        // The tail bent for an ollie presses snow out to both sides and behind it, and kicks a lot more up as it springs.
        const bool springs = s.airborne && s.hopped && tail_ > 0.2 && ground.surface.loose > 0 && course.keepsTracks(s.pos);
        pressed_ += lies ? 200 * s.tail * dt : 0;
        const int press = int(pressed_), kick = springs ? int(150 * tail_) : 0;
        pressed_ -= press;
        tail_ = s.airborne ? 0 : s.tail;
        for (int i = 0; i < press + kick; ++i) {
            if (int(grains.size()) >= maxGrains - 200) break;
            const bool all = i >= press;
            const double side = i % 2 ? 1 : -1, much = clump * random(3, 12);
            const Vec3 from = ground.point - way * (random(0.36, 0.52) * tune.boardLength) + right * (side * ride.halfWidth * random(0.3, 1));
            if (bare(from, ground.surface)) continue;
            throwGrain(from + s.up * 0.03, right * (side * random(0.4, all ? 3.2 : 2.0)) + s.up * (low * random(0.5, all ? 4.2 : 1.8)) + s.vel * random(0.35, 0.75), much);
            fleck();
            drop(from.x, from.y, -much);
        }
    }
    // What an edge scratches off ice: specks as fine as dust, low over it, and none under a flat board. It is so little that it is gone where it lands.
    void shave(const State& s, const Tuning& ride, const Ground& ground, double drive, double dt, double share = 1) {
        const double icy = ground.surface.icy;
        if (icy <= 0.06 || s.airborne || s.fall != Fall::None || s.load <= 0) return;
        const auto any = [&](double lo, double hi) { chips_ = chips_ * 1664525u + 1013904223u; return lo + (hi - lo) * double(chips_ >> 8) / 16777216.0; };
        const double slip = dot(s.vel, cross(s.up, s.heading)), speed = length(s.vel), tilt = std::fabs(s.edge), side = s.edge < 0 ? -1 : 1;
        const double push = std::min(tune.fastest, std::fabs(slip) * 1.15 + speed * 0.22 * smooth(speed / 10) * smooth(tilt / 0.4)), lands = smooth((drive - 1.5) / 3.5);
        const double away = std::fabs(slip) > 0.3 ? (slip < 0 ? -1 : 1) : -side;
        const Vec3 right = cross(s.up, s.heading);
        for (int i = int(share * (tune.shaved * smooth(push / 5) * clamp(tilt / 0.1, 0, 1) + 0.6 * tune.shaved * lands) * dt + any(0, 1)); i > 0; --i) {
            if (grains.size() >= size_t(maxGrains) - spare) return;
            const double hard = std::max(push, 2.5 * lands), much = any(0, 1);
            const Vec3 from = s.pos + s.heading * (any(-0.5, 0.35) * s.travel * tune.boardLength) + right * (side * ride.halfWidth) + s.up * 0.015;
            if (stony(from) || !Sheets::at(from.x, from.y, icy)) continue;
            Grain g;
            g.pos = from;
            g.vel = g.thrown = right * (away * hard * any(0.25, 1.0)) + s.up * (0.5 + hard * any(0.10, 0.60)) + s.vel * any(0.40, 0.80);
            g.volume = iceDust * (0.1 + 0.9 * much * much);
            do g.id = ++nextId_; while (g.mist() || inky(g));  // white, and never one of the broad splashes
            addedVolume += g.volume;
            grains.push_back(g);
        }
    }
    // A puff thrown by somebody too far off to mark the fine snow.
    void plume(const Vec3& at, const Vec3& vel, double volume) {
        if (grains.size() >= size_t(maxGrains) - 3 * spare) return;
        addedVolume += volume;
        throwGrain(at, vel, volume);
    }

    // Snow falling from somewhere else, fine enough to hang in the air.
    void sift(const Vec3& pos, const Vec3& vel, double volume, bool blown = false) {
        if (grains.size() >= size_t(maxGrains) - spare) return;
        addedVolume += volume;
        throwGrain(pos, vel, volume);
        grains.back().id = nextId_ += 5 - nextId_ % 5;  // a mist() one
        grains.back().blown = blown;
    }
    // A small lump dropping off something, never one of the broad splashes.
    void crumb(const Vec3& pos, const Vec3& vel, double volume, bool blown = false) {
        if (grains.size() >= size_t(maxGrains) - spare) return;
        addedVolume += volume;
        throwGrain(pos, vel, volume);
        if (nextId_ % 5 == 0) grains.back().id = ++nextId_;
        grains.back().blown = blown;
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
    Vec3 shoves_;       // how fast snow that hangs goes once somebody has ridden into it
    Vec3 from_;         // where the board was a step ago, and how deep
    double sink_ = 0;
    double lay_ = 0, onFeet_ = 1;  // how deep somebody lay, and 0 to 1 how far they have got from there
    double deep_ = 0;   // how deep the ride itself had the board in soft snow a step ago
    double under_ = 0;  // how deep the soft snow is there, m
    bool airborne_ = false;
    std::vector<Limb> limbs_, hands_;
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

    // How deep the lowest edge goes below where the board rests. `trodden` is how far the snow was pressed down before, m, below 0.
    double sinks(const State& s, double width, double load, const Surface& on, double trodden) const {
        const double strength = tune.strength / (on.loose * on.loose * on.loose * on.loose) * (1 + std::max(0.0, -trodden) / 0.03);  // pressed before, so firmer
        const double force = load * tune.riderMass, slope = std::tan(std::min(std::fabs(s.edge), 1.4)), len = tune.boardLength;
        // Deep enough that the pressed snow carries the load: a wedge under a tilted board, and
        // the whole base once the wedge is as wide as the board.
        double depth = std::sqrt(2 * force * slope / (strength * len));
        if (depth >= width * slope) depth = force / (strength * len * width) + width / 2 * slope;
        depth = std::min(depth, 0.30);
        return on.depth > 0 ? std::max(depth, std::min(s.sink + tune.settled * std::min(on.depth, 0.5), on.depth)) : depth;  // deep snow, where the ride itself says how far
    }

    // Where snow breaks into lumps, 0 to 1: always the same at a spot, a hand or two across.
    static double lump(int ix, int iy) {
        constexpr int wide = 4;  // cells
        const auto luck = [](int x, int y) { uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return double((h ^ (h >> 16)) & 0xffffu) / 65535.0; };
        const int x = ix >= 0 ? ix / wide : -((wide - 1 - ix) / wide), y = iy >= 0 ? iy / wide : -((wide - 1 - iy) / wide);
        const double u = smooth((ix - x * wide + 0.5) / wide), v = smooth((iy - y * wide + 0.5) / wide);
        const double a = luck(x, y) + (luck(x + 1, y) - luck(x, y)) * u, b = luck(x, y + 1) + (luck(x + 1, y + 1) - luck(x, y + 1)) * u;
        return a + (b - a) * v;
    }
    // How far beside a track of this depth the wall has fallen in, m. A shallow one stands.
    double fallsIn(double depth) const { return std::min(0.26, tune.slump * std::max(0.0, depth - 0.04)); }

    // ---------- what the board finds under it ----------
    // The board presses its own track as it goes, and must not feel that one. So the snow is noted
    // just before the board gets there, and kept for as long as it stays under it.
    struct Met { int x = 1 << 30, y = 0; uint32_t pass = 0; float height = 0; };
    static constexpr int metSize = 64;  // cells each way, more than the board and its margin
    std::vector<Met> met_ = std::vector<Met>(size_t(metSize) * metSize);  // not inside the object, which Unreal wants small
    uint32_t pass_ = 0;
    Vec3 metAt_;
    double rides_ = 0;   // how far above or below the untouched snow the board rests, m
    double carries_ = 0; // the load it settles under, m/s^2
    double trodden_ = 0; // how deep the snow under it was dented before it came, on average, m, below 0
    double tips_ = 0;    // how far it is tilted, up to its right
    double nears_ = 0, tilts_ = 0;  // where those two are on their way to
    double climbs_ = 0;  // slope of its path
    Met& met(int ix, int iy) { return met_[size_t(iy & (metSize - 1)) * metSize + size_t(ix & (metSize - 1))]; }

    // Notes the snow about to come under the board. Returns whether any of it has been marked.
    bool meet(const State& s, const Tuning& ride) {
        const double a = tune.boardLength / 2, b = ride.halfWidth;
        const double hx = s.heading.x, hy = s.heading.y, l = std::max(1e-6, std::hypot(hx, hy)), c = hx / l, d = hy / l;
        const double ahead = a + 0.25, aside = b + 0.45;  // past the snow it is turning up right now
        const double rx = std::fabs(c) * ahead + std::fabs(d) * aside, ry = std::fabs(d) * ahead + std::fabs(c) * aside;
        bool any = false;
        for (int iy = index(s.pos.y - ry); iy <= index(s.pos.y + ry); ++iy)
            for (int ix = index(s.pos.x - rx); ix <= index(s.pos.x + rx); ++ix) {
                const double dx = (ix + 0.5) * cell - s.pos.x, dy = (iy + 0.5) * cell - s.pos.y;
                const double u = std::fabs(dx * c + dy * d), v = std::fabs(dy * c - dx * d);
                if (u > ahead || v > aside) continue;
                Met& m = met(ix, iy);
                if (m.x != ix || m.y != iy || pass_ - m.pass > 2) {
                    m.x = ix; m.y = iy;
                    m.height = inside(ix, iy) ? at(ix, iy).height : 0;
                }
                m.pass = pass_;
                any = any || (m.height != 0 && u <= a && v <= b);
            }
        return any;
    }

    // Where the board comes to rest on what it has met.
    void bear(const State& s, const Tuning& ride, const Ground& g, bool rutted, double moved, double dt) {
        // The board spans a trail and the knees take up what is left, so what the rider meets is the snow smoothed out along
        // the way. Soft walls crumble under the board, so it runs further before they carry it, and further still with
        // the nose light. Twice over, so that the way never turns sharply. Standing still it sinks in slowly.
        const double soft = tune.crumbles * std::min(g.surface.depth, 0.5) + tune.loosens * std::max(0.0, g.surface.loose - 1);
        const double yields = 1 - std::exp(-moved / (tune.gives * (1 + soft) * (1 + tune.skims * BoardSim::overFoot(s, ride, -1))) - dt / 1.0);
        const auto comes = [&](double to, double tip) {
            nears_ += (to - nears_) * yields;
            rides_ += (nears_ - rides_) * yields;
            tilts_ += (tip - tilts_) * yields;
            tips_ += (tilts_ - tips_) * yields;
        };
        if (!rutted) { comes(0, 0); trodden_ = 0; return; }
        const Vec3 n = g.normal, along = onPlane(s.heading, n), right = cross(n, along);
        const double half = ride.halfWidth, len = tune.boardLength, slope = std::tan(std::min(std::fabs(s.edge), 1.4)), side = s.edge < 0 ? -1 : 1;
        const double load = carries_;
        struct Spot { double u, v, base, snow, holds; };
        std::array<Spot, 512> spots;
        size_t count = 0;
        double dented = 0;
        const double reach = std::hypot(len / 2, half);
        for (int iy = index(s.pos.y - reach); iy <= index(s.pos.y + reach); ++iy)
            for (int ix = index(s.pos.x - reach); ix <= index(s.pos.x + reach); ++ix) {
                const Met& m = met(ix, iy);
                if (m.x != ix || m.y != iy || m.pass != pass_ || count == spots.size()) continue;
                const double dx = (ix + 0.5) * cell - s.pos.x, dy = (iy + 0.5) * cell - s.pos.y;
                const Vec3 d{dx, dy, -(n.x * dx + n.y * dy) / n.z};
                const double u = dot(d, along), v = dot(d, right);
                if (std::fabs(u) > len / 2 || std::fabs(v) > half) continue;
                const double tip = std::max(0.0, std::fabs(u) - (len / 2 - 0.2)) / 0.2;
                dented += std::min(0.0, double(m.height));
                spots[count++] = {u, v, u * s.trim + (half - v * side) * slope + 0.06 * tip * tip, m.height, m.height > 0 ? tune.heap : 1.0};
            }
        // Snow that was pressed before is firmer. That is read off the snow and not off where the board rests: the board
        // would then rise from firm snow and drop into soft snow in turns, and lose its speed to that.
        trodden_ = count ? dented / double(count) : 0;
        const double depth = std::max(0.004, sinks(s, 2 * half, load, g.surface, trodden_));
        for (size_t i = 0; i < count; ++i) spots[i].base -= depth;
        // What untouched snow would push back with, and about where.
        double push = 0, fore = 0, over = 0;
        for (size_t i = 0; i < count; ++i) { const double p = std::max(0.0, -spots[i].base); push += p; fore += p * spots[i].u; over += p * spots[i].v; }
        if (push <= 0) return;
        double z = nears_, q = 0, across = 0;
        for (int turn = 0; turn < 8; ++turn) {
            double f = 0, m = 0, k = 0, ku = 0, kuu = 0;
            across = 0;
            for (size_t i = 0; i < count; ++i) {
                const Spot& t = spots[i];
                const double p = t.snow - t.base - z - q * t.u;
                if (p <= 0) continue;
                f += p * t.holds; m += p * t.holds * t.u; across += p * t.holds * t.v;
                k += t.holds; ku += t.holds * t.u; kuu += t.holds * t.u * t.u;
            }
            if (k < 1) { z -= 0.01; continue; }  // hanging over a hole
            const double a = f - push, b = m - fore, e = kuu + 0.02 * k, det = k * e - ku * ku;
            const double dz = (a * e - b * ku) / det, dq = (b * k - a * ku) / det;
            z += clamp(dz, -0.05, 0.05);
            q = clamp(q + clamp(dq, -0.1, 0.1), -0.25, 0.25);
            if (std::fabs(dz) < 1e-5 && std::fabs(dq) < 1e-5) break;
        }
        // More push on one side than there should be turns the board as far as the ankles let it.
        const double moment = (across - over) / push * load * tune.riderMass;
        comes(clamp(z, -0.6, 0.12), clamp(moment / tune.ankles, -tune.steep, tune.steep));
    }

    // Pushes the board into the snow, all the way from where it was a step ago. Returns how deep its
    // lowest edge goes.
    double press(const State& s, const Vec3& right, double width, double load, const Ground& ground, const Vec3& gone, double rests, double deepest = 1) {
        const Vec3& along = s.heading;
        const double len = tune.boardLength, tilt = s.edge;
        const double loose = ground.surface.loose;
        const double slope = std::tan(std::min(std::fabs(tilt), 1.4)), side = tilt < 0 ? -1 : 1;
        const double depth = std::min(deepest, sinks(s, width, load, ground.surface, trodden_));

        const double slip = dot(s.vel, right), speed = length(s.vel);
        const double half = width / 2, broken = fallsIn(depth), ends = tune.filmed ? 0.78 : len / 2, reach = std::hypot(ends, half) + 0.05 + broken;
        const double rough = tune.lumps * smooth((depth - 0.05) / 0.08);
        const double scrape = tune.comb * smooth(std::fabs(slip) / 1.5);
        const Vec3 n = ground.normal;
        // Hard snow and ice hardly give way, but an edge scratches them. A flat base only dulls them.
        const double hard = clamp((0.85 - loose) / 0.35, 0, 1), bite = clamp(std::fabs(tilt) / 0.08, 0, 1);
        // A tip that has gone under has snow over it, which only opens as the rest of the board comes through.
        const double front = ends - std::min(0.25, 1.5 * s.buried);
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
                    if (std::fabs(u) > ends || u * s.travel > front || std::fabs(v) > half + cell / 2 + broken) continue;
                    // Nose and tail curve up out of the snow.
                    const double tip = std::max(0.0, std::fabs(u) - (tune.filmed ? 0.6 : len / 2 - 0.2)) / 0.2;
                    double base = rests + std::min(0.0, -depth + u * s.trim) + std::max(0.0, half - v * side) * slope + 0.06 * tip * tip;
                    // The edge is not one straight blade, so a skid is combed along the way it slides.
                    if (scrape > 0) base += depth * scrape * (0.5 + 0.5 * std::sin(u * 37 + 1.7 * std::sin(u * 11)));
                    // A cell the board only half covers goes half as deep, or a thin line comes out in steps. In a deep
                    // track the wall has fallen in there instead, further in some places than in others.
                    const double lumpy = rough > 0 ? lump(ix, iy) : 0, past = std::fabs(v) - half;
                    if (base < 0 && broken > 0) base *= clamp(1 - (past + cell / 2) / (cell + broken * (0.4 + 1.2 * lumpy)), 0, 1);
                    else if (base < 0) base *= clamp((cell / 2 - past) / cell, 0, 1);
                    if (base < 0 && std::fabs(v) < half + broken) base *= 1 - rough * lumpy;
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
            // Out of a deep track it comes in lumps, which gather where snow breaks that way.
            Vec3 best;
            double most = -1;
            for (int k = 0; k < (rough > 0 ? 3 : 1); ++k) {
                const double u = (random() - 0.5) * len, out = random(0.0, 0.10) + broken * random(0.6, 1.3);
                const double v = both || (broken > 0.05 && i % 3 == 0) ? (i % 2 ? 1 : -1) * (half + out) : away * (away == side ? lip + out : out - lip);
                const Vec3 at = s.pos + along * u + right * v;
                if (const double here = rough > 0 ? lump(index(at.x), index(at.y)) : 0; here > most) { most = here; best = at; }
            }
            drop(best.x, best.y, shoved / spots);
        }
        settle(s.pos, reach + 0.3);
        const double push = std::fabs(slip) * 1.15 + speed * 0.22 * std::max(carving, bow(s));
        // The air and the clumps' own weight hold a fast spray to a fan beside the board.
        launch(s, ground.surface, right, away, push / std::hypot(1.0, push / tune.fastest), half, away == side ? half : lip);
        return depth;
    }

    // Whether spray.hlsl paints it black.
    static bool inky(const Grain& g) { const uint32_t id = g.id % 4095; return g.mist() ? id / 5 % 6 == 0 : id % 7 == 0; }
    // Going off a tall cliff breaks the loose top off the roll of snow at its edge. It goes up as a cloud, which hangs there behind the rider.
    void breakRoll(const State& s, const Course& course) {
        const double speed = length(s.vel);
        if (speed < 3 || length(s.pos - from_) > 1) return;
        for (const Ledge& e : course.ledges()) {
            if (!e.crag || s.pos.x < e.x - e.turns - 3 || s.pos.x > e.x + 3 || s.pos.y <= e.y0 || s.pos.y >= e.y1 || e.tall(s.pos.y) < 2) continue;
            const double lip = e.lip(s.pos.y);
            if (from_.x >= lip || s.pos.x < lip || s.pos.z > course.hill(lip - 0.3, s.pos.y) + 2.5) continue;
            const double big = std::min(1.0, e.tall(s.pos.y) / 6) * clamp(speed / 12, 0.4, 1);
            edge_ = {lip, s.pos.y, course.hill(lip - 0.3, s.pos.y)};
            went_ = s.vel;
            pours_ = 0.7 * big;
            burst(int(50 * big));
            // Lumps of it break off and fall beside the rider.
            for (int i = int(26 * big); i > 0; --i) {
                const double much = random() * random();
                crumb(edge_ + Vec3{random(-0.6, 0.9), (i % 2 ? 1 : -1) * random(0.5, 2.2), random(-0.4, 0.1)}, s.vel * random(0.55, 0.98) + Vec3{0, random(-0.7, 0.7), random(-0.6, 1.6)}, (30 + 260 * much) * clump);
                while (grains.back().mist() || inky(grains.back())) grains.back().id = ++nextId_;
            }
        }
    }
    // The powder of it goes on coming for a moment: a thin veil down the face. The cloud comes off the board, see stream.
    void pour(double dt) {
        if (pours_ <= 0) return;
        pours_ -= dt;
        due_ += 60 * dt;
        const int now = int(due_);
        due_ -= now;
        went_ = went_ * std::exp(-2.5 * dt);
        burst(now);
    }
    void burst(int count) {
        for (int i = count; i > 0; --i) {
            const double high = random(), back = random();
            if (i % 5 == 0) {
                crumb(edge_ + Vec3{0.8 - 2.6 * back, random(-1.0, 1.0), 0.1}, went_ * random(0.1, 0.7) + Vec3{0, random(-1.6, 1.6), random(0.6, 5.0)}, random(0.5, 1.5) * clump);
                while (grains.back().mist() || inky(grains.back())) grains.back().id = ++nextId_;
                continue;
            }
            sift(edge_ + Vec3{0.9 - 1.6 * back, random(-1.2, 1.2), 0.1}, went_ * random(0.0, 0.5) + Vec3{0, random(-1.0, 1.0), 2 * high - 1.2}, 1.5e-6);
        }
    }
    Vec3 edge_, went_;      // where that was, and how fast it went
    double pours_ = 0, due_ = 0;  // s that it still comes, and grains not yet thrown

    bool stony(const Vec3& at) const { return stones && stones->at(at.x, at.y); }
    // Whether there is no snow to throw at a spot: it is drawn as rock, wood or ice.
    bool bare(const Vec3& at, const Surface& on) const { return stony(at) || Sheets::at(at.x, at.y, on.icy); }
    uint32_t chips_ = 5;
    static constexpr double iceDust = 9e-7;  // m^3, the biggest speck of ice. Nearly all else that flies is bigger

    double fans_ = 0, pressed_ = 0, stomp_ = 0, tail_ = 0;  // parts of a grain still due, and State::stomp and State::tail a step ago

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
    void launch(const State& s, const Surface& on, const Vec3& right, double away, double out, double half, double lip) {
        // Fewer and bigger as the air fills up, so that it never fills and then bursts.
        const int count = std::min({int(loft_ / clump), 20, (maxGrains - int(grains.size())) / 30});
        if (count <= 0) return;
        const double each = loft_ / count, both = drive_ / (drive_ + out + 1e-9);
        loft_ = 0;
        const double lipAt = s.edge < 0 ? -lip : lip;
        // Legs that push off in deep powder press it down, and it sighs out from under the board. It doesn't burst.
        const double sighs = s.spring > 0 ? smooth((under_ - 0.1) / 0.2) : 0;
        for (int i = 0; i < count; ++i) {
            // Most of it leaves from under the back foot, where the board bears hardest. A
            // landing throws from the whole length.
            const bool squeezed = random() < both;
            const bool ahead = random() < bow(s);  // over the front of the board, into the rider's face
            const double u = (ahead ? random(0.35, 0.55) : !squeezed && random() < 0.7 ? random(-0.5, 0.0) : random(-0.5, 0.5)) * tune.boardLength * s.travel;
            const double way = (squeezed || ahead) && random() < 0.5 ? -away : away, push = (squeezed ? drive_ * 0.8 : out) * (1 - 0.8 * sighs);
            const Vec3 from = s.pos + s.heading * u + right * (squeezed || ahead ? way * half : lipAt) + s.up * 0.03;
            if (bare(from, on)) { lostVolume += each; continue; }  // what an edge takes off ice is no snow: see shave
            throwGrain(from,
                       right * (way * push * random(0.4, 1.1)) + s.up * (push * random(0.25, 0.95) + random(0.2, 0.7) * (1 - 0.6 * sighs)) + s.vel * random(0.25, 0.65), each);
            if (sighs > 0.3 && grains.back().mist()) { loft_ += each - 1.5e-6; grains.back().volume = 1.5e-6; }  // atomized, and no splash
        }
    }

    // One round part of a falling body, moving at vel.
    void dig(const Limb& limb, Vec3 vel, const Course& course, double lively = 1) {
        const Vec3& p = limb.pos;
        const double speed = length(vel), r = limb.radius, hill = course.hill(p.x, p.y);
        const Surface on = course.surfaceAt(p.x, p.y);
        if (p.z - r > hill + heightAt(p.x, p.y) || on.loose <= 0 || !course.keepsTracks(p)) return;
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
        const double thrown = moved * tune.shoveThrow * smooth(speed / 4) * lively, push = std::min(speed, 9.0) * 0.5 * lively;
        const int count = std::min(int(thrown / clump), std::min(60, maxGrains - int(grains.size())));
        for (int i = 0; i < count; ++i) {
            const double turn = random(0, 6.2832);
            const Vec3 out{std::cos(turn), std::sin(turn), 0};
            const Vec3 from{p.x + out.x * r, p.y + out.y * r, hill + sx * out.x * r + sy * out.y * r + 0.03};
            if (bare(from, on)) { lostVolume += thrown / count; continue; }
            throwGrain(from,
                       out * (push * random(0.2, 0.9)) + Vec3{vel.x, vel.y, 0} * random(0.3, 0.8) + Vec3{0, 0, push * random(0.3, 1.0) + 0.3}, thrown / count);
        }
        const double left = (moved - (count > 0 ? thrown : 0)) / 16;
        for (int i = 0; i < 16; ++i) { const double turn = random(0, 6.2832), away = r * random(1.0, 1.4); drop(p.x + std::cos(turn) * away, p.y + std::sin(turn) * away, left); }
        settle(p, r + 0.3);
    }

    static constexpr double clump = 1e-5;  // smallest worth drawing, m^3
    static constexpr double powderLife = 1.8;  // the same for powder()
    static constexpr double mistLife = 1.1;  // s; spray.hlsl has it faded away by then
    void throwGrain(const Vec3& pos, const Vec3& vel, double volume) {
        Grain g;
        g.pos = pos;
        g.vel = g.thrown = vel;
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
        if (!g.mist()) settle(g.pos, wide + 3 * cell);  // or clump upon clump grows into spikes
    }
    void add(const Vec3& pos, const Vec3& vel, double volume) {
        if (grains.size() < size_t(maxGrains)) throwGrain(pos, vel, volume); else drop(pos.x, pos.y, volume);
    }
    uint32_t nextId_ = 0, dice_ = 7, dust_ = 11;
    Cargo cargo_;
    double lifts_ = 0;

    // Where time runs backwards a clump loses its way within a moment and climbs, getting smaller until nothing is left of it.
    bool rise(Grain& g, const Course& course, double pace, double dt) {
        const double up = pace * (1.0 + 0.1 * (g.id % 7)), turns = g.age + g.id * 2.4 + 0.9 * g.pos.z;
        g.hung = true;
        g.vel = g.vel + (Vec3{0.25 * std::sin(turns), 0.25 * std::cos(turns), up} - g.vel) * (1 - std::exp(-dt / 0.35));
        g.pos = g.pos + g.vel * dt;
        const double ground = course.height(g.pos.x, g.pos.y) + heightAt(g.pos.x, g.pos.y);
        g.pos.z = std::max(g.pos.z, ground + 0.02);
        // Sooner where the air is full, or boards have no room for theirs, and at once when they are far from it.
        const bool full = grains.size() > maxGrains / 2;
        if (g.pos.z < ground + (full ? 1 : 3) + g.id % 3 && !(full && length(g.pos - still.mover) > 15)) return true;
        const double gone = g.volume * (1 - std::exp(-dt / (full ? 0.3 : 0.8)));
        g.volume -= gone; lostVolume += gone;
        return g.volume > 2e-7;
    }

    // And untouched snow comes off the ground there, round whoever moves. Only so much that a board still has room for its own.
    void lift(const Course& course, double dt) {
        const auto any = [&] { return double((dice_ = dice_ * 1664525u + 1013904223u) >> 8) / (1 << 24); };
        for (lifts_ += 160 * dt; lifts_ >= 1; lifts_ -= 1) {
            const double off = 2 + 13 * std::sqrt(any()), way = 6.2832 * any(), big = any();
            const double x = still.mover.x + off * std::cos(way), y = still.mover.y + off * std::sin(way);
            const Vec3 at{x, y, course.height(x, y) + heightAt(x, y) + 0.02};
            if (grains.size() > maxGrains * 4 / 5 || -still.flow(at) < 0.7 * any() || course.surfaceAt(x, y).loose <= 0) continue;
            if (course.cabin.there && std::hypot(x - course.cabin.at.x, y - course.cabin.at.y) < 4.2) continue;  // its floor
            Grain g;
            g.pos = at; g.volume = clump * (2 + 12 * big * big); g.age = 0.3; g.hung = true;
            const bool inked = any() < 0.4;  // spray.hlsl paints every seventh in ink, and white on white can't be seen to rise
            do g.id = nextId_++; while (g.mist() || (inked && g.id % 7));
            addedVolume += g.volume;
            grains.push_back(g);
        }
    }

    void fly(const Course& course, double real) {
        const bool slows = still.any();
        if (still.rises()) lift(course, real);
        for (size_t i = 0; i < grains.size();) {
            Grain& g = grains[i];
            double dt = real;
            if (slows) {
                const double pace = still.flow(g.pos, g.blown);
                dt *= pace;
                if (pace < -0.02) {
                    if (rise(g, course, -pace, real)) { ++i; continue; }
                    lostVolume += g.volume;
                    g = grains.back();
                    grains.pop_back();
                    continue;
                }
                if (pace < 0.02) { g.hung = true; ++i; continue; }
                if (const double by = g.hung ? still.stirred(g.pos) : 0; by > 0) {  // knocked aside
                    const Vec3 out = g.pos - still.mover;
                    g.vel = g.vel + (shoves_ + out * (1.5 / std::max(0.2, length(out))) - g.vel) * (by * (1 - std::exp(-real / 0.05)));
                }
            }
            g.age += dt;
            const double drag = g.mist() ? tune.mistDrag : tune.airDrag, fall = g.mist() ? tune.mistFall * tune.mistDrag : 9.81;
            g.vel = g.vel * std::exp(-drag * dt) + Vec3{0, 0, -fall * dt};
            g.pos = g.pos + g.vel * dt;
            const double top = course.height(g.pos.x, g.pos.y) + heightAt(g.pos.x, g.pos.y);
            // Fine snow hangs just over the ground until it has faded, or it would blink out.
            if (g.mist() && g.age < (g.powder() ? powderLife : mistLife)) { g.pos.z = std::max(g.pos.z, top + 0.02); ++i; continue; }
            if (!g.mist() && g.pos.z > top) { ++i; continue; }
            if (g.volume > iceDust && course.surfaceAt(g.pos.x, g.pos.y).loose > 0) scatter(g); else lostVolume += g.volume;
            g = grains.back();
            grains.pop_back();
        }
    }

public:
    double flyingVolume() const { double v = loft_; for (const Grain& g : grains) v += g.volume; return v; }
    double heapedVolume() const { double v = 0; for (const Cell& c : cells) v += double(c.height) * cell * cell; return v; }
};

}  // namespace board
