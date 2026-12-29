// Riding by tracks that were there before anybody else came down (Layout::traces). It knows how far the player is from the nearest
// one, how long they have been away from all of them, and how clearly they should hear that. Standard C++17, no engine dependency.
#pragma once
#include "Courses.h"
#include "missions/Mission.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace board {

class Following {
public:
    double off = 0;        // m to the nearest track
    double clear = 0;      // how well they are with it, 0 to 1
    double strayed = 0;    // s away from all of them. It runs off faster than it builds up
    int strays = 0;        // how often somebody has had to say so
    bool called = false;   // and they aren't back yet
    bool returned = false; // for one step, as they are
    bool lost = false;

    // `patience` stretches the time they have.
    void update(const State& s, const Course& course, const Mission::Follow& f, double patience, double dt) {
        returned = false;
        off = nearest(course, s.pos);
        const int way = course.wayAt(s.pos.x, s.pos.y);
        const bool around = way >= 0 && !std::strcmp(course.ways()[size_t(way)].key, f.around);  // there is no track there, and that is fine
        const double part = std::max(0.0, std::min(1.0, 1 - (off - sure) / (f.wide + 1 - sure)));
        clear += (part * part - clear) * (1 - std::exp(-dt / 0.35));
        // Nobody is lost while they are down, in the air or standing still.
        if (off > f.wide && !around) { if (s.fall == Fall::None && !s.airborne && length(s.vel) > 1.5) strayed += dt; }
        else strayed = std::max(0.0, strayed - 3 * dt);
        if (!called && strayed > f.calls) { called = true; ++strays; }
        if (called && strayed <= 0) { called = false; returned = true; }
        lost = lost || strayed > f.loses * patience;
    }
    static double nearest(const Course& course, const Vec3& at) {
        const double y = at.y - course.trackCentre(at.x);
        double least = 1e9;
        for (const Trace& t : course.traces()) if (at.x >= t.x0 && at.x <= t.x1) least = std::min(least, std::fabs(t.off(at.x) - y));
        return at.x < before ? 0 : least;
    }

private:
    static constexpr double sure = 0.8;    // m within which it can't be clearer
    static constexpr double before = 30;   // m down, where they have found it
};

}  // namespace board
