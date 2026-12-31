// A fall that nobody gets up from. In some missions a hole across the run, or land that stands on end, ends the run for whoever falls there.
// This shows that it does: the body drops into the hole, or off the land and away into the sky, while the view swings round to it, and then
// black ink closes over the picture. The ink is the sign for it everywhere: it also creeps in from the edges ahead of any stretch where a
// fall ends that way (`MissionView::deadly`). Any other way to fail a mission closes in the same ink, and it is used for nothing else. Standard C++17, no engine dependency.
//
// The first time that somebody falls so is free, for each of the two kinds: they see all of it and are put back a little above the place.
//
// A run can be like that without a mission too, where every gap ends it (Layout::fatal). Then `back` is the start of the run after the
// first time, and Missions::watch takes the place of Missions::update.
//
// Missions.h owns one. A host does this with it:
//     missions.taught = menu.taught();                       before each step: which kinds the player has met before
//     if (missions.gone.on() ? missions.gone.due() : lost.step(...)) putBack();   and there missions.gone.back(course) says where
//     missions.gone.on() ? missions.gone.film(camera, body, course, dt) : camera.update(...)
//     missions.foldedAt(sim.s)                               where the land is held still for the picture, in place of the rider's own spot
#pragma once
#include "Lessons.h"
#include "RideCamera.h"

namespace board {

class Gone {
public:
    enum Kind { Nothing, Pit, Sky };
    double watches[2] = {2.3, 1.6};   // s that the fall is watched before the ink comes: the first time, and once they know
    double inks = 0.5, holds = 0.8;   // s for the ink to close, and that the black stays with its words
    double runUp = 78;                // m above a hole that they are put back
    double above = 30;                // and above where they fell off the land

    bool top = false;                 // back to the start of the run instead, on one without a mission (Layout::fatal)

    void clear() { *this = Gone{}; }
    bool on() const { return kind != Nothing; }
    bool spared() const { return on() && spared_; }
    Kind kind = Nothing;
    double age = 0;
    Vec3 at;                          // where it began

    // It has happened. `hole` is the middle of the hole, m down the run.
    void begin(Kind what, State& s, const Course& course, bool spared, double hole = 0) {
        clear();
        kind = what; spared_ = spared; at = s.pos; up_ = s.up; hole_ = hole;
        const double flat = std::max(1e-6, std::hypot(s.vel.x, s.vel.y));
        way_ = flat > 0.5 ? Vec3{s.vel.x / flat, s.vel.y / flat, 0} : Vec3{1, 0, 0};
        if (s.fall == Fall::None) s.fall = Fall::OverNose;
        s.rising = false;
        if (kind == Pit) { s.loose = {0, 0, -9.81}; s.vel = {(hole_ - s.pos.x) / 0.45, 0.3 * s.vel.y, std::min(s.vel.z, -2.5)}; s.airborne = s.taken = true; return; }  // it takes them, however fast they came tumbling
        // Nothing holds them to land like that. They come straight off it and away, into the clouds (Life::bank).
        s.loose = (course.fold.felt(s.pos.x, s.pos.y).lies.back()({0, 0, -1}) * 0.25 + s.up * 0.9) * (0.6 * 9.81);  // slow enough to be read, and among the clouds as the ink comes
        s.vel = s.vel * 0.3 + s.up * 2.5;
        falls_ = unit(s.loose);
        s.airborne = true;
    }
    const Vec3& up() const { return up_; }  // off the land there
    const Vec3& falls() const { return falls_; }  // and the way they go from it, into the sky
    void step(double dt) { if (on()) age += dt; }

    // How much of the picture is black, 0 to 1.
    double ink() const { const double t = std::max(0.0, std::min(1.0, (age - watched()) / inks)); return on() ? t * t * (3 - 2 * t) : 0; }
    bool over() const { return on() && age > watched() + inks + holds; }  // all of it has been seen
    bool due() const { return (spared_ || top) && over(); }                        // and they go back up

