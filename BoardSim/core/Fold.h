// Land that changes its shape as it is ridden: slowly, from one lasting shape to the next. Any level can have it, by
// giving `Layout::folds`. The land then goes on far past the run, with mountains of its own (`Scenery::range`), and a move bends all of it
// beyond some place at once. By the time the rider gets there it has settled, and they ride what it has become.
//
// Underneath, the hill never moves: riding, tracks, trees, shadows and other riders all stay on the plain hill that
// Courses.h gives. What changes is how it is seen and how it is felt. For the eye it is bent along its line like a strip of
// paper, held still where the rider is: a host sends `rows` to its shaders once a picture and bends every corner it draws
// with Look/fold.hlsl. For the body, snow that has turned is on the hill at rest the same as gravity leaning the other way
// (`down`, unless the land keeps its hold on them, see `Fold::heavy`), and a rider carried round a bend is pressed into it or lifted off it (`turns`, `curls`).
//
// How far a move has come depends only on where the rider is. Stop, and the world stops. Ghosts, saved spots and friends
// need nothing more, and each player sees the land folded round themselves.
#pragma once
#include "Layout.h"
#include <array>
#include <functional>

namespace board {

struct Turned {  // a rotation as a quaternion, with cross() as in BoardSim.h
    Vec3 v; double w = 1;
    Vec3 operator()(const Vec3& a) const { return a + cross(v, cross(v, a) + a * w) * 2; }
    Turned operator*(const Turned& o) const { return {v * o.w + o.v * w + cross(v, o.v), w * o.w - dot(v, o.v)}; }
    Turned back() const { return {v * -1.0, w}; }
    static Turned by(const Vec3& rad) {
        const double a = length(rad);
        return a < 1e-12 ? Turned{} : Turned{rad * (std::sin(a / 2) / a), std::cos(a / 2)};
    }
};

class Folding {
public:
    static constexpr int count = 128, behind = 48;  // rows, and how many of them lie behind the rider
    static constexpr double step = 14;              // m between them
    static constexpr double wide = 124;             // of the land that a curl rolls up. Past that it goes straight on

    static constexpr int numbers = 28, lifts = 4;   // of a row in the table that `rows` gives, and how often in a row heaves are given

    // What has an edge and has yet to come up (Heave::sharp), by its own height at `points` even steps. The nearest `strips` of them stand in the
    // last texel of the rows, `count / strips` each: where it begins, its step, how far
    // it reaches and over how much it comes down first, then four heights in each. What is further off than all of those is drawn as if it were there.
    static constexpr int strips = 16, points = (count / strips - 1) * 4;
    static_assert(points == Heave::cuts + 1, "a strip has every corner of its heave");
    struct Strip { double x0 = 0, step = 0; const Heave* of = nullptr; std::array<double, size_t(points)> up{}; };

