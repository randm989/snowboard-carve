// The snowcats that groom the open mountain's runs at dusk. Three of them climb each stretch side by side. Behind them
// lies fresh corduroy with none of the day's tracks, and it wears out through the next day. Lines
// through the trees are never groomed. Standard C++17.
//
// Where the cats are and what they have groomed follows from the hour alone, so it is the same for everybody who rides
// together and nothing has to be sent or saved. `hours` is 24 * day + hour of the day and only goes up.
#pragma once
#include "Scarves.h"
#include "Scenery.h"
#include "Snow.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace board {

class Groomer {
public:
    static constexpr double starts = 17.1, ends = 18.85;  // hours of the day
    static constexpr int team = 3;            // cats side by side
    static constexpr double stretch = 1450;   // m of run that a team grooms in an evening, about
    static constexpr double behind = 13;      // m between a cat and the next one beside it
    static constexpr double halfLong = 3.6, halfWide = 2.5, tall = 3.0;  // m, blade and tiller included
    static constexpr double lampsReach = 26;  // m of snow that the lamps light

    // Where a spot lies on a groomed run, for whoever draws the corduroy. Everything changes evenly over the ground.
    struct Bed {
        double across = 0;  // m to the right of the run's middle
        double share = 0;   // the same against half the run's width, -1 to 1
        double along = 0;   // how far down its stretch, 0 to 1. The cats start at 1
        double groomed = 0; // 0 to 1, as Mountain::groomed
    };
    struct Cat {
        Vec3 pos, way, up;  // on the snow, the way it drives, and the slope's normal
        double there = 1;   // how much of it to show, while the team arrives and leaves
        int run = 0, part = 0, lane = 0;
    };

    explicit Groomer(const Mountain& m) : mountain_(m) {
        for (const Trail& t : m.trails) {
            if (!t.groomed || t.points.size() < 50) continue;
            Run r;
            r.from = t.points.front().x;
            r.length = t.points.back().x - r.from;
            r.parts = std::max(1, int(std::lround(r.length / stretch)));
            size_t at = 1;
            for (int i = 0; i <= int(r.length); ++i) {
                const double x = r.from + i;
                while (at + 1 < t.points.size() && t.points[at].x < x) ++at;
                const Trail::Point &a = t.points[at - 1], &b = t.points[at];
                r.middle.push_back(float(a.y + (b.y - a.y) * (x - a.x) / std::max(1e-6, b.x - a.x)));
            }
            for (size_t i = 0; i < r.middle.size(); ++i) {
                const size_t a = i > 6 ? i - 6 : 0, b = std::min(r.middle.size() - 1, i + 6);
                r.slant.push_back(float((r.middle[b] - r.middle[a]) / double(std::max<size_t>(1, b - a))));
                r.half.push_back(float(Mountain::groomedHalf(r.from + double(i))));
            }
            if (r.middle.size() > 50) runs_.push_back(std::move(r));
        }
    }

    // Once a frame, and before anything here is asked. A day of the marks in Trails.h is counted from the first call.
    void set(double hours) {
        if (hours_ < 0) base_ = 24 * std::floor(hours / 24);
        hours_ = hours;
    }
    double hours() const { return hours_; }
    // The time now, small enough for a float.
    float stamp() const { return float(hours_ - base_); }
    double hourOfDay() const { return hours_ - 24 * std::floor(hours_ / 24); }
    bool working() const { const double h = hourOfDay(); return h > starts && h < ends; }
    // How far the evening's work has got, 0 to 1. For the snow's material, which takes `part` of a stretch from it as passed() does.
    double done() const { return working() ? (hourOfDay() - starts) / (ends - starts) : 0; }
    // How fresh the corduroy is that the cats have not come to yet, 0 to 1. What they left this evening is 1.
    double fresh() const {
        const double h = hourOfDay();
        return h >= ends || h < 7 ? 1 : 1 - 0.85 * std::min(1.0, (h - 7) / 9.5);  // people ride it all day
    }
    // How many people are still on the hill, 0 to 1.
    double busy() const {
        if (hours_ < 0) return 1;  // nobody has said what time it is
        const double h = hourOfDay();
        return h < 6.5 || h > 18.5 ? 0.12 : h > 16 ? 1 - 0.88 * (h - 16) / 2.5 : 1;
    }

