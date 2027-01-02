// What a level is made of. Every level is only numbers in a Layout, read by one set of
// equations in Courses.h; no level has code of its own there.
#pragma once
#include <random>
#include "BoardSim.h"
#include "Bits.h"
#include "Meshes.h"
#include "River.h"
#include "TreeRun.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace board {

// A number that changes down the hill. Between keys it eases from one value to the next, so it
// is level at every key: keys at the peaks of a winding line make smooth S-bends.
class Curve {
public:
    struct Key { double x, value; };
    Curve(double value = 0) : keys_{{0, value}} {}
    Curve(std::initializer_list<Key> keys) : Curve(std::vector<Key>(keys)) {}
    Curve(std::vector<Key> keys) : keys_(std::move(keys)) {
        sums_.assign(keys_.size(), 0);
        for (size_t i = 1; i < keys_.size(); ++i) sums_[i] = sums_[i - 1] + (keys_[i].x - keys_[i - 1].x) * (keys_[i].value + keys_[i - 1].value) / 2;
    }
    Curve times(double k) const { Curve c(*this); for (Key& key : c.keys_) key.value *= k; for (double& v : c.sums_) v *= k; for (double& v : c.slopes_) v *= k; return c; }
    // One that keeps moving through its keys, for a shape that is worked out point by point.
    static Curve through(std::vector<Key> keys) {
        Curve c(std::move(keys));
        const auto& k = c.keys_;
        const auto rise = [&](size_t i) { return (k[i + 1].value - k[i].value) / (k[i + 1].x - k[i].x); };
        c.slopes_.assign(k.size(), 0);
        for (size_t i = 1; i + 1 < k.size(); ++i) {
            const double a = rise(i - 1), b = rise(i);
            if (a * b > 0) c.slopes_[i] = 2 * a * b / (a + b);
        }
        double extra = 0;
        for (size_t i = 1; i < k.size(); ++i) {
            const double w = k[i].x - k[i - 1].x;
            c.sums_[i] += extra += w * w * (c.slopes_[i - 1] - c.slopes_[i]) / 12;
        }
        return c;
    }
    double operator()(double x) const {
        const size_t i = after(x);
        if (i == 0) return keys_.front().value;
        if (i == keys_.size()) return keys_.back().value;
        const Key &a = keys_[i - 1], &b = keys_[i];
        const double t = (x - a.x) / (b.x - a.x);
        const double eased = a.value + (b.value - a.value) * t * t * (3 - 2 * t);
        if (slopes_.empty()) return eased;
        return eased + (b.x - a.x) * t * (1 - t) * (slopes_[i - 1] * (1 - t) - slopes_[i] * t);
    }
    double first() const { return keys_.front().x; }
    double last() const { return keys_.back().x; }
    // Area under the curve from the first key to x.
    double sum(double x) const {
        const size_t i = after(x);
        if (i == 0) return keys_.front().value * (x - keys_.front().x);
        const Key& a = keys_[i - 1];
        const double before = sums_.empty() ? 0 : sums_[i - 1];
        if (i == keys_.size()) return before + a.value * (x - a.x);
        const double w = keys_[i].x - a.x, t = (x - a.x) / w;
        const double eased = before + w * (a.value * t + (keys_[i].value - a.value) * t * t * t * (1 - t / 2));
        if (slopes_.empty()) return eased;
        const double c = t * t * t * t / 4, at = t * t / 2 - 2 * t * t * t / 3 + c, end = t * t * t / 3 - c;
        return eased + w * w * (slopes_[i - 1] * at - slopes_[i] * end);
    }
    const std::vector<Key>& keys() const { return keys_; }
    bool flows() const { return !slopes_.empty(); }  // made by `through`

private:
    std::vector<Key> keys_;
    std::vector<double> sums_, slopes_;
    size_t after(double x) const {
        size_t i = 0, n = keys_.size();
        while (n) { const size_t half = n / 2; if (keys_[i + half].x <= x) { i += half + 1; n -= half + 1; } else n = half; }
        return i;
    }
};

// How a box or a rail goes that isn't straight. All by the metres down the hill from its near end. Nothing steers a board on metal, so where it bends it
// leans into the bend, as a track does, by as much as carries a rider round at `speed`. `dish` makes it a little hollow, which keeps one in who is somewhat
// faster or slower.
struct MetalLine {
    Curve off, up, lean;   // m to the right of where it starts, m over the snow, and how steeply it leans (its tangent, up to the right)
    Curve dish;
    double half = 1;
    double stretch(double u) const { const double t = off(u + 0.05) - off(u - 0.05); return std::sqrt(1 + 100 * t * t); }
};

// A shape standing on the hill, over the rectangle x0..x1, y0..y1.
struct Feature {
    enum Kind { Ramp, Lead, Box, Rock, Trunk, Rail, Boulder, Fallen } kind;  // Scenery.h draws trunks and boulders. Fallen is the crown of a tree that folds
    double x0, x1, y0, y1;
    double height;  // at its highest, above the hill
    Surface surface;
    double bar = 0;  // of a rail, how wide the metal is. The rest of its width is the board lying across it, half on each side
    int snap = -1;   // of a tree that folds and its crown, which of Layout::snaps
    bool young = false;  // of a tree: a sapling, as they stand along the edges of a run
    bool drawn = true;   // or something else is there to be seen, see Sight
    bool grown = false;  // of a tree: an old fir, half as tall again as the others, to be seen from far off
    std::shared_ptr<const MetalLine> bend;  // of a box or a rail that is not straight, or not as high all along
    std::shared_ptr<const Curve> roof;      // of snow on a roof, and of the kicker up to it: how high it lies at x, whatever the hill does under it
    // Of the board lying on it, from its middle: to an edge, to the end of the base, and to about where the feet stand.
    static constexpr double baseHalf = 0.13, baseReach = 0.7, feetReach = 0.26;
    double metalHalf() const { return bend ? bend->half : kind == Rail ? bar / 2 : (y1 - y0) / 2; }
    // Of a box or a rail at x: its middle, half its width as it is cut by a line across the hill, and how high the metal is over the hill at y (past its
    // edges as high as at the edge).
    double middle(double x) const { return (y0 + y1) / 2 + (bend ? bend->off(x - x0) : 0); }
    double halfAt(double x) const { return bend ? bend->half * bend->stretch(x - x0) : metalHalf(); }
    double metalTop(double x, double y) const {
        if (!bend) return height;
        const double u = x - x0, h = bend->half, v = std::max(-h, std::min(h, (y - middle(x)) / bend->stretch(u)));
        return bend->up(u) + bend->lean(u) * v + bend->dish(u) * v * v;
    }
    bool covers(double x, double y) const { return !bend || std::fabs(y - middle(x)) <= halfAt(x) + (kind == Rail ? baseHalf : 0); }
    bool hollow() const { return kind == Box && bend && bend->dish((x1 - x0) / 2) > 0; }  // as all boxes are that swing from side to side
    bool ridden() const { return kind == Ramp || kind == Lead || kind == Box || kind == Rail; }  // rather than something to stay clear of
};

// A way laid out as one drives it: how far along it, m, and which way it goes from there, in degrees off straight down the hill,
// above 0 to the right. `line` is then for Layout::wander. Turns are eased, each over `bend` m around its key, so a short one is tight.
// Real roads up a mountain go 60 to 75 degrees off, and that is about as far as a level can.
struct Road {
    struct Leg { double from, heading, bend = 40, ramp = 0; };  // `ramp`: the share of the bend in which it tightens and lets go again, and between those it's as tight all along. 0 is one soft swing
    Curve line;
    explicit Road(const std::vector<Leg>& legs, double end, double y0 = 0) {
        double x = 0, y = y0, last = -1;
        std::vector<Curve::Key> keys;
        for (int s = 0; s <= int(end); ++s) {
            const double way = heading(legs, s + 0.5) / 57.29578;
            double over = 11;
            for (const Leg& l : legs) if (l.ramp > 0 && l.ramp < 0.2 && std::fabs(s - l.from) <= l.bend / 2) over = 6;
            over_.push_back(over);
            at_.push_back({x, y});
            heads_.push_back(heading(legs, s) / 57.29578);
            if (x > last + 0.8) { keys.push_back({x, y}); last = x; }
            x += std::cos(way);
            y += std::sin(way);
        }
        line = Curve::through(keys);
    }
    double x(double along) const { return at_[index(along)].x; }
    double y(double along) const { return at_[index(along)].value; }
    double heads(double along) const { return heads_[index(along)]; }  // rad
    double over(double along) const { return over_[index(along)]; }  // m before and after a bend in which its wall comes up and goes down. Short where the bend itself tightens at once, so that one wall ends where the next begins
    double length() const { return double(at_.size()) - 1; }
    double drop() const { return at_.back().x; }  // m down the hill
private:
    std::vector<Curve::Key> at_;
    std::vector<double> heads_, over_;
    size_t index(double along) const { return size_t(std::max(0.0, std::min(double(at_.size()) - 1, along + 0.5))); }
    static double heading(const std::vector<Leg>& legs, double s) {
        double h = legs[0].heading;
        for (size_t i = 1; i < legs.size(); ++i) {
            const double t = std::max(0.0, std::min(1.0, (s - legs[i].from) / legs[i].bend + 0.5));
            const double a = legs[i].ramp, k = 2 * a * (1 - a);
            h += (legs[i].heading - legs[i - 1].heading) * (a <= 0 ? t * t * (3 - 2 * t) : t < a ? t * t / k : t > 1 - a ? 1 - (1 - t) * (1 - t) / k : (t - a / 2) / (1 - a));
        }
        return h;
    }
};

