#include "../core/Ambience.h"
#include <cstdio>
#include <memory>
#include <string>
using namespace board;
static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

// A rider pulled down a course at a steady speed, which is all that Ambience looks at.
struct Outing {
    Course course; Scenery scenery; Ambience air; SoundFeel board; State s; double lift = 0;
    double mean[Ambience::BedCount] = {}, woods = 0; int said[Ambience::VoiceCount] = {}; double lowest = 9, highest = 0;
    explicit Outing(CourseId id) : course(id), scenery(course), air(course, scenery) { air.setLight(daylights[lightFor(id)]); }
    void ride(double from, double seconds, double speed, bool menu = false, double y = 0) {
        const int frames = int(seconds * 60);
        for (double& m : mean) m = 0;
        woods = 0;
        for (int i = 0; i < frames; ++i) {
            const double x = from + speed * i / 60;
            s.pos = {x, y + course.trackCentre(x), 0}; s.vel = {speed, 0, 0};
            air.update(s, board, lift += 1.0 / 60, menu, 1.0 / 60);
            for (int k = 0; k < Ambience::BedCount; ++k) mean[k] += air.level[k] / frames;
            woods += air.woods / frames;
            for (const auto& h : air.heard) {
                ++said[h.what];
                if (h.what == Ambience::Pluck) { lowest = std::min(lowest, h.pitch); highest = std::max(highest, h.pitch); }
                if (!(h.loud > 0 && h.loud <= 1 && std::fabs(h.pan) <= 1)) CHECK(false, "a sound of %.2f at %.2f", h.loud, h.pan);
            }
            air.heard.clear();
        }
    }
};

int main() {
    using A = Ambience;
    if (FILE* f = std::fopen("BoardSim/data/mountain.bin", "rb")) {
        std::vector<uint8_t> all; uint8_t part[65536];
        for (size_t n; (n = std::fread(part, 1, sizeof part, f)) > 0;) all.insert(all.end(), part, part + n);
        std::fclose(f); theMountain().load(all.data(), all.size());
    }
    for (const Level& l : levels) {
        Outing o(l.id); o.air.music = 1; o.ride(0, 120, o.course.length / 120);
        std::printf("%-14s breeze %.2f pines %.2f lift %.2f woods %.2f | rumble %d creak %d peck %d bell %d clack %d notes %d\n", l.name, o.mean[0], o.mean[1], o.mean[2], o.woods, o.said[0], o.said[1], o.said[2], o.said[3], o.said[4], o.said[5]);
        CHECK(o.said[A::Rumble] + o.said[A::Creak] + o.said[A::Peck] + o.said[A::Bell] <= 8 && o.said[A::Pluck] <= 30, "it stays sparse");
    }
    Outing top(CourseId::LongCarve), foot(CourseId::LongCarve);
    top.ride(0, 20, 0.5); foot.ride(top.course.length, 20, 0.5);
    CHECK(top.mean[A::Breeze] > 1.4 * foot.mean[A::Breeze], "the wind is stronger up high: %.2f, %.2f", top.mean[A::Breeze], foot.mean[A::Breeze]);
    { // Into the trees on the mountain and out again.
      Outing o(CourseId::Mountain); const Mountain& m = theMountain();
      double thick = -1, bare = -1, most = 0;
      for (double x = 600; x < 2400 && thick < 0; x += 16) for (double y = -800; y < 800; y += 16) if (m.treesIn(Mountain::treeSquare(x), Mountain::treeSquare(y)).size() >= 4) { thick = x; most = y; break; }
      for (double x = 600; x < 2400 && bare < 0; x += 16) if (m.groomed(x, o.course.trackCentre(x)) > 0.5) bare = x;
      if (thick > 0) { o.ride(thick, 30, 0.1, false, most); CHECK(o.woods > 0.4 && o.mean[A::Pines] > o.mean[A::Breeze], "the woods hush the wind and sigh instead: %.2f over %.2f", o.mean[A::Pines], o.mean[A::Breeze]); } }
    { // A warning quiets everything at once, and it comes back slowly.
      Outing o(CourseId::BunnyHill); o.air.music = 1; o.ride(50, 10, 4); const double calm = o.air.level[A::Breeze];
      o.board.level[SoundFeel::Biting] = 1; o.ride(90, 0.3, 4); const double tense = o.air.level[A::Breeze];
      CHECK(tense < 0.35 * calm, "a warning is given room within 0.3 s: %.2f to %.2f", calm, tense);
      for (int& n : o.said) n = 0;
      o.ride(91, 60, 1); CHECK(o.said[A::Pluck] == 0 && o.said[A::Rumble] + o.said[A::Peck] + o.said[A::Creak] == 0, "no music or far-off sounds while it lasts");
      o.board.level[SoundFeel::Biting] = 0; o.ride(150, 0.5, 4); const double soon = o.air.level[A::Breeze]; o.ride(152, 6, 4);
      CHECK(soon < 0.75 * calm && o.air.level[A::Breeze] > 0.6 * calm, "then it eases back: %.2f, %.2f", soon, o.air.level[A::Breeze]); }
    { Outing o(CourseId::BunnyHill); o.ride(20, 200, 1); CHECK(o.said[A::Pluck] == 0 && o.said[A::Clack] > 5, "no music unless it is wanted, and the lift rattles: %d", o.said[A::Clack]);
      for (int& n : o.said) n = 0;
      o.air.music = 1; o.ride(20, 200, 0, true);
      CHECK(o.said[A::Pluck] > 5 && o.said[A::Clack] + o.said[A::Peck] + o.said[A::Rumble] == 0 && o.mean[A::Breeze] > 0.05, "in a menu only wind and music: %d notes", o.said[A::Pluck]);
      CHECK(o.lowest >= 0.49 && o.highest <= 3.6, "notes from %.2f to %.2f times the string", o.lowest, o.highest); }
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
