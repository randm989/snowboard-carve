// Snow sticks to the rider where they lay in it, and shakes off as they ride.
#include "Caked.h"
#include "Courses.h"
#include "RiderSnow.h"
#include "rides.h"
#include <cstdio>
#include <string>

static int failures = 0;
static void check(bool ok, const std::string& what) { std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str()); failures += !ok; }

using namespace rider;

struct Day {
    const board::Course& course;
    board::BoardSim sim;
    Animator body;
    board::Snow snow;
    Caked caked;
    double time = 0, owed = 0;
    Day(const board::Course& on, double x, double y, double speed) : course(on) {
        const board::Ground at = course.sample(x, y);
        sim.reset(at.point, board::onPlane({1, 0, 0}, at.normal), speed);
        snow.reset(sim.s.pos);
        body.goofy = false;
    }
    void frame(const board::Input& in, double fps) {
        const double dt = 1 / fps;
        // In fixed steps, as the game does, so some frames get one more than others.
        constexpr double h = 1.0 / 120;
        for (owed += dt; owed >= h; owed -= h) {
            const board::Ground g = course.under(sim.s.pos);
            sim.step(in, g, course, h);
            snow.step(sim.s, sim.tune, g, course, h);
        }
        body.sunk = snow.sink;
        body.update(sim.s, in, sim.tune, dt, false, &course);
        tumble(body, sim.s, course, snow, dt);
        caked.update(body, sim.s, course, snow, dt);
        body.holdBack(sim.s, dt);
        time += dt;
    }
    bool down() const { return sim.s.fall != board::Fall::None; }
    // How much of the cloth looks white, 0 to 1, over all the patches.
    double white() const { double sum = 0; for (float on : caked.on) sum += shows(on); return sum / patchCount; }
    // The share of a patch that Look/caked.hlsl paints white for an amount, measured on its lumps. Little snow hardly shows.
    static double shows(double on) {
        constexpr double seen[] = {0, 0, 0.002, 0.010, 0.034, 0.082, 0.144, 0.221, 0.308, 0.392, 0.473};
        const int i = std::min(9, int(on * 10));
        return seen[i] + (seen[i + 1] - seen[i]) * (on * 10 - i);
    }
    double all() const { double sum = 0; for (float on : caked.on) sum += on; return sum / patchCount; }
};

int main(int argc, char**) {
    const board::Course hill(board::CourseId::BunnyHill);
    const auto fallen = [&](const board::Course& course, double x, double y, board::Input in, double fps, double seconds) {
        Day d(course, x, y, 9);
        for (int i = 0; i < 4 * fps && !d.down(); ++i) d.frame(in, fps);
        for (int i = 0; i < seconds * fps; ++i) d.frame({}, fps);
        return d;
    };
    board::Input heels, toes;
    heels.lean = -0.8; heels.right = 0.9;
    toes.lean = 0.9; toes.left = 1;
    // On their feet, nothing sticks.
    {
        Day d(hill, 60, 0, 6);
        for (int i = 0; i < 240; ++i) d.frame({}, 60);
        check(!d.down() && d.caked.most() == 0, "a rider who has not fallen is clean");
    }
    for (const board::Input& in : {heels, toes}) {
        const std::string which = in.lean < 0 ? "one way" : "the other way";
        for (double fps : {30.0, 60.0, 77.0, 144.0}) {
            Day d = fallen(hill, 60, 0, in, fps, 2.5);
            const double lying = d.white();
            check(d.down() && lying > 0.1 && lying < 0.75, "a fall " + which + " leaves snow on part of them: " + std::to_string(lying) + " at " + std::to_string(int(fps)) + " frames a second");
            d.sim.s.rising = true;
            for (int i = 0; i < 14 * fps && d.down(); ++i) d.frame({}, fps);
            const double up = d.white();
            check(!d.down() && up > 0.1, "and it is still on them as they get up: " + std::to_string(up));
            double after[4] = {};
            for (int k = 0; k < 4; ++k) {
                for (int i = 0; i < 4 * fps && !d.down(); ++i) d.frame({}, fps);
                after[k] = d.white();
                if (argc > 1) std::printf("      %d s: %.3f, most %.2f, %.1f m/s\n", 4 * k + 4, after[k], d.caked.most(), length(d.sim.s.vel));
            }
            check(d.down() || (after[0] < up * 0.85 && after[0] > up * 0.6 && after[2] > up * 0.2 && after[3] < up * 0.2), "it shakes off as they ride, not all at once: " + std::to_string(after[0]) + " after 4 s, " + std::to_string(after[2]) + " after 12 s, " + std::to_string(after[3]) + " after 16 s");
        }
    }
    // Put back on their feet somewhere, they are clean.
    {
        Day d = fallen(hill, 60, 0, heels, 60, 2);
        const board::Ground at = hill.sample(60, 0);
        d.sim.reset(at.point, {1, 0, 0}, 3);
        d.frame({}, 60);
        check(d.caked.most() == 0, "going back to a spot leaves them clean");
    }
    // What the snow ends up holding is what fell off, and no more than somebody could carry.
    {
        Day d = fallen(hill, 60, 0, heels, 60, 2);
        d.sim.s.rising = true;
        const double before = d.snow.addedVolume;
        for (int i = 0; i < 1800 && !(i > 900 && d.down()); ++i) d.frame({}, 60);
        const double litres = (d.snow.addedVolume - before) * 1000;
        check(litres > 0.3 && litres < 6, std::to_string(litres) + " litres came off");
    }
    std::printf(failures ? "%d FAILED\n" : "All good\n", failures);
    return failures != 0;
}