    // `half`: how far to each side of the line the heaves go, see Layout.
    void set(std::vector<Fold> folds, double length, std::function<Vec3(double)> line, std::vector<Heave> heaves = {}, double half = 16, std::vector<Straight> straight = {}) {
        folds_ = std::move(folds);
        straight_ = std::move(straight);
        heaves_ = std::move(heaves);
        half_ = half;
        keepsAway_ = onlyCurls_ = true;
        for (const Fold& f : folds_) for (double x = first; x < length + 1300; x += step / 2) keepsAway_ = keepsAway_ && f.rise(x) == 0 && f.turn(x) == 0 && f.curl(x) == 0;
        for (const Fold& f : folds_) for (double x = first; x < length + 1300; x += step / 2) onlyCurls_ = onlyCurls_ && f.rise(x) == 0 && f.turn(x) == 0;
        rows_.clear();
        if (still()) return;
        for (double x = first; x < length + 1300; x += step) line_.push_back(line(x));
        if (empty()) return;
        const double h = 0.5, end = length + 400;
        const Turned last = lie(end, end).back();
        for (int i = 0; i < int(length) + 400; ++i) {
            const Turned here = lie(i, i), on = lie(i - h, i).back() * lie(i + h, i);
            bool upright = false;
            for (const Fold& f : folds_) upright = upright || (f.rights && i >= f.to);
            felt_.push_back({upright ? last * here : here, lie(i, i, true), on.v * (2 * (on.w < 0 ? -1 : 1) / (2 * h)), curl(i, i, true)});
        }
    }
    bool empty() const { return folds_.empty(); }                       // no land without end that bends,
    bool still() const { return folds_.empty() && heaves_.empty(); }    // and nothing on the hill ever moves
    double half() const { return half_; }
    // How far down the hill what `Fold::zips` has shut, and how far ahead of that it still stands as far open as it can.
    mutable double shut = -1e9;
    static constexpr double shuts = 12, opens = 130, openest = 0.62;
    double zipped(double x) const { return 1 - (1 - openest) * smooth((x - shut - shuts) / (opens - shuts)); }
    double seaFrom = 0, seaTo = 0, seaWash = 1;  // as in Layout, for FoldSea in Look/fold.hlsl
    // Whether far land stays as far as it lies at rest, so that a host can draw it plainer. Rolling about the line keeps every
    // distance to somebody on it. Any other bend can bring land from far off close by.
    bool keepsAway() const { return keepsAway_; }
    // The same where sides also roll up over the line. Whatever is hundreds of metres down the hill still is, so it can be drawn plainer. But it is
    // seen in another direction than it lies, so a host must not leave out single things for lying out of the picture.
    bool onlyCurls() const { return onlyCurls_; }
    // Whether any land between x0 and x1 is seen elsewhere than it lies, by the last `rows`. What isn't can be left out when it is out of sight.
    bool bent(double x0, double x1) const {
        if (rows_.empty()) return false;
        const auto place = [&](double x) { return std::max(0, std::min(count - 1, int(std::floor((x - rows_[0].rest.x) / step)))); };
        for (const Strip& s : strips_) if (s.step > 0 && s.x0 < x1 && s.x0 + s.step * points > x0) return true;
        for (int i = place(x0), last = std::min(count - 1, place(x1) + 1); i <= last; ++i) {
            const Row& r = rows_[size_t(i)];
            if (length(r.seen - r.rest) > 0.05 || length(r.turned.v) > 1e-4 || std::fabs(r.curl) > 1e-6 || std::fabs(r.roll) > 1e-4) return true;
            for (const Lift& l : r.missing) if (std::fabs(l.up) + std::fabs(l.lean) * half_ + std::fabs(l.wall) * Heave::wallTop(half_) > 0.05) return true;
        }
        return false;
    }

    // What heaves make of the snow at one place down the hill: how much higher it is, and how much it leans, rise over run.
    struct Lift {
        double up = 0, lean = 0, wall = 0;  // and how much of Heave::wall stands there
        double at(double off, double half) const {
            const double y = std::max(-half, std::min(half, off)), out = std::fabs(off) - half;
            return (up + std::fabs(lean) * half - lean * y) * (1 - smooth(out / Heave::side)) + (wall == 0 ? 0 : std::fabs(wall) * Heave::wallAt(wall < 0 ? -off : off, half));
        }
    };
    // All of them but those with an edge, which reach less far to the side.
    static Lift lifted(const std::vector<Heave>& heaves, double x) {
        Lift all;
        for (const Heave& h : heaves) if (!h.sharp) { all.up += h.up(x); all.wall += h.wall(x); if (const double a = h.lean(x); a != 0) all.lean += std::tan(a * deg); }
        return all;
    }

    // The air for Look/ink.hlsl: clear enough that land far off is still ink and not mist.
    double mist(double as) const { return empty() ? as : as - 0.8; }

    // The snow someone is on, against the hill at rest: how it lies in the world, how it goes on turning, rad/m down the
    // hill about each axis, and the same for each metre to the right. `pull` is the part of `lies` that gravity does not follow.
    struct Felt { Turned lies, pull; Vec3 turns; double curls = 0; };
    Felt felt(double x, double y) const {
        if (empty()) return {};
        const double at = std::max(0.0, std::min(double(felt_.size()) - 1.001, x));
        const size_t i = size_t(at);
        const double t = at - double(i);
        const Felt &a = felt_[i], &b = felt_[i + 1];
        Felt f{mixed(a.lies, b.lies, t), mixed(a.pull, b.pull, t), a.turns + (b.turns - a.turns) * t, a.curls + (b.curls - a.curls) * t};
        const double up = f.curls * middle(y - line(x).y);
        f.lies = f.lies * Turned::by({up, 0, 0});
        f.pull = f.pull * Turned::by({up, 0, 0});
        f.turns = Turned::by({up, 0, 0}).back()(f.turns);
        return f;
    }
    // The way things fall there, and the way up, seen from the hill at rest.
    Vec3 down(double x, double y) const { return felt(x, y).pull.back()({0, 0, -1}); }
    Vec3 up(double x, double y) const { return down(x, y) * -1.0; }

