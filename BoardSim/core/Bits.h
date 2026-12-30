// Small things that a hill has of its own, to be ridden over, off, along or through: a rock with a drift up its back, a log, a
// lip the wind and other riders have made, a knoll with a hole right through it. Each is a height over the hill and nothing else, so it works
// on any ground that adds it: the runs do (Courses.h), and so can the big mountain (Mountain.h).
// Shaped after what stands beside real groomed runs; see "Something every ten seconds" in the README.
// Standard C++17, no engine dependency. All lengths in metres.
#pragma once
#include "Rise.h"
#include <algorithm>
#include <cmath>
#include <iterator>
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
        Tunnel,  // a knoll with a way through under it, which dips, with a kicker in the open on the knoll's far side
        Ledge,   // the snow goes flat and breaks off over a band of rock
        Spine,   // a ridge that runs down the hill, to be ridden along its top or hopped across
        Bowl,    // a round hollow, which pumps whoever goes through it
        Pillows, // three boulders deep under the snow, one after another and never in line
        Stump,   // a sawn-off tree with snow drifted up to its top
        KindCount
    } kind;
    double x, y;          // the lip, or the middle of what has none. A tunnel's is its far mouth
    double high = 0.6;    // against the hill it stands on
    double half = 2.0;    // half its width. Of a tunnel, that of the way through
    double yaw = 0;       // the way it is ridden: 0 is straight down the hill, above 0 to the right, rad
    int hand = 1;         // of a hip: 1 stands at the right side of the run, -1 at the left. Of what is taller at one side: which
    int form = 0;         // which sort of its kind, see `forms`

    // What each kind is called, and the sorts there are of it.
    static const char* called(int kind) {
        static constexpr const char* all[] = {"rock", "log", "lip", "knuckle", "bank", "hump", "rolls", "beam", "tunnel", "ledge", "spine", "bowl", "pillows", "stump"};
        return all[kind];
    }
    enum { Fallen, Leaning, Stack, Sawn, Pair, Snapped };  // logs that lie across
    enum { Even, Rising, Twin, Bowed, Kinked, Planks };   // and those that lie down the hill
    enum { Straight, Skewed, StepDown, Gap };              // lips
    static const std::vector<const char*>& forms(int kind) {
        static const std::vector<const char*> all[] = {
            {"boulder", "slab", "twin"}, {"fallen", "leaning", "stack", "sawn", "pair", "snapped"}, {"straight", "skewed", "step down", "gap"}, {"plain"}, {"plain"}, {"round", "long", "pair"}, {"even", "growing", "staggered"},
            {"level", "rising", "twin", "bowed", "kinked", "planks"}, {"plain"}, {"straight", "stairs", "horseshoe"}, {"straight", "winding"}, {"plain"}, {"plain"}, {"single", "row"}};
        return all[kind];
    }

    // How far it reaches before and after the lip, and to each side of its middle.
    double before() const {
        switch (kind) {
        case Rock: return 2.5 + 5 * high + (form == 1 ? 2 : 0);
        case Log: case Stump: return 1.2 + 3.4 * high;
        case Ledge: return 3 + 6 * high;
        case Spine: return 9;
        case Bowl: return half;
        case Pillows: return pillow + 3.6;
        case Lip: case Hip: return run() + hollow;
        case Knuckle: return 16 * high;
        case Beam: return 6;
        case Hump: return form == 1 ? 15 : form == 2 ? 11 : 9;
        case Rolls: return 1.5 * roll;
        default: return 24;
        }
    }
    double after() const {
        switch (kind) {
        case Rock: return face() + 0.6;
        case Log: return face() + 0.6 + (form == Pair ? apart : 0);
        case Stump: return face() + 0.6 + (form == 1 ? 2 * hop : 0);
        case Ledge: return face() + 0.6 + (form == 1 ? stair : 0);
        case Spine: return 9;
        case Bowl: return half + 3;
        case Pillows: return pillow + 2.6;
        case Lip: return form == StepDown ? 17 : shape().back();
        case Hip: return shape().back();
        case Knuckle: return 7 * high;
        case Beam: return length() + 1;
        case Hump: return form == 1 ? 15 : form == 2 ? 11 : 9;
        case Rolls: return 1.5 * roll;
        default: return 15;
        }
    }
    double side() const { return kind == Tunnel ? knoll + 5 : kind == Bowl ? half : half + (kind == Knuckle ? 7 : kind == Hip ? 3.5 : fade()); }
    double fade() const { return kind == Beam || kind == Stump ? 0.7 : kind == Log ? 0.3 + 1.4 * high : kind == Ledge ? 2 + 2 * high : kind == Spine ? 0.6 + 1.6 * high : kind == Pillows ? 1.5 : kind == Rock ? 1 + 2.4 * high : kind == Hump ? 2 + 3 * high : 1.3 + 3 * high; }  // over which its sides come down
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
    double edge(double b) const { return kind == Ledge ? (form == 2 ? -1.3 * b * b / (half * half) : 0.35 * std::sin(0.9 * b + x)) :  kind == Rock ? 0.30 * std::sin(1.4 * b + x) + 0.16 * std::sin(3.1 * b + 2 * x) : 0; }
    double face() const { return 0.3 + 0.2 * high; }

    // How much higher it makes the snow.
    double at(double a, double b) const {
        if (a <= -before() - 0.5 || a >= after() + 0.5 || std::fabs(b) >= side()) return 0;
        const double out = std::fabs(b) - half;
        switch (kind) {
        case Rock: {
            const double past = a - edge(b), stands = high * (1 - ease(out / fade())) * (form == 2 ? 0.4 + 0.6 * ease((std::fabs(b) - 0.2) / 1.1) : 1);
            return stands * (past < 0 ? form == 1 ? ease(1 + (past + 2) / (before() - 2.4)) : kicker(1 + past / (before() - 0.4)) : 1 - ease(past / face()));  // a slab is level for its last 2 m
        }
        case Log: {
            const double stands = high * (1 - ease(out / fade())) * share(b);
            return stands * std::max(drift(a), form == Pair ? drift(a - apart, 0.6 * (apart - face())) : 0.0);
        }
        case Stump: return high * (1 - ease(out / fade())) * std::max(drift(a), form == 1 ? std::max(drift(a - hop, hop - face() - 0.5), drift(a - 2 * hop, hop - face() - 0.5)) : 0.0);
        case Ledge: {
            const double past = a - edge(b), up = past < 0 ? kicker(1 + past / (before() - 2.4)) : 1, down = ease(past / face());
            return high * (1 - ease(out / fade())) * (form == 1 ? up - 0.5 * down - 0.5 * ease((past - stair) / face()) : up - down);
        }
        case Spine: {
            const double c = b - (form == 1 ? 1.1 * std::sin(a * 0.42) : 0), u = std::fabs(c) / (half + 0.6 * high), in = ease((a + 9) / 6) * (1 - ease((a - 7) / 2));
            return u < 1 ? high * in * (1 - u * u) * (1 - u * u) : 0;
        }
        case Bowl: {
            const double r2 = (a * a + b * b) / (half * half), in = r2 < 1 ? (1 - r2) * (1 - r2) : 0, far_ = (a - half) / 3, aside = b / half;
            return -high * in + 0.45 * high * std::max(0.0, 1 - far_ * far_) * std::max(0.0, 1 - aside * aside);
        }
        case Pillows: {
            double z = 0;
            for (int i = -1; i < 2; ++i) {  // each climbs slowly and falls away faster
                const double u = a - i * pillow, v = b - (i ? -0.45 : 0.45) * half * hand, w = u < 0 ? u / 3.4 : u / 2.4, d = w * w + v * v / (0.6 * half * 0.6 * half + 1.5);
                if (d < 1) z = std::max(z, high * (1 + 0.15 * i) * (1 - d) * (1 - d));
            }
            return z;
        }
        case Lip: {
            const double wide = 1 - ease(out / fade());
            const double z = bump(a) * (form == Skewed ? 0.8 + 0.24 * ease((b * hand / half + 1) / 2) : 1);
            return wide * (form == StepDown && a > 0 ? z - 0.5 * high * ease(a / 3.5) * (1 - ease((a - 7) / 10)) : z);
        }
        case Hip: {
            const double t = b * hand / half;  // -1 at the side toward the run
            return bump(a) * (0.35 + 0.65 * ease((t + 1) / 2)) * (1 - ease(-(t + 1) * half / 2.6)) * (1 - ease((t - 1) * half / 3.5));
        }
        case Knuckle: return high * (a < 0 ? ease(1 + a / before()) : 1 - ease(a / after())) * (1 - ease(out / 7));
        case Beam: return a > 0 ? 0 : (stands(0) + 0.02) * ease(1 + a / 5.5) * (1 - ease((out - 0.3) / 0.7));  // only the way up. The log itself lies on the snow, see `along`
        case Hump: {
            const auto mound = [&](double u, double v) { const double away = u * u + v * v; return away < 1 ? high * (1 - away) * (1 - away) : 0; };
            if (form == 2) return std::max(mound((a + 4) / 7, (b + 0.45 * half * hand) / (0.8 * side())), mound((a - 4) / 7, (b - 0.45 * half * hand) / (0.8 * side())));  // one behind the other, to both sides
            return mound(a / before(), b / side());
        }
        case Rolls: return (form == 1 ? 1 + 0.35 * std::floor((a + 0.5 * roll) / roll) : form == 2 ? 0.25 + 0.75 * ease(0.5 + 0.5 * b * hand * (int(std::floor(a / roll + 1.5)) % 2 ? 1 : -1)) : 1) * high * (1 - std::cos((a + 1.5 * roll) * 6.28318530717959 / roll)) / 2 * (std::fabs(a) < 1.5 * roll) * (1 - ease(out / fade()));
        default: {
            const double over = top(a, b), in = 1 - ease((std::fabs(b) - wide(a)) / (wall + 1.5 * flare(a)));
            return in <= 0 ? over : over + in * (floor(a) + kicked(a, b) + 0.06 * b * b * std::max(0.0, 1 - flare(a)) - over);
        }
        }
    }
    // How much of a spot is rock or wood and not snow, 0 or 1.
    bool hard(double a, double b) const {
        if (std::fabs(b) > half + 0.2) return false;
        const double past = a - edge(b);
        if (kind == Rock) return past > 0 && past < face() && (form != 2 || std::fabs(b) > 0.7);
        if (kind == Ledge) return (past > 0 && past < face()) || (form == 1 && past > stair && past < stair + face());
        const auto bare = [&](double from) { return a > from - 0.12 && a < from + face(); };
        if (kind == Stump) return bare(0) || (form == 1 && (bare(hop) || bare(2 * hop)));
        return kind == Log && (form != Snapped || std::fabs(b) > 0.9) && (bare(0) || (form == Pair && bare(apart)));
    }
    bool wooden() const { return kind == Log || kind == Stump || kind == Beam; }

    // A log to ride along: how long it is, and how far its top is over the snow.
    double length() const { return kind != Beam ? 0 : form == Rising ? 7 : form == Even ? 8 : form == Planks ? 9 : 10; }
    double stands(double a) const {
        const double t = std::max(0.0, std::min(1.0, a / length()));
        switch (form) {
        case Rising: return high * (0.65 + 1.5 * t * t);
        case Bowed: return high * (0.75 + 1.1 * std::pow(std::sin(3.14159265358979 * t), 2));
        case Kinked: return high * (1.3 - 0.7 * ease((t - 0.35) / 0.4));
        default: return high;
        }
    }
    bool along(double a, double b) const { return kind == Beam && a > 0 && a < length() && std::fabs(b) < half; }

    static constexpr double apart = 5.5, hop = 3.2, stair = 3.5, pillow = 5.5;  // from one of a pair of logs, row of stumps, flight of steps or boulders to the next
    // How tall a log is there, as a share: one that leans has an end up in the air, and a snapped one a way through.
    double share(double b) const {
        return form == Leaning ? 0.5 + 0.65 * ease((b * hand / half + 1) / 2) : form == Snapped ? ease((std::fabs(b) - 0.35) / 0.9) : 1;
    }

    // ---------- the tunnel ----------
    static constexpr double knoll = 5;     // half the width of the top of the knoll it goes through
    static constexpr double wall = 0.3;    // that its sides take
    static constexpr double mouth = -13;   // where its roof begins, along it. It ends at 0: about 40 feet
    static constexpr double tall = 3.1;    // from its floor to the top of the knoll
    // The snow over it, m over the hill, as if nobody had dug.
    double top(double a, double b) const { return kind == Tunnel ? high * ease((a + 24) / 15) * (1 - ease((a + 1) / 15)) * (1 - ease((std::fabs(b) - knoll) / 5)) : at(a, b); }
    // Its floor: down in front of it, and slowly up again where the daylight begins.
    double floor(double a) const { return (high - tall - 0.35) * ease((a + 23) / 10) * (1 - ease((a + 2) / 8)); }
    // Behind the mouth stands a kicker in the middle of the cut. All of it is out in the open, or it would throw people at the roof, and
    // there is a way past it on both sides for whoever has come to a stop in there.
    static constexpr double beyond = 4.6, kick = 1.25, ramp = 2.6;
    double kicked(double a, double b) const { return Rise{ramp, kick, 0.8, 0.3, 2}.at(a - beyond) * (1 - ease((std::fabs(b) - half - 0.3) / 0.9)); }
    // The cut that leads to it and away from it opens out, so that nobody has to thread a needle. 0 is as narrow as inside.
    static double flare(double a) { return a < mouth ? ease((mouth - a) / 9) : 1.4 * ease(a / 6); }
    double wide(double a) const { return half + 2.6 * flare(a); }
    bool roofed(double a, double b) const { return kind == Tunnel && a > mouth && a < 0 && std::fabs(b) < half + wall; }

    double height(double px, double py) const { double a, b; place(px, py, a, b); return at(a, b); }
    // Of a lip: how long the way up it is, and the shape of all of it.
    double runUp() const { return run(); }
    Rise landing() const { return shape(); }

