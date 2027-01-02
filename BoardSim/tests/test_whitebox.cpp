// The level files that come with the game: each can be read, and on those that are only a structure so far, people who can ride get down
// the run and every way beside it. `test_whitebox <part of a name>` rides only some.
#include "../playtest/Pro.h"
#include "LevelFile.h"
#include "Pilot.h"
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
using namespace board;

static int failed = 0;
static void check(bool ok, const std::string& what) { std::printf("%s %s\n", ok ? "pass " : "FAIL ", what.c_str()); failed += !ok; }

// How many of `riders` get down one way, or the whole run without one.
static int down(const Course& c, const Way* w, const Skill& skill, int riders) {
    std::atomic<int> next{1}, back{0};
    std::vector<std::thread> all;
    const double from = w ? std::max(0.0, w->x0 - 40) : 0, to = w ? std::min(w->x1 + 30, c.length) : c.length;
    for (int k = 0; k < 4; ++k) all.emplace_back([&] {
        for (int seed; (seed = next++) <= riders;) {
            const auto on = [&](double x) { return w && x > w->x0 && x < w->x1; };
            PilotOptions o;
            if (w) {
                o.lane = o.middle = [&](double x) { return on(x) ? w->line(x) : c.trackCentre(x); };
                o.wide = [&](double x) { return on(x) ? w->half(x) : c.trackHalf(x); };
            }
            const Ground at = c.sample(from, c.trackCentre(from) + 0.3 * (seed % 5 - 2));
            BoardSim b;
            b.reset(at.point, onPlane({1, 0, 0}, at.normal), w ? 8 : 3);
            Pilot p(c, skill, unsigned(seed), o);
            for (double t = 0; t < 900 && b.s.fall == Fall::None && b.s.pos.x < to; t += 1 / 120.0) b.step(p(b.s, 1 / 120.0), c.beneath(b.s), c, 1 / 120.0);
            back += b.s.pos.x >= to && b.s.fall == Fall::None;
        }
    });
    for (std::thread& t : all) t.join();
    return back;
}

int main(int count, char** words) {
    std::vector<std::string> files;
    for (const auto& f : std::filesystem::directory_iterator("Levels")) if (f.path().extension() == ".json" && (count < 2 || f.path().string().find(words[1]) != std::string::npos)) files.push_back(f.path().string());
    check(!files.empty(), std::to_string(files.size()) + " level files");
    for (const std::string& file : files) {
        std::ifstream in(file);
        std::stringstream text;
        text << in.rdbuf();
        const CourseId id = LevelFile::give(file, text.str());
        const OwnLevel* own = fileLevel(id);
        check(own && own->good(), file + " is read" + (own && !own->good() ? ": " + own->wrong[0] : std::string()));
        if (!own || !own->good() || !own->whitebox || own->level.rating == Rating::Park || own->level.skills) continue;  // in a park they don't know which jump to pick, and test_skills sends a pro down the skills runs
        const Course c(id);
        const int run = down(c, nullptr, skills::expert, 24);
        // A run may be too hard for most of them, but never for the rider who plans ahead: that one is as good as the game allows.
        const bool clean = run >= 8 || pro::ride(c).down;
        check(clean, std::string(own->title) + ": " + std::to_string(run) + " of 24 experts get down" + (run >= 8 ? "" : clean ? ", and the best rider there is" : ", and not even the best rider there is"));
        for (const Way& w : c.ways()) {
            const int good = down(c, &w, skills::expert, 48);
            // The same goes for a way off it, as on a hard run no way is the easy one.
            const auto on = [&](double x) { return x > w.x0 && x < w.x1; };
            pro::Options o; o.from = std::max(0.0, w.x0 - 4); o.to = std::min(c.length - 1, w.x1 + 20); o.speed = 9;
            o.line = [&](double x) { return on(x) ? w.line(x) : c.trackCentre(x); }; o.half = [&](double x) { return on(x) ? w.half(x) : c.trackHalf(x); };
            const bool rides = good >= 24 || pro::ride(c, o).down;
            check(rides, std::string(own->title) + ", " + w.name + ": " + std::to_string(good) + " of 48 experts get down" + (good >= 24 ? "" : rides ? ", and the best rider there is" : ", and not even the best rider there is"));
        }
    }
    std::printf(failed ? "%d FAILED\n" : "all good\n", failed);
    return failed != 0;
}