    // For whoever plays the sound of it: how many moves have begun, and how fast the land is going, from 0 at rest
    // to 1 half way through a move, for someone who keeps riding.
    // How tightly the land will ever be bent near x at rest, 1/m. What stands on it must stay lower than that circle's middle.
    double tight(double x) const {
        double most = 0;
        for (const Fold& f : folds_) for (double d = -60; d <= 60; d += 20) most = std::max(most, std::fabs(f.rise(x + d + 10) - f.rise(x + d - 10)) * deg / 20);
        return most;
    }
    double view(double x) const { double all = 0; for (const Fold& f : folds_) all += f.view(x); return all; }
    int begun(double x) const { int n = 0; for (const Fold& f : folds_) n += x >= f.from; for (const Heave& h : heaves_) n += x >= h.from; return n; }
    double moving(double x) const {
        double most = 0;
        for (const Fold& f : folds_) most = std::max(most, (done(f, x + 0.5) - done(f, x - 0.5)) * (f.to - f.from) / 1.8);
        for (const Heave& h : heaves_) most = std::max(most, 0.45 * (done(h, x + 0.5) - done(h, x - 0.5)) * (h.to - h.from) / 1.8);
        return std::min(1.0, most);
    }

    // One row across the land: where its middle lies at rest and where it is seen, how it is turned, how it curls, 1/m, how it is
    // rolled about the line before it is turned, rad, and how much lower than at rest it is yet, from the row on in even steps to the
    // next. The roll has a number of its own because between two rows it may go so far round that the land can't be drawn straight across.
    struct Row { Vec3 rest, seen; Turned turned; double curl = 0, roll = 0; std::array<Lift, lifts> missing; };
    Row row(int i) const { return rows_[size_t(i)]; }

