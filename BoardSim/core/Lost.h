// Over the edge: a rider who goes off a cliff that nobody comes back from (Brink::lost), or down into a gap (Notch), falls out of
// the picture and starts again on the run a little above. So does a rider who comes to a stop in a dip, or right above a gap, on a run that says where to start
// again (Course::restarts), such as between two walls on a skills run. Standard C++17, no engine dependency.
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

    double waits = 1.5;      // s at a standstill in a dip before they are taken out of it

    void clear() { since_ = after_ = still_ = 0; on_ = false; from_ = -1; }
    bool on() const { return on_; }

    bool step(const State& s, const Course& course, double dt) {
        after_ = std::max(0.0, after_ - dt);
        if (course.mountain || (course.notches().empty() && course.brinks().empty() && course.cracks().empty() && !course.models.digs())) return false;
        const double x = s.pos.x;
        if (from_ < 0) from_ = x;
        still_ = !on_ && !course.restarts().empty() && s.fall == Fall::None && !s.airborne && !s.seated && length(s.vel) < 0.9 && dip(course, x, s.pos.y) ? still_ + dt : 0;
        if (still_ > waits) { on_ = true; since_ = watched; still_ = 0; }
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
        double off = 0;
        for (int k = 0; !course.cracks().empty() && k < 200; ++k) {  // where there is time to see the next crack
            off = (k % 2 ? 1 : -1) * 3.0 * ((k % 10 + 1) / 2);
            if (!course.crackAhead(to.x - 3, to.x + 24, off, 2.5)) break;
            if (k % 10 == 9) to.x = std::max(2.0, to.x - 5);
        }
        to.y = course.trackCentre(to.x) + off;
        to.heading = {1, course.trackCentre(to.x + 1) + off - to.y, 0};
        return to;
    }

    double fade() const { return on_ ? std::max(0.0, std::min(1.0, (since_ - watched) / covers)) : after_ / covers; }

private:
    // Whether the way on goes up from there, by more than a hand, or over a gap that takes a run up.
    static bool dip(const Course& course, double x, double y) {
        for (const Notch& n : course.notches()) if (x < n.x + n.gap + 1.5 && x > n.x - 8) return true;  // or hanging on its far edge
        for (double on = 0.5; on < 14; on += on < 2 ? 0.5 : 1.5) if (course.height(x + on, y) > course.height(x, y) + 0.1) return true;
        return false;
    }

    bool on_ = false;
    double from_ = -1, since_ = 0, after_ = 0, still_ = 0;
};

}  // namespace board
