// Snow that is not a hill (core/Paths.h), and the level made of it: what the board, the ground and the camera do there.
#include "../core/PathRider.h"
#include "../core/RideCamera.h"
#include "../core/RiderPose.h"
#include <cstdio>
#include <deque>
#include <random>
#include <cstring>
using namespace board;

static int failed = 0;
static void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failed;
}

int main() {
    // Every other level is the ground it was, to the last bit.
    bool same = true;
    for (const Level& l : levels) {
        if (l.id == CourseId::Mountain || l.id == CourseId::Impossible || l.id == CourseId::Blasting || l.id == CourseId::EasyStreet) continue;  // the last two have a roof to ride on
        const Course c(l.id);
        if (!c.paths.empty()) continue;  // corkscrews and loops lie over the hill
        for (double x = 3; x < c.length; x += 7.3) for (double y = -20; y <= 20; y += 3.1) {
            const Ground a = c.sample(x, y), b = c.beneath(Vec3{x, y, a.point.z + 0.1});
            same &= !std::memcmp(&a.normal, &b.normal, sizeof a.normal) && !std::memcmp(&a.point, &b.point, sizeof a.point);
        }
    }
    check(same, "a level without paths gives the ground it always did");

    const Course course(CourseId::Impossible);
    const int the = 3;  // the path with the loop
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
            if (k > 120) roomy &= length(camera.eye - sim.s.pos) > 2.7;  // the low view among trees stands 2.76 m off
        }
        finished += sim.s.fall == Fall::None;
        over += turnedOver;
    }
    std::printf("     %d of 6 finish, %d of them went over the top\n", finished, over);
    check(finished == 6 && over == 6, "a scripted rider gets down the impossible one, upside down on the way");
    check(seen, "the camera keeps them in the picture");
    check(clear, "and stays out of the snow");
    check(roomy, "it keeps its distance, in the tunnel too");

    // Only the shape is impossible: the loop holds people who know nothing of it. They stand as they like, forward or
    // back, wobble, and steer late and only when they drift off.
    BoardSim sim;
    const double foot = 90, out = course.paths.at(the).loopTo;
    const auto person = [&](double from, double speed, double stands, double wobble, unsigned seed, double feet = 0) {
        std::mt19937 dice(seed);
        std::normal_distribution<double> any;
        Vec3 at, along, right, up;
        course.paths.frameAt(the, from, at, along, right, up);
        sim.reset(at + right * (0.1 * (int(seed % 7) - 3)), along, speed);
        sim.s.up = up;
        sim.s.load = 9.81;
        std::deque<double> late;
        double got = from, body = 0, weight = 0;
        for (int k = 0; k < 120 * 30 && sim.s.fall == Fall::None && got < out; ++k) {
            const Ground g = course.beneath(sim.s.pos);
            const Paths::Spot on = course.paths.nearest(sim.s.pos);
            if (on.path == the) got = on.along;
            course.paths.frameAt(the, got, at, along, right, up);
            const double off = 0.12 * dot(sim.s.pos - at, right) + 0.12 * dot(sim.s.vel, right);
            late.push_back(std::fabs(off) < 0.06 ? 0 : std::max(-0.4, std::min(0.4, -off)));
            const double steer = late.front();
            if (late.size() > 24) late.pop_front();  // 0.2 s
            body += -body / 36 + wobble * 0.24 * any(dice);
            weight += -weight / 36 + 2 * wobble * 0.24 * any(dice);
            Input in;
            in.lean = steer + body;
            in.right = std::max(0.0, 0.6 * steer);
            in.left = std::max(0.0, -0.6 * steer);
            in.fore = std::max(-1.0, std::min(1.0, stands + weight));
            in.feet = feet;
            sim.step(in, g, course, 1 / 120.0);
        }
        return got >= out;
    };
    int round = 0, people = 0;
    for (const double stands : {0.0, -0.45, 0.25, -1.0}) for (const double speed : {12.0, 15.0, 18.0, 21.0}) for (unsigned seed = 0; seed < 3; ++seed) { ++people; round += person(2, speed, stands, 0.08, seed); }
    std::printf("     %d of %d people get round the loop\n", round, people);
    check(round >= people * 9 / 10, "most people get round it, from the plunge on");
    for (const double feet : {1.0, -1.0}) {
        int kept = 0, tried = 0;
        for (const double speed : {12.0, 15.0, 18.0, 21.0}) for (unsigned seed = 0; seed < 3; ++seed) { ++tried; kept += person(2, speed, 0, 0.08, seed, feet); }
        std::printf("     %d of %d with the %s foot pressed all the way\n", kept, tried, feet > 0 ? "front" : "back");
        check(kept >= tried * 9 / 10, "and with one foot pressed and the other pulled up");
    }
    check(person(foot, 33, 0, 0, 3) && person(foot, 41, 0, 0, 3), "from 119 to 148 km/h at its foot, with hands off");
    check(!person(foot, 22, 0, 0, 3), "80 km/h is too slow");

    // A fallen body lies on the snow, also where that is steep, and leaves no smear on the map of tracks.
    bool lies = true, neat = true;
    for (const double from : {122.0, 130.0, 138.0, 148.0}) {
        Vec3 at, along, right, up;
        course.paths.frameAt(the, from, at, along, right, up);
        sim.reset(at, along, 12);
        sim.s.up = up;
        sim.s.load = 9.81;
        sim.s.fall = Fall::WashedOut;
        rider::Animator body;
        for (int k = 0; k < 360; ++k) {
            for (int i = 0; i < 2; ++i) { const Ground g = course.beneath(sim.s.pos); sim.step({}, g, course, 1 / 120.0); }
            body.update(sim.s, {}, sim.tune, 1 / 60.0, false, &course);
            for (int b = rider::ScarfA1; b <= rider::ScarfB5; ++b) neat &= length(body.pose[size_t(b)].pos - body.pose[rider::Spine3].pos) < 1.2;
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
