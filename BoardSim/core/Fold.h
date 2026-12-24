// Land that folds as it is ridden. The hill itself never moves: riding, tracks, trees and other riders all
// stay on the plain hill that Courses.h gives. What folds is how it is seen. The hill is bent along its line like a strip
// of paper, held still where the rider is, so that nothing near them moves and the far end swings by hundreds of
// metres. A host sends `rows` to its shaders once a picture and bends every corner it draws with Look/fold.hlsl.
//
// How far each stretch bends depends only on where it is and where the rider is. Stop, and the world stops. Ghosts,
// saved spots and friends need nothing more, and each player sees the land folded round themselves.
//
// What is left of a fold once it is reached is felt. The snow under the rider then really has turned, which on
// the hill at rest is the same as gravity leaning the other way (`down`), and a rider carried round a bend is pressed
// into it or lifted off it (`turns`).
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
    static constexpr int count = 128, behind = 28;  // rows, and how many of them lie behind the rider
    static constexpr double step = 7;               // m between them
    static constexpr double wide = 230;             // a curl reaches this far to each side and goes straight on after it

    void set(std::vector<Fold> folds, std::vector<Swell> swells, double length, std::function<Vec3(double)> line) {
        folds_ = std::move(folds);
        swells_ = std::move(swells);
        if (empty()) return;
        line_.clear();
        for (double x = first; x < length + 700; x += step) line_.push_back(line(x));
        lies_.assign(1, {});
        for (int i = 0; i < int(length) + 400; ++i) lies_.push_back(lies_.back() * Turned::by(turns(i + 0.5)));
    }
    bool empty() const { return folds_.empty() && swells_.empty(); }

    // The air for Look/ink.hlsl: clear enough that land over the rider's head is still ink and not mist.
    double mist(double as) const { return empty() ? as : as - 0.8; }

    // How the land lies in the world where someone is, against the hill at rest.
    Turned lies(double x) const {
        if (empty() || x <= 0) return {};
        const size_t i = std::min(size_t(x), lies_.size() - 1);
        return lies_[i] * Turned::by(turns(x) * (std::min(x, double(lies_.size() - 1)) - double(i)));
    }
    // The way things fall there, and the way up, seen from the hill at rest.
    Vec3 down(double x) const { return lies(x).back()({0, 0, -1}); }
    Vec3 up(double x) const { return down(x) * -1.0; }
    // How the land goes on turning there, rad/m.
    Vec3 turns(double x) const {
        Vec3 all;
        for (const Fold& f : folds_) if (x > f.x0 && x < f.x1) all = all + bend(f, 0) * share(f, x);
        return all;
    }

    // One row across the land: where its middle lies at rest and where it is seen, how it is turned, and how it curls, 1/m.
    struct Row { Vec3 rest, seen; Turned turned; double curl = 0; };
    Row row(int i) const { return rows_[size_t(i)]; }

    // The rows for someone at x. Twelve numbers each, for a texture `count` high and three texels wide:
    // seen and curl, the rotation, rest and nothing. All on the simulation's axes.
    const float* rows(double x) const {
        rows_.assign(size_t(count), {});
        rows_[size_t(behind)] = {line(x), line(x), {}, curl(x, x)};
        for (int way : {1, -1}) {
            for (int i = behind + way; i >= 0 && i < count; i += way) {
                const Row& from = rows_[size_t(i - way)];
                Row& to = rows_[size_t(i)];
                const double at = x + (i - behind) * step;
                const Vec3 half = bends(at - way * step / 2, x) * (way * step / 2);
                const Turned middle = from.turned * Turned::by(half);
                to.rest = line(at);
                to.seen = from.seen + middle(to.rest - from.rest);
                to.turned = middle * Turned::by(half);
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
        const double k = (p.x - rows_[0].rest.x) / step;
        const int i = std::max(0, std::min(count - 2, int(std::floor(k))));
        const double t = std::max(0.0, std::min(1.0, k - i));
        const Row &a = rows_[size_t(i)], &b = rows_[size_t(i) + 1];
        const Vec3 off = curled(p - (a.rest + (b.rest - a.rest) * t), a.curl + (b.curl - a.curl) * t);
        Turned q{a.turned.v + (b.turned.v - a.turned.v) * t, a.turned.w + (b.turned.w - a.turned.w) * t};
        const double k2 = 1 / std::sqrt(dot(q.v, q.v) + q.w * q.w);
        return a.seen + (b.seen - a.seen) * t + Turned{q.v * k2, q.w * k2}(off);
    }

private:
    static constexpr double deg = 1 / 57.29578, pi = 3.14159265358979, first = -300;
    std::vector<Fold> folds_;
    std::vector<Swell> swells_;
    std::vector<Vec3> line_;    // the middle of the hill, every `step`
    std::vector<Turned> lies_;  // every metre
    mutable std::vector<Row> rows_;  // the last ones asked for
    mutable std::vector<float> sent_;

    static double smooth(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
    Vec3 line(double x) const {
        const double k = (x - first) / step;
        const int i = std::max(0, std::min(int(line_.size()) - 2, int(std::floor(k))));
        return line_[size_t(i)] + (line_[size_t(i) + 1] - line_[size_t(i)]) * (k - i);
    }
    // A bend begins and ends gently. This is its share of the whole for each metre.
    static double share(const Fold& f, double x) { return (1 - std::cos((x - f.x0) / (f.x1 - f.x0) * 2 * pi)) / (f.x1 - f.x0); }
    // All of what a fold bends for someone that far before it, rad.
    static Vec3 bend(const Fold& f, double left) { return Vec3{-f.twist(left), -f.rise(left), f.swing(left)} * deg; }
    Vec3 bends(double at, double rider) const {
        Vec3 all;
        for (const Fold& f : folds_) if (at > f.x0 && at < f.x1) all = all + bend(f, std::max(0.0, f.x0 - rider)) * share(f, at);
        for (const Swell& s : swells_) {
            const double open = smooth((at - rider - 45) / 120), k = 2 * pi / s.length;
            if (open > 0) all.y -= open * smooth((at - s.x0) / 60) * smooth((s.x1 - at) / 60) * s.steep * deg * k * std::cos(k * (at + s.speed * rider));
        }
        return all;
    }
    double curl(double at, double rider) const {
        double all = 0;
        for (const Fold& f : folds_) if (at > f.x0 && at < f.x1) {
            const double t = (at - f.x0) / (f.x1 - f.x0);
            all += f.curl(std::max(0.0, f.x0 - rider)) * deg / 220 * smooth(4 * t) * smooth(4 * (1 - t));
        }
        return all;
    }
    static Vec3 curled(const Vec3& off, double c) {
        const double y = std::max(-wide, std::min(wide, off.y)), past = off.y - y, a = y * c, s = std::sin(a), h = std::sin(a / 2);
        const double along = std::fabs(c) < 1e-6 ? y : s / c, over = std::fabs(c) < 1e-6 ? 0 : 2 * h * h / c;
        return {off.x, along + past * std::cos(a) - off.z * s, over + past * s + off.z * std::cos(a)};
    }
};

}  // namespace board