    Bed bed(double x, double y) const {
        Bed b;
        b.groomed = mountain_.groomed(x, y);
        if (b.groomed <= 0) return b;
        double off = 1e9;
        if (const Run* r = nearest(x, y, off)) {
            const double half = r->at(r->half, x), l = r->length / r->parts, in = std::max(0.0, std::min(r->length - 1e-6, x - r->from));
            b.across = off;
            b.share = std::max(-1.0, std::min(1.0, off / half));
            b.along = in / l - std::floor(in / l);
        } else b.groomed = 0;
        return b;
    }
    // When a cat last went over a spot, as a stamp(). Never, off the groomed runs.
    double passed(double x, double y) const {
        const Bed b = bed(x, y);
        if (b.groomed < 0.5) return -1e9;
        const double at = 24 * std::floor(hours_ / 24) + starts + (ends - starts) * turn(b.along, laneOf(b.share));
        return (at <= hours_ ? at : at - 24) - base_;
    }
    // Whether the cats may have been over something that has lain there since `born`.
    bool since(float born) const {
        if (hours_ < 0) return false;  // nobody has said what time it is
        const double h = hourOfDay();
        return double(born) < hours_ - h + (h > starts ? std::min(h, ends) : ends - 24) - base_;
    }
    bool gone(double x, double y, float born) const { return since(born) && passed(x, y) > double(born); }
    static int laneOf(double share) { return std::max(0, std::min(team - 1, int((share + 1) / 2 * team))); }
    // The part of the evening at which the cat in a lane comes to a spot. The middle one leads.
    static double turn(double along, int lane) { return ((1 - along) * stretch + back(lane)) / (stretch + back(0)); }

    // The cats within `reach` metres.
    std::vector<Cat> cats(const Vec3& near, double reach) const {
        std::vector<Cat> all;
        if (!working()) return all;
        for (size_t i = 0; i < runs_.size(); ++i) {
            const Run& r = runs_[i];
            const double l = r.length / r.parts;
            for (int part = 0; part < r.parts; ++part)
                for (int lane = 0; lane < team; ++lane) {
                    const double along = 1 - (done() * (stretch + back(0)) - back(lane)) / stretch;
                    const double x = std::max(r.from + 4, std::min(r.from + r.length - 4, r.from + (part + along) * l));
                    if (std::fabs(x - near.x) > reach) continue;
                    Cat c;
                    c.run = int(i), c.part = part, c.lane = lane;
                    place(c, x, (lane + 0.5) / team * 2 - 1, 0);
                    if (std::hypot(c.pos.x - near.x, c.pos.y - near.y) > reach) continue;
                    c.there = std::max(0.0, std::min({1.0, done() / 0.012, (1 - done()) / 0.012}));
                    all.push_back(c);
                }
        }
        return all;
    }

    // Once a frame: moves the cats near the player and grooms the fine snow behind them.
    void update(const State& player, Snow& snow, double dt) {
        near_ = cats(player.pos, 420);
        // A driver who sees somebody ahead steers round them, as far as the room beside allows.
        std::vector<Swerve> swerves;
        for (Cat& c : near_) {
            Swerve s{c.run, c.part, c.lane, 0};
            for (const Swerve& was : swerves_) if (was.run == s.run && was.part == s.part && was.lane == s.lane) s.by = was.by;
            const Vec3 to = player.pos - c.pos;
            // How far to the cat's right they stand of where its lane goes past them. Straight ahead of the cat would be wrong: the run bends on the way there.
            const Run& r = runs_[size_t(c.run)];
            const double slant = r.at(r.slant, player.pos.x), aside = ((c.lane + 0.5) / team * 2 - 1) * r.at(r.half, player.pos.x) - (player.pos.y - r.at(r.middle, player.pos.x)) / std::sqrt(1 + slant * slant);
            const double ahead = dot(to, c.way), room = halfWide + 1.6, sees = 20 + 1.2 * std::max(0.0, -dot(player.vel, c.way));
            double want = 0;
            if (ahead > -halfLong - 3 && ahead < sees && std::fabs(aside) < room) want = (std::fabs(aside) < 1 && s.by != 0 ? s.by < 0 : aside > 0) ? aside - room : aside + room;  // and no changing sides for somebody in the middle
            s.by += std::max(-2.5 * dt, std::min(2.5 * dt, want - s.by));
            swerves.push_back(s);
            if (s.by != 0) place(c, c.pos.x, (c.lane + 0.5) / team * 2 - 1, s.by);
        }
        swerves_ = std::move(swerves);
        smooth(player, snow);
        if (dt <= 0) return;
        for (const Cat& c : near_) {  // the tiller throws up a little fine snow
            if (std::hypot(c.pos.x - player.pos.x, c.pos.y - player.pos.y) > 90) continue;
            const Vec3 right = cross(c.up, c.way);
            for (due_ += 22 * dt; due_ > 1; --due_) snow.sift(c.pos - c.way * (halfLong + 0.1) + right * random(-2.4, 2.4) + c.up * 0.25, c.way * random(-1.4, 0.4) + right * random(-0.5, 0.5) + c.up * random(0.6, 2.0), 6e-5);
        }
    }
    const std::vector<Cat>& nearby() const { return near_; }
    // The lamps nearest to the eye, for Lamplight in Look/groom.hlsl: x, y, then the way they shine, as long as they are strong.
    static constexpr int lampCount = 3;
    std::array<std::array<float, 4>, lampCount> lamps(const Vec3& eye) const {
        std::array<std::array<float, 4>, lampCount> all{};
        std::vector<const Cat*> order;
        for (const Cat& c : near_) order.push_back(&c);
        const auto off = [&](const Cat* c) { return std::hypot(c->pos.x - eye.x, c->pos.y - eye.y); };
        std::sort(order.begin(), order.end(), [&](const Cat* a, const Cat* b) { return off(a) < off(b); });
        const double dusk = std::max(0.0, std::min(1.0, (hourOfDay() - 17.0) / 0.9));  // they are on by daylight, but light nothing yet
        for (size_t i = 0; i < std::min(order.size(), all.size()); ++i) {
            const Cat& c = *order[i];
            const double l = std::max(1e-6, std::hypot(c.way.x, c.way.y)), bright = std::max(0.02, dusk * c.there);
            all[i] = {float(c.pos.x), float(c.pos.y), float(c.way.x / l * bright), float(c.way.y / l * bright)};
        }
        return all;
    }

