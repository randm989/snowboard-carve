// Snow that is not a hill (core/Paths.h), and the level made of it: what the board, the ground and the camera do there.
#include "../core/PathRider.h"
#include "../core/RideCamera.h"
#include <cstdio>
#include <cstring>
using namespace board;

static int failed = 0;
static void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failed;
}

// Rides on from a spot of a path. Gives how far they got along it.
static double rideFrom(const Course& course, int path, double from, double to, double speed, BoardSim& sim) {
    Vec3 at, along, right, up;
    course.paths.frameAt(size_t(path), from, at, along, right, up);
    sim.reset(at, along, speed);
    sim.s.up = up;
    sim.s.load = 9.81;
    PathRider rider;
    rider.path = path;
    rider.along = from;
    for (double t = 0; t < 8 && sim.s.fall == Fall::None && rider.along < to; t += 1 / 120.0) {
        const Ground g = course.beneath(sim.s.pos);
        sim.step(rider.ride(sim.s, sim.tune, course, 1 / 120.0), g, course, 1 / 120.0);
    }
    return rider.along;
}

int main() {
    // Every other level is the ground it was, to the last bit.
    bool same = true;
    for (const Level& l : levels) {
        if (l.id == CourseId::Mountain || l.id == CourseId::Impossible) continue;
        const Course c(l.id);
        for (double x = 3; x < c.length; x += 7.3) for (double y = -20; y <= 20; y += 3.1) {
            const Ground a = c.sample(x, y), b = c.beneath({x, y, a.point.z + 0.1});
            same &= !std::memcmp(&a.normal, &b.normal, sizeof a.normal) && !std::memcmp(&a.point, &b.point, sizeof a.point);
        }
    }
    check(same, "a level without paths gives the ground it always did");

    const Course course(CourseId::Impossible);
    bool on = true;
    for (size_t p = 0; p < course.paths.count(); ++p) for (double s = 2; s < course.paths.lengthOf(p) - 2; s += 1.7) for (double w : {-0.8, 0.0, 0.8}) {
        const Vec3 n = course.paths.normalAt(p, s, w), at = course.paths.pointAt(p, s, w);
        const Paths::Spot spot = course.paths.nearest(at + n * 0.2);
        on &= spot.path == int(p) && std::fabs(spot.high - 0.2) < 0.02 && dot(spot.normal, n) > 0.999;
    }
    check(on, "the ground under a spot over a path is that path");

    int finished = 0, over = 0;
    bool seen = true, clear = true;
    for (int i = 0; i < 6; ++i) {
        BoardSim sim;
        const Ground start = course.sample(0, 0);
        sim.reset(start.point, onPlane({1, 0, 0}, start.normal), 2.5 + 0.3 * i);
        PathRider rider;
        rider.habits.aside = 0.3 * (i % 5 - 2);
        RideCamera camera;
        camera.restart(sim.s, {1, 0, 0}, course);
        bool turnedOver = false;
        for (int k = 0; k < 120 * 100 && sim.s.fall == Fall::None && sim.s.pos.x < course.length; ++k) {
            const Ground g = course.beneath(sim.s.pos);
            sim.step(rider.ride(sim.s, sim.tune, course, 1 / 120.0), g, course, 1 / 120.0);
            turnedOver |= sim.s.up.z < -0.9;
            if (k % 2) continue;
            camera.update(sim.s, sim.s.pos, {}, course, 1 / 60.0);
            // The rider's middle is in the picture, and the eye is on the snowy side of whatever it is near.
            const Vec3 look = camera.target - camera.eye, to = sim.s.pos + sim.s.up - camera.eye;
            seen &= dot(look, to) / (length(look) * length(to)) > std::cos(camera.fov / 2 / 57.29578);
            const Paths::Spot spot = course.paths.nearest(camera.eye);
            clear &= spot.path < 0 || spot.high > 0;
        }
        finished += sim.s.fall == Fall::None;
        over += turnedOver;
    }
    std::printf("     %d of 6 finish, %d of them went over the top\n", finished, over);
    check(finished == 6 && over == 6, "a scripted rider gets down the impossible one, upside down on the way");
    check(seen, "the camera keeps them in the picture");
    check(clear, "and stays out of the snow");

    // The loop is there to be failed: too slow falls off the top, too fast is more than legs can take.
    BoardSim sim;
    check(rideFrom(course, 2, 58, 120, 18, sim) < 120, "65 km/h is too slow for the loop");
    check(rideFrom(course, 2, 58, 120, 28, sim) >= 120, "100 km/h gets round it");
    check(rideFrom(course, 2, 58, 120, 36, sim) < 120 && sim.s.fall == Fall::Crumpled, "130 km/h crushes the legs");

    std::printf("%s\n", failed ? "failed" : "all good");
    return failed != 0;
}
