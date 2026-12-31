// Snow that need not be a hill: paths that hang in the air, cross over each other, tip past vertical and close
// into tunnels. Standard C++17, no engine dependency.
//
// A hill has one height for every x and y, so nothing on it can pass over or under anything else. A path is a
// line through space with a cross-section carried along it. The rider meets it exactly as they meet the hill: as
// a Ground, a point with a normal. BoardSim does not know which of the two it stands on, and has no code for
// walls, loops or tunnels.
#pragma once
#include "Layout.h"
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace board {

class Paths {
public:
    static constexpr double thick = 0.45;   // of the snow, for drawing
    static constexpr double behind = 0.6;   // how far through a surface something still counts as on it, m

    struct Spot {
        int path = -1;
        double along = 0;    // metres from the start of the path
        double around = 0;   // across it: -1 to 1 over the flat floor, and past that how far up the wall, in radians
        double high = 1e9;   // distance out of the surface, below 0 behind it
        Vec3 point, normal{0, 0, 1};
    };
    // A piece of the drawing. tone is ice on the snow side, or below 0 how grey the snow is, and grey on the underside.
    struct Corner { float x, y, z, nx, ny, nz, tone; };
    struct Sheet {
        std::vector<Corner> corners;
        std::vector<unsigned> indices;
        int gate = 0;  // 1 where a loop runs through itself on the way up, 2 on the way down
    };
    std::vector<Sheet> snow, under;   // wound like the hill, in pieces of about 40 m

    bool empty() const { return lines_.empty(); }
    size_t count() const { return lines_.size(); }
    double lengthOf(size_t i) const { return lines_[i].p.length; }
    const Path& at(size_t i) const { return lines_[i].p; }

    void add(const Path& p) {
        Line l{p, {}, {}};
        Vec3 c = p.from;
        const int n = int(std::ceil(p.length / step)) + 1;
        for (int i = 0; i <= n; ++i) {
            l.middle.push_back(c);
            const double s = i * step;
            c = c + (ahead(p, s) + ahead(p, s + step / 2) * 4 + ahead(p, s + step)) * (step / 6);
        }
        for (double s = 0; s < p.length; s += stretch) {
            Stretch part{s, std::min(p.length, s + stretch), {}, 0};
            part.centre = middle(l, (part.s0 + part.s1) / 2);
            for (double t : {part.s0, (part.s0 + part.s1) / 2, part.s1})
                part.reach = std::max(part.reach, stretch / 2 + p.flat(t) + (std::max(p.left(t), p.right(t)) > 0 ? 2.1 * p.radius(t) : 0) + 1);
            l.stretches.push_back(part);
        }
        lines_.push_back(std::move(l));
        draw(lines_.back());
    }

    // Whether something is inside a tunnel. Rock and snow lie between it and the hill then, however near that is.
    bool inside(const Spot& on) const {
        if (on.path < 0 || on.high < -0.2) return false;
        const Path& p = lines_[size_t(on.path)].p;
        return std::min(p.left(on.along), p.right(on.along)) > 60 && on.high < 2 * p.radius(on.along);
    }
    // Where the ride is, for the parts of a loop that pass through each other. Off the snow, all of it is solid.
    void follow(const Spot& on) const { riding_ = on.high < 0.3 ? on.path : -1; ridingAt_ = on.along; }
    // Whether a gate stands open: not drawn, as the rider goes through it and it would come between them and the eye.
    bool passing(int gate, const State& s) const {
        if (!gate || riding_ < 0 || s.fall != Fall::None) return false;
        const Path& p = lines_[size_t(riding_)].p;
        const double past = ridingAt_ - (gate == 1 ? p.gateOut : p.gateIn);
        return p.gateOut > 0 && past > -gateBefore && past < gateAfter;
    }
    // Whether tracks can be kept there. They are held on a map seen from above, on which steep snow is a smear and
    // the two sides of a loop lie on each other.
    bool keepsTracks(const Spot& on) const {
        if (on.normal.z < 0.6) return false;
        const Path& p = lines_[size_t(on.path)].p;
        if (p.loopTo > 0 && on.along > p.loopFrom - 35 && on.along < p.loopTo + 35) return false;
        for (double s = on.along - 25; s <= on.along + 25; s += 5) if (frame(p, s).up.z < 0.5) return false;
        return true;
    }

    // The surface that something at `pos` is on or over: of those that face it, the closest.
    Spot nearest(const Vec3& pos) const {
        Spot best;
        each(pos, [&](int i, double s, const Frame&, double across, double up) {
            const Line& l = lines_[size_t(i)];
            if (i == riding_ && std::fabs(s - ridingAt_) > 12 && within(l.p, s) && within(l.p, ridingAt_)) return;
            double high, around;
            if (!over(l.p, s, across, up, high, around) || high < -behind || high > best.high) return;
            best = {i, s, around, high, {}, {}};
        });
        if (best.path >= 0) {
            const Line& l = lines_[size_t(best.path)];
            best.point = point(l, best.along, best.around);
            best.normal = normal(l, best.along, best.around);
        }
        return best;
    }
    Surface surface(const Spot& on) const {
        const Path& p = lines_[size_t(on.path)].p;
        const double ice = p.ice(on.along);
        return surfaces::pressed(ice > 0 ? mix(p.snow, surfaces::metal, ice) : p.snow);
    }
    // Whether snow of the hill at this spot would stand in the open part of a path, and so was dug away.
    bool open(const Vec3& pos) const {
        bool in = false;
        each(pos, [&](int i, double s, const Frame&, double across, double up) {
            const Path& p = lines_[size_t(i)].p;
            const bool roofed = std::min(p.left(s), p.right(s)) > 150;
            const double spare = roofed ? 0.25 : 0;  // into the thickness of its snow, or corners of the hill's squares poke through
            const double flat = p.flat(s), r = p.radius(s) + spare, wall = rad(across < 0 ? p.left(s) : p.right(s)), out = std::fabs(across) - flat;
            up += spare;
            if (up <= 0 || up > (roofed ? 2 * r : 14)) return;
            if (out <= 0) { in = true; return; }
            if (wall <= 0 || out >= r) return;
            const double rim = r * (1 - std::cos(std::min(wall, pi / 2)));  // the wall's top, or where it is widest
            in |= up >= rim ? out < r * std::sin(std::min(wall, pi / 2)) && (!roofed || std::hypot(out, up - r) < r) : std::hypot(out, r - up) < r;
        });
        return in;
    }

    // Highest snow at x, y no higher than `most`. False if there is none. For drawing and for loose snow; the ride uses `nearest`.
    bool top(double x, double y, double most, double& z) const {
        const auto found = squares_.find(square(x, y));
        bool any = false;
        if (found == squares_.end()) return false;
        for (const Flat& t : found->second) {
            const double d = (t.b.y - t.c.y) * (t.a.x - t.c.x) + (t.c.x - t.b.x) * (t.a.y - t.c.y);
            const double u = ((t.b.y - t.c.y) * (x - t.c.x) + (t.c.x - t.b.x) * (y - t.c.y)) / d, v = ((t.c.y - t.a.y) * (x - t.c.x) + (t.a.x - t.c.x) * (y - t.c.y)) / d;
            if (u < -1e-6 || v < -1e-6 || u + v > 1 + 1e-6) continue;
            const double h = u * t.a.z + v * t.b.z + (1 - u - v) * t.c.z;
            if (h <= most && (!any || h > z)) { z = h; any = true; }
        }
        return any;
    }

    // Where the middle of a path's floor is, and which way it goes and faces, for tests, maps and the scripted rider.
    void frameAt(size_t i, double s, Vec3& at, Vec3& along, Vec3& right, Vec3& up) const {
        const Frame f = frame(lines_[i].p, s);
        at = middle(lines_[i], s); along = f.along; right = f.right; up = f.up;
    }
    Vec3 pointAt(size_t i, double s, double around) const { return point(lines_[i], s, around); }
    Vec3 normalAt(size_t i, double s, double around) const { return normal(lines_[i], s, around); }

private:
    static constexpr double pi = 3.14159265358979, step = 0.25, stretch = 4, cell = 2;
    struct Stretch { double s0, s1; Vec3 centre; double reach; };
    struct Line { Path p; std::vector<Vec3> middle; std::vector<Stretch> stretches; };
    struct Frame { Vec3 along, right, up; };
    struct Flat { Vec3 a, b, c; };  // a triangle that can be stood on
    std::vector<Line> lines_;
    mutable int riding_ = -1;
    mutable double ridingAt_ = 0;
    static constexpr double gateHalf = 7, gateBefore = 9, gateAfter = 6;  // m along the path
    static bool within(const Path& p, double s) { return s > p.loopFrom && s < p.loopTo; }
    std::unordered_map<int64_t, std::vector<Flat>> squares_;

    static double rad(double degrees) { return degrees * pi / 180; }
    static int64_t square(double x, double y) { return (int64_t(std::floor(x / cell)) << 32) ^ int64_t(uint32_t(int32_t(std::floor(y / cell)))); }

    static Vec3 level(double turn) { return {-std::sin(turn), std::cos(turn), 0}; }
    static Vec3 ahead(const Path& p, double s) {
        const double turn = rad(p.turn(s)), down = rad(p.pitch(s)), drift = rad(p.drift(s));
        return Vec3{std::cos(down) * std::cos(turn), std::cos(down) * std::sin(turn), -std::sin(down)} * std::cos(drift) + level(turn) * std::sin(drift);
    }
    static Frame frame(const Path& p, double s) {
        const double turn = rad(p.turn(s)), down = rad(p.pitch(s)), roll = rad(p.roll(s));
        const Vec3 along = ahead(p, s), over{std::sin(down) * std::cos(turn), std::sin(down) * std::sin(turn), std::cos(down)}, side = cross(over, along);
        return {along, side * std::cos(roll) - over * std::sin(roll), over * std::cos(roll) + side * std::sin(roll)};
    }
    // A smooth curve through the points worked out in `add`, with the exact direction at each.
    static Vec3 middle(const Line& l, double s) {
        const size_t i = std::min(l.middle.size() - 2, size_t(std::max(0.0, s / step)));
        const double t = s / step - double(i);
        const Vec3 &a = l.middle[i], &b = l.middle[i + 1], da = ahead(l.p, double(i) * step) * step, db = ahead(l.p, double(i + 1) * step) * step;
        return a + (da + ((b - a) * 3 - da * 2 - db + (da + db - (b - a) * 2) * t) * t) * t;
    }
    static Vec3 point(const Line& l, double s, double around) {
        const Frame f = frame(l.p, s);
        const double flat = l.p.flat(s), side = around < 0 ? -1 : 1, a = std::fabs(around) - 1;
        if (a <= 0) return middle(l, s) + f.right * (flat * around);
        const double r = l.p.radius(s);
        return middle(l, s) + f.right * (side * (flat + r * std::sin(a))) + f.up * (r * (1 - std::cos(a)));
    }
    static Vec3 normal(const Line& l, double s, double around) {
        const Frame f = frame(l.p, s);
        const double e = 0.05, side = around < 0 ? -1 : 1, a = std::max(0.0, std::fabs(around) - 1);
        const Vec3 on = point(l, s + e, around) - point(l, s - e, around), across = f.right * std::cos(a) + f.up * (side * std::sin(a));
        const Vec3 n = cross(on, across);
        return n * (1 / length(n));
    }
    // How far out of the surface something is that lies `across` and `up` from the middle of the floor. False where there is none.
    static bool over(const Path& p, double s, double across, double up, double& high, double& around) {
        const double flat = p.flat(s), out = std::fabs(across) - flat, side = across < 0 ? -1 : 1;
        const double wall = rad(across < 0 ? p.left(s) : p.right(s)), r = p.radius(s);
        bool any = false;
        if (out <= 0) {
            high = up;
            around = flat > 1e-6 ? across / flat : 0;
            any = true;
            if (wall < 0.99 * pi || up < r) return any;
            high = 2 * r - up;  // the roof between the two walls
            around = side * (1 + pi);
            return any;
        }
        const double a = std::atan2(out, r - up);
        if (a > wall + 1e-9) return false;
        high = r - std::hypot(out, r - up);
        around = side * (1 + a);
        return true;
    }
    // Tells `visit` of every place where a path passes `pos`: the path, how far along, its frame there, and where pos lies in it.
    template <class Visit> void each(const Vec3& pos, const Visit& visit) const {
        for (size_t i = 0; i < lines_.size(); ++i) {
            const Line& l = lines_[i];
            for (const Stretch& part : l.stretches) {
                const Vec3 to = pos - part.centre;
                const double most = std::max(part.reach, 30.0);  // someone in the air may be some way over it
                if (dot(to, to) > most * most) continue;
                double a = part.s0, b = part.s1;
                const auto off = [&](double s) { return dot(pos - middle(l, s), ahead(l.p, s)); };
                double fa = off(a), fb = off(b);
                if (fa < 0 || fb >= 0) continue;
                for (int k = 0; k < 16 && b - a > 1e-6; ++k) {  // where the plane across the path goes through pos
                    double m = a + (b - a) * fa / (fa - fb);
                    if (k % 3 == 2) m = (a + b) / 2;
                    const double fm = off(m);
                    if (std::fabs(fm) < 1e-6) { a = b = m; break; }
                    if (fm > 0) { a = m; fa = fm; } else { b = m; fb = fm; }
                }
                const double s = (a + b) / 2;
                const Frame f = frame(l.p, s);
                const Vec3 d = pos - middle(l, s);
                visit(int(i), s, f, dot(d, f.right), dot(d, f.up));
            }
        }
    }

    void draw(const Line& l) {
        const Path& p = l.p;
        double flat = 0, left = 0, right = 0, r = 1;  // the most of each, so that every row has as many corners
        for (double s = 0; s <= p.length; s += 1) {
            flat = std::max(flat, p.flat(s)); left = std::max(left, rad(p.left(s))); right = std::max(right, rad(p.right(s)));
            r = std::max(r, p.radius(s));
        }
        const int floor_ = std::max(2, int(std::ceil(2 * flat / 0.8))), walls = std::max(4, int(std::ceil(std::max(left, right) * r / 0.55)));
        const int nl = left > 0 ? walls : 0, nr = right > 0 ? walls : 0, across = nl + floor_ + nr;
        const int rows = std::max(1, int(std::ceil(p.length / 0.5)));
        const auto aroundAt = [&](int j, double s) {
            if (j < nl) return -(1 + rad(p.left(s)) * double(nl - j) / nl);
            if (j > nl + floor_) return 1 + rad(p.right(s)) * double(j - nl - floor_) / nr;
            return -1 + 2.0 * (j - nl) / floor_;
        };
        const auto put = [](Sheet& to, const Vec3& at, const Vec3& n, double tone) { to.corners.push_back({float(at.x), float(at.y), float(at.z), float(n.x), float(n.y), float(n.z), float(tone)}); };
        const int piece = 80;
        std::vector<int> cuts;  // where a piece starts
        for (int i = 0; i <= rows; i += piece) cuts.push_back(i);
        const auto rowAt = [&](double s) { return std::max(0.0, std::min(double(rows), std::round(s * rows / p.length))); };
        if (p.gateOut > 0) for (const double s : {p.gateIn, p.gateOut}) for (const double end : {s - gateHalf, s + gateHalf}) cuts.push_back(int(rowAt(end)));
        cuts.push_back(rows);
        std::sort(cuts.begin(), cuts.end());
        cuts.erase(std::unique(cuts.begin(), cuts.end()), cuts.end());
        for (size_t part = 0; part + 1 < cuts.size(); ++part) {
            const int from = cuts[part], to = cuts[part + 1], wide = across + 1;
            Sheet top_, low;
            const double centre = p.length * (from + to) / 2 / rows;
            if (p.gateOut > 0) top_.gate = low.gate = std::fabs(centre - p.gateIn) < gateHalf ? 1 : std::fabs(centre - p.gateOut) < gateHalf ? 2 : 0;
            std::vector<Vec3> skin, out;
            for (int i = from; i <= to; ++i) {
                const double s = p.length * i / rows;
                for (int j = 0; j < wide; ++j) {
                    const double w = aroundAt(j, s);
                    skin.push_back(point(l, s, w));
                    out.push_back(normal(l, s, w));
                    put(top_, skin.back(), out.back(), p.ice(s));
                }
            }
            const auto quad = [](Sheet& on, unsigned a, unsigned b, unsigned c, unsigned d, bool turned) {  // a, one across, one along, both
                if (turned) for (unsigned k : {a, c, b, b, c, d}) on.indices.push_back(k); else for (unsigned k : {a, b, c, b, d, c}) on.indices.push_back(k);
            };
            const auto id = [&](int i, int j) { return unsigned((i - from) * wide + j); };
            for (int i = from; i < to; ++i) for (int j = 0; j < across; ++j) {
                quad(top_, id(i, j), id(i, j + 1), id(i + 1, j), id(i + 1, j + 1), false);
                keep(skin[id(i, j)], skin[id(i, j + 1)], skin[id(i + 1, j)]);
                keep(skin[id(i, j + 1)], skin[id(i + 1, j + 1)], skin[id(i + 1, j)]);
            }
            // The far side is packed and dark, darkest at the edges, so that a path shows from below and from the side.
            const auto back = [&](size_t k) { return skin[k] - out[k] * thick; };
            for (int i = from; i <= to; ++i) for (int j = 0; j < wide; ++j) {
                const size_t k = id(i, j);
                put(low, back(k), out[k] * -1, 0.17 + 0.10 * (i % 8 < 4));  // ribs, that show its speed from below
            }
            for (int i = from; i < to; ++i) for (int j = 0; j < across; ++j) quad(low, id(i, j), id(i, j + 1), id(i + 1, j), id(i + 1, j + 1), true);
            // The mouth of a tunnel is broken snow, pale with a dark crack here and there. Other edges are dark, to be seen from afar.
            const auto torn = [](const Vec3& at) { return 0.72 - 0.5 * std::max(0.0, std::sin(5.3 * at.y + 1.7 * std::sin(3.1 * at.z)) * std::sin(4.1 * at.z + 0.6 * at.y) - 0.45); };
            const auto ragged = [](const Vec3& at) { return thick * (0.75 + 0.5 * std::sin(2.9 * at.y + 1.3 * at.z) + 0.35 * std::sin(6.1 * at.y - 4.3 * at.z)); };
            // Two walls that curl all the way over end apart by the width of the floor. The ride finds a roof between them, so
            // there is one to see.
            const auto shut = [&](int i) { const double s = p.length * i / rows; return std::min(p.left(s), p.right(s)) > 179; };
            for (int i = from; i < to; ++i) {
                if (!shut(i) || !shut(i + 1)) continue;
                const unsigned a = unsigned(top_.corners.size()), b = unsigned(low.corners.size());
                for (int row = i; row <= i + 1; ++row) {
                    const size_t l0 = id(row, 0), r0 = id(row, across);
                    for (int j = 0; j <= floor_; ++j) {
                        const double t = double(j) / floor_;
                        const Vec3 at = skin[l0] * (1 - t) + skin[r0] * t, n = out[l0] * (1 - t) + out[r0] * t;
                        put(top_, at, n, p.ice(p.length * row / rows));
                        put(low, at - n * thick, n * -1, 0.17 + 0.10 * (row % 8 < 4));
                    }
                }
                const unsigned w = unsigned(floor_ + 1);
                for (unsigned j = 0; j + 1 < w; ++j) {
                    quad(top_, a + j, a + j + 1, a + w + j, a + w + j + 1, true);
                    quad(low, b + j, b + j + 1, b + w + j, b + w + j + 1, false);
                }
                // Where it begins and ends its thickness shows, as that of the walls does.
                for (const int end : {i, i + 1}) {
                    if (end == i ? i > 0 && shut(i - 1) : i + 1 < rows && shut(i + 2)) continue;
                    const Vec3 way = ahead(p, p.length * end / rows) * (end == i ? -1.0 : 1.0), l0 = skin[id(end, 0)], r0 = skin[id(end, across)], up = out[id(end, 0)] * -1.0;
                    const unsigned first = unsigned(low.corners.size());
                    for (int j = 0; j <= floor_; ++j) {
                        const Vec3 at = l0 + (r0 - l0) * (double(j) / floor_);
                        put(low, at, way, torn(at)); put(low, at + up * ragged(at), way, torn(at + up));
                    }
                    const bool turned = dot(cross(r0 - (l0 + up), l0 - (l0 + up)), way) < 0;
                    for (unsigned j = 0; j < unsigned(floor_); ++j) quad(low, first + 2 * j, first + 2 * j + 2, first + 2 * j + 1, first + 2 * j + 3, turned);
                }
            }
            const auto edge = [&](int i, int j, int i2, int j2, const Vec3& way, bool mouth = false) {  // the cut side
                const size_t a = id(i, j), b = id(i2, j2);
                const unsigned first = unsigned(low.corners.size());
                const auto rim = [&](size_t k) { return mouth ? skin[k] - out[k] * ragged(skin[k]) : back(k); };
                for (const Vec3& at : {skin[a], skin[b], rim(a), rim(b)}) put(low, at, way, mouth ? torn(at) : 0.08);
                const Vec3 faces = cross(skin[b] - back(a), skin[a] - back(a));
                quad(low, first, first + 1, first + 2, first + 3, dot(faces, way) < 0);
            };
            for (int i = from; i < to; ++i) {
                const Frame f = frame(p, p.length * (i + 0.5) / rows);
                edge(i, 0, i + 1, 0, f.right * -1);
                edge(i, across, i + 1, across, f.right);
            }
            for (int j = 0; j < across; ++j) {
                if (from == 0) edge(0, j, 0, j + 1, ahead(p, 0) * -1, shut(0));
                if (to == rows) edge(to, j, to, j + 1, ahead(p, p.length));
            }
            snow.push_back(std::move(top_));
            under.push_back(std::move(low));
        }
    }
    void keep(const Vec3& a, const Vec3& b, const Vec3& c) {
        const Vec3 n = cross(b - a, c - a) * -1.0;
        if (std::fabs(n.z) < 0.03 * length(n)) return;
        if (n.z <= 0) return;  // a roof
        for (int i = int(std::floor(std::min({a.x, b.x, c.x}) / cell)); i <= int(std::floor(std::max({a.x, b.x, c.x}) / cell)); ++i)
            for (int j = int(std::floor(std::min({a.y, b.y, c.y}) / cell)); j <= int(std::floor(std::max({a.y, b.y, c.y}) / cell)); ++j)
                squares_[square((i + 0.5) * cell, (j + 0.5) * cell)].push_back({a, b, c});
    }
};

}  // namespace board
