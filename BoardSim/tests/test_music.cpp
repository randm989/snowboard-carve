#include "../core/Music.h"
#include <cstdio>
#include <vector>
using namespace board;
static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

struct Listener {
    Music m; Daylight day = daylights[0]; std::vector<int> heard; double quiet = 0, jump = 0, was = 0;
    void go(double seconds, double speed = 8, double warning = 0, double wanted = 0.6, bool menu = false, bool wait = false) {
        for (int i = 0; i < int(seconds * 60); ++i) {
            const int before = m.serial;
            m.update(day, speed, warning, wanted, menu, wait, 1.0 / 60);
            if (m.serial != before) heard.push_back(m.tune);
            if (m.tune < 0) quiet += 1.0 / 60;
            jump = std::max(jump, std::fabs(m.level - was)); was = m.level;
        }
    }
    double share(int t) const { return double(std::count(heard.begin(), heard.end(), t)) / heard.size(); }
};

int main() {
    { Listener l; l.go(30, 0, 0, 0.6, true, true); CHECK(l.heard.empty(), "it waits for the opening film");
      l.go(3, 0, 0, 0.6, true); CHECK(l.heard.size() == 1 && l.heard[0] == Music::DuskLaps && l.m.level > 0.5, "then Dusk Laps begins, behind a menu too: %.2f", l.m.level); }
    { Listener l; l.go(24 * 3600.0);
      const double liked = l.share(Music::DuskLaps) + l.share(Music::NightGroomer); bool twice = false, all = true;
      for (size_t i = 1; i < l.heard.size(); ++i) twice |= l.heard[i] == l.heard[i - 1];
      for (int t = 0; t < Music::TuneCount; ++t) all &= l.share(t) > 0.05;
      CHECK(liked > 0.55 && liked < 0.8 && all && !twice, "the two favourites are %.0f%% of a day, all five are heard, none twice running", 100 * liked);
      CHECK(l.quiet / (24 * 3600) > 0.04 && l.quiet / (24 * 3600) < 0.2, "it rests %.0f%% of the time", 100 * l.quiet / (24 * 3600));
      CHECK(l.jump < 0.1, "and never jumps in loudness: %.3f in a frame", l.jump);
      Listener fast; fast.go(24 * 3600.0, 16); CHECK(fast.share(Music::NightGroomer) > l.share(Music::NightGroomer), "fast riding brings Night Groomer: %.2f over %.2f", fast.share(Music::NightGroomer), l.share(Music::NightGroomer)); }
    { Listener l; l.go(20); const double calm = l.m.level; l.go(0.4, 8, 1); const double tense = l.m.level; l.go(0.5); const double soon = l.m.level; l.go(8);
      CHECK(tense < 0.42 * calm && soon < 0.7 * calm && l.m.level > 0.97 * calm, "a warning is given room, and it eases back: %.2f, %.2f, %.2f, %.2f", calm, tense, soon, l.m.level); }
    { Listener l; l.go(20); l.go(3, 8, 0, 0); CHECK(l.m.tune < 0 && l.m.level == 0, "turned off, it ends"); l.go(60, 8, 0, 0); CHECK(l.heard.size() == 1, "and stays off");
      l.go(3); CHECK(l.heard.size() == 2 && l.m.level > 0.5, "turned on, it is back at once"); }
    std::printf(failed ? "%d FAILED\n" : "all good\n", failed);
    return failed != 0;
}