    // The rows for someone at x and y, who finds the snow under them where the hill at rest has it. `numbers` each,
    // for a texture `count` high and seven texels wide: seen and curl, the rotation, rest and roll, four heights, four slopes, four walls and the strips. All
    // on the simulation's axes.
    const float* rows(double x, double y) const {
        rows_.assign(size_t(count), {});
        const Vec3 mid = line(x);
        const double c = curl(x, x), off = y - mid.y;
        const Turned back = (lie(x, x) * Turned::by({c * middle(off), 0, 0})).back();
        const Vec3 held{0, off, 0}, root = mid + held - (Turned::by({c * middle(off), 0, 0}).back())(curled(held, c));
        rows_[size_t(behind)] = {mid, root, back * tipped(x, x), c, roll(x, x), {}};
        for (int way : {1, -1}) {
            for (int i = behind + way; i >= 0 && i < count; i += way) {
                Row& to = rows_[size_t(i)];
                const Row& from = rows_[size_t(i - way)];
                const double at = x + (i - behind) * step;
                to.rest = line(at);
                to.seen = from.seen;
                // The line between two rows bends, so it is followed in short steps.
                constexpr int parts = 7;
                Vec3 was = from.rest;
                for (int k = 1; k <= parts; ++k) {
                    const double end = at - way * step * (1 - double(k) / parts);
                    const Vec3 next = from.rest + (to.rest - from.rest) * (double(k) / parts);
                    to.seen = to.seen + (back * lie(end - way * step / parts / 2, x))(next - was);
                    was = next;
                }
                to.turned = back * tipped(at, x);
                to.roll = roll(at, x);
                if (dot(to.turned.v, from.turned.v) + to.turned.w * from.turned.w < 0) to.turned = {to.turned.v * -1.0, -to.turned.w};
                to.curl = curl(at, x);
            }
        }
        cut(x);
        if (!heaves_.empty()) for (int i = 0; i < count; ++i) for (int k = 0; k < lifts; ++k) rows_[size_t(i)].missing[size_t(k)] = missing(x + (i - behind + double(k) / lifts) * step, x);
        sent_.clear();
        for (const Row& r : rows_) {
            for (double v : {r.seen.x, r.seen.y, r.seen.z, r.curl, r.turned.v.x, r.turned.v.y, r.turned.v.z, r.turned.w, r.rest.x, r.rest.y, r.rest.z, r.roll}) sent_.push_back(float(v));
            for (const Lift& l : r.missing) sent_.push_back(float(l.up));
            for (const Lift& l : r.missing) sent_.push_back(float(l.lean));
            for (const Lift& l : r.missing) sent_.push_back(float(l.wall));
            const size_t at = size_t(&r - rows_.data()), each = size_t(count / strips), in = at % each;
            const Strip& strip = strips_[at / each];
            for (size_t k = 0; k < 4; ++k) sent_.push_back(float(in ? strip.up[(in - 1) * 4 + k] : !strip.of ? 0 : k == 0 ? strip.x0 : k == 1 ? strip.step : k == 2 ? strip.of->half : strip.of->soft));
        }
        return sent_.data();
    }
    // The other way round: the spot on the hill at rest that is seen at `at`. `p` is where to start looking. False where none is found.
    bool lying(const Vec3& at, Vec3& p) const {
        for (int i = 0; i < 12; ++i) {
            const Vec3 now = seen(p), miss = at - now;
            if (length(miss) < 0.05) return true;
            const double e = 0.05;
            const Vec3 a = (seen(p + Vec3{e, 0, 0}) - now) * (1 / e), b = (seen(p + Vec3{0, e, 0}) - now) * (1 / e), c = (seen(p + Vec3{0, 0, e}) - now) * (1 / e);
            const double d = dot(a, cross(b, c));
            if (std::fabs(d) < 0.02) return false;
            const Vec3 go{dot(miss, cross(b, c)) / d, dot(a, cross(miss, c)) / d, dot(a, cross(b, miss)) / d};
            p = p + go * std::min(1.0, 8 / std::max(1e-9, length(go)));
        }
        return false;
    }
    // The same without knowing where to start.
    bool found(const Vec3& at, Vec3& p) const {
        p = at;
        if (lying(at, p)) return true;
        double best = 1e9;
        Vec3 from;
        for (int i = -16; i <= 16; ++i) for (int up = 0; up < 6; ++up) {
            const Vec3 q{at.x + 12.0 * i, at.y, line(at.x + 12.0 * i).z + 12.0 * up}, miss = seen(q) - at;
            if (const double off = length(miss); off < best) { best = off; from = q; }
        }
        p = from;
        return lying(at, p);
    }
    // What Look/fold.hlsl does with them: where a spot on the hill at rest is seen. For tests, and for sounds or names over heads.
    Vec3 seen(const Vec3& p) const {
        if (rows_.empty()) return p;  // nobody has asked for them yet, or nothing folds
        const double k = (p.x - rows_[0].rest.x) / step;
        const int i = std::max(0, std::min(count - 2, int(std::floor(k))));
        const Row &one = rows_[size_t(i)], &two = rows_[size_t(i) + 1];
        const double t = k - i, in = std::max(0.0, std::min(1.0, t)), at = in * lifts;
        const int part = std::min(lifts - 1, int(at));
        const Lift &l = one.missing[size_t(part)], &m = part + 1 < lifts ? one.missing[size_t(part) + 1] : two.missing[0];
        const Lift low{l.up + (m.up - l.up) * (at - part), l.lean + (m.lean - l.lean) * (at - part), l.wall + (m.wall - l.wall) * (at - part)};
        const Vec3 mid = one.rest + (two.rest - one.rest) * t, off = p - mid - Vec3{0, 0, low.at(p.y - mid.y, half_) + edged(p.x, p.y - mid.y)};
        const Turned over = Turned::by({one.roll + (two.roll - one.roll) * in, 0, 0});
        const auto from = [&](const Row& r) { return r.seen + r.turned(mid - r.rest + over(curled(off, r.curl))); };
        const Vec3 a = from(one), b = from(two);
        return a + (b - a) * smooth(t);
    }

private:
    static constexpr double deg = 1 / 57.29578, first = -900;
    std::vector<Fold> folds_;
    std::vector<Heave> heaves_;
    std::vector<Straight> straight_;
    double half_ = 16;
    bool keepsAway_ = true, onlyCurls_ = true;
    std::vector<Vec3> line_;    // the middle of the hill, every `step`
    std::vector<Felt> felt_;    // for the middle of the hill, every metre
    mutable std::vector<Row> rows_;  // the last ones asked for
    mutable std::vector<float> sent_;
    mutable std::array<Strip, size_t(strips)> strips_{};

