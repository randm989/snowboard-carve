// Over the edge: a rider who goes off a cliff that nobody comes back from (Brink::lost), or down into a gap (Notch), falls out of
// the picture and starts again on the run a little above. Standard C++17, no engine dependency.
//
// How a host runs it:
//     lost.clear();                                     when the rider is put anywhere
//     if (lost.step(sim.s, course, dt)) { ... }         after each step of the ride. True once, when it is time to put them at lost.back()
//     lost.on() ? camera.letGo(pos, dt) : camera.update(...)
//     lost.fade()                                       how much bare paper lies over the picture, 0 to 1
#pragma once
#include "Lessons.h"

namespace board {

class Lost {
public:
    double deep = 1.8;       // m under the run before they are lost
    double watched = 1.0;    // s that the empty edge is watched
    double covers = 0.28;    // s for the picture to go, and to come back
    double above = 18;       // m further up the run that they start again
    double runUp = 78;       // and at least so far above the lip of a gap

    void clear() { since_ = after_ = 0; on_ = false; from_ = -1; }
    bool on() const { return on_; }

    bool step(const State& s, const Course& course, double dt) {
        after_ = std::max(0.0, after_ - dt);
        if (course.mountain || (course.notches().empty() && course.brinks().empty() && !course.models.digs())) return false;
        const double x = s.pos.x;
        if (from_ < 0) from_ = x;
        if (!on_) {
            if (course.under(x, s.pos.y, s.pos.z) < deep && !(s.fall != Fall::None && course.inNotch(x, s.pos.y))) {
                if (!s.airborne && std::fabs(s.pos.y - course.trackCentre(x)) < course.trackHalf(x) + 1) from_ = x;
                return false;
            }
            on_ = true;
            since_ = 0;
        }
        since_ += dt;
        if (since_ < watched + covers) return false;
        on_ = false;
        after_ = covers;
        return true;
    }

    // Where to start again: on the line, pointed along it, and already moving.
    LessonStart back(const Course& course) const {
        LessonStart to;
        if (!course.restarts().empty()) {  // the run says where
            const Layout::Restart* last = &course.restarts().front();
            for (const Layout::Restart& r : course.restarts()) if (r.x <= from_) last = &r;
            to.x = last->x; to.y = course.trackCentre(to.x); to.speed = last->speed;
            to.heading = {1, course.trackCentre(to.x + 1) - to.y, 0};
            return to;
        }
        to.x = std::max(2.0, from_ - above);
        to.speed = 7 * ridePace;
        for (const Notch& n : course.notches()) if (to.x > n.x - runUp && to.x < n.x + n.gap + 4) { standAbove(to, course, n, runUp); break; }
        to.y = course.trackCentre(to.x);
        to.heading = {1, course.trackCentre(to.x + 1) - to.y, 0};
        return to;
    }

    double fade() const { return on_ ? std::max(0.0, std::min(1.0, (since_ - watched) / covers)) : after_ / covers; }

private:
    bool on_ = false;
    double from_ = -1, since_ = 0, after_ = 0;
};

}  // namespace board
