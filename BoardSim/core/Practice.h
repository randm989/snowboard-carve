// Practicing one spot: a start placed anywhere on a run, with a speed and a direction, to be ridden again and again.
// Standard C++17, no engine dependency.
//
// GameUi.h runs the placing and says what it wants in Commands::practice. How a host carries that out:
//     Pick:   spots.hold(ride), then as Place             the ride waits as it is, and the rider goes where the start is
//     Place:  practice.stand(sim, course)                 true when they were moved, and the camera has to follow
//     Cancel: spots.release(ride)                         as if nothing had happened
//     Drop:   spots.release(ride), put the rider at practice.start(), then spots.plant(ride)
// From then on every try is a return to that saved spot, so the snow, the clock and the first moment are the same each time.
#pragma once
#include "Lessons.h"
#include <vector>

namespace board {

class Practice {
public:
    double before = 3.0;                       // s ahead of a fall, or of where they are, that the start is first put
    static constexpr double fastest = 25;      // m/s
    static constexpr double notch = 5 / 3.6;   // m/s that one press changes
    static constexpr double turned = 0.1745;   // rad, the same for the direction
    static constexpr double widest = 1.4;      // rad from the way the run goes

    bool on() const { return on_; }
    void stop() { on_ = false; }
    void begin() { on_ = true; }
    double speed() const { return at_.speed; }

    // Tunnels and paths that hang in the air have no one ground to put a start on.
    static bool possible(const Course& course) { return course.paths.empty(); }

    // Every frame of a ride, to know later where they were and how fast.
    void note(const State& s, double dt) {
        if (std::hypot(s.pos.x - last_.x, s.pos.y - last_.y) > 6) { trace_.clear(); clock_ = 0; }  // put somewhere else
        last_ = s.pos;
        if (s.fall != Fall::None) return;
        clock_ += dt;
        if (s.airborne || s.walks()) return;
        if (!trace_.empty() && std::hypot(s.pos.x - trace_.back().x, s.pos.y - trace_.back().y) < 1) return;
        if (trace_.size() >= 8000) trace_.erase(trace_.begin(), trace_.begin() + 2000);
        trace_.push_back({s.pos.x, s.pos.y, s.vel.x, s.vel.y, length(s.vel), clock_});
    }

    // Starts placing. The first time that is a little up the way they came, as they were there. After that it is the last start.
    void open(const Course& course, const State& now) {
        was_ = at_;
        held_ = 0;
        stood_ = false;
        if (on_) return;
        at_ = {now.pos.x, now.pos.y, 0, std::min(fastest, std::max(length(now.vel), 2 * notch)), false};
        for (size_t i = trace_.size(); i-- > 0;) {
            const Step& t = trace_[i];
            if (clock_ - t.when < before && i > 0) continue;
            if (!fits(course, t.x, t.y) && i > 0) continue;
            at_.x = t.x; at_.y = t.y; at_.speed = std::min(fastest, t.speed);
            if (t.speed > 1) at_.aim = limit(around(std::atan2(t.vy, t.vx) - wayAt(course, t.x, t.y)));
            break;
        }
    }
    void cancel() { at_ = was_; }

    // Moves the start: `down` the run and `across` it to the right, each -1 to 1. It gathers pace while it is held, for the long runs.
    void move(const Course& course, double down, double across, double dt) {
        if (down == 0 && across == 0) { held_ = 0; return; }
        held_ += dt;
        const double far = down * dt * std::min(75.0, 7 + 14 * held_ * held_), aside = across * dt * std::min(14.0, 5 + 5 * held_);
        if (course.mountain) {
            const double way = wayAt(course, at_.x, at_.y), side = halfWidthOf(course);
            at_.x += far * std::cos(way) - aside * std::sin(way);
            at_.y += far * std::sin(way) + aside * std::cos(way);
            at_.y = std::max(-side, std::min(side, at_.y));
        } else {
            const int on = course.wayAt(at_.x, at_.y);
            const auto line = [&](double x) { return on >= 0 && x > course.ways()[size_t(on)].x0 && x < course.ways()[size_t(on)].x1 ? course.ways()[size_t(on)].line(x) : course.trackCentre(x); };
            const double off = at_.y - line(at_.x), x = inside(course, at_.x + far * std::cos(wayAt(course, at_.x, at_.y))), side = halfWidthOf(course);
            const double to = line(x) + off + aside;
            // Where a side trail meets the run its line gives way to the run's, and the start must not jump across.
            at_.y = std::max(-side, std::min(side, std::fabs(to - at_.y) > std::fabs(x - at_.x) * 3 + std::fabs(aside) + 0.01 ? at_.y + aside : to));
            at_.x = x;
        }
        at_.x = inside(course, at_.x);
        at_.aim = 0;
        if (const Step* t = at_.set ? nullptr : rode(3)) at_.speed = std::min(fastest, t->speed);  // as fast as they came by here, until they choose
    }
    // One step faster or slower, to round numbers.
    void faster(int by) {
        const double steps = at_.speed / notch;
        at_.speed = std::max(0.0, std::min(fastest, notch * (by > 0 ? std::floor(steps + 0.01) + 1 : std::ceil(steps - 0.01) - 1)));
        at_.set = true;
    }
    void turn(int by) { at_.aim = limit(at_.aim + by * turned); }
    // How fast they last came by, m/s, or below 0 where they did not.
    double rodeAt() const { const Step* t = rode(3); return t ? t->speed : -1; }

