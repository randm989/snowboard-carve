// Scripted rides with known endings, so any compiler or engine can show it runs the same physics.
#pragma once
#include "Courses.h"

namespace board {

struct Ride {
    const char* name;
    CourseId course;
    double y;                            // where across the start
    double lean, left, right, twist;     // size of each input
    double period;                       // s for a full swing from side to side; 0 holds still
    double wait;                         // s of hands off before the inputs start
    double seconds;
    // How it ends.
    double endX, endY, speed;
    Fall fall;
};

inline const Ride rides[] = {
#include "rides.inc"
};

inline BoardSim play(const Ride& ride, const Tuning& tune = {}) {
    const Course course(ride.course);
    BoardSim sim;
    sim.tune = tune;
    const Ground start = course.sample(0, ride.y);
    sim.reset(start.point, onPlane({1, 0, 0}, start.normal), 2 * tune.pace);
    const int steps = int(ride.seconds * 120 + 0.5);
    for (int i = 0; i < steps; ++i) {
        const double wave = i / 120.0 < ride.wait ? 0 : ride.period > 0 ? std::sin((i / 120.0 - ride.wait) * 6.283185307179586 / ride.period) : 1;
        const Input in{ride.lean * wave, wave > 0 ? ride.left * wave : ride.right * -wave, wave > 0 ? ride.right * wave : ride.left * -wave,
                       ride.twist * wave};
        sim.step(in, course.sample(sim.s.pos.x, sim.s.pos.y), 1.0 / 120);
    }
    return sim;
}

}  // namespace board