// Evenly spaced bumps right across the line, starting and ending level. Where the run goes across the hill they turn with it by `yaw`
// (rad, dy/dx is its tangent) round their start at x0, y, and reach `half` m to each side. With `half` 0 they go right across the hill.
struct Rollers {
    double x0; int count; double spacing, height;
    double yaw = 0, y = 0, half = 0;
    double length() const { return count * spacing; }
    double at(double x, double py) const {
        const double c = std::cos(yaw), s = std::sin(yaw), u = half > 0 ? (x - x0) * c + (py - y) * s : x - x0;
        if (u <= 0 || u >= length()) return 0;
        const double out = half > 0 ? std::max(0.0, std::min(1.0, (std::fabs((py - y) * c - (x - x0) * s) - half) / 6)) : 0;
        return height * (1 - std::cos(u * 2 * 3.14159265358979 / spacing)) / 2 * (1 - out * out * (3 - 2 * out));
    }
};
// A stretch of different snow with soft edges. Later ones lie on top of earlier ones.
// With `stays` it lies on steep ground too, where loose snow would have slid off: what the wind keeps bringing over a cliff.
// With `bends` y is measured from the middle of the run, and the patch swings with it.
struct Patch { double x0, x1, y0, y1; Surface surface; double amount = 1, blend = 8; bool stays = false, bends = false; };
// A tilt across the hill round one spot: snow heaped (height above 0) or scooped (below).
struct Mound {
    double x, y, length, width, height;
    double at(double px, double py) const {
        if (std::fabs(px - x) >= length) return 0;
        const double u = (px - x) / length, v = (py - y) / width, away = u * u + v * v;
        return away < 1 ? height * (1 - away) * (1 - away) : 0;
    }
};
// A tree that shakes as the rider comes, then folds at the trunk and lies across the way (Snaps.h). The crown is about 7 m long.
struct Snap {
    double x, y;
    double side = 1;       // the way it falls: 1 to the right as the hill is ridden, -1 to the left
    double shake = 0.9;    // s that it shakes before
    double folds = 0.30;   // s that it takes to go down. 0 for one that never does and only stands in the way
    double high = 2.2;     // m from the snow to where the trunk gives way
};
// A field of moguls: rounded bumps in rows, each row set between those above it, with the way down winding between them.
// `across` is from one bump to the next in its row, `along` to the next one straight below it, which is two rows down. `height` is
// from trough to top. The troughs are scraped firm, and `powder` is how deep the snow lies that nobody has scraped off the tops.
// `lane` is half the width of a strip without bumps that everybody has scraped, or 0. It snakes through the field, `swing` to either side
// of the field's middle and once from side to side and back in `wave`, all m.
struct Moguls {
    double x0, x1, y0, y1, along = 8, across = 4.4, height = 0.45, powder = 0, lane = 0, swing = 0, wave = 80;
    double middle(double x) const { return (y0 + y1) / 2 + swing * std::sin(2 * 3.14159265358979 * (x - x0) / wave); }  // of the lane
};
// A powder pillow: a boulder that stands out of a steep hill, with far more snow on it than lies around. Its top is a deck, a good
// deal flatter than the hill, that ends in a round brow and drops off. `snow` is how deep the powder on it is, m: that is all that
// makes it ride as it does. Too deep to keep the nose up without leaning right back, and over in about a second.
// Those that overlap grow together, and one below another's brow is what its rider lands on. `y` is from the start, as for a Mound.
struct Pillow {
    double x, y;                 // the middle of its brow
    double high = 1.9;           // from the brow down to the hill
    double length = 5.5, half = 2.8;  // from where it leaves the hill to the brow, and half the width of its top
    double snow = 1.1;
    double luck = 0;             // no two are the same shape
    double face() const { return 0.62 * high; }  // how far the front reaches down the hill
    double side() const { return 0.5 + 0.9 * high; }
    double brow(double v) const { const double t = v / (half + side()); return x - 0.36 * length * t * t + 0.28 * std::sin(1.1 * v + luck) + 0.12 * std::sin(2.3 * v + 2 * luck); }
    double at(double px, double py) const {
        const double v = py - y, out = std::fabs(v) - half, end = brow(v), off = px - end, back = x - 1.15 * length;
        if (px <= back || off >= face() || out >= side()) return 0;
        const double t = (px - back) / (end - back), up = off > 0 ? 1 - ease(off / face()) : t < 0.2 ? t * t / 0.28 : t < 0.6 ? (0.4 * t - 0.04) / 0.28 : 1 - (1 - t) * (1 - t) / 0.56;
        const double r = std::fabs(v) / (half + side());  // heaped round from side to side, too
        return high * up * (1 - r * r * r) * ease((1 - r) / 0.4);
    }
    // How far under its brow a spot of its front is, 0 to 1.
    double hangs(double px, double py) const {
        const double v = py - y, off = (px - brow(v)) / face();
        return ease(off / 0.45) * (1 - ease((off - 0.85) / 0.35)) * (1 - ease((std::fabs(v) - half) / (0.8 * side())));
    }
    // The snow of all of them at one spot, m over the hill, and how deep it is there to sink into.
    struct Lies { double up = 0, snow = 0; };
    static Lies all(const std::vector<Pillow>& pillows, double x, double y) {
        Lies l;
        for (const Pillow& p : pillows) {
            if (x < p.x - 2 * p.length || x > p.x + p.face() + 0.5) continue;
            const double z = p.at(x, y), soft = p.snow * ease(z / (0.35 * p.high)), k = std::max(0.0, 0.5 - std::fabs(z - l.up)) / 0.5;
            if (z <= 0) continue;
            l.up = std::max(l.up, z) + (l.up > 0 ? 0.125 * k * k * std::min(1.0, 4 * std::min(l.up, z)) : 0);  // without a crease between two
            l.snow = std::max(l.snow, soft);
        }
        return l;
    }

private:
    static double ease(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
};
// A spine: one rib of deep snow down a steep face. It comes up out of the slope, is narrow at first and broader lower down, and
// sinks back into it. Its two sides may be of different width, so that one is steeper. Where two meet they grow together, so
// one that starts on another's crest and leans away splits it. A short one is a lump, as over a rock that is snowed in.
// `y` is from Layout::route, and above 0 is to the rider's right.
struct Rib {
    double x0, x1, y0;                  // where it starts and where it has gone again, and its crest at the start, m
    double height = 2, left = 8, right = 8;  // m from crest to foot
    double lean = 0, bow = 0, luck = 0; // how far aside it goes for each metre down, how far it winds, m, and a number that makes it another one
    static constexpr double sharp = 0.28, hollow = 0.45;  // shares of a side that are rounded over the crest and into the foot. Between them it is even
    double crest(double x) const { return y0 + lean * (x - x0) + bow * (std::sin((x - x0) / 44 + luck) - std::sin(luck)); }
    // How tall the crest stands at x.
    double tall(double x) const {
        if (x <= x0 || x >= x1) return 0;
        const double length = x1 - x0;
        const double uneven = 1 + 0.16 * std::sin(x / 27 + 3 * luck) + 0.07 * std::sin(x / 9.5 + 5 * luck) + 0.03 * std::sin(x / 3.1 + luck);
        return height * ease((x - x0) / std::min(38.0, 0.4 * length)) * ease((x1 - x) / std::min(130.0, 0.65 * length)) * (length < 40 ? 1 : uneven);
    }
    double at(double x, double y) const {
        if (x <= x0 || x >= x1) return 0;
        const double off = y - crest(x), wide = (off > 0 ? right : left) * (0.65 + 0.7 * ease((x - x0) / (0.8 * (x1 - x0)))), d = std::fabs(off) / wide;
        if (d >= 1) return 0;
        const double fell = (d < sharp ? d * d / (2 * sharp) : d < 1 - hollow ? d - sharp / 2 : 1 - (sharp + hollow) / 2 - (1 - d) * (1 - d) / (2 * hollow)) / (1 - (sharp + hollow) / 2);
        return tall(x) * (1 - fell);
    }
    // The snow of all of them at one spot, m over the slope.
    static double all(const std::vector<Rib>& ribs, double x, double y) {
        double up = 0;
        for (const Rib& r : ribs) if (const double h = r.at(x, y); h > 0) {
            const double k = std::min(0.5, std::min(up, h)), apart = std::fabs(up - h);  // the crease between two is filled in
            up = std::max(up, h) + (apart < k ? (k - apart) * (k - apart) / (4 * k) : 0);
        }
        return up;
    }
private:
    static double ease(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
};
// A band of rock across part of a run: over `run` metres the snow comes out level, then drops off a face `height` high.
// It gets lower toward both ends, where a rider can go round it.
struct Ledge {
    double x, y0, y1, height, run = 14;
    double ends = 3.5;   // m that it takes to come down to nothing at each end
    bool crag = false;   // a tall one: broken rock in layers with a roll of blown snow over its edge, as Scenery::buildCliffs draws it, and not a row of boulders
    double left = 0;     // the same as `ends` for the left end alone, where it is above 0
    double turns = 0;    // how far up the hill the edge swings back at the right end, m, so that the rock goes round the corner
    double spill = 0;    // above 0 there is no rock in it, but snow that takes this many metres to come down. With a height below 0 it is dug out instead: a chute between two cliffs
    // A little kicker on its edge, as a few amateurs make one with a shovel: a heap of snow patted down, not quite even and not quite straight, and a hole on
    // either side of it where the snow came from. So high at its lip, m, above 0 if there is one, and its middle at `kickAt`.
    double kick = 0, kickAt = 0;
    static constexpr double kickLong = 2.4, kickHalf = 1.15;
    double wedge(double past, double y) const {  // `past` the lip, which is where it ends too
        const double b = y - kickAt - 0.12 * std::sin(1.7 * past), side = std::fabs(b);
        if (kick <= 0 || past < -kickLong - 0.9 || side > 3.2) return 0;
        const auto soft = [](double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); };
        const double u = std::max(0.0, 1 + std::min(0.0, past) / kickLong), cut = 1 - soft((side - kickHalf) / 0.45);
        const double heap = kick * u * u * cut * (1 + 0.07 * std::sin(2.9 * b + 0.8) + 0.05 * b);  // a little taller at one side
        const double c = (side - 2.25) / 0.8, d = (past + (b < 0 ? 1.5 : 1.9)) / 1.0, r = c * c + d * d;
        return heap - (past < 0 && r < 1 ? 0.5 * kick * (1 - r) * (1 - r) : 0);
    }
    double middle() const { return left > 0 ? (y0 + left + y1 - ends) / 2 : (y0 + y1) / 2; }  // of the part that is as tall as it gets
    double half() const { return y1 - middle(); }
    double face() const { return spill > 0 ? spill : 0.35 + 0.22 * height; }  // how far the face reaches down the hill
    double lip(double y) const { return x + 0.9 * std::sin(0.45 * y + x) + 0.35 * std::sin(1.3 * y + 2 * x) - swings(y); }
    double swings(double y) const { const double t = turns > 0 ? std::max(0.0, std::min(1.0, 1 - (y1 - y) / (0.35 * (y1 - y0)))) : 0; return turns * t * t; }
    double tall(double y) const {  // the face at y
        const double in = std::min((y - y0) / (left > 0 ? left : ends), (y1 - y) / ends), t = std::max(0.0, std::min(1.0, in));
        return height * t * t * (3 - 2 * t);
    }
};
// A tabletop jump built into the hill: a curved run up from x0 to the lip, a flat deck, then a
// landing that falls away from the knuckle to the foot, where it is the hill again.
// `right` above 0 is how far its right side takes to come down, where `side` is then only the left one. A long side is a landing: a hip.
struct Table { double x0, lip, knuckle, foot, y, half, height, side = 6, right = 0; };
// A jump with a downhill landing, for a run that flows: see Rise.h. It is part of the hill, `half` its width at the lip. The landing is wider.
// Where the run goes across the hill it turns with it by `yaw` (rad) round the middle of its lip.
struct FlowJump {
    double lip, y, half; Rise shape; double side = 3, yaw = 0;
    double past(double x, double py) const { return (x - lip) * std::cos(yaw) + (py - y) * std::sin(yaw); }  // m beyond the lip
    double off(double x, double py) const { return (py - y) * std::cos(yaw) - (x - lip) * std::sin(yaw); }   // m to the right of its middle
};
// A pipe standing on the hill: a floor, walls that curve up as arcs of a circle until they are `steep`
// (rad), and a deck along the top of each. The walls grow out of the snow over the first `grow` metres
// and go back into it over the last `sink`: too short, and they drop away under whoever is on them.
struct Pipe { double x0, x1, y, floor, radius, steep, grow = 25, sink = 25, deck = 6; };
// A curved wall of snow running down the hill, `steep` (rad) at its lip. With one face it is a quarter pipe: ride up it, turn, and come
// down again. With two it is a spine jump: ride up one face, fly over the top and land on the other. It bends with a winding run.
struct Quarter {
    double x0, x1, y;                 // where it starts and has gone again, and its lip (or its crest) halfway, from Layout::route
    int faces = 0;                    // the side of the lip that is ridden: -1 the left one, 1 the right one, 0 both
    double height = 2.4, steep = 1.0; // of the face
    double deck = 3, back = 9;        // how wide it is on top, and how far it takes to come down behind
    double lean = 0;                  // how far aside it goes for each metre down
    double grow = 14, sink = 16;      // m it takes to rise and to end
    double at(double x, double v) const {
        if (x <= x0 || x >= x1) return 0;
        const double turned = steep * ease((x - x0) / grow) * ease((x1 - x) / sink), radius = height / (1 - std::cos(steep));
        const double top = radius * (1 - std::cos(turned)), wide = radius * std::sin(turned);
        const double off = (v - y - lean * (x - (x0 + x1) / 2)) / std::sqrt(1 + lean * lean);
        const double down = faces ? off * faces : std::fabs(off) - deck / 2;  // m down the face from its lip
        if (down < 0) return faces ? top * (1 - ease((-down - deck) / back)) : top;
        return down < wide ? radius - std::sqrt(radius * radius - (wide - down) * (wide - down)) : 0;
    }
private:
    static double ease(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
};
// Something to tell the rider when they pass x.
// `steer` takes the place of a hint about edges for a player whose edges look after themselves (Helper.h).
struct Section { double x; const char* name; const char* hint; const char* steer = nullptr; };
// Dynamite in the snow, which goes off when a rider comes near; see Blasts.h. It leaves a crater `radius` wide from the
// middle to the rim and about `depth` deep. With `through` above 0 it stands against a wall of snow instead and blows a
// hole in that, twice `radius` wide, whose far end is at x = through. The ground there is what `heaped` left out.
struct Charge {
    double x, y, radius, depth = 0.9, through = 0;
    bool hangs = false;           // no dynamite: the snow goes up by itself and stops in midair until the rider has gone through, see Blasts.h
    double ramp = 0;              // of what it throws up, a wave this high stands before the crater, m, to be ridden up and over it
    double lid = 0;               // no dynamite either: snow over the way into a `Cavern`, whole until it falls in. How far it reaches
    double across = 1;            // how many times as wide as it is long. One that spans the run is a gap to be flown
    double pit = 0;               // m that its middle goes down further, straight, so that nobody comes out again: see Gone.h
    static constexpr double runUp = 8;  // m that such a wave takes to rise
    double reach() const { return lid > 0 ? lid : through > 0 ? 13.013 : ramp > 0 ? std::max(1.8 * radius * across, radius + runUp + 1.007) : 1.8 * radius * across; }  // it changes nothing further off, sideways or lengthways
    bool covers(double px, double py) const { return std::fabs(px - x) < reach() && std::fabs(py - y) < reach(); }
};
// A way under the hill, as wide as the run is there. Its floor goes down from x0 and is `deep` below the hill at `full`, a roof lies over it from
// `mouth` to x1, and by x2 it has come back up in a cut. The hill itself is that floor. The roof, with the hill's snow on it, is only drawn
// (Scenery.h), but can be ridden (Course::onRoof). The way in is under the `lid` of a charge until that falls in.
struct Cavern {
    double x0 = 0, full = 0, x1 = 0, x2 = 0;
    double deep = 7, wall = 2.6, thick = 1.3;  // m that its sides take, and of the roof in the middle
    bool any() const { return x2 > x0; }
    double mouth() const { return full - 3; }
    bool roofed(double x) const { return any() && x > mouth() && x < x1; }
    double down(double x) const { return x <= x0 || x >= x2 ? 0 : deep * ease((x - x0) / (full - x0)) * (1 - ease((x - x1) / (x2 - x1))); }
    // `out` m past the side of the run, on the left or the right. No wall of it is straight.
    double at(double x, double out, int hand) const {
        const double d = down(x);
        if (d <= 0) return 0;
        const double t = (out + 0.4 * std::sin(0.83 * x + 2 * hand) + 0.25 * std::sin(2.1 * x + hand)) / wall;
        return t <= 0 ? d : d * (1 - ease(t));
    }
private:
    static double ease(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
};
// A black line painted on the snow through these places, m, as the crews of real courses do with dye, so that a lip, the edge of a bank or the side
// of a run can be read on white. It is only drawn. Nobody feels it.
struct Dye { std::vector<Vec3> through; double wide = 0.3, clear = 0; bool flick = false; };  // flick: a quick stroke, which runs out to a point at both ends

// A thin pole in the snow, which riders pass straight through. Josh wants none of them (2026-12-30): paint a line instead.
struct Pole { double x, y; enum Kind { Edge, Finish } kind = Edge; };

// A path of snow through space, for what a hill can't be: it may hang in the air, cross over itself, lean past
// vertical or close into a tunnel. See Paths.h. Everything below changes along the path, in metres from its start,
// and angles are in degrees. The turn, pitch and roll are the way it points there, not how fast that changes, so a
// loop is a pitch that eases from 10 to -350.
struct Path {
    Vec3 from;                    // the middle of its floor at the start, z over the hill there
    double length;
    Curve turn{0.0};              // from straight down the hill to the right
    Curve pitch{8.0};             // positive is downhill
    Curve roll{0.0};              // positive falls away to the right
    Curve drift{0.0};             // sideways out of the line that turn and pitch give, for a loop to miss itself
    // Across it: a flat floor, then walls that curve up. At 90 a wall is vertical, and with 180 on both sides
    // it is a tunnel.
    Curve flat{4.0};              // half of the floor's width, m
    Curve radius{4.0};            // of the walls, m
    Curve left{0.0}, right{0.0};  // how far round each wall goes
    Curve ice{0.0};               // 0 to 1
    // Between these it passes through its own snow, which a loop in one plane has to. Whoever rides one part of it
    // there does not meet the other.
    double loopFrom = 0, loopTo = 0;
    double gateIn = 0, gateOut = 0;  // the two places on it that are the same spot, on the way up and on the way down
    Surface snow = surfaces::groomed;
};

// One slow move of the land from one lasting shape to the next; see Fold.h. It begins when the rider passes `from` and
// has settled when they reach `to`. The angles say how the land then lies at every metre down the hill, on top of its
// own pitch and on top of what earlier moves have made of it. They stay, and are ridden, so make them something a person
// can ride, and have them start from nothing after `to`: nobody has the snow moved from under them.
struct Fold {
    double from, to;
    Curve turn{0.0};              // which way it goes, degrees. More than 360 winds it round over itself
    Curve rise{0.0};              // degrees of climb
    Curve bank{0.0};              // positive falls away to the right
    // How far down the hill the bank comes from, m. At 0 it grows in place, and then all the land beyond it lies tilted while it does,
    // seen on edge, ending in a straight line against the sky. One that goes whole turns round can come up the hill instead.
    double comes = 0;
    Curve curl{0.0};              // rolls the land up from its sides, degrees. 360 closes it to a tube
    // Its curl is no part of the ride and goes by time instead: a mission moves Folding::shut down the hill, and behind that the sides have met.
    // Ahead of it they stand open, the further the more. Nobody feels it but by being caught there (Missions::zip).
    bool zips = false;
    Curve view{0.0};              // how many degrees higher the picture reaches for a rider at x, to take in what hangs overhead
    // Once this has settled, the painted sky turns so that the land stands upright in it where the last fold leaves it. Only where land hides all of it.
    bool rights = false;
    // Whether down is still toward the ground far below. If not, it is toward the snow, as if the whole world had turned: then
    // a slope that stands on end or hangs upside down rides like any other. Curls are always felt.
    bool heavy = false;
};

// Land that folds back over itself can't stay as it is: the run would sooner or later meet the land it came from. So once the rider is at `from`,
// all of it above `before` goes straight on up behind them, as if it had never bent. It happens at once, so only where none of it is in sight:
// inside a fold, for what lies before the fold, or after half a turn of `bank`, which puts the old land under the rider's own.
struct Straight { double from, before; };

// Snow that rises ahead of the rider and stays: one side of the run, so that it leans, or a wave to be pumped or flown off. It begins as the
// rider passes `from` and is still by `to`, before anybody is on it. What is ridden is the hill as it ends up, and until then it is drawn
// lower than it is (Fold.h), so other riders, tracks and trees need to know nothing. No two may lie at the same place.
struct Heave {
    double from, to;
    Curve up{0.0};                // m, across the whole run
    Curve lean{0.0};              // degrees, positive falls away to the right. The low side stays where it was and the other comes up
    // How far down the hill it comes from, m. Until it is still it is seen that much further down, rolling up toward the rider. At 0 it rises in place.
    double comes = 0;
    // One side of the run curls up into a wall: a quarter pipe from the floor of the run, ending in a face that all but stands on end.
    // 1 is the whole of it on the right, -1 on the left, and between them it is as much lower.
    Curve wall{0.0};
    // `up` has an edge, as a kicker's lip, and until it is all there it is drawn from a profile of its own (Folding::Strip), in `cuts` even steps. For
    // what is short, some 50 m at most. It reaches `half` m to each side of the line instead of Layout::heaveHalf, and comes down over `soft` m.
    bool sharp = false;
    double half = 6, soft = 2.5;
    static constexpr int cuts = 27;
    double across(double off) const { const double t = std::max(0.0, std::min(1.0, (std::fabs(off) - half) / soft)); return 1 - t * t * (3 - 2 * t); }
    static constexpr double side = 14;  // m

