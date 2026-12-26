// A ride kept step by step, and the script that films it. Run from the repository root.
#include "../core/Film.h"
#include "../core/Pilot.h"
#include "../core/Snow.h"
#include <cstdio>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
constexpr double dt = 1.0 / 120;

static std::string planned(FilmScript& film, const std::string& text, const RideLog& log, const Course& c) {
    const std::string wrong = film.read(text);
    return wrong.empty() ? film.plan(log, c) : wrong;
}

int main() {
    // A number added to State must be kept too, or a filmed rider would lack whatever it does.
    size_t bytes = 0;
    { State s; Input in; double g = 0; RideLog::each(s, in, g, [&](const char* name, auto& v) { if (std::string(name).compare(0, 3, "in.") && std::string(name) != "ground") bytes += sizeof v; }); }
    CHECK(sizeof(State) - bytes < 48, "all of State is kept (%zu of %zu bytes, the rest is room between them)", bytes, sizeof(State));

    const Course c(CourseId::LongCarve);
    BoardSim sim;
    const Ground from = c.sample(0, c.startY);
    sim.reset(from.point, onPlane({1, 0, 0}, from.normal), 3);
    Pilot pilot(c, skills::expert, 4);
    RideLog log;
    RideLog::Start start;
    start.course = int(c.id); start.goofy = 1; start.hours = 16.5;
    log.begin(start);
    std::vector<State> truth;
    for (int k = 0; k < 120 * 30; ++k) {
        const Input in = pilot(sim.s, dt);
        sim.step(in, c.beneath(sim.s.pos), c, dt);
        log.note(sim.s, in, c.height(sim.s.pos.x, sim.s.pos.y));
        truth.push_back(sim.s);
    }
    const auto file = log.save();
    RideLog back;
    CHECK(back.load(file.data(), file.size()) && back.size() == log.size() && back.start.goofy == 1 && std::fabs(back.start.hours - 16.5) < 1e-6, "a ride comes back from its file, %.0f KB a second", double(file.size()) / 1024 / log.seconds());
    double off = 0, between = 0;
    for (size_t k = 0; k + 1 < truth.size(); ++k) {
        const State a = back.at(double(k) / 120).s, half = back.at((double(k) + 0.5) / 120).s;
        off = std::max({off, length(a.pos - truth[k].pos), std::fabs(a.edge - truth[k].edge), std::fabs(a.load - truth[k].load) / 10, length(a.heading - truth[k].heading)});
        between = std::max(between, length(half.pos - (truth[k].pos + truth[k + 1].pos) * 0.5));
    }
    CHECK(off < 1e-3, "every step is as it was, within %.5f", off);
    CHECK(between < 1e-3, "and between two steps the rider is half way, within %.5f m", between);
    CHECK(!back.load(file.data(), file.size() - 5) && !back.load(file.data(), 40) && !back.load(nullptr, 0), "half a file is refused");
    back.load(file.data(), file.size());

    FilmScript film;
    CHECK(planned(film, "film ride=a from=5 to=15\nspeed at=8 x=1\nspeed at=9 x=0.1\nspeed at=10 x=0.1\nspeed at=11 x=1\nhold at=12 for=1.5\nshot at=5 kind=follow around=0\nkey at=9 around=90\nkey at=14 around=60\n", back, c).empty(), "a script is read");
    bool on = true, still = false;
    double slowest = 1;
    int held = 0;
    for (size_t f = 1; f < film.frames.size(); ++f) {
        const double step = film.frames[f].ride - film.frames[f - 1].ride;
        on = on && step >= 0;
        held += film.frames[f].held;
        if (step > 0 && !film.frames[f].held && !film.frames[f - 1].held) slowest = std::min(slowest, step * 60);
        still = still || step == 0;
    }
    CHECK(on && still && held == 90, "time only goes forward, and stands still for %d pictures", held);
    CHECK(slowest > 0.09 && slowest < 0.11, "it slows to a tenth: %.3f", slowest);
    // A jolt in how the camera moves would be seen at once, slowed down or not.
    double most = 0, low = 1e9, aside = 0;
    for (size_t f = 2; f < film.frames.size(); ++f) {
        const FilmScript::View a = film.view(f - 2), b = film.view(f - 1), v = film.view(f);
        if (!film.frames[f].held && !film.frames[f - 1].held && !film.frames[f - 2].held && !film.frames[std::min(f + 1, film.frames.size() - 1)].held)  // a hold is a dead stop, and meant to be
            most = std::max(most, length(v.eye - b.eye * 2 + a.eye) * 3600);
        low = std::min(low, v.eye.z - c.height(v.eye.x, v.eye.y));
        double x = 9, y = 9;
        const State s = film.rideAt(film.frames[f].ride).s;
        film.seen(v, s.pos + s.up * 0.8, x, y);
        aside = std::max({aside, std::fabs(x), std::fabs(y + 0.1)});
    }
    CHECK(most < 60, "the camera never jolts: at most %.1f m/s^2", most);
    CHECK(low > 0.24, "it stays %.2f m above the snow", low);
    CHECK(aside < 0.12, "and what it aims at stays put in the picture, within %.3f", aside);
    CHECK(film.view(film.frames.size() - 1).fov == 45 && !film.view(0).game, "and it ends as the last key says");

    CHECK(planned(film, "film ride=a from=20 to=26\nshot at=20 kind=stand spot=23 ahead=0 side=5 high=1\n", back, c).empty(), "a camera that stands");
    CHECK(length(film.view(0).eye - film.view(300).eye) < 1e-9, "does not move");
    const char* const bad[][2] = {{"film ride=a\nshot kind=follow\n", "no time"}, {"film ride=a\nshot at=1 kind=spin\n", "no such kind"}, {"film ride=a\nshoot at=1\n", "no such word"}, {"film ride=a\nshot at=1 fast=2\n", "no such setting"},
        {"film ride=a\nshot at=x\n", "no number"}, {"shot at=1\n", "no ride"}, {"film ride=a size=1080\n", "half a size"}, {"film ride=a from=50\n", "after the end"}, {"film ride=a clip=../b\n", "a name that leads elsewhere"},
        {"film ride=a\nshot at=5\nkey at=4\n", "a key that goes back"}, {"film ride=a\nspeed at=1 x=0\n", "no speed"}};
    for (const auto& b : bad) { const std::string wrong = planned(film, b[0], back, c); CHECK(!wrong.empty(), "refused, %s: %s", b[1], wrong.c_str()); }

    // A hard landing, a tenth of a second of it: in a film the board goes in bit by bit, and no snow stands over its nose.
    for (const bool filmed : {false, true}) {
        Snow snow;
        snow.tune.filmed = filmed;
        const Tuning ride;
        State s;
        const Ground g = c.sample(0, c.startY + 40);
        s.pos = g.point; s.up = g.normal; s.heading = onPlane({1, 0, 0}, g.normal); s.load = 90;
        double jump = 0, was = 0;
        for (int k = 0; k < 48; ++k) { snow.step(s, ride, snow.under(g, s, ride, dt / 4), c, dt / 4); jump = std::max(jump, snow.sink - was); was = snow.sink; }
        const Vec3 nose = s.pos + s.heading * 0.66;
        const double over = snow.heightAt(nose.x, nose.y) + snow.sink;
        if (filmed) CHECK(snow.sink > 0.05 && jump < 0.009 && over < 0.03, "in a film it goes in %.0f mm at a time, and the nose is clear (%.0f mm)", jump * 1000, over * 1000);
        else CHECK(jump > 0.05 && over > 0.03, "in the game all at once, %.0f mm", jump * 1000);
    }

    std::printf(failed ? "\n%d FAILED\n" : "\nAll good\n", failed);
    return failed ? 1 : 0;
}
