// Snow that is not a hill (core/Paths.h), and the level made of it: what the board, the ground and the camera do there.
#include "../core/PathRider.h"
#include "../core/RideCamera.h"
#include "../core/RiderPose.h"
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
        const Path& p_ = course.paths.at(p);
        Paths::Spot here;
        here.path = s > p_.loopFrom && s < p_.loopTo ? int(p) : -1;  // a loop runs through itself, so there it matters who asks
        here.along = s;
        here.high = 0;
        course.paths.follow(here);
        const Paths::Spot spot = course.paths.nearest(at + n * 0.2);
        on &= spot.path == int(p) && std::fabs(spot.high - 0.2) < 0.02 && dot(spot.normal, n) > 0.999;
    }
    check(on, "the ground under a spot over a path is that path");

    int finished = 0, over = 0;
    bool seen = true, clear = true, roomy = true;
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
            if (k > 120) roomy &= length(camera.eye - sim.s.pos) > 3;
        }
        finished += sim.s.fall == Fall::None;
        over += turnedOver;
    }
    std::printf("     %d of 6 finish, %d of them went over the top\n", finished, over);
    check(finished == 6 && over == 6, "a scripted rider gets down the impossible one, upside down on the way");
    check(seen, "the camera keeps them in the picture");
    check(clear, "and stays out of the snow");
    check(roomy, "it keeps its distance, in the tunnel too");

    // The loop is there to be failed: too slow falls off the top, too fast is more than legs can take.
    BoardSim sim;
    check(rideFrom(course, 2, 58, 120, 18, sim) < 120, "65 km/h is too slow for the loop");
    check(rideFrom(course, 2, 58, 120, 28, sim) >= 120, "100 km/h gets round it");
    check(rideFrom(course, 2, 58, 120, 36, sim) < 120 && sim.s.fall == Fall::Crumpled, "130 km/h crushes the legs");

    // What a person has to do there: point straight, and hold the stick all the way back.
    int round = 0;
    for (const double speed : {26.0, 27.0, 28.0, 29.0}) {
        Vec3 at, along, right, up;
        course.paths.frameAt(2, 54, at, along, right, up);
        sim.reset(at, along, speed);
        sim.s.up = up;
        double got = 0;
        for (int k = 0; k < 600 && sim.s.fall == Fall::None && got < 120; ++k) {
            const Ground g = course.beneath(sim.s.pos);
            got = course.paths.nearest(sim.s.pos).along;
            Input in;
            in.fore = got > 72 ? -1 : 0;
            sim.step(in, g, course, 1 / 120.0);
        }
        round += got >= 120;
    }
    check(round == 4, "leaning all the way back is enough to get round it");

    // A fallen body lies on the snow, also where that is steep, and leaves no smear on the map of tracks.
    bool lies = true, neat = true;
    for (const double from : {78.0, 84.0, 90.0, 96.0}) {
        Vec3 at, along, right, up;
        course.paths.frameAt(2, from, at, along, right, up);
        sim.reset(at, along, 12);
        sim.s.up = up;
        sim.s.load = 9.81;
        sim.s.fall = Fall::WashedOut;
        rider::Animator body;
        for (int k = 0; k < 360; ++k) {
            for (int i = 0; i < 2; ++i) { const Ground g = course.beneath(sim.s.pos); sim.step({}, g, course, 1 / 120.0); }
            body.update(sim.s, {}, sim.tune, 1 / 60.0, false, &course);
            for (int b = rider::ScarfA1; b < rider::BoneCount; ++b) neat &= length(body.pose[size_t(b)].pos - body.pose[rider::Spine3].pos) < 1.2;
            if (k < 40) continue;
            const Vec3 aside = cross(sim.s.up, sim.s.heading);
            for (const auto part : {rider::Pelvis, rider::Head, rider::Spine3}) {
                const Vec3 v = body.pose[part].pos, p = sim.s.pos + sim.s.heading * v.x + aside * v.y + sim.s.up * v.z;
                const Ground g = course.under(p);
                lies &= dot(p - g.point, g.normal) > -0.12;
            }
        }
    }
    check(lies, "a body that falls in the loop stays out of the snow");
    check(neat, "and their scarf stays with them");

    std::printf("%s\n", failed ? "failed" : "all good");
    return failed != 0;
}