    static double smooth(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
    static Turned mixed(const Turned& a, const Turned& b, double t) {
        const double s = dot(a.v, b.v) + a.w * b.w < 0 ? -t : t;
        const Turned q{a.v * (1 - t) + b.v * s, a.w * (1 - t) + b.w * s};
        const double k = 1 / std::sqrt(dot(q.v, q.v) + q.w * q.w);
        return {q.v * k, q.w * k};
    }
    Vec3 line(double x) const {
        const double k = (x - first) / step;
        const int i = std::max(0, std::min(int(line_.size()) - 2, int(std::floor(k))));
        return line_[size_t(i)] + (line_[size_t(i) + 1] - line_[size_t(i)]) * (k - i);
    }
    // How much of a move is done, 0 to 1. Something that heavy starts slowly, and it takes longest to settle, so that
    // what the rider is about to reach has all but stopped.
    template <class Move> static double done(const Move& f, double rider) {
        const double t = std::max(0.0, std::min(1.0, (rider - f.from) / (f.to - f.from))), u = 1 - std::pow(1 - t, 1.3);
        return u * u * (3 - 2 * u);
    }
    // The place whose bend the land at x has for someone at `rider`: its own, or for what now goes straight on behind them, that of where it begins.
    double as(double x, double rider) const {
        for (const Straight& s : straight_) if (rider >= s.from) x = std::max(x, s.before);
        return x;
    }
    // How the land lies at x for someone at `rider`: rolled, then raised, then turned to where it goes.
    Turned lie(double x, double rider, bool heavy = false) const {
        return tipped(x, rider, heavy) * Turned::by({roll(x, rider, heavy), 0, 0});
    }
    // The same without the roll, and the roll.
    Turned tipped(double x, double rider, bool heavy = false) const {
        double turn = 0, rise = 0;
        x = as(x, rider);
        for (const Fold& f : folds_) if (const double k = done(f, rider); k > 0 && (f.heavy || !heavy)) { turn += k * f.turn(x); rise += k * f.rise(x); }
        return Turned::by({0, 0, turn * deg}) * Turned::by({0, -rise * deg, 0});
    }
    double roll(double x, double rider, bool heavy = false) const {
        double bank = 0;
        x = as(x, rider);
        for (const Fold& f : folds_) if (const double k = done(f, rider); k > 0 && (f.heavy || !heavy)) bank += f.comes > 0 ? f.bank(x - (1 - k) * f.comes) : k * f.bank(x);
        return -bank * deg;
    }
    void cut(double rider) const {
        strips_ = {};
        size_t n = 0;
        for (const Heave& h : heaves_) {
            const double k = h.sharp ? 1 - done(h, rider) : 0;
            if (k <= 0) continue;
            if (n == strips_.size()) break;
            Strip& s = strips_[n++];
            s.of = &h; s.x0 = h.up.first(); s.step = (h.up.last() - s.x0) / (points - 1);
            for (int j = 0; j < points; ++j) s.up[size_t(j)] = k * h.up(s.x0 + j * s.step);
        }
    }
    // How much of them is missing there. The first and last step are the edges, and round as Curve::through makes them. `off` is m from the line.
    double edged(double x, double off) const {
        double all = 0;
        for (const Strip& s : strips_) if (const double at = s.of ? (x - s.x0) / s.step : -1; at >= 0 && at < points - 1) { const size_t j = size_t(at); const double t = at - double(j); all += (s.up[j] + (s.up[j + 1] - s.up[j]) * (j == 0 || j == size_t(points - 2) ? smooth(t) : t)) * s.of->across(off); }
        return all;
    }
    // How much of what heaves will make of the snow at x is still to come, but for those with an edge, which the strips have.
    Lift missing(double x, double rider) const {
        Lift all;
        for (const Heave& h : heaves_) if (h.sharp) continue; else if (h.comes > 0) {  // it is seen where it has got to, and at first taller than it will be
            const double k = done(h, rider), from = x - (1 - k) * h.comes, tall = std::min(1.0, 3 * k) * (1 + 1.8 * (1 - k));
            if (k >= 1) continue;
            all.up += h.up(x) - tall * h.up(from);
            all.wall += h.wall(x) - tall * h.wall(from);
            all.lean += std::tan(h.lean(x) * deg) - tall * std::tan(h.lean(from) * deg);
        } else if (const double k = 1 - done(h, rider); k > 0) { all.up += k * h.up(x); all.wall += k * h.wall(x); if (const double a = h.lean(x); a != 0) all.lean += k * std::tan(a * deg); }
        return all;
    }
    double curl(double x, double rider, bool felt = false) const {
        double all = 0;
        x = as(x, rider);
        for (const Fold& f : folds_) if (const double k = done(f, rider); k > 0 && !(felt && f.zips)) all += k * f.curl(x) * (f.zips ? zipped(x) : 1) * deg / wide;
        return all;
    }
    static double middle(double off) { return std::max(-wide / 2, std::min(wide / 2, off)); }  // as far as a curl reaches
    static Vec3 curled(const Vec3& off, double c) {
        const double y = middle(off.y), out = off.y - y, a = y * c, s = std::sin(a), h = std::sin(a / 2);
        const double along = std::fabs(c) < 1e-6 ? y : s / c, over = std::fabs(c) < 1e-6 ? 0 : 2 * h * h / c;
        return {off.x, along + out * std::cos(a) - off.z * s, over + out * s + off.z * std::cos(a)};
    }
};

}  // namespace board
