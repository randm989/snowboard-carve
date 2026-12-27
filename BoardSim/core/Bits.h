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
        case Hump: return 9;
        case Rolls: return 1.5 * roll;
        default: return 15;
        }
    }
    double side() const { return kind == Tunnel ? knoll + 5 : half + (kind == Knuckle ? 7 : kind == Hip ? 3.5 : fade()); }
    double fade() const { return kind == Log ? 0.7 : kind == Rock ? 1 + 2.4 * high : kind == Hump ? 2 + 3 * high : 1.3 + 3 * high; }  // over which its sides come down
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

    // ---------- the tunnel ----------
    static constexpr double knoll = 7;     // half the width of the top of the knoll it goes through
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

}  // namespace board