    // The shape of the wall, by how far to its side of the line somebody is and Layout::heaveHalf, where its lip stands.
    static constexpr double wallSteep = 3.0777, wallFace = 1.6, wallDeck = 4, wallBack = 24;  // 72 degrees, how wide the straight face is (narrower, and the ground's mesh draws teeth where the run winds), how wide its top is, and what the hill takes behind it to come down
    static double wallArc(double half) { return std::min(8.0, 0.5 * half); }                   // how far across the curve goes
    static double wallFoot(double half) { return half - wallFace - wallArc(half); }
    static double wallTop(double half) { return 0.72654 * wallArc(half) + wallSteep * wallFace; }
    static double wallAt(double out, double half) {
        const double arc = wallArc(half), radius = arc * 1.05146, u = out - wallFoot(half);
        if (u <= 0) return 0;
        if (u < arc) return radius - std::sqrt(radius * radius - u * u);
        if (u < arc + wallFace) return 0.72654 * arc + (u - arc) * wallSteep;
        const double t = std::max(0.0, std::min(1.0, (u - arc - wallFace - wallDeck) / wallBack));
        return wallTop(half) * (1 - t * t * (3 - 2 * t));
    }
};

// Another way down beside the line: it leaves the line somewhere, runs on its own through the woods and comes back.
// No trees stand on it. Coming upon one for the first time shows its name.
struct Way {
    const char* key;              // never changes, for saved progress
    const char* name;
    const char* hint;
    double x0, x1;                // where it parts from the line, and where it is back
    Curve line;                   // its middle, across the hill
    Curve half;                   // half its width
    Surface snow = surfaces::groomed;
    bool carved = false;          // dug as a tree run, see TreeRun.h
    double kicker = 0;            // where that ends in a small kicker, or 0
    bool sign = true;             // a signpost where it parts. Without one it is for the rider to notice
    std::vector<Piece> pieces = {};  // what goes up and down along a carved one, see TreeRun.h
};

// An open edge beside the line: from `off` metres past the side of the run the land lies `deep` lower, down a face of rock. It
// begins at x0 and is all there from `full` until `last`. By x1 what lies below has come back up to the run.
struct Brink {
    double x0, full, last, x1;
    int side;                     // -1 is the left, 1 the right
    double off, deep;
    double face = 5;              // m that the drop takes, across the hill. A wide one is no cliff but a slope to ride
    bool lost = false;            // nobody comes back from down there: whoever goes over is put back on the run, see Lost.h
    bool cliff() const { return face < 10 || deep > 1.5 * face; }
    // Where the low side climbs back up, the face runs out into a slope that leans away from it. Whoever turns toward the run too soon slides on along it, and isn't held against a wall.
    double faceAt(double x) const {
        const double t = std::max(0.0, std::min(1.0, 2.5 * (x - last) / (x1 - last)));
        return cliff() && !lost ? face + 26 * t * t * (3 - 2 * t) : face;
    }
    double share(double x) const {
        const auto ease = [](double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); };
        return x <= x0 || x >= x1 ? 0 : ease((x - x0) / (full - x0)) * (1 - ease((x - last) / (x1 - last)));
    }
};

// A cut right across the run, over which a jump goes: from the lip at x it is `gap` m to the far side, between walls of rock. Whoever
// ends up in it is lost, as over a cliff. It closes `past` m beyond the right or left side of the run, where that isn't a cliff.
struct Notch {
    double x, gap, deep = 14, past = 22;
    double less = 0;    // m that the gap is shorter by at one side of the run, so that there is a side to choose. `gap` is its longest
    int side = -1;      // -1 left, 1 right
    double bridge = 0, broad = 0;  // a bridge of snow over it: how far right of the middle of the run, and half its width, or 0 without one
    double mid = 0;     // the middle of the run there, which the sides are counted from
    static constexpr double wall = 0.5;  // m that each side of it takes
    // Neither side is quite straight.
    double from(double y) const { return x + 0.35 + 0.12 * std::sin(1.1 * y + x); }
    double to(double y) const { return x + 0.35 + gap - (less > 0 ? less * std::max(0.0, std::min(1.0, 0.5 + side * (y - mid) / 12)) : 0) + 0.22 * std::sin(0.8 * y + 2 * x) + 0.1 * std::sin(2.3 * y); }
};

// A crack in the snow of a steep face, as they open where all of it creeps down over smooth rock: a mouth across the hill, widest in its middle, between walls
// of rock. It takes only a part of the run, so there is a way past it, and whoever ends up in it is lost, as in a Notch.
struct Crack {
    double x, off, half;              // its upper edge, how far right of the line its middle is, and how far it reaches to each side of that, m
    double gap = 6, lean = 0;         // m down the hill where it is widest, and how much further down its right end lies than its middle
    double deep = 14, lip = 0.9;      // how far down it goes, and how high its lower edge stands up
    static constexpr double wall = 0.5;
    // `across` is m right of its middle. Where the edges are there, or nothing at its ends.
    double from(double across) const { return x + lean * across / half + 0.25 * gap * (1 - open(across)) + 0.25 * std::sin(0.9 * across + x); }
    double to(double across) const { return from(across) + gap * open(across) + 0.3 * std::sin(0.7 * across + 2 * x) * open(across); }
    double open(double across) const { const double u = across / half; return u * u >= 1 ? 0 : std::pow(1 - u * u, 0.4); }
};

// A track in the snow from before anybody came down today. It keeps `off` metres to the right of the middle of the run, whose bends it
// follows. A mission lays them (Missions.h), and one can ask the player to stay with them (Following.h).
struct Trace {
    Curve off;
    double x0, x1;                    // where it comes in, and where it ends
    bool skis = false;                // two narrow lines instead of a board's one
    bool glows = false;               // beads of light lie in it (TraceLights in TreeLights.h)
};

// Something to look at on the way down, beside the run, over it or far out in the air. Scenery.h has their shapes.
struct Sight {
    enum Kind { Balloon, Glider, Icefall, Gondola, Mine, Trestle, Arch, Elk, Wheel, Bent, OldTree, Lot, Gun, Buoy, Lighthouse, Boards, Sled, Lamp, Signal, Cab, House, Goat, BlackIce, Cottage, Snowman, Feather, Judges, Crowd, StartArch, KindCount } kind;  // Bent is two birches bowed over the way by snow, OldTree one that people have hung things on, Lot a plowed lot full of cars beside the road
    double x, off;                    // where it stands, and how far to the right of the line, m
    double yaw = 0, scale = 1;        // as shapes are drawn it looks down the hill. rad, toward the right
    double up = 0;                    // over the snow, for what flies
    double tilt = 0;
    double room() const {             // kept free of trees around it, m
        constexpr double all[] = {0, 0, 9, 3.5, 9, 7, 9, 3.5, 7, 4.5, 6, 25, 3, 1.5, 7, 3, 3, 1.5, 2, 3, 7, 0, 0, 7, 1.5, 0.8, 4, 3.5, 0};
        return all[kind] * scale;
    }
};

// A row of houses to ride over, their roofs deep in snow: from x0 to x1, its middle at y, and then a drift from the last of them down to the
// hill. The houses stand as deep in the snow as it takes. Course works it out, as the hill under it has to be known.
struct Roof {
    double x0, x1, y;
    double high, low;                 // over the hill where it begins and where the houses end, m
    double drift = 0;                 // how long the way down from it is. 0: it ends at a wall
    double run = 0, rise = 0, gap = 12;  // of the kicker in front of it, m, if any: how long, how high, and the air after it
    int faces = -1;                   // which side the doors are on, -1 the left
    double half = 4.3;
    double bridge = 0;                // with a wavy box of metal from it to the next one: how long, m
    static constexpr double house = 8, tall = 9.7;
};

// Somebody with a camera beside the run, who waits there for the player to come by. Photos.h says when they press the button and how they aim.
struct Photographer {
    double x, y;                      // where they stand, y as everything else of a layout
    std::vector<Vec3> shows;          // what has to be in the picture besides the rider: x, y, and m over the snow there
    double x0, x1, y0, y1;            // a rider in here is theirs to take
    double passes;                    // whoever goes by without a jump is taken at this x. Past x1 they aren't taken at all
    double shape = 0.8;               // of the picture, its width over its height
    enum Wants { Air, Carve, Trail } wants = Air;  // a jump, a turn at its hardest, or somebody coming past `passes` with their snow in the air behind them
    double high = 0;                  // the picture takes in at least this much of the hill from top to bottom, m
    // At a few jumps animals turn up more often than elsewhere, for a picture that feels lucky. Life.h sends them.
    double lucky = 0;                 // how often, 0 to 1
    double wildX = 0, wildY = 0;      // where birds sit then: beside the lip, on the side away from the camera
    double denX = 0, denY = 0;        // and a bear, near the landing but out of everybody's way. 0 for none
};

// What no planner drew: how the woods and the ground of a hill differ from the shapes its numbers give. The figures come from real
// runs, measured from the air and from laser scans of the ground; see "Runs like real ones" in the README.
struct Wild {
    double edge = 0;     // the woods stand back from the run by up to this much, m, here more and there less, on each side as it likes
    double across = 0;   // height of the low ribs and hollows that go down the hill and make it lean one way and then the other, m
    double along = 0;    // height of the swells that lie across it, m. Never straight across, nor evenly spaced
    double luck = 0;     // another number makes other ones
    bool clumps = true;  // a few trees together out on the run where it is wide. Not on a run ridden flat out
    double rolls = 0;    // how far the hill goes down in benches with a short, steeper drop after each, 0 to 1. From the board the snow then
                         // ends at a crest close ahead, and the rest of the run shows up again far below
};
// Trees left standing beside the run, with a way past them on the far side too: `length` m down the hill from x, `width` m at the widest.
struct Island { double x; int side; double length, width, gap = 9; };

struct Layout {
    double length = 400;          // the finish line
    double side = 45;             // how far out to each side the level goes
    double startY = 0;
    Curve pitch{8.0};             // steepness down the hill, degrees; negative is uphill
    Curve line{0.0};              // middle of the ridden line, across the hill
    Curve half{45.0};             // half the width of the ridden line
    // Across the line the snow is flat out to `flat`, curves up to `half` and rounds off into
    // a shoulder over the next `shoulder` metres or so. The bank is its slope at `half`, for each side.
    Curve flat{0.0}, bankLeft{0.0}, bankRight{0.0};
    Curve bowl{0.0};              // above 0 the bank is that many metres wide from its foot to its top, steeper all the way up like a berm, and the middle of the line keeps its height
    Curve wall{0.0};              // how far right of the line the banks have their middle, so the line can climb one
    double shoulder = 12;         // short makes a wall with a top, long makes a valley
    Curve heaped{0.0};            // snow heaped on the hill from side to side, m: walls and cliffs, which `pitch` can't make
    Curve tilt{0.0};              // slope across the whole hill, positive falls away to the right
    Curve route{0.0};             // where `wander` has taken everything, across the hill. Set by that alone
    Curve cut{0.0};               // how far the run is dug into the hillside it crosses, 0..1, so that it doesn't lean downhill
    Curve chop{0.0};              // height of small uneven bumps
    Curve woods{0.0};             // how thick trees stand outside the line, 0..1
    Curve glades{0.0};            // and inside it
    Curve rocks{0.0};             // low rocks inside it
    Curve carved{0.0};            // where a tree run is dug along the line, 0..1; see TreeRun.h
    double kicker = 0;            // where that run ends in a small kicker, or 0 if it does without
    std::vector<Piece> pieces;    // and what goes up and down along it
    unsigned seed = 11;
    double besides = 0;           // how much of the snow off the line and the ways is `beside` and not `snow`
    Surface beside = surfaces::powder;
    bool marked = false;          // a painted line down both sides of the run
    double startLine = 0;         // where the clock of a race starts, painted right across the run. Every Level::race needs one, a few metres below the start
    Surface snow = surfaces::groomed;
    std::vector<Rollers> rollers;
    std::vector<Patch> patches;
    std::vector<Mound> mounds;
    std::vector<Moguls> moguls;
    std::vector<Rib> ribs;
    std::vector<Pillow> pillows;
    std::vector<Ledge> ledges;
    std::vector<Table> tables;
    std::vector<FlowJump> jumps;      // for any run that isn't a park. The tables are for parks
    std::vector<Pipe> pipes;
    std::vector<Quarter> quarters;
    std::vector<std::vector<RiverNode>> rivers;  // frozen, and sunk into the hill: see River.h. `wander` leaves them where they are
    std::vector<Feature> features;
    std::vector<Section> sections;
    std::vector<Path> paths;
    std::vector<Charge> charges;  // no two may reach the same spot
    Cavern cavern;                // `wander` leaves it where it is: it goes where the run goes
    std::vector<Fold> folds;      // with any, the land goes on without an edge and bends. One after another
    std::vector<Straight> straight;  // in the order they are ridden
    std::vector<Heave> heaves;
    double seaFrom = 0, seaTo = 0;  // between them the near side of every wave is drawn with a wash, as a sea is painted, m down the hill
    double seaWash = 1;           // how strong that is, 0 to 1
    double shelf = 0;             // m beside the run over which ground that was levelled for it goes back to the hill as it was. 0 leaves it to the game: 14, or 30 with `trench`
    double trench = 0;            // 1 sinks the rivers into the run as it lies, level across, and not into the hill it is dug into. For a run laid out with `follow`
    double heaveHalf = 16;        // how far to each side of the line heaves reach, m. From there they come down to nothing over Heave::side
    std::vector<Snap> snaps;      // trees that fold in front of the rider
    std::vector<Pole> poles;      // none, please: use `dyes`
    std::vector<Dye> dyes;        // lines painted on the snow, see `paint`, `paintAcross` and `paintAlong`. `wander` takes them along
    std::vector<Brink> brinks;
    std::vector<Crack> cracks;    // like notches, each over a part of the run
    std::vector<Notch> notches;
    std::vector<Sight> sights;
    std::vector<Photographer> photographers;
    std::vector<Roof> roofs;      // in the order they are ridden
    Wild wild;
    std::vector<Island> islands;
    std::vector<Bit> bits;        // small things to ride over, see Bits.h. Most come from `breakUp`
    std::vector<Way> ways;        // a later one lies on top of an earlier one
    std::vector<Way> cuts;        // short ways out of a tree run to what lies beside it, see `cutBack`. Nobody has to find them
    struct Hut { double x = 0, y = 0, yaw = 0; } cabin;  // where one stands, y from the line, and the way its door looks: see Gem.h. None at x 0

