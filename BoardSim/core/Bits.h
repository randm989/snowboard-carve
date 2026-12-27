// Small things that a hill has of its own, to be ridden over, off, along or through: a rock with a drift up its back, a log, a
// lip the wind and other riders have made, a knoll with a hole right through it. Each is a height over the hill and nothing else, so it works
// on any ground that adds it: the runs do (Courses.h), and so can the big mountain (Mountain.h).
// Shaped after what stands beside real groomed runs; see "Something every ten seconds" in the README.
// Standard C++17, no engine dependency. All lengths in metres.
#pragma once
#include "Rise.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace board {

struct Bit {
    enum Kind {
        Rock,    // snow has drifted up the back of a boulder. The face it drops off is bare
        Log,     // lies across, half snowed in
        Lip,     // a hollow and then a small kicker, that lands downhill
        Knuckle, // the hill goes flat, then breaks away steeply. Meant to go right across a run
        Hip,     // a bank at the side of a run, that sends whoever rides up it back out over the run. Taller toward its `hand`
        Hump,    // long and round, to be ridden over or carved round
        Rolls,   // three small rolls
        Beam,    // a log that lies down the hill, to be ridden along. Snow leads up onto its near end, which is at x, y
        Tunnel,  // a knoll with a way through under it, which dips, and ends in a lip on the knoll's far side
        KindCount
    } kind;
    double x, y;          // the lip, or the middle of what has none. A tunnel's is its far mouth
    double high = 0.6;    // against the hill it stands on
    double half = 2.0;    // half its width. Of a tunnel, that of the way through
    double yaw = 0;       // the way it is ridden: 0 is straight down the hill, above 0 to the right, rad
    int hand = 1;         // of a hip: 1 stands at the right side of the run, -1 at the left

    // How far it reaches before and after the lip, and to each side of its middle.
    double before() const {
        switch (kind) {
        case Rock: return 2.5 + 5 * high;
        case Log: return 1.2 + 3 * high;
        case Lip: case Hip: return run() + hollow;
        case Knuckle: return 16 * high;
        case Beam: return 6;
        case Hump: return 9;
        case Rolls: return 1.5 * roll;
        default: return 24;
        }
    }
    double after() const {
        switch (kind) {
        case Rock: case Log: return face() + 0.6;
        case Lip: case Hip: return shape().back();
        case Knuckle: return 7 * high;
        case Beam: return beam + 1;
        case Hump: return 9;
        case Rolls: return 1.5 * roll;
        default: return 15;
        }
    }
    double side() const { return kind == Tunnel ? knoll + 5 : half + (kind == Knuckle ? 7 : kind == Hip ? 3.5 : fade()); }
    double fade() const { return kind == Log || kind == Beam ? 0.7 : kind == Rock ? 1 + 2.4 * high : kind == Hump ? 2 + 3 * high : 1.3 + 3 * high; }  // over which its sides come down
    // Whether it changes the snow at a spot, give or take `room` m.
    bool covers(double px, double py, double room = 0) const { double a, b; place(px, py, a, b); return a > -before() - 0.5 - room && a < after() + 0.5 + room && std::fabs(b) < side() + room; }
    double reach() const { return std::hypot(std::max(before(), after()), side()); }

    // Where a spot lies as the piece is ridden: `a` along it, past the lip, and `b` to the right of its middle.
    void place(double px, double py, double& a, double& b) const {
        const double c = std::cos(yaw), s = std::sin(yaw), u = px - x, v = py - y;
        a = u * c + v * s; b = v * c - u * s;
    }
    // And the other way round.
    void spot(double a, double b, double& px, double& py) const {
        const double c = std::cos(yaw), s = std::sin(yaw);
        px = x + a * c - b * s; py = y + a * s + b * c;
    }
    // Neither rock nor log ends in a straight line.
    double edge(double b) const { return kind == Rock ? 0.30 * std::sin(1.4 * b + x) + 0.16 * std::sin(3.1 * b + 2 * x) : 0; }
    double face() const { return 0.3 + 0.2 * high; }