    LessonStart back(const Course& course) const {
        LessonStart to;
        if (top) { to.x = 0; to.y = course.startY; to.speed = 2; return to; }
        to.speed = 7 * ridePace;
        to.x = at.x - above;
        if (kind == Pit) {
            to.x = hole_ - runUp;
            for (const Notch& n : course.notches()) if (hole_ >= n.x && hole_ <= n.x + n.gap) { standAbove(to, course, n, runUp); break; }
            // Not into the hole before it.
            for (int i = 0; i < 4; ++i) {
                for (const Charge& c : course.charges()) if (c.across > 1 && to.x > c.x - 30 && to.x < c.x + c.radius + 14) to.x = c.x - runUp;
                for (const Notch& n : course.notches()) if (to.x > n.x - 30 && to.x < n.x + n.gap + 13.9) to.x = n.x - runUp;
            }
        }
        to.x = std::max(2.0, to.x);
        to.y = course.trackCentre(to.x);
        to.heading = {1, course.trackCentre(to.x + 1) - to.y, 0};
        return to;
    }

    // Once a picture, in place of RideCamera::update. `body` is the middle of the rider.
    void film(RideCamera& camera, const Vec3& body, const Course& course, double dt) {
        if (!started_) { started_ = true; eye_ = camera.eye - body; look_ = camera.target; over_ = camera.overhead; fov_ = camera.fov;
            // Round from where it is now, and not from behind the way they go, which may be back at it after they ran into somebody.
            if (const Vec3 on = body - camera.eye, level = on - up_ * dot(on, up_); length(level) > 0.5) way_ = unit(level);
            side_ = dot(camera.eye - at, cross(up_, way_)) < 0 ? -1 : 1; }
        filmed_ += dt;
        const double in = ease(filmed_ / 0.55), sees = ease(filmed_ / 0.25), round = 2.4 * ease(filmed_ / 2.2) * side_;
        const Vec3 up = kind == Pit ? Vec3{0, 0, 1} : up_, along = unit(way_ - up * dot(way_, up)), aside = cross(up, along);
        const Vec3 out = along * -std::cos(round) + aside * std::sin(round);  // from behind them round to the front
        // A hole is narrow, so the eye goes round close over it. Off the land it stays by the snow and looks after them.
        Vec3 eye;
        if (kind == Pit) {
            const Vec3 middle{hole_, body.y, 0};
            eye = middle + Vec3{out.x * 1.6, out.y * 3.2, 0};
            eye.z = std::max(at.z, course.bare(hole_ - 5, body.y)) + 2.6;
        } else {
            eye = at + out * 4.5 + up * 1.2;
            const Vec3 gone = body - eye;
            eye = eye + gone * (0.6 * std::max(0.0, 1 - 6 / std::max(6.0, length(gone))));  // and goes after them, though not as fast
            eye.z = std::max(eye.z, course.height(eye.x, eye.y) + 1.1);  // over any bank there
        }
        const Vec3 from = body + eye_;
        camera.eye = from * (1 - in) + eye * in;
        const Vec3 to = body - camera.eye;
        const double far = std::max(0.5, length(to));
        camera.target = camera.eye + unit(unit(look_ - from) * (1 - sees) + to * (sees / far)) * 8;
        // Straight up or down there is no level to go by, so the way that the eye faces takes its place.
        const double steep = dot(to, up) / far;
        camera.overhead = unit(over_ * (1 - in) + (up * std::max(0.05, 1 - std::fabs(steep)) - (out * -1.0) * steep) * in);
        camera.fov = fov_ + ((kind == Pit ? 60 - 16 * ease((filmed_ - 0.8) / 1.2) : 52) - fov_) * in;
        camera.roll *= std::exp(-dt / 0.2);
        camera.thin = 0;
    }

private:
    bool spared_ = false, started_ = false;
    double hole_ = 0, filmed_ = 0, side_ = 1, fov_ = 60;
    Vec3 up_{0, 0, 1}, way_{1, 0, 0}, falls_, eye_, look_, over_{0, 0, 1};
    double watched() const { return watches[spared_ ? 0 : 1]; }
    static double ease(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
    static Vec3 unit(const Vec3& v) { return v * (1 / std::max(1e-9, length(v))); }
};

}  // namespace board