    bool remote = false;          // deep in the woods: no lift, fence or string of lights beside it, and trees all the way

    bool treeless = false;        // above the tree line: the same, but nothing grows there
    bool laden = false;           // snow lies thick on its trees

    double overhead = 0;          // the lift starts up beside the finish as ever, but its top lies this far to the right of the start, m, so that it passes over the run. 0 is beside it. Its towers stand where nobody's line goes

    std::vector<Trace> traces;    // tracks from before anybody came down today
    std::vector<PlacedModel> models;   // pieces from 3D model files
    bool fatal = false;             // whoever falls into one of its `notches` starts again at the top (Gone.h)
    Curve thick{1.0};               // how many of the trees that Thicket.h adds to the woods it gets, 0..1
    struct Restart { double x, speed; };
    std::vector<Restart> restarts;  // where whoever goes over an edge starts again, m/s. The last one they came past counts. Without any, Lost.h picks a place
    double tread = 0;  // half the width of the packed floor of its tree runs, or 0 for the usual
    // Where the land bends, rolls and curls about, if that isn't the middle of the run. With a straight one the run can wind over land that folds.
    Curve spine{0.0};
    double middle(double x) const { return spine.keys().size() > 1 ? spine(x) : line(x); }

    // One side of the run comes up from x0 to x1, and the ground leans by `degrees`, down to the right if that is above 0. It takes `ease_` m
    // at each end to do so. `ahead` is how far before it the rider sets it off.
    void leans(double x0, double x1, double degrees, double ahead = 130, double ease_ = 26) {
        Heave h{x0 - ahead, x0 - 0.25 * ahead};
        h.lean = {{x0, 0}, {x0 + ease_, degrees}, {x1 - ease_, degrees}, {x1, 0}};
        heaves.push_back(h);
    }
    // One side of the run, 1 the right and -1 the left, curls up from x0 to x1 into a wall like a quarter pipe. `heaveHalf` is where its lip stands. The rest of the run stays
    // as it was, to ride on. This is what the ground does when the rider is meant to see that it did something; `leans` is hardly noticed.
    void walls(double x0, double x1, double which, double ahead = 130, double ease_ = 26) {
        Heave h{x0 - ahead, x0 - 0.25 * ahead};
        h.wall = {{x0, 0}, {x0 + ease_, which}, {x1 - ease_, which}, {x1, 0}};
        heaves.push_back(h);
    }
    // Waves rise across the run, each `long_` m from foot to foot and `high` m tall. Ridden fast, one throws a rider onto the far side of the next.
    void waves(double x0, int count, double long_, double high, double ahead = 130) {
        Heave h{x0 - ahead, x0 - 0.25 * ahead};
        std::vector<Curve::Key> keys{{x0, 0}};
        for (int i = 0; i < count; ++i) { keys.push_back({x0 + (i + 0.5) * long_, high}); keys.push_back({x0 + (i + 1) * long_, 0}); }
        h.up = keys;
        heaves.push_back(h);
    }
    // A kicker rises in the middle of the run and then what to land on, just in time for whoever keeps riding, and carries them over `gap` m. With
    // `hole` that is a cut right across, which nobody gets round. The lip stands `high` m over the hill after `run` m, the landing begins `lands` m over it
    // and takes `back` m to come down. `late`: the rider is this many metres from the foot of the kicker when it stands still. It takes `takes` m of
    // their way to rise, and the landing as long again. They are 2 `wide` m across, and the landing a little more.
    void carries(double lip, double high, double run, double gap, bool hole, double lands, double back, double wide = 9, double late = 9, double takes = 60) {
        const int n = Heave::cuts, front = hole ? 1 : 4;  // steps up to where the landing begins: all at once behind a hole, or else so that whoever comes up short rides over it
        const double foot = lip - run, landing = lip + 0.35 + gap, step = run / (n - 1), long_ = back / (n - front);
        std::vector<Curve::Key> kick, land;
        const double soft = 0.55 * run, slope = high / (run - soft / 2);  // curved at first and then straight, so that the lip throws
        for (int i = 0; i < n; ++i) { const double t = step * i; kick.push_back({foot + t, t < soft ? slope * t * t / (2 * soft) : slope * (t - soft / 2)}); }
        kick.push_back({lip + step, 0});
        for (int i = 0; i < front; ++i) land.push_back({landing - (front - i) * long_, lands * i / front});
        for (int i = 0; i <= n - front; ++i) { const double t = double(i) / (n - front), u = t < 0.15 ? 1 - t * t / 0.255 : t < 0.75 ? 0.9118 - (t - 0.15) * 1.1765 : 0.2059 * (1 - t) * (1 - t) / 0.0625; land.push_back({landing + back * t, lands * u}); }
        Heave k{foot - late - takes, foot - late}, d{foot - late - 0.6 * takes, foot - 0.2 * late};
        k.up = Curve::through(kick); d.up = Curve::through(land);
        k.sharp = d.sharp = true;
        k.half = wide; k.soft = 3; d.half = wide + 1.5; d.soft = 5;
        heaves.push_back(k); heaves.push_back(d);
        if (hole) notches.push_back({lip, gap});
    }
    // The same as waves, but with sharper crests, and they roll up the hill from further down, as a sea does. Far off they are seen at it, a
    // good deal taller than they will be to ride. Each is `tip` degrees lower on one side and the next on the other, so that no two crests run alike.
    void swell(double x0, int count, double long_, double high, double tip = 0) {
        std::vector<Curve::Key> up, lean;
        for (int i = 0; i <= 16 * count; ++i) {  // round at the foot and steeper toward the crest
            const double tall = i % 16 ? std::pow(0.5 - 0.5 * std::cos(i * 3.14159265 / 8), 1.6) : 0, at = tip * tall * (i / 16 % 2 ? -1 : 1);
            up.push_back({x0 + i * long_ / 16, high * tall - std::fabs(std::tan(at / 57.29578)) * heaveHalf});  // its middle stays as high
            lean.push_back({x0 + i * long_ / 16, at});
        }
        swells(x0, Curve::through(up), Curve::through(lean), 2.5 * long_);
    }
    // One that is given by its height and its lean, both 0 at x0 and before it.
    void swells(double x0, const Curve& up, const Curve& lean, double comes = 150) { heaves.push_back({x0 - 420, x0 - 45, up, lean, comes}); }
    // The world rolls right over about the way the rider goes, `turns` times, and down stays toward the snow all along.
    // It begins far enough ahead to be seen coming.
    void corkscrew(double x0, double x1, double turns = 1, double ahead = 330) {
        Fold f{x0 - ahead, x0 - 0.15 * ahead};
        f.bank = {{x0, 0}, {x1, 360 * turns}};
        if (turns == std::floor(turns)) f.comes = 1130 - ahead;  // from where land is lost in the distance, just past the last row in Fold.h
        folds.push_back(f);
    }

    // A way under the hill from x0, where the snow falls in, to x1, where it comes out again. Call it before `wander`.
    void hollow(double x0, double x1, double deep = 7) {
        cavern = {x0, x0 + 30, x1, x1 + 100, deep};
        Charge c{x0 + 17, line(x0 + 17), 13};
        c.lid = 20.013;
        charges.push_back(c);
    }

    // How far the woods stand back from the edge of the run, m. `hand` is -1 on the left and 1 on the right.
    double cove(double x, int hand) const {
        if (wild.edge <= 0) return 0;
        const double s = wild.luck + (hand > 0 ? 0.7 : 4.9);
        const double n = 0.58 * std::sin(x / 21 + s + 1.7 * std::sin(x / 58 + 2 * s)) + 0.28 * std::sin(x / 8.9 + 3 * s + std::sin(x / 27)) + 0.14 * std::sin(x / 3.7 + s);
        return wild.edge * std::pow(0.5 + 0.5 * n, 1.5);
    }
    // What an island makes of a spot `out` m past the edge of the run: 1 among its trees, -1 where the way past it is kept open, 0 elsewhere.
    int islandAt(double x, double out, int hand) const {
        for (const Island& i : islands) {
            const double u = (x - i.x) / i.length, open = (x - i.x + 1.5 * i.gap) / (i.length + 3 * i.gap);
            if (i.side != hand || open <= 0 || open >= 1) continue;
            const double wide = u <= 0 || u >= 1 ? 0 : i.width * std::pow(std::sin(3.14159265 * std::pow(u, 0.8)), 0.7) * (0.86 + 0.14 * std::sin(x / 5.3 + i.x)), middle = 1.5 + i.width / 2;
            if (std::fabs(out - middle) < wide / 2) return 1;
            if (out < (i.width + i.gap + 1.5) * std::pow(std::sin(3.14159265 * open), 0.5)) return -1;
        }
        return 0;
    }

    // Where something was built that needs the hill as it is, with `room` m on both sides.
    std::vector<std::pair<double, double>> works(double room) const {
        std::vector<std::pair<double, double>> built;
        for (const FlowJump& j : jumps) built.push_back({j.lip - 34 - room, j.lip + j.shape.gap + j.shape.back() + 26 + room});
        for (const Table& t : tables) built.push_back({t.x0 - 24 - room, t.foot + 24 + room});
        for (const Pipe& p : pipes) if (room > 0 || std::fabs(p.y - line(p.x0)) < half(p.x0) + p.floor + 20) built.push_back({p.x0 - 20 - room, p.x1 + 20 + room});
        for (const Quarter& q : quarters) built.push_back({q.x0 - 20 - room, q.x1 + 20 + room});
        for (const Charge& c : charges) built.push_back({c.x - c.reach() - 20 - room, std::max(c.x, c.through) + c.reach() + 20 + room});
        for (const Feature& f : features) if (f.ridden()) built.push_back({f.x0 - 22 - room, f.x1 + 14 + room});
        for (const auto& r : rivers) for (const RiverNode& at : r) if (room > 0 || std::fabs(at.y - line(at.x)) < half(at.x) + 9) built.push_back({at.x - 22 - room, at.x + 22 + room});
        for (const Rollers& r : rollers) built.push_back({r.x0 - room, r.x0 + r.count * r.spacing + room});
        for (const Pillow& p : pillows) built.push_back({p.x - 1.2 * p.length - 12 - room, p.x + 12 + room});
        for (const Ledge& e : ledges) built.push_back({e.x - 20 - room, e.x + 20 + room});
        for (const Way& w : ways) if (room > 0) { for (const Piece& p : w.pieces) if (p.jump()) built.push_back({p.at - 20 - room, p.at + 20 + room}); if (w.kicker > 0) built.push_back({w.kicker - 25 - room, w.kicker + 25 + room}); }
        return built;
    }