    // How much higher it makes the snow.
    double at(double a, double b) const {
        if (a <= -before() - 0.5 || a >= after() + 0.5 || std::fabs(b) >= side()) return 0;
        const double out = std::fabs(b) - half;
        switch (kind) {
        case Rock: case Log: {
            const double past = a - edge(b), stands = high * (1 - ease(out / fade()));
            return stands * (past < 0 ? ease(1 + past / (before() - 0.4)) : 1 - ease(past / face()));
        }
        case Lip: return bump(a) * (1 - ease(out / fade()));
        case Hip: {
            const double t = b * hand / half;  // -1 at the side toward the run
            return bump(a) * (0.35 + 0.65 * ease((t + 1) / 2)) * (1 - ease(-(t + 1) * half / 2.6)) * (1 - ease((t - 1) * half / 3.5));
        }
        case Knuckle: return high * (a < 0 ? ease(1 + a / before()) : 1 - ease(a / after())) * (1 - ease(out / 7));
        case Beam: return a > 0.1 ? 0 : (high + 0.02) * ease(1 + a / 5.5) * (1 - ease((out - 0.3) / 0.7));  // only the way up. The log itself lies on the snow, see `along`
        case Hump: {
            const double u = a / 9, v = b / side(), away = u * u + v * v;
            return away < 1 ? high * (1 - away) * (1 - away) : 0;
        }
        case Rolls: return high * (1 - std::cos((a + 1.5 * roll) * 6.28318530717959 / roll)) / 2 * (std::fabs(a) < 1.5 * roll) * (1 - ease(out / fade()));
        default: {
            const double over = top(a, b), in = 1 - ease((std::fabs(b) - wide(a)) / (wall + 1.5 * flare(a)));
            return in <= 0 ? over : over + in * (floor(a) + 0.06 * b * b * (1 - flare(a)) - over);
        }
        }
    }
    // How much of a spot is rock or wood and not snow, 0 or 1.
    bool hard(double a, double b) const {
        if (std::fabs(b) > half + 0.2) return false;
        if (kind == Rock) return a - edge(b) > 0 && a - edge(b) < face();
        return kind == Log && a > -0.12 && a < face();
    }

    static constexpr double beam = 8;  // how long a log to ride along is
    bool along(double a, double b) const { return kind == Beam && a > 0 && a < beam && std::fabs(b) < half; }

    // ---------- the tunnel ----------
    static constexpr double knoll = 5;     // half the width of the top of the knoll it goes through
    static constexpr double wall = 0.3;    // that its sides take
    static constexpr double mouth = -13;   // where its roof begins, along it. It ends at 0: about 40 feet
    static constexpr double tall = 3.1;    // from its floor to the top of the knoll
    // The snow over it, m over the hill, as if nobody had dug.
    double top(double a, double b) const { return kind == Tunnel ? high * ease((a + 24) / 15) * (1 - ease((a + 1) / 15)) * (1 - ease((std::fabs(b) - knoll) / 5)) : at(a, b); }
    // Its floor: down in front of it, and up at the end.
    double floor(double a) const {
        const double lip = 0.35, dip = high - tall - 0.35;  // below 0
        return a < 0 ? dip * ease((a + 23) / 10) + (lip - dip) * ease((a + 6) / 6) : lip * (1 - ease(a / 6));
    }
    // The cut that leads to it and away from it opens out, so that nobody has to thread a needle. 0 is as narrow as inside.
    static double flare(double a) { return a < mouth ? ease((mouth - a) / 9) : ease(a / 7); }
    double wide(double a) const { return half + 2.6 * flare(a); }
    bool roofed(double a, double b) const { return kind == Tunnel && a > mouth && a < 0 && std::fabs(b) < half + wall; }

