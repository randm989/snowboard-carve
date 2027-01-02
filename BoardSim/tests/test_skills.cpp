// Skills runs: an obstacle course on one narrow lane (Level::skills). Each of them in Levels is listed under its own tab, and whoever goes
// over an edge is back on the run on the piece they fell from, never further down it, and can ride on from there.
#include "GameUi.h"
#include "LevelFile.h"
#include "Lost.h"
#include "Pilot.h"
#include "../playtest/BestLine.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
using namespace board;

static int failed = 0;
static void check(bool ok, const std::string& what) { std::printf("%s %s\n", ok ? "pass " : "FAIL ", what.c_str()); failed += !ok; }

int main() {
    int runs = 0;
    for (const auto& f : std::filesystem::directory_iterator("Levels")) {
        if (f.path().extension() != ".json") continue;
        std::ifstream in(f.path());
        std::stringstream text;
        text << in.rdbuf();
        const OwnLevel* own = ownLevel(LevelFile::give(f.path().string(), text.str()));
        if (!own || !own->good() || !own->level.skills) continue;
        ++runs;
        check(!own->level.race && own->whitebox, own->title + " is no race");
        const Course c(own->level.id);
        check(!c.restarts().empty(), "it says where to start again");
        // Off the lane every few metres, on both sides, and into each gap.
        int back = 0, all = 0, ahead = 0, holes = 0;
        for (double x = 20; x < c.length - 30; x += 5) for (int side : {-1, 0, 1}) {
            Lost lost;
            State s;
            s.pos = {x, c.trackCentre(x), 0}; s.pos.z = c.bare(s.pos.x, s.pos.y);
            if (c.inNotch(x, s.pos.y)) continue;
            lost.step(s, c, 1 / 120.0);
            s.airborne = true;
            s.pos.x += side ? 1 : 0;
            if (side) s.pos.y += side * (c.trackHalf(x) + 8);
            else { const auto n = std::find_if(c.notches().begin(), c.notches().end(), [&](const Notch& one) { return one.x > x && one.x < x + 5; }); if (n == c.notches().end()) continue; s.pos.x = n->x + n->gap / 2; }
            s.pos.z = c.bare(s.pos.x, s.pos.y);
            bool due = false;
            for (int i = 0; i < 400 && !due; ++i) due = lost.step(s, c, 1 / 120.0);
            if (!due) continue;  // a wall, no edge
            ++all;
            const LessonStart to = lost.back(c);
            ahead += to.x > x;
            for (const Notch& n : c.notches()) holes += to.x > n.x - 8 && to.x < n.x + n.gap + 1;
            int down = BestLine::from(c, to, std::min(c.length, x + 45));
            for (unsigned seed = 1; seed <= 2 && !down; ++seed) {
                const Ground at = c.sample(to.x, to.y);
                BoardSim b;
                b.reset(at.point, onPlane(to.heading, at.normal), to.speed);
                Pilot p(c, skills::expert, seed);
                for (double t = 0; t < 30 && b.s.fall == Fall::None && b.s.pos.x < std::min(c.length, x + 45); t += 1 / 120.0) b.step(p(b.s, 1 / 120.0), c.beneath(b.s), c, 1 / 120.0);
                down += b.s.fall == Fall::None;
            }
            back += down > 0;
        }
        check(all > 60, std::to_string(all) + " ways over an edge");
        check(ahead == 0 && holes == 0, std::to_string(ahead) + " put somebody further down than they were, and " + std::to_string(holes) + " at a break");
        check(back == all, "from " + std::to_string(back) + " of the " + std::to_string(all) + " places they come back to, one rides on past where they fell");
        // Whoever stops anywhere on the lane gets going again, or is taken out of the dip they stand in.
        int held = 0;
        for (double x = 2; x < c.length - 20; x += 3) {
            if (c.inNotch(x, c.trackCentre(x))) continue;
            const Ground at = c.sample(x, c.trackCentre(x));
            BoardSim b;
            b.reset(at.point, onPlane({1, 0, 0}, at.normal), 0);
            Pilot p(c, skills::expert, 1);
            Lost lost;
            bool free = false;
            for (double t = 0; t < 40 && !free && b.s.fall == Fall::None; t += 1 / 120.0) {
                Input in = p(b.s, 1 / 120.0);
                if (length(b.s.vel) < 1.5) { in.toward = {1, 0, 0}; in.ahead = 1; }  // pushes along with a foot
                b.step(in, c.beneath(b.s), c, 1 / 120.0);
                free = lost.step(b.s, c, 1 / 120.0) || b.s.pos.x > x + 25;
            }
            held += !free && b.s.fall == Fall::None && length(b.s.vel) < 0.5;
        }
        check(held == 0, std::to_string(held) + " places where somebody who stops is stuck");
        // These runs are meant to be too hard for most, so the one that has to get down is a pro. And it has to take some riding.
        const BestLine pro = BestLine::of(c, {BestLine::Any, true, true, 4});
        check(pro.clean, "a pro rides it clean" + (pro.clean ? ", in " + std::to_string(int(pro.time)) + " s" : ": only to " + std::to_string(int(pro.reached)) + " m"));
        const BestLine lazy = BestLine::of(c, {BestLine::Middle, false, false, 4});
        check(!lazy.clean || lazy.time > pro.time, "keeping to the middle without jumping or braking is not the best way down");
    }
    check(runs > 0, std::to_string(runs) + " skills runs");
    ui::GameUi menu;
    menu.load("met=1\n");
    ui::RideView view;
    const auto tap = [&](uint32_t button) { ui::MenuInput in; in.hasPad = true; in.pressed = button; menu.update(in, view, 1.0 / 60); menu.draw(view, 16.0 / 9); };
    for (int i = 0; i < 60; ++i) tap(0);
    for (int i = 0; i < 9 && menu.choosing() != "Trail map"; ++i) tap(ui::Down);
    tap(ui::Cross);
    bool listed = false;
    for (int i = 0; i < 12 && !listed; ++i) { tap(ui::Right); for (const auto& l : ownLevels()) listed |= l->level.skills && menu.choosing() == l->title; }
    check(listed, "they are first in a part of the list: " + menu.choosing());
    std::printf(failed ? "%d FAILED\n" : "all good\n", failed);
    return failed != 0;
}