    // Makes the run `k` times as wide as `half` and `flat` say. Call it right after they are set.
    void slim(double k) { half = half.times(k); flat = flat.times(k); }
    // Shapes the hill itself under a jump, for riders who jump off its lip and don't only glide: `base` degrees from `before` m above the lip to `from` m
    // past it, then steeper until it has `steep` degrees at `full` m, where they come down, and that until `to` m. `after` m of `base` again take the speed back out. Call it before `wander` or `follow`.
    struct Drop { double from, full, steep, to, base = 8, before = 16, after = 0; };
    void fallAway(double lip, const Drop& d) {
        const double x0 = std::max(0.0, lip - d.before), x2 = lip + d.to + 12, x1 = x2 + (d.after > 0 ? d.after + 12 : 0), in = pitch(std::max(0.0, x0 - 8)), out = pitch(x1);
        std::vector<Curve::Key> keys;
        for (const Curve::Key& k : pitch.keys()) if (k.x < x0 - 8) keys.push_back(k);
        for (const Curve::Key& k : {Curve::Key{std::max(0.0, x0 - 8), in}, {x0, d.base}, {lip + d.from, d.base}, {lip + d.full, d.steep}, {lip + d.to, d.steep}, {x2, d.after > 0 ? d.base : out}, {x2 + d.after, d.after > 0 ? d.base : out}, {x1, out}}) if (keys.empty() || k.x > keys.back().x) keys.push_back(k);
        for (const Curve::Key& k : pitch.keys()) if (k.x > x1) keys.push_back(k);
        pitch = Curve(keys);
    }
    // A flat bit and then a short steep one right across the run, to pick up speed on: at x, or as soon after it as there is room.
    void pitchOver(double x, double high = 1.2) {
        const std::vector<std::pair<double, double>> built = works(-8);
        for (const double x1 = x + 80; x < x1; x += 4) {
            const Bit b{Bit::Knuckle, x, line(x), high, half(x), std::atan((line(x + 2) - line(x - 2)) / 4)};
            if (fits(b, built)) { bits.push_back(b); return; }
        }
    }
    // Puts small things along the run from x0 to x1, one about every `every` m, each to one side with a way past it. Where something was
    // built already, or a way parts, it leaves the run alone. Call it last, after `wander`.
    void breakUp(double x0, double x1, double every, unsigned luck, const BitMix& of = {}) {
        BitChooser choose(luck, of);
        const std::vector<std::pair<double, double>> built = works(-8);
        for (double x = x0; x < x1; ) {
            const double wide = half(x), way = std::atan((line(x + 2) - line(x - 2)) / 4);
            Bit b = choose.next(x, line(x), wide, std::tan(pitch(x) / 57.29578), way);
            if (!fits(b, built) && !(choose.nearer(b, x, line(x), wide, way) && fits(b, built))) { x += 5; continue; }
            bits.push_back(b);
            choose.took(b);
            x += every * (0.75 + 0.5 * choose.random());
        }
    }
    // Small things on both sides of the run at once, about twice as many as `breakUp` can, for that leaves each to itself. Beside what stands there already it
    // puts another only where at least `lane` m stay free between the two, and one behind another only where there is room to land. Also for a way: `mid` is its middle.
    // Call it after `breakUp`.
    void strew(double x0, double x1, double every, unsigned luck, const BitMix& of = {}, double lane = 2.6) { strew(line, half, x0, x1, every, luck, of, lane, nullptr); }
    void strew(const Way& w, double every, unsigned luck, const BitMix& of = {}) { const Curve mid = w.line, wide = w.half; const double x0 = w.x0, x1 = w.x1; strew(mid, wide, x0 + 48, x1 - 26, every, luck, of, 1.8, w.key); }
    void strew(const Curve& mid, const Curve& wide, double x0, double x1, double every, unsigned luck, const BitMix& of, double lane, const char* own) {
        BitChooser choose(luck, of);
        const std::vector<std::pair<double, double>> built = works(-8);
        const std::vector<Bit> before = std::move(bits);
        bits.clear();
        std::vector<Bit> all = before;
        for (double x = x0; x < x1; ) {
            const double w = wide(x), way = std::atan((mid(x + 2) - mid(x - 2)) / 4);
            const auto good = [&](const Bit& b) {
                // Whoever leaves the snow in a bend lands outside it.
                const auto heads = [&](double at) { return std::atan((mid(at + 2) - mid(at - 2)) / 4); };
                if ((b.kind == Bit::Lip || b.kind == Bit::Ledge || b.kind == Bit::Hip || b.kind == Bit::Rock) && std::fabs(heads(b.x + b.after() + 12) - heads(b.x - 6)) > 0.3) return false;
                if (own ? !fitsOn(b, mid, own) : !fits(b, built)) return false;
                if (b.kind == Bit::Beam) return false;  // a log to ride along needs a straight, level lead in, which `breakUp` looks for
                // Never two of a kind one after the other.
                const Bit *above = nullptr, *below = nullptr;
                for (const Bit& o : all) if (o.x <= b.x) { if (!above || o.x > above->x) above = &o; } else if (!below || o.x < below->x) below = &o;
                if ((above && above->kind == b.kind) || (below && below->kind == b.kind)) return false;
                for (const Bit& o : all) {
                    double a, c;
                    o.place(b.x, b.y, a, c);
                    const double apart = std::fabs(c) - b.side() - o.side();
                    if (a - b.before() - 3 < o.after() && a + b.after() + 3 > -o.before() && apart < lane) return false;          // side by side
                    if ((b.kind == Bit::Beam || o.kind == Bit::Beam) && a - b.before() - 14 < o.after() && a + b.after() + 14 > -o.before() && apart < 5) return false;  // whoever rides one needs to look at nothing else
                    if (a - b.before() - 11 < o.after() && a + b.after() + 11 > -o.before() && apart < 0) return false;               // one behind the other
                }
                return true;
            };
            Bit b = choose.next(x, mid(x), w, std::tan(pitch(x) / 57.29578), way);
            if (!good(b)) { choose.turn(); b = choose.next(x, mid(x), w, std::tan(pitch(x) / 57.29578), way); }
            if (!good(b) && !(choose.nearer(b, x, mid(x), w, way) && good(b))) { x += 4; continue; }
            all.push_back(b);
            choose.took(b);
            x += every * (0.75 + 0.5 * choose.random());
        }
        bits = std::move(all);
    }
    // Whether it can stand on the way called `own`: clear of the run, of the other ways, and of what is built there.
    bool fitsOn(const Bit& b, const Curve& mid, const char* own) const {
        for (double x : {b.x - b.before() - 4, b.x, b.x + b.after() + 6}) {
            if (std::fabs(mid(x) - line(x)) < half(x) + 5) return false;
            for (const Way& w : ways) if (w.key != own && x > w.x0 - 10 && x < w.x1 + 10 && std::fabs(w.line(x) - b.y) < w.half(x) + b.side() + 2) return false;
        }
        for (const FlowJump& j : jumps) if (std::fabs(j.y - b.y) < j.half + b.side() + 4 && b.x + b.after() > j.lip - j.shape.run - 24 && b.x - b.before() < j.lip + j.shape.back() + 16) return false;
        for (const Feature& f : features) if (f.kind != Feature::Trunk && f.x1 > b.x - b.before() - 12 && f.x0 < b.x + b.after() + 8 && f.y1 > b.y - b.side() - 1 && f.y0 < b.y + b.side() + 1) return false;
        for (const Sight& s : sights) if (std::fabs(s.x - b.x) < 10 && std::fabs(line(s.x) + s.off - b.y) < s.room() + b.side()) return false;
        return true;
    }
    // Drifts, long soft heaps of snow, every `every` m or so from x0 to x1: now left of the middle and now right, over the top or round one side. A board nobody steers is turned aside by
    // them, and nobody runs into anything solid, so they suit an easy run with a group on it. After `wander`, before `breakUp`.
    void drifts(double x0, double x1, double every, unsigned luck, double high = 1.0) {
        std::mt19937 dice(luck);
        const auto chance = [&] { return double(dice() % 1000) / 1000; };
        const std::vector<std::pair<double, double>> built = works(-8);
        double hand = luck % 2 ? 1 : -1;
        for (double x = x0; x < x1; x += 3) {
            const double wide = half(x), off = hand * (0.25 + 0.3 * chance()) * wide, y = line(x) + off;
            bool free = true;
            for (const auto& b : built) free = free && (x < b.first || x > b.second);
            for (const Way& w : ways) free = free && !(x > w.x0 - 25 && x < w.x1 + 12 && std::fabs(w.line(x) - y) < w.half(x) + 4);
            for (const Sight& s : sights) free = free && !(std::fabs(s.x - x) < 9 && std::fabs(s.off - off) < s.room() + 3);
            for (const Bit& b : bits) free = free && !(x > b.x - b.before() - (b.kind == Bit::Tunnel ? 45 : 12) && x < b.x + b.after() + 10 && std::fabs(b.y - y) < b.side() + (b.kind == Bit::Tunnel ? 20 : 4));
            if (!free) continue;
            const double longs = 10 + 4 * chance(), most = longs * (std::tan(pitch(x) / 57.29578) - 0.085) / 1.45;  // its upper side still runs downhill
            mounds.push_back({x, y, longs, std::min(5.5, 0.65 * wide), std::max(0.1, std::min(most, high * (0.8 + 0.4 * chance())))});
            hand = chance() < 0.8 ? -hand : hand;
            x += every * (0.75 + 0.5 * chance()) - 3;
        }
    }
    // Slow snow on the inside of some of the run's bends from x0 to x1, so that the shortest way through them isn't always the quickest. What lies there changes from
    // bend to bend: nothing, rough snow past the middle of the run, soft snow up to it, rough snow along the edge alone. Only for bends tighter than `least` (1/m). After `wander`.
    void insides(double x0, double x1, unsigned luck = 0, double least = 0.008, const Surface& rough = surfaces::chopped) {
        const auto bends = [&](double x) { return (line(x + 9) + line(x - 9) - 2 * line(x)) / 81; };
        const size_t before = patches.size();
        unsigned i = luck;
        for (double x = x0 + 10; x < x1 - 10; x += 2) {
            const double k = bends(x);
            if (std::fabs(k) < least || std::fabs(k) < std::fabs(bends(x - 2)) || std::fabs(k) <= std::fabs(bends(x + 2)) || (patches.size() > before && x - (patches.back().x0 + patches.back().x1) / 2 < 30)) continue;
            double a = x, b = x;
            while (a > x - 24 && bends(a) * k > 0.3 * k * k) a -= 2;
            while (b < x + 24 && bends(b) * k > 0.3 * k * k) b += 2;
            const double in = k > 0 ? 1 : -1, wide = half(x);
            const unsigned what = i++ % 5;
            if (what == 2) continue;
            double ease = pitch(x);
            for (double at = a; at <= b + 6; at += 3) ease = std::min(ease, pitch(at));
            const double most = (0.6 * (std::tan(ease / 57.29578) - 0.022) - surfaces::groomed.glide) / (rough.glide - surfaces::groomed.glide);  // never so slow that anybody is left standing in it
            if (most < 0.2 || std::any_of(bits.begin(), bits.end(), [&](const Bit& t) { return (t.kind == Bit::Tunnel && std::fabs(t.x - x) < 45) || (t.kind == Bit::Knuckle && std::fabs(t.x - x) < 34); })) continue;
            const double from = (what == 1 ? 0.3 : what == 3 ? 0 : 0.15) * wide, y0 = in * from, y1 = in * (wide + 2);
            patches.push_back({a, b, std::min(y0, y1), std::max(y0, y1), what == 3 && rough.glide < 0.1 ? surfaces::medium : rough, std::min(1.0, most), 2, false, true});
        }
    }
    // A short way under a knoll, `off` m to the right of the line, and an arch over the run: of rock, or of two bowed birches. After `wander`, before `breakUp`.
    void tunnel(double x, double off) {
        const double way = std::atan((line(x + 2) - line(x - 2)) / 4);
        bits.push_back({Bit::Tunnel, x, line(x) + off / std::cos(way), 2.9, 1.8, way});
    }
    void arch(Sight::Kind kind, double x, double off, double scale) { sights.push_back({kind, x, off, std::atan((line(x + 2) - line(x - 2)) / 4), scale}); }
    // Whether a small thing can stand there without getting in the way of anything else.
    bool fits(const Bit& b, const std::vector<std::pair<double, double>>& built) const {
        const double from = b.x - b.before() - 4, to = b.x + b.after() + 6, off = b.y - line(b.x);
        for (const auto& [p, q] : built) if (from < q && to > p) return false;
        for (const Bit& o : bits) if (from < o.x + o.after() + 12 && to > o.x - o.before() - 12) return false;
        for (const Way& w : ways) for (double x : {from, b.x, to}) if (x > w.x0 && x < w.x1 && std::fabs(w.line(x) - b.y) < w.half(x) + b.side() + 1) return false;
        for (const Way& w : ways) if (to > w.x0 - 42 && from < w.x0 + 8) return false;  // whoever turns off there is looking for the way in
        if (b.kind == Bit::Beam) for (double x = b.x - 8; x < b.x + 16; x += 4) if (std::fabs(std::atan((line(x + 2) - line(x - 2)) / 4) - b.yaw) > 0.22) return false;  // only where the run goes the same way as the log
        for (const Way& w : cuts) if (from < w.x1 + 22 && to > w.x1 - 22) return false;  // where a tree run comes back
        for (const Notch& n : notches) if (from < n.x + n.gap + 30 && to > n.x - 40) return false;
        for (const Brink& e : brinks) if (to > e.x0 && from < e.x1 && e.side * off + b.side() > half(b.x) - (e.lost ? 2.5 : 1)) return false;  // nobody is sent over an edge
        for (const Feature& f : features) if (f.kind != Feature::Trunk && f.x1 > from && f.x0 < to && f.y1 > b.y - b.side() - 1 && f.y0 < b.y + b.side() + 1) return false;
        for (const Sight& s : sights) if ((s.kind == Sight::Arch || s.kind == Sight::Bent) && from < s.x + 14 && to > s.x - 16) return false;
        for (const Snap& t : snaps) if (from < t.x + 12 && to > t.x - 25) return false;
        return true;
    }

    // Whether a crew looks after this run and may paint on it. Josh, 2026-12-30: painted lines are for courses that are officially marked. Lines between
    // trees are made by boarders, and wild ground shows its edges by itself, so nothing is painted there, whatever `dyes` holds.
    bool official() const {
        for (const Curve::Key& k : carved.keys()) if (k.value > 0) return false;
        return !remote && !treeless && snow.depth < 0.1;  // at least mostly packed, as moguls under a lift are
    }
    // Paint. x and y are places on the hill, and every line is black. One across the way has to be about twice as wide as one along it, as
    // riders see it almost edge on.
    // From place to place, for the edge of a cliff or anything else.
    // No tree stands within `clear` m of it, as beside a race.
    void paint(std::vector<Vec3> through, double wide = 0.3, double clear = 0) { if (through.size() > 1) dyes.push_back({std::move(through), wide, clear}); }
    // Across the way at a lip: `out` m to each side of y. `yaw` is which way the run goes there, rad.
    void paintAcross(double x, double y, double out, double yaw = 0, double wide = 0.6) {
        const double a = out * std::sin(yaw), b = out * std::cos(yaw);
        paint({{x + a, y - b, 0}, {x, y, 0}, {x - a, y + b, 0}}, wide);
    }
    // Down the hill from x0 to x1, where `at` says how far across it lies: paintAlong(x0, x1, [&](double x) { return line(x) + half(x); }).
    template <class At> void paintAlong(double x0, double x1, const At& at, double wide = 0.3) {
        std::vector<Vec3> through;
        const int n = std::max(1, int(std::ceil((x1 - x0) / 2)));
        for (int i = 0; i <= n; ++i) { const double x = x0 + (x1 - x0) * i / n; through.push_back({x, at(x), 0}); }
        paint(std::move(through), wide);
    }
    // A short line on both edges of the run at x.
    void gate(double x) {
        for (double way : {-1.0, 1.0}) paintAlong(x - 3, x + 3, [&](double at) { return line(at) + way * half(at); });
    }
    // One solid tree, for places where the woods must have one.
    void tree(double x, double y) { features.push_back({Feature::Trunk, x - 0.3, x + 0.3, y - 0.3, y + 0.3, 6, surfaces::rock}); }