private:
    static constexpr double hollow = 4.5, roll = 6.5;
    // How far the way up to a jump is, so that it always ends as steep: 29 degrees over the hill at a lip, 20 at a bank. Anything flatter
    // only lets people down the other side, as most of it goes into the hill falling away and into their legs.
    double run() const { return high / (0.75 * (kind == Lip ? 0.55 : 0.36)); }
    // Snow that has blown up against something that stands at 0, from `from` m before it, 0 to 1.
    double drift(double a, double from = 0) const { return a < 0 ? kicker(1 + a / (from > 0 ? from : 0.8 + 3.4 * high)) : 1 - ease(a / face()); }
    // A run up that ends straight, with a hollow before it, and a far side that goes on downhill.
    double bump(double a) const {
        const double u = (a + run() + hollow) / hollow;
        return u <= 0 ? 0 : u < 1 ? -(kind == Lip ? 0.12 : 0.3) * high * std::pow(std::sin(3.14159265358979 * u), 2) : shape().at(a);
    }
    // A lip is steep enough for half a second of air at the pace most people come at it. The snow behind it stays as tall as the lip and then goes
    // down in a landing about four times as long as the way up, so that everybody sees one and comes down on it (Josh, 2026-12-30).
    Rise shape() const { return kind == Lip ? form == Gap ? Rise{run(), high, 0.6, 0.24, 4, 4.5, 0.35 * high} : Rise{run(), high, 0.6, 0.24, 4, 3, 0.15 * high, 1} : Rise{run(), high, 0.6, 0.24, 4}; }
    // From 0 to 1 like `ease`, but still climbing at the end, so that it throws people up.
    static double kicker(double t) { return t <= 0 ? 0 : t >= 1 ? 1 : t < 0.5 ? t * t / 0.75 : (t - 0.25) / 0.75; }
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
struct BitMix { double rock = 1, log = 1.1, lip = 1.3, knuckle = 0, hip = 1.0, hump = 0.6, rolls = 0.5, beam = 0.8, size = 1, ledge = 0.7, spine = 0.6, bowl = 0.4, pillows = 0.6, stump = 0.5; };