    // Whether a rider has run into one of them.
    bool hit(const State& s) const {
        for (const Cat& c : near_) {
            const Vec3 to = s.pos - c.pos;
            const double high = dot(to, c.up);
            if (c.there > 0.5 && std::fabs(dot(to, c.way)) < halfLong + 0.2 && std::fabs(dot(to, cross(c.up, c.way))) < halfWide + 0.15 && high < tall && high > -2) return true;
        }
        return false;
    }

    // Three corners a triangle, as Riders draws people. light: how light things stand here, 0 to 1.
    // cast: the same again for those near the eye, only to cast a shadow.
    void draw(Shape& mesh, Shape& cast, const Vec3& eye, double light) const {
        for (const Cat& c : near_) {
            const double away = length(c.pos - eye);
            const size_t from = mesh.vertices.size();
            body(mesh, c, light, away < 110);
            // Into the pale distance, like everything else.
            const double fade = std::max(0.0, std::min(1.0, (away - 280) / 130));
            for (size_t i = from; i < mesh.vertices.size(); ++i) mesh.vertices[i].tone += float((0.7 - double(mesh.vertices[i].tone)) * fade);
            if (c.there < 1) keep(mesh, from, c.there);
            if (away < 45 && c.there > 0.5) body(cast, c, light, false);
        }
    }

private:
    struct Run {
        double from = 0, length = 0;
        int parts = 1;
        std::vector<float> middle, slant, half;  // y, dy/dx and half the width, at every metre of x
        double at(const std::vector<float>& v, double x) const {
            const double u = std::max(0.0, std::min(double(v.size() - 1) - 1e-6, x - from));
            const size_t i = size_t(u);
            return double(v[i]) + double(v[i + 1] - v[i]) * (u - double(i));
        }
    };
    struct Swerve { int run, part, lane; double by; };
    const Mountain& mountain_;
    std::vector<Run> runs_;
    double hours_ = -1, base_ = 0, due_ = 0, smoothed_ = -1;
    std::vector<Cat> near_;
    std::vector<Swerve> swerves_;
    uint32_t seed_ = 5;
    double random(double lo, double hi) { seed_ = seed_ * 1664525u + 1013904223u; return lo + (hi - lo) * double(seed_ >> 8) / 16777216.0; }

    static constexpr double back(int lane) { return lane == 1 ? 0 : lane == 0 ? 2 * behind : behind; }  // m behind the first one