    // Sends the whole level on a winding way down: `way` is where its middle goes across the hill, on top of what the line
    // does already. Lay everything out for a straight run first and call this last. All of it moves along: the line and the ways,
    // jumps, rocks, snow and trees. Jumps, boxes and pipes always point straight down, so keep `way` level wherever they stand.
    // Patches of snow and moguls bend with it instead of moving (Courses.h).
    // Where the run crosses the hill it stays as wide as it was, measured across itself, with everything as far from its middle.
    // `hold` is how much of its steepness it keeps there, measured along itself. A steep run is better with less than all.
    // `dig` is how far it is cut into the hillside there. What is left leans downhill, so a rider has to hold the uphill edge.
    // `every` is how finely all that is worked out, m down the hill. A road with hairpins needs 1.
    void wander(const Curve& way, double dig = 0.7, double hold = 1, double every = 4) {
        const auto lean = [&](double x) { return (way(x + 1) - way(x - 1)) / 2; };
        const auto each = [&](const Curve& of, auto change) {
            std::vector<Curve::Key> keys;
            for (double x = 0; x <= length + 200; x += every) keys.push_back({x, change(x, of(x))});
            return Curve::through(keys);
        };
        const auto stretch = [&](double x) { const double t = lean(x); return std::sqrt(1 + t * t); };
        const Curve middle = line;
        const auto moved = [&](double x, double y) { return way(x) + middle(x) + (y - middle(x)) * stretch(x); };
        const auto along = [&](double x, double v) { return v * stretch(x); };
        const auto across = [&](double x, double v) { return v / stretch(x); };
        if (spine.keys().size() > 1) spine = each(spine, moved);
        line = each(line, moved);
        half = each(half, along);
        flat = each(flat, along);
        wall = each(wall, along);
        bankLeft = each(bankLeft, across);
        bankRight = each(bankRight, across);
        pitch = each(pitch, [&](double x, double v) { return std::atan(std::tan(v / 57.29578) * std::pow(stretch(x), hold)) * 57.29578; });
        cut = dig;
        route = way;
        startY += way(0);
        for (Notch& n : notches) n.mid = moved(n.x, n.mid);
        const auto shift = [&](double x, double& y0, double& y1) { const double by = moved(x, (y0 + y1) / 2) - (y0 + y1) / 2; y0 += by; y1 += by; };
        for (Way& w : ways) {
            std::vector<Curve::Key> keys;
            for (double x = w.x0 - 60; x <= w.x1 + 60; x += w.carved ? 1 : every) keys.push_back({x, moved(x, w.line(x))});
            w.line = Curve::through(keys);
            if (!w.carved) w.half = each(w.half, along);
        }
        for (Way& w : cuts) {
            std::vector<Curve::Key> keys;
            for (double x = w.x0 - 10; x <= w.x1 + 10; x += 1) keys.push_back({x, moved(x, w.line(x))});
            w.line = Curve::through(keys);
        }
        for (Feature& f : features) shift((f.x0 + f.x1) / 2, f.y0, f.y1);
        for (Ledge& e : ledges) { e.y0 = moved(e.x, e.y0); e.y1 = moved(e.x, e.y1); }
        for (Mound& m : mounds) m.y = moved(m.x, m.y);
        for (Pillow& p : pillows) p.y = moved(p.x, p.y);
        for (Table& t : tables) t.y = moved(t.lip, t.y);
        for (FlowJump& j : jumps) j.y = moved(j.lip, j.y);
        for (Pipe& p : pipes) p.y = moved((p.x0 + p.x1) / 2, p.y);
        for (Charge& c : charges) c.y = moved(c.x, c.y);
        for (Snap& t : snaps) t.y = moved(t.x, t.y);
        for (Bit& b : bits) { b.y = moved(b.x, b.y); b.yaw += std::atan(lean(b.x)); }
        for (Pole& p : poles) p.y = moved(p.x, p.y);
        for (Photographer& p : photographers) { p.y = moved(p.x, p.y); shift((p.x0 + p.x1) / 2, p.y0, p.y1); for (Vec3& v : p.shows) v.y = moved(v.x, v.y); }
        for (Dye& d : dyes) for (Vec3& p : d.through) p.y = moved(p.x, p.y);
        double most = 0;
        for (double x = 0; x <= length; x += 4) most = std::max(most, std::fabs(way(x)));
        side += most;
    }

    // Where something lies that is `along` m down a road and `off` m to the right of its middle, square to it.
    // How high a bank is and how steep, `off` m to the right of the middle of the banks.
    struct Banked { double up = 0, slope = 0; };
    Banked banked(double x, double off) const {
        const double bank = off < 0 ? bankLeft(x) : bankRight(x);
        if (bank == 0) return {};
        const double foot = flat(x), rise = std::fabs(off) - foot, wide = bowl(x) > 0 ? bowl(x) : half(x) - foot, curl = bowl(x) > 0 ? 0.85 * wide : wide;
        if (rise <= 0) return {};
        if (rise < curl) return {bank * rise * rise / (2 * curl), bank * rise / curl};
        if (rise < wide) return {bank * (rise - curl / 2), bank};
        const double over = std::exp(-(rise - wide) / shoulder);
        return {bank * (wide - curl / 2 + shoulder * (1 - over)), bank * over};
    }
    // A run `half` m to each side as it is in a bend, `bend` 0 to 1: pinched to `pinch` of its width, with a berm over `share` of it from the outside in.
    struct Berm { double half, wall, bowl; };  // `wall` towards the inside of the bend
    static Berm berm(double half, double flat, double bend, double share, double pinch) {
        const double h = half * (1 - (1 - pinch) * bend);
        return {h, bend * (h * (2 * share - 1) + flat), std::max(2.0, (half - flat) * (1 - bend) + 2 * share * h * bend)};
    }

    struct Spot { double x, y; };
    static Spot spotOn(const Road& road, double along, double off) { const double h = road.heads(along); return {road.x(along) - off * std::sin(h), road.y(along) + off * std::cos(h)}; }

    // Lays the whole level along a road. Lay everything out as if the run went straight, with every x measured along the road, and call this: the road is
    // then what all of it hangs on, however far across the hill it goes. Steepness is what a rider on the run feels. Jumps, rollers and what lies in the
    // snow turn with the road; whatever can only point straight down (parks, gaps, cliffs) has to stand where the road does too.
    // `banks` is how steep the outside of a tight bend is at the most (its tangent), on top of the banks there are. With a `share` they are berms (see `berm`).
    void follow(const Road& road, double dig = 0.9, double banks = 0.55, double share = 0, double pinch = 1) {
        const double end = road.length();
        const Curve middle = line;
        const auto along = [&](const Curve& of) {
            std::vector<Curve::Key> keys;
            for (double s = 0; s <= end; s += 2) if (keys.empty() || road.x(s) > keys.back().x + 0.5) keys.push_back({road.x(s), of(s)});
            return Curve::through(keys);
        };
        std::vector<Curve::Key> bent, aside, wide, lefts, rights, bowls;
        for (double s = 0; s <= end; s += 2) {
            const Spot at = spotOn(road, s, middle(s));
            if (bent.empty() || at.x > bent.back().x + 0.5) bent.push_back({at.x, at.y - road.line(at.x)});
            // The wall comes up a little before its bend and goes a little after it.
            const double over = road.over(s), turning = (road.heads(s + over) - road.heads(s - over)) / (2 * over), bend = std::min(1.0, std::fabs(turning) / 0.030);
            const Berm b = share > 0 ? berm(half(s), flat(s), bend, share, pinch) : Berm{half(s) * (1 + 0.15 * bend), 0.35 * half(s) * bend * std::min(1.0, banks / 0.5), 0};
            aside.push_back({s, wall(s) + (turning > 0 ? b.wall : -b.wall)});
            wide.push_back({s, b.half});
            bowls.push_back({s, b.bowl});
            lefts.push_back({s, std::max(bankLeft(s), turning > 0 ? banks * bend : 0)});
            rights.push_back({s, std::max(bankRight(s), turning < 0 ? banks * bend : 0)});
        }
        const Curve half0 = half;
        half = Curve::through(wide); bankLeft = Curve::through(lefts); bankRight = Curve::through(rights);
        if (banks > 0) wall = Curve::through(aside);
        if (share > 0) bowl = Curve::through(bowls);
        for (Curve* c : {&pitch, &half, &flat, &bankLeft, &bankRight, &wall, &bowl, &heaped, &tilt, &chop, &woods, &glades, &rocks}) *c = along(*c);
        line = Curve::through(bent);
        // What stands somewhere is put there below, and not moved by `wander`.
        std::vector<Way> ways0; std::vector<Feature> features0; std::vector<Ledge> ledges0; std::vector<Mound> mounds0; std::vector<Table> tables0; std::vector<FlowJump> jumps0;
        std::vector<Pole> poles0; std::vector<Notch> notches0; std::vector<Bit> bits0; std::vector<Dye> dyes0;
        ways0.swap(ways); features0.swap(features); ledges0.swap(ledges); mounds0.swap(mounds); tables0.swap(tables); jumps0.swap(jumps); poles0.swap(poles); notches0.swap(notches); bits0.swap(bits); dyes0.swap(dyes);
        length = std::floor(road.drop());
        trench = 1;
        wander(road.line, dig, 1, 1);
        const auto slope = [&](double s) { return std::sqrt(1 + std::pow(std::tan(road.heads(s)), 2)); };
        for (Way w : ways0) {
            std::vector<Curve::Key> mid, broad;
            for (double s = w.x0; s <= w.x1; s += 1) { const Spot at = spotOn(road, s, w.line(s)); if (mid.empty() || at.x > mid.back().x + 0.4) mid.push_back({at.x, at.y}); }
            const Curve way = Curve::through(mid);
            double s = w.x0;
            for (const Curve::Key& k : mid) {
                while (s < w.x1 && spotOn(road, s, w.line(s)).x < k.x) s += 1;
                broad.push_back({k.x, w.half(s) * std::sqrt(1 + std::pow((way(k.x + 1) - way(k.x - 1)) / 2, 2))});
            }
            w.x0 = mid.front().x; w.x1 = mid.back().x; w.line = way; w.half = Curve::through(broad);
            ways.push_back(w);
        }
        const auto moved = [&](double& x, double& y) { const Spot at = spotOn(road, x, y); x = at.x; y = at.y; };
        for (Feature f : features0) {
            double x = (f.x0 + f.x1) / 2, y = (f.y0 + f.y1) / 2;
            const double x0 = x, y0 = y;
            moved(x, y);
            f.x0 += x - x0; f.x1 += x - x0; f.y0 += y - y0; f.y1 += y - y0;
            features.push_back(f);
        }
        for (Ledge e : ledges0) { const Spot a = spotOn(road, e.x, e.y0), b = spotOn(road, e.x, e.y1); e.x = road.x(e.x); e.y0 = a.y; e.y1 = b.y; ledges.push_back(e); }
        for (Mound m : mounds0) { moved(m.x, m.y); mounds.push_back(m); }
        for (Table t : tables0) { const double by = road.x(t.lip) - t.lip; t.y = spotOn(road, t.lip, t.y).y; t.x0 += by; t.lip += by; t.knuckle += by; t.foot += by; tables.push_back(t); }
        for (FlowJump j : jumps0) { j.yaw += road.heads(j.lip); moved(j.lip, j.y); jumps.push_back(j); }
        for (Pole p : poles0) { moved(p.x, p.y); poles.push_back(p); }
        for (Notch n : notches0) { n.mid = spotOn(road, n.x, n.mid).y; n.x = road.x(n.x); notches.push_back(n); }
        for (Brink& b : brinks) {
            const double k = (slope(b.x0) + slope((b.x0 + b.x1) / 2) + slope(b.x1)) / 3;
            b.x0 = road.x(b.x0); b.full = road.x(b.full); b.last = road.x(b.last); b.x1 = road.x(b.x1); b.off *= k; b.face *= k;
        }
        for (Dye d : dyes0) { for (Vec3& p : d.through) moved(p.x, p.y); dyes.push_back(d); }
        for (Bit b : bits0) { b.yaw += road.heads(b.x); moved(b.x, b.y); bits.push_back(b); }
        for (Rollers& r : rollers) { const double s = r.x0; r.yaw = road.heads(s); r.y = spotOn(road, s, middle(s)).y; r.half = half0(s) + 1; r.x0 = road.x(s); }
        for (Patch& p : patches) { const double k = slope((p.x0 + p.x1) / 2); p.x0 = road.x(p.x0); p.x1 = road.x(p.x1); p.y0 *= k; p.y1 *= k; }
        for (Moguls& m : moguls) { const double k = slope((m.x0 + m.x1) / 2); m.x0 = road.x(m.x0); m.x1 = road.x(m.x1); m.y0 *= k; m.y1 *= k; }
        for (Section& t : sections) t.x = road.x(t.x);
    }

    // Another trail that parts from the run, crosses it between two of its bends and joins it again. `through` are the places
    // it passes, as they lie on the hill, so call this after `wander`. No tree, pole or painted line stands on it.
    Way& crossing(const char* key, const char* name, const char* hint, double x0, double x1, std::vector<Curve::Key> through, double wide = 7) {
        through.insert(through.begin(), {x0, line(x0)});
        through.push_back({x1, line(x1)});
        Way w{key, name, hint, x0, x1, Curve::through(through), wide};
        const auto on = [&](double x, double y) { return x > x0 && x < x1 && std::fabs(y - w.line(x)) < wide + 1.5; };
        features.erase(std::remove_if(features.begin(), features.end(), [&](const Feature& f) { return f.kind == Feature::Trunk && on((f.x0 + f.x1) / 2, (f.y0 + f.y1) / 2); }), features.end());
        poles.erase(std::remove_if(poles.begin(), poles.end(), [&](const Pole& p) { return on(p.x, p.y); }), poles.end());
        std::vector<Dye> kept;  // a line is cut where the trail goes over it
        for (const Dye& d : dyes) {
            Dye piece{{}, d.wide};
            const auto done = [&] { if (piece.through.size() > 1) kept.push_back(piece); piece.through.clear(); };
            for (const Vec3& p : d.through) if (on(p.x, p.y)) done(); else piece.through.push_back(p);
            done();
        }
        dyes = std::move(kept);
        ways.push_back(w);
        return ways.back();
    }