    // Whether a rider can be put there.
    bool fits(const Course& course) const { return fits(course, at_.x, at_.y); }
    static bool fits(const Course& course, double x, double y) {
        if (x != inside(course, x) || std::fabs(y) > halfWidthOf(course) || !course.clear(x, y, 0.9)) return false;
        const Ground g = course.sample(x, y);
        return g.normal.z > 0.6 && !course.inNotch(x, y) && course.under(x, y, g.point.z) < 1;  // no cliff, and no gap
    }

    LessonStart start(const Course& course) const {
        LessonStart from;
        from.course = course.id;
        from.x = at_.x; from.y = at_.y;
        const double way = wayAt(course, at_.x, at_.y) + at_.aim;
        from.heading = {std::cos(way), std::sin(way), 0};
        from.speed = at_.speed;
        return from;
    }
    // Puts the rider where the start is, to be looked at.
    bool stand(BoardSim& sim, const Course& course) {
        if (stood_ && shown_.x == at_.x && shown_.y == at_.y && shown_.aim == at_.aim && shown_.speed == at_.speed) return false;
        const LessonStart from = start(course);
        const Ground g = course.sample(from.x, from.y);
        sim.reset(g.point, onPlane(from.heading, g.normal), from.speed);
        sim.s.up = g.normal;
        shown_ = at_;
        return stood_ = true;
    }

private:
    struct Start { double x = 0, y = 0, aim = 0, speed = 2 * notch; bool set = false; };  // set: the speed is their own choice
    struct Step { double x, y, vx, vy, speed, when; };

    static double limit(double aim) { return std::max(-widest, std::min(widest, aim)); }
    static double around(double a) { return std::atan2(std::sin(a), std::cos(a)); }
    static double inside(const Course& course, double x) { return std::max(1.0, std::min(course.length - 12, x)); }
    static double halfWidthOf(const Course& course) { return (course.mountain ? Mountain::halfWidth : course.halfWidth) - 8; }

    // The way the run goes at a spot, as an angle from straight down the hill to the right.
    static double wayAt(const Course& course, double x, double y) {
        if (!course.mountain) {
            const int on = course.wayAt(x, y);
            const auto line = [&](double at) { return on >= 0 ? course.ways()[size_t(on)].line(at) : course.trackCentre(at); };
            return std::atan2(line(x + 1) - line(x - 1), 2);
        }
        const Mountain& m = *course.mountain;
        Mountain::Near n = m.nearest(x, y, 10);  // a line through the trees, or else the groomed run they are on
        if (n.trail < 0) n = m.nearest(x, y, Mountain::groomedHalf(x) + 5, true);
        if (n.trail >= 0) {
            const auto& p = m.trails[size_t(n.trail)].points;
            const size_t a = size_t(std::max(0, n.point - 2)), b = std::min(p.size() - 1, size_t(n.point) + 3);
            if (b > a && std::hypot(p[b].x - p[a].x, p[b].y - p[a].y) > 0.1) return std::atan2(p[b].y - p[a].y, p[b].x - p[a].x);
        }
        // Off the trails, the way a ball would roll over a good stretch of it.
        const double e = 12, dx = m.height(x - e, y) - m.height(x + e, y), dy = m.height(x, y - e) - m.height(x, y + e);
        return std::hypot(dx, dy) > 0.5 ? std::atan2(dy, dx) : 0;
    }
    const Step* rode(double within) const {
        const Step* best = nullptr;
        for (const Step& t : trace_) if (const double d = std::hypot(t.x - at_.x, t.y - at_.y); d < within) { within = d; best = &t; }
        return best;
    }

    Start at_, was_, shown_;
    std::vector<Step> trace_;
    Vec3 last_;
    double clock_ = 0, held_ = 0;
    bool on_ = false, stood_ = false;
};

}  // namespace board