    const Run* nearest(double x, double y, double& off) const {
        const Run* best = nullptr;
        for (const Run& r : runs_) {
            if (x < r.from - 40 || x > r.from + r.length + 40) continue;
            const double slant = r.at(r.slant, x), d = (y - r.at(r.middle, x)) / std::sqrt(1 + slant * slant);
            if (std::fabs(d) < std::fabs(off)) { off = d; best = &r; }
        }
        return best;
    }
    // On the run at x, `share` of half its width to the side and `by` metres more to the cat's right.
    void place(Cat& c, double x, double share, double by) const {
        const Run& r = runs_[size_t(c.run)];
        const double slant = r.at(r.slant, x), l = std::sqrt(1 + slant * slant), half = r.at(r.half, x);
        const Vec3 up{-1 / l, -slant / l, 0}, side{slant / l, -1 / l, 0};  // up the run, and the right hand of who drives that way
        const double y = r.at(r.middle, x) + share * half * l + side.y * by, e = 2;
        const auto ground = [&](double gx, double gy) { return mountain_.hill(gx, gy); };
        c.pos = {x + side.x * by, y, 0};
        const Vec3 fore{up.x * e, up.y * e, ground(c.pos.x + up.x * e, y + up.y * e) - ground(c.pos.x - up.x * e, y - up.y * e)};
        const Vec3 beside{side.x * e, side.y * e, ground(c.pos.x + side.x * e, y + side.y * e) - ground(c.pos.x - side.x * e, y - side.y * e)};
        const Vec3 f{2 * fore.x, 2 * fore.y, fore.z}, s{2 * beside.x, 2 * beside.y, beside.z};
        c.pos.z = ground(c.pos.x, y);
        c.way = f * (1 / length(f));
        const Vec3 n = cross(f, s);
        c.up = n * ((n.z < 0 ? -1 : 1) / length(n));
    }
    // Wipes whatever the cats have passed since the last time out of the fine snow.
    void smooth(const State& player, Snow& snow) {
        const double was = smoothed_;
        smoothed_ = hours_;
        if (was < 0 || hours_ <= was) return;
        const double since = was - base_;
        if (!working() && (hours_ - was < 0.02 || passed(player.pos.x, player.pos.y) <= since)) return;
        const double reach = Snow::size * Snow::cell / 2;
        const auto over = [&](double x, double y) { return passed(x, y) > since && std::hypot(x - player.pos.x, y - player.pos.y) > 0.9; };
        // The strip that each cat near enough has gone over, or everything after a leap in time.
        if (hours_ - was > 0.05) { snow.groom(player.pos.x - reach, player.pos.x + reach, player.pos.y - reach, player.pos.y + reach, over); return; }
        for (const Cat& c : near_) {
            const double back_ = (hours_ - was) / (ends - starts) * (stretch + back(0)) + 1, wide = mountain_.groomedHalf(c.pos.x) / team * 1.3 + 1;
            if (std::fabs(c.pos.x - player.pos.x) > reach + back_ || std::fabs(c.pos.y - player.pos.y) > reach + wide) continue;
            snow.groom(c.pos.x - 1, c.pos.x + back_, c.pos.y - wide, c.pos.y + wide, over);
        }
    }