    // How far one strand of a rope is from the other, by x, for `weave` and `parted`: apart by each of `wide` in turn, and together every `every` m.
    static std::vector<Curve::Key> strand(double x0, double every, const std::vector<double>& wide) {
        std::vector<Curve::Key> keys{{x0, 0}};
        for (size_t i = 0; i < wide.size(); ++i) { keys.push_back({x0 + (i + 0.5) * every, wide[i]}); keys.push_back({x0 + (i + 1) * every, 0}); }
        return keys;
    }
    // For `wander`: the way across the hill, with the run swinging out the other way wherever another trail swings out from it. `share` is how much of what
    // is between them the run itself makes. Without it one is straight and the other does all the bending.
    static Curve parted(const std::vector<Curve::Key>& way, const std::vector<std::vector<Curve::Key>>& strands, double share = 0.45) {
        const Curve middle = Curve::through(way);
        const double end = way.back().x;
        std::vector<Curve::Key> keys;
        for (double x = 0; x <= end; x += 8) {
            double off = 0;
            for (const auto& s : strands) if (x > s.front().x && x < s.back().x) off += Curve::through(s)(x);
            keys.push_back({x, middle(x) - share * off});
        }
        return Curve::through(keys);
    }
    // Another trail that weaves through the run like the other strand of a rope: `off` says how far to the right of the line it is, by x, and it goes over the
    // run wherever that changes sides. The run's banks come down there, or whoever crosses would jump off them. Call it after `wander`.
    Way& weave(const char* key, const char* name, const char* hint, std::vector<Curve::Key> off, double wide = 6, double soft = 0) {
        const Curve strand = Curve::through(off);
        const double x0 = off.front().x, x1 = off.back().x;
        std::vector<Curve::Key> through;
        for (double x = x0 + 6; x < x1 - 5; x += 6) through.push_back({x, line(x) + strand(x)});
        crossing(key, name, hint, x0, x1, through, wide);
        lower(ways.back(), soft);
        return ways.back();
    }
    // The run's banks come down where a way goes over them. With `soft` they take that many metres more to do it, above and below: a tall bank that
    // goes at once is a step for whoever rides along it.
    void lower(const Way& w, double soft = 0) {
        for (const int hand : {-1, 1}) {
            Curve& bank = hand < 0 ? bankLeft : bankRight;
            const auto open = [&](double x) {
                if (x <= w.x0 - 6 || x >= w.x1 + 6) return 0.0;
                const double off = hand * (w.line(std::max(w.x0, std::min(w.x1, x))) - line(x)), edge = half(x);  // only where it goes over this side's bank
                return ease(1.5 - std::fabs(off - edge + 1) / (0.5 * edge + w.half(x)) * 1.5);
            };
            std::vector<Curve::Key> keys;
            for (double x = 0; x <= length + 200; x += 4) {
                double down = 0, all = 0;
                for (int i = -4; i <= 4; ++i) { const double k = soft > 0 || i == 0 ? 5 - std::abs(i) : 0; down += k * open(x + soft * i / 4); all += k; }
                keys.push_back({x, bank(x) * (1 - 0.8 * down / all)});
            }
            bank = Curve::through(keys);
        }
    }
    static double ease(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }

    // Makes the last way show from up the run: tall old firs that split it from the run and stand across from there. No crew marks a way through the woods, so nothing is painted.
    void mouth() { mouth(ways.back()); }
    void mouth(const Way& w) {
        for (double x = w.x0; x < w.x1; x += 1) {
            const double apart = w.line(x) - line(x), hand = apart > 0 ? 1 : -1, wide = w.half(x);
            if (std::fabs(apart) < half(x) + wide + 2.4) continue;
            for (int i = 0; i < 3; ++i) { tree(x + 5.0 * i, w.line(x + 5.0 * i) - hand * (w.half(x + 5.0 * i) + 1.6)); features.back().grown = true; }
            for (int i = 0; i < 2; ++i) { tree(x - 3 + 6.0 * i, w.line(x - 3 + 6.0 * i) + hand * (wide + 2.2)); features.back().grown = true; }
            return;
        }
    }

    // A wall of tall old firs between a way and the run, wherever from x0 to x1 there are `least` metres for it. After a place where they cross, that
    // shows as lanes going out of open snow. They keep `clear` m off the way, because riders come out of a turn later than its line does.
    void part(const Way& w, double x0, double x1, double least = 3, double clear = 4.5) {
        int row = 0;
        for (double x = x0; x < x1; x += 3.6, ++row) {
            const double side_ = w.line(x) > line(x) ? 1 : -1, near_ = line(x) + side_ * (half(x) + 2.2), far_ = w.line(x) - side_ * (w.half(x) + clear), room = side_ * (far_ - near_);
            if (room < least) continue;
            const int n = std::min(4, 1 + int(room / 3.2));
            for (int i = 0; i < n; ++i) { tree(x + 0.8 * std::sin(2.3 * row + i), n == 1 ? (near_ + far_) / 2 : near_ + (far_ - near_) * i / (n - 1)); features.back().grown = true; }
        }
    }

    // How a tree run winds, see `treeRun` and `treeWay`.
    struct Weave {
        Curve every{14.0};        // m from one bend to the next, by x
        Curve sharp{0.105};       // the tightest they get, 1/m
        double hopEvery = 48;     // m between small jumps, or 0
        double room = 2.2;        // from the middle to the nearest trunks
        unsigned seed = 1;
        double chaos = 0;         // 0 has small jumps only, 1 has drops, gaps, dips, humps and boulders to dodge
    };
    // The line of a tree run that follows `middle` from x0 to x1 and winds on the way, with trees close on both sides
    // and one inside each bend. Gives the line back and adds what goes up and down to `made`.
    Curve treeRun(const Curve& middle, double x0, double x1, const Weave& how, std::vector<Piece>& made) {
        const int n = int(x1 - x0) + 1;
        // Steeper ground carries more speed, so its turns are drawn out. Set `pitch` before calling this.
        const auto sharp = [&](int i) { return std::min(how.sharp(x0 + i), std::max(0.050, 0.0105 / std::max(0.02, std::tan(pitch(x0 + i) / 57.29578)))); };
        const auto every = [&](int i) { return how.every(x0 + i) * std::sqrt(how.sharp(x0 + i) / sharp(i)); };
        const Winding w = Winding::of(n, 0, n, every, sharp, how.hopEvery, how.seed, how.chaos);
        std::vector<Curve::Key> keys;
        for (double x = x0 - 60; x < x0; x += 2) keys.push_back({x, middle(x)});
        for (int i = 0; i < n; ++i) keys.push_back({x0 + i, middle(x0 + i) + w.off[size_t(i)]});
        for (double x = x0 + n; x < x1 + 60; x += 2) keys.push_back({x, middle(x)});
        const Curve run = Curve::through(keys);
        for (Piece p : w.pieces) { p.at += x0; made.push_back(p); }
        for (const Winding::Rock& r : w.rocks) boulder(x0 + r.at, run(x0 + r.at) + r.side * (1.45 + 0.9 * r.size), r.size);
        for (int a : w.apexes) { const double x = x0 + std::abs(a); if (std::none_of(w.rocks.begin(), w.rocks.end(), [&](const Winding::Rock& r) { return r.at == std::abs(a); })) tree(x, run(x) + (a > 0 ? 1 : -1) * (how.room + 0.1)); }
        unsigned s = how.seed * 7919u + 3u;
        const auto luck = [&] { s = s * 1664525u + 1013904223u; return double(s >> 8) / 16777216.0; };
        for (double hand : {-1.0, 1.0}) for (double x = x0 + 3; x < x1 + 4; x += 3.6 + 2.4 * luck()) {
            const double y = run(x) + hand * (how.room + 0.35 + 1.5 * luck());
            double least = 9;  // a bend further on may come this way
            for (double u = x - 6; u <= x + 6; u += 0.5) least = std::min(least, std::hypot(u - x, run(u) - y));
            for (const Winding::Rock& r : w.rocks) if (r.side == hand && std::fabs(x0 + r.at - x) < r.size + 1) least = 0;
            if (least > how.room) tree(x, y);
        }
        return run;
    }
    // The same as a way beside the run, on chopped snow that keeps it slow, from x0 to x1 along `middle`. It winds from `in` to `out` and ends in a kicker at `lip`.
    Way& treeWay(const char* key, const char* name, const char* hint, double x0, double x1, const Curve& middle, double in, double out, double lip, const Weave& how) {
        Way w{key, name, hint, x0, x1, 0.0, 2.4, surfaces::chopped, true, lip};
        w.line = treeRun(middle, in, out, how, w.pieces);
        ways.push_back(w);
        return ways.back();
    }
    // A tree run laid by hand, turn after turn, as somebody rode it: each turns to a heading, in degrees from straight down the hill and positive
    // to the right, over so many metres of track. The same heading again is a straight, and what goes up and down lies `at` metres into its stretch.
    // Big turns that are held for two to four seconds, and not many of them, are what makes a real one (see `blueprint`).
    struct Bend { double to, length; struct { Piece::Kind kind; double at, size; } bump{Piece::Hop, 0, 0}; };
    struct Laid { Curve line, wide; double end; };  // `wide` is half its width by y, for `half`: more where it runs across the hill. `end` is the x of its end
    struct Step { double x, y, heading; };  // every quarter of a metre
    static constexpr double stride = 0.25;
    static std::vector<Step> trackOf(double x, double y, const std::vector<Bend>& bends, double longer, std::vector<Piece>& made) {
        const auto ease = [](double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); };
        std::vector<Step> track;
        double was = 0;
        for (const Bend& b : bends) {
            const int n = int(std::lround(longer * b.length / stride));
            // It begins to turn softly, holds it, and lets go softly.
            std::vector<double> share(size_t(n) + 1, 0);
            for (int i = 0; i < n; ++i) { const double t = (i + 0.5) / n; share[size_t(i) + 1] = share[size_t(i)] + ease(t / 0.3) * ease((1 - t) / 0.3); }
            for (int i = 0; i < n; ++i) {
                const double heading = (was + (b.to - was) * share[size_t(i)] / share.back()) * 3.14159265358979 / 180;
                if (b.bump.size > 0 && std::fabs(i * stride - longer * b.bump.at) < stride / 2) made.push_back({b.bump.kind, x, b.bump.size});
                track.push_back({x, y, heading});
                x += stride * std::cos(heading); y += stride * std::sin(heading);
            }
            was = b.to;
        }
        track.push_back({x, y, was * 3.14159265358979 / 180});
        return track;
    }
    // Trunks along both sides of a track, the nearest `room` from its middle.
    void trunksAlong(const std::vector<Step>& track, double room, unsigned luckySeed) {
        unsigned luckily = luckySeed * 7919u + 3u;
        const auto luck = [&] { luckily = luckily * 1664525u + 1013904223u; return double(luckily >> 8) / 16777216.0; };
        for (double hand : {-1.0, 1.0}) for (double at = 2; at < double(track.size() - 1) * stride - 1; at += 2.2 + 1.8 * luck()) {
            const Step& s = track[size_t(at / stride)];
            const double off = hand * (room + 0.35 + 1.1 * luck() * luck()), tx = s.x - off * std::sin(s.heading), ty = s.y + off * std::cos(s.heading);
            // The next turn may come back this way.
            if (std::all_of(track.begin(), track.end(), [&](const Step& o) { return std::hypot(o.x - tx, o.y - ty) > room + 0.3; })) tree(tx, ty);
        }
    }
    // `room` is how far the nearest trunks stand from the middle.
    Laid treeTurns(double x0, double y0, const std::vector<Bend>& bends, double room, unsigned luckySeed, std::vector<Piece>& made) {
        const std::vector<Step> track = trackOf(x0, y0, bends, 1, made);
        const double in = std::tan(track.front().heading), out = std::tan(track.back().heading), x = track.back().x, y = track.back().y;
        std::vector<Curve::Key> keys, clear;
        for (double d = 40; d > 0; d -= 2) keys.push_back({x0 - d, y0 - d * in});
        clear = {{x0 - 20, 30}, {x0 - 4, room + 0.3}};
        double last = -1e9;
        for (size_t i = 0; i + 1 < track.size(); ++i) if (const Step& s = track[i]; s.x - last > 0.5) { keys.push_back({s.x, s.y}); clear.push_back({s.x, (room + 0.3) / std::cos(s.heading)}); last = s.x; }
        for (double d = 1; d < 60; d += 2) keys.push_back({x + d, y + d * out});
        clear.push_back({x + 1, 5}); clear.push_back({x + 14, 26});
        trunksAlong(track, room, luckySeed);
        return {Curve::through(keys), Curve::through(clear), x};
    }
    // The same as a way beside the run, like the other `treeWay`. Its turns lie along `middle` and fill what is between `in` and `out`: they
    // are all made longer or shorter for that, so keep near the metres there are, and end on 0.
    Way& treeWay(const char* key, const char* name, const char* hint, double x0, double x1, const Curve& middle, double in, double out, double lip, const std::vector<Bend>& bends, double room, unsigned luckySeed) {
        Way w{key, name, hint, x0, x1, 0.0, 2.4, surfaces::chopped, true, lip};
        std::vector<Piece> none;
        const double longer = (out - in) / trackOf(0, 0, bends, 1, none).back().x;
        std::vector<Step> track = trackOf(in, 0, bends, longer, w.pieces);
        const double drift = track.back().y / (track.back().x - in);
        for (Step& s : track) s.y += middle(s.x) - drift * (s.x - in);
        for (size_t i = 0; i + 1 < track.size(); ++i) track[i].heading = std::atan2(track[i + 1].y - track[i].y, track[i + 1].x - track[i].x);
        std::vector<Curve::Key> keys, clear = {{x0, 2.4}, {in - 4, 2.4}};
        for (double x = x0 - 60; x < in - 1; x += 2) keys.push_back({x, middle(x)});
        double last = -1e9;
        for (const Step& s : track) if (s.x - last > 0.5) { keys.push_back({s.x, s.y}); clear.push_back({s.x, 2.4 / std::cos(s.heading)}); last = s.x; }
        for (double x = last + 1; x < x1 + 60; x += 2) keys.push_back({x, middle(x)});
        clear.push_back({last + 4, 2.4});
        w.line = Curve::through(keys);
        w.half = Curve::through(clear);
        trunksAlong(track, room, luckySeed);
        ways.push_back(w);
        return ways.back();
    }
    // How far to each side of a way out the trees are felled: more and more toward the run, so that it is seen from the woods.
    static double clears(const Way& w, double x) { return 2.6 + 3 * std::max(0.0, std::min(1.0, (x - w.x0) / 20)); }
    // A way out of the tree run `from`, back to the run whose middle is `to`, `wide` to each side: a packed track that goes straight on
    // where the other one turns away. It parts within 26 m after `x`. Its trees are felled, so call this after `treeWay`.
    void cutBack(const Curve& from, const Curve& to, const Curve& wide, double x) {
        const double hand = from(x) > to(x) ? 1 : -1;
        const auto heads = [&](double at) { return (from(at + 1.5) - from(at - 1.5)) / 3; };
        double x0 = x;
        for (double at = x; at < x + 26; at += 1) {
            const bool jump = std::any_of(pieces.begin(), pieces.end(), [&](const Piece& p) { return p.jump() && at > p.at - 6 && at < p.at + 10; });
            if (!jump && -hand * heads(at) > -hand * heads(x0)) x0 = at;
        }
        const double out = std::max(6.0, std::fabs(from(x0) - to(x0)) - wide(x0)), span = std::max(24.0, 1.35 * out + 12), x1 = x0 + span;
        const double y0 = from(x0), y1 = to(x1) + hand * (wide(x1) - 3), s0 = heads(x0), s1 = (to(x1 + 4) - to(x1 - 4)) / 8 - hand * 0.3;
        std::vector<Curve::Key> keys;
        for (double at = x0 - 10; at <= x1 + 10; at += 1) {
            const double u = std::max(0.0, std::min(1.0, (at - x0) / span)), h = u * u * (3 - 2 * u);
            keys.push_back({at, at < x0 ? from(at) : y0 + (y1 - y0) * h + span * (s0 * u * (1 - u) * (1 - u) + s1 * u * u * (u - 1)) + (at > x1 ? s1 * (at - x1) : 0)});
        }
        const Way w{"", "", "", x0, x1, Curve::through(keys), 1.8, surfaces::chopped, true};
        // Nothing in the wedge between the two hides the way out or the open run behind it. No sign either: a tree run has no marks.
        double fork = x0 + 6;
        while (fork < x1 - 4 && std::fabs(w.line(fork) - from(fork)) < 6.4) fork += 0.5;
        const double mid = (w.line(fork) + from(fork)) / 2;
        features.erase(std::remove_if(features.begin(), features.end(), [&](const Feature& f) {
            if (f.kind != Feature::Trunk && f.kind != Feature::Boulder) return false;
            const double at = (f.x0 + f.x1) / 2, y = (f.y0 + f.y1) / 2, big = (f.y1 - f.y0) / 2;
            return (at > x0 + 2 && at < x1 + 4 && std::fabs(y - w.line(at)) < clears(w, at) + big) || std::hypot(at - fork, y - mid) < 1.8 + big;
        }), features.end());
        cuts.push_back(w);
    }
    // Something to ride around, out on the run: firs, or rocks, close together from `left` to `right` m off the middle of the run, `deep` m down the hill.
    // It comes to a point uphill, where it is furthest from the nearer edge of the run. Two of them on different sides, each past the middle, and nobody gets by both without a turn.
    void island(double x, double left, double right, double deep = 9, bool stony = false) {
        const double edge = half(x), nose = left < -edge + 1 && right < edge ? right - 1.5 : right > edge - 1 && left > -edge ? left + 1.5 : (left + right) / 2, apart = stony ? 3.1 : 2.1;
        int n = 0;
        for (double y = left; y <= right + 0.01; y += apart) for (double d = 0; d < (stony ? 1 : deep); d += 3, ++n) {
            const double at = x + std::min(14.0, 0.8 * std::fabs(y - nose)) + d + 0.7 * std::sin(2.7 * n + x);
            if (stony) boulder(at, line(at) + y, 1.6 + 0.5 * std::sin(1.9 * n + x));
            else tree(at, line(at) + y + 0.35 * std::sin(1.7 * n + x));
        }
    }
    // One solid rock that stands out of the snow, `size` from its middle to its side.
    void boulder(double x, double y, double size) { features.push_back({Feature::Boulder, x - size, x + size, y - 0.9 * size, y + 0.9 * size, 0.9 * size, surfaces::rock}); }

