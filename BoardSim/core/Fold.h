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

    void set(std::vector<Fold> folds, double length, std::function<Vec3(double)> line) {
        folds_ = std::move(folds);
        if (empty()) return;
        for (double x = first; x < length + 1300; x += step) line_.push_back(line(x));
        const double h = 0.5;
        for (int i = 0; i < int(length) + 400; ++i) {
            const Turned here = lie(i, i), on = lie(i - h, i).back() * lie(i + h, i);
            bool upright = false;
            for (const Fold& f : folds_) upright = upright || (f.rights && i >= f.to);
            felt_.push_back({upright ? Turned{} : here, lie(i, i, true), on.v * (2 * (on.w < 0 ? -1 : 1) / (2 * h)), curl(i, i)});
        }
    }
    bool empty() const { return folds_.empty(); }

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
    int begun(double x) const { int n = 0; for (const Fold& f : folds_) n += x >= f.from; return n; }
    double moving(double x) const {
        double most = 0;
        for (const Fold& f : folds_) most = std::max(most, (done(f, x + 0.5) - done(f, x - 0.5)) * (f.to - f.from) / 1.8);
        return std::min(1.0, most);
    }

    // One row across the land: where its middle lies at rest and where it is seen, how it is turned, and how it curls, 1/m.
    struct Row { Vec3 rest, seen; Turned turned; double curl = 0; };
    Row row(int i) const { return rows_[size_t(i)]; }

    // The rows for someone at x and y, who finds the snow under them where the hill at rest has it. Twelve numbers each,
    // for a texture `count` high and three texels wide: seen and curl, the rotation, rest and nothing. All on the
    // simulation's axes.
    const float* rows(double x, double y) const {
        rows_.assign(size_t(count), {});
        const Vec3 mid = line(x);
        const double c = curl(x, x), off = y - mid.y;
        const Turned back = (lie(x, x) * Turned::by({c * middle(off), 0, 0})).back();
        const Vec3 held{0, off, 0}, root = mid + held - (Turned::by({c * middle(off), 0, 0}).back())(curled(held, c));
        rows_[size_t(behind)] = {mid, root, back * lie(x, x), c};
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
                to.turned = back * lie(at, x);
                if (dot(to.turned.v, from.turned.v) + to.turned.w * from.turned.w < 0) to.turned = {to.turned.v * -1.0, -to.turned.w};
                to.curl = curl(at, x);
            }
        }
        sent_.clear();
        for (const Row& r : rows_)
            for (double v : {r.seen.x, r.seen.y, r.seen.z, r.curl, r.turned.v.x, r.turned.v.y, r.turned.v.z, r.turned.w, r.rest.x, r.rest.y, r.rest.z, 0.0}) sent_.push_back(float(v));
        return sent_.data();
    }
    // What Look/fold.hlsl does with them: where a spot on the hill at rest is seen. For tests, and for sounds or names over heads.
    Vec3 seen(const Vec3& p) const {
        if (rows_.empty()) return p;  // nobody has asked for them yet, or nothing folds
        const double k = (p.x - rows_[0].rest.x) / step;
        const int i = std::max(0, std::min(count - 2, int(std::floor(k))));
        const auto from = [&](const Row& r) { return r.seen + r.turned(curled(p - r.rest, r.curl)); };
        const Vec3 a = from(rows_[size_t(i)]), b = from(rows_[size_t(i) + 1]);
        return a + (b - a) * smooth(k - i);
    }

private:
    static constexpr double deg = 1 / 57.29578, first = -900;
    std::vector<Fold> folds_;
    std::vector<Vec3> line_;    // the middle of the hill, every `step`
    std::vector<Felt> felt_;    // for the middle of the hill, every metre
    mutable std::vector<Row> rows_;  // the last ones asked for
    mutable std::vector<float> sent_;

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
    static double done(const Fold& f, double rider) {
        const double t = std::max(0.0, std::min(1.0, (rider - f.from) / (f.to - f.from))), u = 1 - std::pow(1 - t, 1.3);
        return u * u * (3 - 2 * u);
    }
    // How the land lies at x for someone at `rider`: rolled, then raised, then turned to where it goes.
    Turned lie(double x, double rider, bool heavy = false) const {
        double turn = 0, rise = 0, bank = 0;
        for (const Fold& f : folds_) if (const double k = done(f, rider); k > 0 && (f.heavy || !heavy)) { turn += k * f.turn(x); rise += k * f.rise(x); bank += k * f.bank(x); }
        return Turned::by({0, 0, turn * deg}) * Turned::by({0, -rise * deg, 0}) * Turned::by({-bank * deg, 0, 0});
    }
    double curl(double x, double rider) const {
        double all = 0;
        for (const Fold& f : folds_) if (const double k = done(f, rider); k > 0) all += k * f.curl(x) * deg / wide;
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
