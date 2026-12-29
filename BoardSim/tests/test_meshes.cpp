// Pieces from 3D models (core/Meshes.h): what is read of a file, and that they are ridden as the hill and its paths are.
//   test_meshes                 all of it
//   test_meshes write <folder>  the loop and the level it stands on, as files for the game
#include "LoopPiece.h"
#include "../core/Guide.h"
#include "../core/LevelCheck.h"
#include "../core/LevelFile.h"
#include "../core/PathRider.h"
#include "../core/RideCamera.h"
#include <cstring>
#include <fstream>
using namespace board;

static int failed = 0;
#define CHECK(ok, ...) do { const bool good_ = (ok); failed += !good_; std::printf("%s  ", good_ ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static void loop() {
    const std::string text = looped::model();
    LevelFile::giveModel("Loop-Tunnel.obj", &text);
    const CourseId id = LevelFile::give("test-piece", looped::level);
    const OwnLevel& own = *ownLevel(id);
    for (const std::string& w : own.wrong) std::printf("      %s\n", w.c_str());
    const ModelFile& file = *modelFiles()["loop-tunnel.obj"];
    for (const std::string& n : file.notes) std::printf("      note: %s\n", n.c_str());
    CHECK(own.good() && file.closed && file.lines.size() == 1, "the loop is read: %.1f MB, %zu triangles, closed %d, %zu line", double(text.size()) / 1e6, file.skin.size(), file.closed, file.lines.size());
    const Course c(id);
    const Guide guide(c);
    CHECK(guide.count() == 1 && guide.loose(0) < 0, "its line lies on it (%.0f)", guide.count() ? guide.loose(0) : -2);
    int down = 0, over = 0, under = 0;
    double air = 0, closest = 99, jump = 0;
    int lost = 0, hidden = 0, buried = 0, tight = 0, frames = 0, step = 0;
    for (int i = 0; i < 12; ++i) {
        BoardSim sim;
        const Ground start = c.start();
        sim.reset(start.point, onPlane({1, 0, 0}, start.normal), 2.5 + 0.2 * i);
        PathRider r;
        r.habits.aside = 0.3 * (i % 5 - 2);
        RideCamera camera;
        camera.restart(sim.s, {1, 0, 0}, c);
        Vec3 was = camera.eye;
        bool top = false, below = false;
        double t = 0;
        for (; t < 100 && sim.s.fall == Fall::None && sim.s.pos.x < c.length; t += 1 / 120.0) {
            sim.step(r.ride(sim.s, sim.tune, c, guide, 1 / 120.0), c.beneath(sim.s), c, 1 / 120.0);
            top |= sim.s.up.z < -0.9;
            below |= c.bare(sim.s.pos.x, sim.s.pos.y) > sim.s.pos.z + 3;
            if (++step % 2 == 0) {
                camera.update(sim.s, sim.s.pos, {}, c, 1 / 60.0);
                const Vec3 look = camera.target - camera.eye, to = sim.s.pos + sim.s.up - camera.eye;
                const double off = std::acos(std::min(1.0, dot(look, to) / (length(look) * length(to)))) * 57.3, gap = length(camera.eye - sim.s.pos);
                const bool shut = c.models.clear(sim.s.pos + sim.s.up, camera.eye) < 1, sunk = camera.eye.z < c.bare(camera.eye.x, camera.eye.y) && !c.undug(camera.eye);
                lost += off > camera.fov / 2; hidden += shut; buried += sunk; tight += gap < 2.2; ++frames;
                if (gap < closest) closest = gap;
                jump = std::max(jump, length(camera.eye - was - sim.s.vel * (1 / 60.0)));
                was = camera.eye;
            }
            if (sim.s.airborne) air = std::max(air, sim.s.airTime);
        }
        down += sim.s.fall == Fall::None && t < 100; over += top; under += below;
        if (sim.s.fall != Fall::None || t >= 100) std::printf("      %d: fall %d at x %.0f, %.0f m along, %.1f s, %.0f km/h\n", i, int(sim.s.fall), sim.s.pos.x, r.along, t, 3.6 * length(sim.s.vel));
    }
    CHECK(down == 12 && over == 12 && under == 12, "%d of 12 get down it, %d of them over the top and %d under the hill, %.1f s in the air at most", down, over, under, air);
    CHECK(lost == 0 && hidden * 200 < frames && buried * 200 < frames, "of %d pictures the rider is out of %d, behind something in %d; the eye is in the snow in %d", frames, lost, hidden, buried);
    CHECK(tight * 50 < frames && jump < 0.9, "the eye comes closer than 2.2 m in %d (%.1f at the closest), and never jumps more than %.2f m", tight, closest, jump);
    const LevelCheck check = LevelCheck::of(own);
    std::printf("%s\n", check.report.c_str());
    CHECK(check.verdict == "Test riders get down it" && check.report.find("got to its end") != std::string::npos, "and the report's riders take it too: %s", check.verdict.c_str());
}

int main(int argc, char** argv) {
    if (argc > 2 && !std::strcmp(argv[1], "write")) {
        std::ofstream(std::string(argv[2]) + "/loop-tunnel.obj") << looped::model();
        std::ofstream(std::string(argv[2]) + "/test-piece.json") << looped::level;
        return 0;
    }
    loop();
    std::printf(failed ? "%d FAILED\n" : "all good\n", failed);
    return failed != 0;
}