    // A cliff with a rock standing at each end, so that a rider sees from above where it begins and where the way round is.
    void cliff(double x, double y0, double y1, double height, double run = 13) {
        ledges.push_back({x, y0, y1, height, run});
        boulder(ledges.back().lip(y0) - 0.5, y0 - 0.2, 0.55 + 0.2 * height);
        boulder(ledges.back().lip(y1) - 0.5, y1 + 0.2, 0.55 + 0.2 * height);
    }
    // Trees close along both sides of the line, two deep, where a run has only just been cut or never was.
    void hem(double x0, double x1, double apart = 3.6) {
        int i = 0;
        for (double x = x0; x < x1; x += apart, ++i)
            for (int out : {-1, 1}) for (int row : {0, 1}) {
                const double u = std::sin(12.9 * i + 5.3 * out + 7.7 * row), at = x + (wild.edge > 0 ? 2.2 : 1.3) * u, back = cove(at, out);
                const double y = line(at) + out * (half(at) + back + 1.4 + 2.6 * row + 0.9 * std::sin(8.1 * i + out + 3 * row));
                if (islandAt(at, back + 1.4 + 2.6 * row, out) < 0) continue;
                if (wild.edge > 0 && std::sin(at / 7.3 + 2 * out + wild.luck) + std::sin(at / 3.1 + 5 * out) < -0.9) continue;  // a gap in the hedge
                bool open = std::fabs(y) < side - 3;
                for (const Way& w : ways) open = open && !(at > w.x0 - 2 && at < w.x1 + 4 && std::fabs(y - w.line(at)) < w.half(at) + 0.8);
                for (const Feature& f : features) open = open && !(at > f.x0 - 0.9 && at < f.x1 + 0.9 && y > f.y0 - 0.9 && y < f.y1 + 0.9);
                for (const Ledge& e : ledges) open = open && !(std::fabs(at - e.x) < 3 && y > e.y0 && y < e.y1);
                if (open && !(row && u > 0.5)) { tree(at, y); features.back().young = wild.edge > 0 && !row && u < 0.1; }
            }
    }

    // A jump that lands downhill, with a line painted along its lip, and one where the landing begins if there is a gap before it. Its run up has to climb less than the hill
    // falls, or whoever stops on it is stuck: tests/test_landings.cpp looks for that.
    void flowJump(double lip, double y, double width, const Rise& shape, bool painted = true) {
        jumps.push_back({lip, y, width / 2, shape});
        if (painted) paintAcross(lip - 0.3, y, width / 2);
        if (painted && shape.gap > 0) paintAcross(lip + shape.gap + 0.3, y, width / 2);
    }

    // Park pieces. x is the lip of a jump or the near end of a box.
    void box(double x, double y, double len, double width, double h) {
        features.push_back({Feature::Lead, x - 6, x, y - width / 2 - 0.4, y + width / 2 + 0.4, h + 0.02, surfaces::groomed});
        features.push_back({Feature::Box, x + 0.15, x + 0.15 + len, y - width / 2, y + width / 2, h, surfaces::metal});
    }
    // A rail, from the same place as a box. The board rests on it for as long as any of the base is over the metal, and
    // past the metal's own edge it starts to tip off. `gap` metres of air before it make it one to hop or fly onto.
    void rail(double x, double y, double len, double h, double bar, double gap = 0) {
        if (gap > 0) jump(x, y, 5, h + 0.05, 2);
        else features.push_back({Feature::Lead, x - 6, x, y - 0.9, y + 0.9, h + 0.02, surfaces::groomed});
        const double from = x + std::max(gap, 0.15), reach = bar / 2 + Feature::baseHalf;
        features.push_back({Feature::Rail, from, from + len, y - reach, y + reach, h, surfaces::metal, bar});
    }
    // A box or a rail (`bar` over 0) that bends and goes up and down. `swings` are how far aside it is, m, and `heights` how high over the snow, both at
    // even distances from its near end to its far one, and round from one to the next. `speed` is what its bends lean for, m/s. With no `gap` there is a ramp of snow up to it, else a kicker
    // that far in front, and below 0 nothing: then it has to begin level with the snow, to be ridden onto. `aims` is how much further to the right its far end is, in one
    // straight line from the near one. Call this after `wander`, or it doesn't bend with the run.
    void bent(double x, double y, double len, double width, double bar, const std::vector<double>& swings, std::vector<double> heights, double gap = 0, double speed = 17, double aims = 0) {
        // Every swing is half a wave, and where the run goes across the hill they swing about the way it goes.
        std::vector<Curve::Key> keys, way;
        for (size_t i = 0; i < swings.size(); ++i) keys.push_back({len * double(i) / double(std::max<size_t>(1, swings.size() - 1)), swings[i]});
        const Curve aside = keys.empty() ? Curve(0) : Curve(keys);
        const double from = x + std::max(gap, 0.0);
        for (double u = -4; u <= len + 4; u += 1) way.push_back({u, aside(u) + aims * u / len + line(from + u) - line(from)});
        if (heights.size() < 2) heights = {heights.empty() ? 0.35 : heights[0], heights.empty() ? 0.35 : heights[0]};
        MetalLine b;
        b.half = bar > 0 ? bar / 2 : width / 2;
        std::vector<Curve::Key> ups;
        for (size_t i = 0; i < heights.size(); ++i) ups.push_back({len * double(i) / double(heights.size() - 1), heights[i]});
        b.up = Curve::through(ups);
        b.off = Curve::through(way);
        std::vector<Curve::Key> lean, high;
        double most = 0, out = 0, tall = 0;
        for (double u = 0; u <= len + 0.01; u += 0.5) {
            const double w = 1.5, turn = (b.off(u + w) - 2 * b.off(u) + b.off(u - w)) / (w * w), t = b.stretch(u);
            const double ends = std::max(0.0, std::min(1.0, std::min(u, len - u) / 4)), slant = b.off(u + 0.5) - b.off(u - 0.5), at = x + std::max(gap, 0.0) + u, goes = (line(at + 1) - line(at - 1)) / 2;
            // Off the way the run goes the hill leans across it, so there it is held level.
            const double level = -(slant - goes * cut(at)) * std::tan(pitch(at) / 57.29577951308232) / t;
            const double lies = level + ends * ends * (3 - 2 * ends) * std::max(-0.55, std::min(0.55, -turn / (t * t * t) * speed * speed / 15.3));  // right end up for a bend to the left
            lean.push_back({u, lies});
            high.push_back({u, b.up(u) + ends * ends * (3 - 2 * ends) * std::max(0.0, std::fabs(lies) * b.half + 0.1 - b.up(u))});  // the low side of a bend stays out of the snow
            tall = std::max(tall, high.back().value);
            most = std::max(most, std::fabs(aside(u + w) - 2 * aside(u) + aside(u - w)));
            out = std::max(out, std::fabs(b.off(u)) + b.half * t);
        }
        b.lean = Curve::through(lean);
        b.up = Curve::through(high);
        if (most > 0.005) b.dish = Curve({{0, 0}, {3, 0.12 / b.half}, {len - 3, 0.12 / b.half}, {len, 0}});
        const double first = b.up(0), wide = 2 * b.half, on = y + aside(0);  // the way up to it leads to where it begins
        const double room = 0.5 + 6 * std::fabs(aims) / len;  // wider for a piece that is come up to from the side
        if (gap > 0) jump(x, on, std::max(5.0, 9 * first), first + 0.1, wide + 1.6);
        else if (gap == 0) features.push_back({Feature::Lead, x - std::max(6.0, 18 * first), x, on - b.half - room, on + b.half + room, first + 0.02, surfaces::groomed});
        const double begins = x + std::max(gap, 0.15), reach = out + (bar > 0 ? Feature::baseHalf : 0);
        features.push_back({bar > 0 ? Feature::Rail : Feature::Box, begins, begins + len, y - reach, y + reach, tall, surfaces::metal, bar});
        features.back().bend = std::make_shared<const MetalLine>(std::move(b));
    }
    // A bed of low bare rock. A board can cross one stone at speed, but drags to a stop over
    // three or four, so boxes and jumps are the ways over.
    void rockBed(double x0, double x1, double y0, double y1) {
        const int along = std::max(1, int((x1 - x0) / 2.2 + 0.5)), across = std::max(1, int((y1 - y0) / 1.9 + 0.5));
        const double len = (x1 - x0) / along, wide = (y1 - y0) / across;
        for (int j = 0; j < across; ++j)
            for (int i = 0; i < along; ++i) {
                const double u = std::sin(37.0 * j + 11.0 * i + y0), v = std::sin(23.0 * i + 5.0 * j + x0);  // uneven, but the same every time
                const double x = x0 + (i + 0.5) * len + 0.35 * u, y = y0 + (j + 0.5) * wide, a = len * (0.5 + 0.06 * v), b = wide * (0.5 + 0.05 * u);
                features.push_back({Feature::Rock, x - a, x + a, std::max(y0, y - b), std::min(y1, y + b), 0.15 + 0.03 * v, surfaces::rock});
            }
    }
    // A kicker of snow `len` long up to a lip of height h, `gap` metres of air, then a raised box.
    void jumpToBox(double lip, double y, double len, double h, double gap, double boxLen, double width, double boxHigh) {
        jump(lip, y, len, h, width + 1.6);
        features.push_back({Feature::Box, lip + gap, lip + gap + boxLen, y - width / 2, y + width / 2, boxHigh, surfaces::metal});
    }
    // A big jump, with its deck `below` lower than the lip so that nobody clips it on the way out.
    void tabletop(double x0, double lip, double deck, double landing, double y, double width, double h, double below = 0.3) {
        tables.push_back({x0, lip, lip + deck, lip + deck + landing, y, width / 2, h - below});
        jump(lip, y, lip - x0, below, width);
    }
    void jump(double x, double y, double len, double h, double width = 5, const Surface& on = surfaces::groomed) {
        features.push_back({Feature::Ramp, x - len, x, y - width / 2, y + width / 2, h, on});
    }
};

}  // namespace board