    double height(double px, double py) const { double a, b; place(px, py, a, b); return at(a, b); }

private:
    static constexpr double hollow = 4.5, roll = 6.5;
    double run() const { return 2 + 4.5 * high; }
    // A run up that ends straight, with a hollow before it, and a far side that goes on downhill.
    double bump(double a) const {
        const double u = (a + run() + hollow) / hollow;
        return u <= 0 ? 0 : u < 1 ? -0.45 * high * std::pow(std::sin(3.14159265358979 * u), 2) : shape().at(a);
    }
    Rise shape() const { return {run(), high, 0.3, 0.26, 2}; }
    static double ease(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
};

// Many of them, found by where they are.
class Bits {
public:
    void add(const Bit& b) {
        const int i = int(all_.size());
        all_.push_back(b);
        for (int k = std::max(0, cell(b.x - b.reach())); k <= cell(b.x + b.reach()); ++k) {
            if (int(near_.size()) <= k) near_.resize(size_t(k) + 1);
            near_[size_t(k)].push_back(i);
        }
    }
    const std::vector<Bit>& all() const { return all_; }
    bool empty() const { return all_.empty(); }
    template <class Visit> void each(double x, const Visit& visit) const {  // those that may reach a spot this far down
        const int k = cell(x);
        if (x >= 0 && k < int(near_.size())) for (int i : near_[size_t(k)]) visit(all_[size_t(i)]);
    }
    double height(double x, double y) const {
        double z = 0;
        each(x, [&](const Bit& b) { z += b.height(x, y); });
        return z;
    }
    // The one that shows bare rock or wood at a spot, or none.
    const Bit* hard(double x, double y) const {
        const Bit* found = nullptr;
        each(x, [&](const Bit& b) { double u, v; b.place(x, y, u, v); if (b.hard(u, v)) found = &b; });
        return found;
    }
    // A log that lies along the way there, or none. It is no part of the snow, and as high over it as its `high`.
    const Bit* beam(double x, double y) const {
        const Bit* found = nullptr;
        each(x, [&](const Bit& b) { double u, v; if (b.kind == Bit::Beam) { b.place(x, y, u, v); if (b.along(u, v)) found = &b; } });
        return found;
    }
    // Under or on the roof of which tunnel a spot is, or none, and how much higher that roof's snow is than the floor.
    const Bit* roof(double x, double y, double& over) const {
        const Bit* found = nullptr;
        each(x, [&](const Bit& b) { double u, v; b.place(x, y, u, v); if (b.roofed(u, v)) { found = &b; over = b.top(u, v) - b.at(u, v); } });
        return found;
    }

private:
    static int cell(double x) { return int(std::floor(x / 16)); }
    std::vector<Bit> all_;
    std::vector<std::vector<int>> near_;
};

// What a run gets, as shares: the more, the more often. 0 is never.
struct BitMix { double rock = 1, log = 0.8, lip = 1.2, knuckle = 0, hip = 1.2, hump = 0.7, rolls = 0.6, beam = 0.5, size = 1; };

// Chooses small things for a run, one after another down the hill: never the same twice in a row, now on one side and now on the other.
class BitChooser {
public:
    BitChooser(unsigned luck, const BitMix& of) : of_(of), s_(luck * 7919u + 17u) { side_ = random() < 0.5 ? -1 : 1; }
    // One for a run whose middle is at x, y, `wide` m from there to its side, `steep` as height over length, that goes the way `way`.
    Bit next(double x, double y, double wide, double steep, double way) {
        const double much = of_.size * std::max(0.6, std::min(1.0, (steep - 0.02) / 0.13)), shares[] = {of_.rock, of_.log, of_.lip, of_.knuckle, of_.hip, of_.hump, of_.rolls, of_.beam};
        const auto share = [&](int k) { return k == last_ || k == before_ || (wide < 8 && (k == Bit::Log || k == Bit::Knuckle || k == Bit::Beam)) ? 0.0 : shares[k]; };
        double all = 0;
        for (int k = 0; k < 8; ++k) all += share(k);
        double pick = random() * all;
        int kind = 0;
        while (kind < 7 && (pick -= share(kind)) > 0) ++kind;
        Bit b{Bit::Kind(kind), x, y};
        const double u = random(), v = random(), w = random();
        off_ = side_ * std::min(wide, 16.0) * (0.18 + 0.36 * u);
        b.yaw = way;
        switch (b.kind) {
        case Bit::Rock: b.high = much * (0.65 + 0.4 * v); b.half = std::min(0.28 * wide, 1.3 + 1.1 * w); break;
        case Bit::Log: b.high = of_.size * (0.32 + 0.12 * v); b.half = std::min(0.32 * wide, 2.4 + 1.4 * w); b.yaw += 0.5 * (v - 0.5); break;
        case Bit::Lip: b.high = much * (0.45 + 0.3 * v); b.half = std::min(0.3 * wide, 1.4 + 1.2 * w); break;
        case Bit::Knuckle: b.high = std::max(0.3, std::min(1.5, 15 * (steep - 0.07))); b.half = wide; off_ = 0; break;
        case Bit::Hip: b.high = much * (0.8 + 0.5 * v); b.half = 2.2 + 0.8 * w; b.hand = side_ > 0 ? 1 : -1; off_ = side_ * (wide - 0.8); b.yaw -= side_ * (0.30 + 0.2 * u); break;
        case Bit::Hump: b.high = much * (0.6 + 0.35 * v); b.half = std::min(0.25 * wide, 1.6 + 1.5 * w); break;
        case Bit::Beam: b.high = 0.36 + 0.1 * v; b.half = 0.3; break;
        default: b.high = much * (0.24 + 0.1 * v); b.half = std::min(0.45 * wide, 4.5 + 2 * w); break;
        }
        aside(b, x, y, way, off_);
        return b;
    }
    // The same one nearer the middle, for where it didn't fit. A narrow run gets a smaller one.
    bool nearer(Bit& b, double x, double y, double wide, double way) const {
        if (b.kind == Bit::Hip || b.kind == Bit::Knuckle) return false;
        aside(b, x, y, way, (wide < 9 ? 0.1 : 0.35) * off_);
        if (wide < 9) b.half = std::min(b.half, 1.2);
        return true;
    }
    void turn() { side_ = -side_; }  // tries the other side next
    void took(const Bit& b) { before_ = last_; last_ = b.kind; if (random() < 0.7) side_ = -side_; }
    double random() { s_ = s_ * 1664525u + 1013904223u; return double(s_ >> 8) / 16777216.0; }

private:
    BitMix of_;
    unsigned s_;
    int last_ = -1, before_ = -1;
    double side_ = 1, off_ = 0;
    static void aside(Bit& b, double x, double y, double way, double off) { b.x = x - off * std::sin(way); b.y = y + off * std::cos(way); }
};

}  // namespace board