// Chooses small things for a run, one after another down the hill: never the same twice in a row, now on one side and now on the other.
class BitChooser {
public:
    BitChooser(unsigned luck, const BitMix& of) : of_(of), s_(luck * 7919u + 17u) { side_ = random() < 0.5 ? -1 : 1; std::fill(std::begin(sort_), std::end(sort_), -1); }
    // One for a run whose middle is at x, y, `wide` m from there to its side, `steep` as height over length, that goes the way `way`.
    Bit next(double x, double y, double wide, double steep, double way) {
        const double much = of_.size * std::max(0.6, std::min(1.0, (steep - 0.02) / 0.13)), shares[] = {of_.rock, of_.log, of_.lip, of_.knuckle, of_.hip, of_.hump, of_.rolls, of_.beam, 0, of_.ledge, of_.spine, of_.bowl, of_.pillows, of_.stump};
        const auto share = [&](int k) { return k == last_ || k == before_ || (wide < 8 && (k == Bit::Log || k == Bit::Knuckle || k == Bit::Beam || k == Bit::Ledge || k == Bit::Bowl)) || (steep < 0.12 && (k == Bit::Lip || k == Bit::Bowl)) ? 0.0 : shares[k]; };
        double all = 0;
        for (int k = 0; k < Bit::KindCount; ++k) all += share(k);
        double pick = random() * all;
        int kind = 0;
        while (kind < Bit::KindCount - 1 && (pick -= share(kind)) > 0) ++kind;
        Bit b{Bit::Kind(kind), x, y};
        const double u = random(), v = random(), w = random();
        const int n = int(Bit::forms(kind).size());  // another sort than the last of its kind
        b.form = n < 2 ? 0 : sort_[kind] < 0 ? int(n * random()) : (sort_[kind] + 1 + int((n - 1) * random())) % n;
        b.hand = random() < 0.5 ? -1 : 1;
        off_ = side_ * std::min(wide, 16.0) * (0.18 + 0.36 * u);
        b.yaw = way;
        switch (b.kind) {
        case Bit::Rock: b.high = much * (0.65 + 0.4 * v); b.half = std::min(0.28 * wide, 1.3 + 1.1 * w); break;
        case Bit::Log:
            b.high = of_.size * (b.form == Bit::Stack ? 0.7 + 0.15 * v : b.form == Bit::Sawn ? 0.55 + 0.1 * v : 0.36 + 0.14 * v);
            b.half = b.form == Bit::Sawn ? 1.3 : std::min(0.32 * wide, 2.4 + 1.6 * w);
            b.yaw += (b.form == Bit::Stack || b.form == Bit::Pair ? 0.4 : 1.1) * (u - 0.5);  // up to 30 degrees either way
            break;
        case Bit::Lip: b.high = of_.size * (1.05 + 0.2 * v); b.half = std::min(0.3 * wide, 1.4 + 1.2 * w); break;
        case Bit::Knuckle: b.high = std::max(0.3, std::min(1.5, 15 * (steep - 0.07))); b.half = wide; off_ = 0; break;
        case Bit::Hip: b.high = much * (0.8 + 0.5 * v); b.half = 2.2 + 0.8 * w; b.hand = side_ > 0 ? 1 : -1; off_ = side_ * (wide - 0.8); b.yaw -= side_ * (0.30 + 0.2 * u); break;
        case Bit::Hump: b.high = much * (0.6 + 0.35 * v); b.half = std::min(0.25 * wide, 1.6 + 1.5 * w); break;
        case Bit::Beam: b.high = 0.36 + 0.1 * v; b.half = b.form == Bit::Twin ? 0.6 : b.form == Bit::Planks ? 0.8 : 0.35; b.yaw += b.form == Bit::Rising ? 0 : 0.24 * (w - 0.5); off_ = side_ * std::min(wide, 16.0) * (0.42 + 0.2 * u); break;
        case Bit::Ledge: b.high = much * (0.6 + 0.4 * v); b.half = std::min(0.4 * wide, 3 + 2 * w); break;
        case Bit::Spine: b.high = much * (0.7 + 0.4 * v); b.half = 1.6 + 0.6 * w; b.yaw += 0.3 * (w - 0.5); break;
        case Bit::Bowl: b.half = std::min(0.4 * wide, 5 + 2 * w); b.high = 0.085 * b.half; break;
        case Bit::Pillows: b.high = much * (0.6 + 0.3 * v); b.half = 1.8 + 0.6 * w; break;
        case Bit::Stump: b.high = of_.size * (0.45 + 0.15 * v); b.half = 0.5; break;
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
    void took(const Bit& b) { before_ = last_; last_ = b.kind; sort_[b.kind] = b.form; if (random() < 0.7) side_ = -side_; }
    double random() { s_ = s_ * 1664525u + 1013904223u; return double(s_ >> 8) / 16777216.0; }

private:
    BitMix of_;
    unsigned s_;
    int last_ = -1, before_ = -1, sort_[Bit::KindCount];
    double side_ = 1, off_ = 0;
    static void aside(Bit& b, double x, double y, double way, double off) { b.x = x - off * std::sin(way); b.y = y + off * std::cos(way); }
};

}  // namespace board
