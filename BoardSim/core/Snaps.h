// Trees that fold: one shakes a little, and then its trunk gives way all at once, as if hinged. The foot stays upright and the rest lies level
// across the run, in the way. Laid out with Layout::snap, stepped by Blasts.h, so that a host has nothing to call but the drawing.
//
// The shake is the warning and always looks the same, however long a level lets it last. A tree is down well before the rider gets there,
// and only then is its crown solid. Where it stands and which way it falls never change, so scripted riders know of it from the start.
#pragma once
#include "Courses.h"
#include "Snow.h"
#include <array>

namespace board {

class Snaps {
public:
    struct Tuning {
        double clear = 1.7;     // s that a rider who keeps their speed has left once it is down
        double least = 20;      // m before it at which it begins at the latest
        double shake = 0.040;   // rad to each side
        double beats = 7.5;     // a second
        double rebound = 0.10;  // rad that it swings back when it stops
    } tune;
    // How a tree is bent, for a host to draw: everything above `high` m over its foot is turned by `angle` rad about the way downhill, to the right if above 0.
    struct Bent { double x = 0, y = 0, angle = 0, high = 0; };
    static constexpr int most = 8;
    std::array<Bent, most> bent{};   // those nearest to the rider. `high` is 0 for none
    double crack = 0;                // loudness of a trunk that gives way now, 0 to 1, until somebody takes it
    double thump = 0;                // the blow of it, for the camera and the pad, until somebody takes it

    void reset(const Course& course, bool down) {
        const auto& all = course.snaps();
        age_.assign(all.size(), -1);
        for (size_t i = 0; i < all.size(); ++i) { const bool lies = down && all[i].folds > 0; if (lies) age_[i] = 1e3; course.lay(i, lies); }
        bent = {};
        crack = thump = 0;
        seed_ = 9;
    }

    void step(const Course& course, const State& s, Snow& snow, double dt) {
        const auto& all = course.snaps();
        if (all.empty()) return;
        if (age_.size() != all.size()) reset(course, false);
        const double speed = std::hypot(s.vel.x, s.vel.y);
        for (size_t i = 0; i < all.size(); ++i) {
            const Snap& t = all[i];
            const double off = t.x - s.pos.x;
            if (t.folds <= 0) continue;  // that one only stands there
            if (age_[i] < 0) {
                if (off > std::max(tune.least, speed * (t.shake + t.folds + tune.clear))) continue;
                age_[i] = off < -2 ? 1e3 : 0;  // put down past it: it fell before
            }
            if (age_[i] > 1e2) { course.lay(i, true); continue; }
            const double before = age_[i], after = age_[i] += dt, gives = t.shake, stops = t.shake + t.folds;
            const double away = std::hypot(off, t.y - s.pos.y), loud = std::min(1.0, 14 / std::max(8.0, away));
            if (after < gives && random() < 90 * dt) shed(course, i, snow, {0, 0, random(-0.5, 0.5)});
            if (before < gives && after >= gives) crack = std::max(crack, loud);
            if (before < stops && after >= stops) {  // it stops dead, and its snow doesn't
                thump = std::max(thump, 0.45 * loud);
                const double side = t.side > 0 ? 1 : -1;
                for (int k = 0; k < 110; ++k) shed(course, i, snow, {random(-2, 2), side * random(-0.5, 3), random(-7, 1)});
            }
            // Never on top of somebody who stands there.
            if (!course.down(i) && after > gives + 0.7 * t.folds && !course.under(i, s.pos.x, s.pos.y, 0.9)) course.lay(i, true);
        }
        show(course, s);
    }

    // How far one is over, rad, that ends at `level`.
    double angleAt(const Snap& t, double age, double level) const {
        if (age < 0) return 0;
        if (age < t.shake) {
            const double in = std::min(1.0, age / 0.15), wave = std::sin(6.2832 * tune.beats * age) + 0.4 * std::sin(6.2832 * 1.7 * tune.beats * age);
            return tune.shake * in * wave;
        }
        const double u = (age - t.shake) / t.folds;
        if (u < 0.22) return -0.10 * std::sin(u / 0.22 * 1.5708);  // it draws back first
        if (u < 1) return -0.10 + (level + 0.10) * std::pow((u - 0.22) / 0.78, 2.4);
        const double t1 = age - t.shake - t.folds;
        return level - tune.rebound * std::exp(-7 * t1) * std::fabs(std::sin(16 * t1));
    }

private:
    std::vector<double> age_;  // s since it began to shake, below 0 before
    uint32_t seed_ = 9;
    double random() { seed_ = seed_ * 1664525u + 1013904223u; return double(seed_ >> 8) / 16777216.0; }
    double random(double lo, double hi) { return lo + (hi - lo) * random(); }

    static double levelOf(const Course& course, size_t i) {  // so that it lies along the snow, which may lean
        const Snap& t = course.snaps()[i];
        const double side = t.side > 0 ? 1 : -1, reach = course.crown(i).tall;
        return 1.5708 - std::atan((course.bare(t.x, t.y + side * reach) - course.bare(t.x, t.y)) / reach);
    }

    // A lump of snow comes off somewhere in the crown.
    void shed(const Course& course, size_t i, Snow& snow, const Vec3& vel) {
        const Snap& t = course.snaps()[i];
        const Crown c = course.crown(i);
        const double side = t.side > 0 ? 1 : -1, a = angleAt(t, age_[i], levelOf(course, i)), up = c.tall * random(0.05, 0.95), out = c.wide * (1 - up / c.tall);
        const double dx = random(-1, 1) * out, dy = random(-1, 1) * out;
        const Vec3 at{t.x + dx, t.y + side * (dy * std::cos(a) + up * std::sin(a)), course.bare(t.x, t.y) + t.high - dy * std::sin(a) + up * std::cos(a)};
        if (random() < 0.5) snow.crumb(at, vel, random(1e-4, 1.5e-3)); else snow.sift(at, vel, random(5e-4, 3e-3));
    }

    void show(const Course& course, const State& s) {
        const auto& all = course.snaps();
        std::vector<std::pair<double, size_t>> near_;
        for (size_t i = 0; i < all.size(); ++i) if (age_[i] >= 0) near_.push_back({std::fabs(all[i].x - s.pos.x - 10), i});
        std::sort(near_.begin(), near_.end());
        for (size_t k = 0; k < bent.size(); ++k) {
            bent[k] = {};
            if (k >= near_.size()) continue;
            const Snap& t = all[near_[k].second];
            bent[k] = {t.x, t.y, (t.side > 0 ? 1 : -1) * angleAt(t, age_[near_[k].second], levelOf(course, near_[k].second)), t.high};
        }
    }
};

}  // namespace board