    // ---------- what a cat looks like ----------
    // Forward, right and up of the middle of its tracks, in metres.
    static void quad(Shape& to, const Cat& c, const Vec3& a, const Vec3& b, const Vec3& d, const Vec3& e, double tone) {
        const Vec3 right = cross(c.up, c.way);
        const auto world = [&](const Vec3& v) { return c.pos + c.way * v.x + right * v.y + c.up * v.z; };
        const Vec3 q[4] = {world(a), world(b), world(d), world(e)};
        Vec3 n = cross(q[1] - q[0], q[2] - q[0]);
        n = n * (1 / std::max(1e-9, length(n)));
        for (int i : {0, 2, 1, 0, 3, 2}) {
            to.indices.push_back(unsigned(to.vertices.size()));
            to.vertices.push_back({float(q[i].x), float(q[i].y), float(q[i].z), float(n.x), float(n.y), float(n.z), float(tone)});
        }
    }
    // Goes from x0 to x1, y0 to y1 and z0 to z1, its top drawn in by `lean` at the front and `trail` behind.
    static void box(Shape& to, const Cat& c, double x0, double x1, double y0, double y1, double z0, double z1, double tone, double lean = 0, double trail = 0, double in = 0) {
        const Vec3 p[8] = {{x0, y0, z0}, {x1, y0, z0}, {x1, y1, z0}, {x0, y1, z0}, {x0 + trail, y0 + in, z1}, {x1 - lean, y0 + in, z1}, {x1 - lean, y1 - in, z1}, {x0 + trail, y1 - in, z1}};
        for (const auto& f : {std::array<int, 4>{4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}}) quad(to, c, p[f[0]], p[f[1]], p[f[2]], p[f[3]], tone);
    }
    static void body(Shape& to, const Cat& c, double light, bool close) {
        const double ink = 0.07 * light, dark = 0.13 * light, coat = 0.40 * light, pane = 0.66 * light, steel = 0.30 * light, lamp = scarf::lamp;
        for (double side : {-1.0, 1.0}) {  // the tracks: flat below, sloping up at both ends
            const double y0 = side < 0 ? -1.95 : 0.85, y1 = y0 + 1.1;
            box(to, c, -1.9, 1.9, y0, y1, -0.1, 0.45, ink, -0.45, -0.45);
            box(to, c, -2.35, 2.35, y0, y1, 0.45, 0.95, ink, 0.45, 0.45);
            if (close) for (int i = 0; i < 5; ++i) box(to, c, -1.65 + i * 0.75, -1.25 + i * 0.75, side < 0 ? y0 - 0.03 : y0, side < 0 ? y1 : y1 + 0.03, 0.25, 0.68, 0.3 * light);
        }
        box(to, c, -2.3, 2.0, -1.25, 1.25, 0.55, 1.15, dark);             // deck
        box(to, c, -2.2, -0.35, -1.05, 1.05, 1.15, 1.75, coat, 0, 0.25, 0.1);   // engine
        box(to, c, -0.3, 1.9, -1.1, 1.1, 1.15, 1.75, coat, 0.1, 0, 0.02);    // cab, then its windows and roof
        box(to, c, -0.28, 1.8, -1.07, 1.07, 1.75, 2.5, pane, 0.5, 0.12, 0.12);
        box(to, c, -0.25, 1.42, -1.02, 1.02, 2.5, 2.64, ink);
        if (close) {
            for (double y : {-1.0, 0.0, 1.0}) quad(to, c, {1.83 , y - 0.05, 1.75}, {1.83, y + 0.05, 1.75}, {1.34, y * 0.9 + 0.05, 2.5}, {1.34, y * 0.9 - 0.05, 2.5}, ink);
            for (double y : {-1.09, 1.09}) box(to, c, 0.55, 0.66, y - 0.03, y + 0.03, 1.75, 2.5, ink);
            box(to, c, -1.6, -1.45, 0.6, 0.75, 1.7, 2.35, ink);  // exhaust
        }
        for (double y : {-0.75, -0.3, 0.3, 0.75}) box(to, c, 1.36, 1.5, y - 0.17, y + 0.17, 2.62, 2.92, lamp);
        for (double y : {-0.9, 0.9}) box(to, c, -0.42, -0.26, y - 0.12, y + 0.12, 2.4, 2.6, lamp);
        box(to, c, 0.3, 0.55, -0.12, 0.12, 2.64, 2.9, lamp);  // beacon
        // The blade, on two arms, a middle and two wings.
        for (double y : {-0.7, 0.7}) box(to, c, 1.9, 3.0, y - 0.1, y + 0.1, 0.4, 0.6, ink);
        box(to, c, 2.95, 3.15, -1.5, 1.5, 0.18, 1.05, steel, -0.12, 0.12);
        box(to, c, 2.96, 3.16, -1.5, 1.5, 0.0, 0.18, ink);
        for (double side : {-1.0, 1.0}) {
            const Vec3 a{3.05, side * 1.5, 0.02}, b{3.5, side * 2.5, 0.02}, up{0.1, 0, 0.98};
            quad(to, c, a, b, b + up, a + up, steel);
            quad(to, c, b, a, a + up, b + up, steel);
        }
        // The tiller and the comb it drags, which leaves the corduroy.
        box(to, c, -2.75, -2.2, -0.35, 0.35, 0.35, 0.6, ink);
        box(to, c, -3.1, -2.65, -2.5, 2.5, 0.12, 0.62, dark, 0.05, 0.1);
        box(to, c, -3.6, -3.05, -2.5, 2.5, 0.0, 0.22, ink, 0, 0.35);
    }
    // Leaves out a share of the triangles.
    static void keep(Shape& mesh, size_t from, double there) {
        size_t to = from;
        for (size_t i = from; i + 2 < mesh.vertices.size(); i += 3) {
            if (grow::chance(int(i - from) / 3, 3, 43) > there) continue;
            for (size_t k = 0; k < 3; ++k) mesh.vertices[to + k] = mesh.vertices[i + k];
            to += 3;
        }
        mesh.vertices.resize(to);
        mesh.indices.resize(to);  // in a list like this each corner is used once, in order
        for (size_t i = from; i < to; ++i) mesh.indices[i] = unsigned(i);
    }
};

// For whoever draws the ground of the one mountain, on any thread: where its groomed runs lie. Ask only bed().
inline const Groomer& groomedRuns() {
    static const Groomer runs(theMountain());
    return runs;
}

}  // namespace board
