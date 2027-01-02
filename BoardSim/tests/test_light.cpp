// The light levels, how one is picked, and their row in Settings. Run from the repository root.
#include "../core/GameUi.h"
#include "../core/Scenery.h"
#include "some_levels.h"
#include <chrono>
#include <cstdio>
#include <functional>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

// Rides for `seconds` at 100 pictures a second. msAt is told the level and the picture's number.
static void ride(LightChooser& c, double seconds, const std::function<double(int, int)>& msAt) {
    for (int i = 0; i < seconds * 100; ++i) c.feed(msAt(c.level(), i), 0.01);
}
// Many rides with a restart between them. Says how often the level changed.
static int day(LightChooser& c, const std::function<double(int, int)>& msAt, int rides = 40) {
    int changes = 0;
    for (int i = 0; i < rides; ++i) { ride(c, 25, msAt); changes += c.take(); }
    return changes;
}
static double wobble(int i) { return std::sin(i * 0.013) * 1.4; }

int main() {
    // The laptop's look and speed: these are what SceneryActor.cpp, MountainStream.cpp and Scenery.h had before there were levels.
    const LightLevel& first = lightLevels[0];
    CHECK(first.snowSteps == 0 && first.shadeCell == 0.25 && first.cascades == 2 && first.shadowReach == 60 && first.shadowTexels == 0 && first.shadowTile == 32 &&
          !first.virtualShadows && first.screenPercentage == 100 && first.cost == 1, "the first level is the game as it was");
    bool climbs = true;
    for (int i = 1; i < lightLevelCount; ++i) {
        const LightLevel &a = lightLevels[i - 1], &b = lightLevels[i];
        climbs = climbs && b.cost > a.cost && b.snowSteps > a.snowSteps && b.shadeCell < a.shadeCell && b.cascades > a.cascades && b.shadowReach > a.shadowReach && b.shadowTile > a.shadowTile && b.cascades <= 4;
    }
    CHECK(climbs, "each level gives more than the one before");

    { LightChooser c; CHECK(day(c, [](int, int i) { return 7.5 + wobble(i); }) == 0 && c.level() == 0, "built-in graphics at 6 to 9 ms stay at the first level"); }
    { LightChooser c; CHECK(day(c, [](int, int) { return 14.0; }) == 0 && c.level() == 0, "so do slower ones"); }
    { LightChooser c; day(c, [](int l, int i) { return (1.8 + 0.2 * wobble(i)) * lightLevels[l].cost; }); CHECK(c.level() == 2, "fast graphics go to the last"); }
    { LightChooser c; day(c, [](int l, int) { return 4.0 * lightLevels[l].cost; }); CHECK(c.level() == 1, "ones in between go to the middle"); }
    {
        LightChooser c;
        const int changes = day(c, [](int l, int) { return l == 0 ? 2.0 : l == 1 ? 6.0 : 12.0; });
        CHECK(changes == 2 && c.level() == 1, "a level that turns out too slow is left once and not tried again: %d changes", changes);
    }
    {
        LightChooser c;
        const int changes = day(c, [](int l, int) { return l == 0 ? 4.0 : 20.0; });
        CHECK(changes == 2 && c.level() == 0, "also when only the first will do: %d changes", changes);
    }
    { LightChooser c; c.start(1); CHECK(day(c, [](int, int) { return 8.5; }) == 0 && c.level() == 1, "between the two limits it stays where it is"); }
    {
        LightChooser c;
        ride(c, 60, [](int, int) { return 1.0; });
        CHECK(c.level() == 0, "nothing changes during a ride");
        CHECK(c.take() && c.level() == 2 && !c.take(), "only when it is asked, and once");
    }
    {
        LightChooser c;
        ride(c, 3, [](int, int) { return 1.0; }); ride(c, 3.9, [](int, int) { return 1.0; });
        CHECK(!c.take() && c.measured() == 0, "four seconds are needed, after three to settle");
        ride(c, 0.2, [](int, int) { return 1.0; });
        CHECK(c.take(), "and are enough");
        LightChooser d;
        ride(d, 60, [](int, int) { return 0.0; });
        CHECK(!d.take() && d.measured() == 0, "without a time from the graphics it stays");
        LightChooser e;
        ride(e, 20, [](int, int i) { return i % 10 == 0 ? 80.0 : i % 7 == 0 ? 0.0 : 2.0; });
        CHECK(std::fabs(e.measured() - 2) < 0.11, "long pictures and missing times are passed over: %.2f ms", e.measured());
    }
    {
        LightChooser c;
        ride(c, 60, [](int, int) { return 2.0; }); ride(c, 60, [](int, int) { return 6.0; });
        CHECK(std::fabs(c.measured() - 6) < 0.11, "a larger window is noticed: %.2f ms", c.measured());
    }
    {
        LightChooser c;
        c.choose(3);
        CHECK(c.take() && c.level() == 2 && day(c, [](int, int) { return 30.0; }) == 0 && c.level() == 2, "a chosen level stays, however slow");
        c.choose(0);
        CHECK(c.take() && c.level() == 0 && c.automatic() == 0, "and automatic goes back to its own");
        LightChooser d;
        d.start(9);
        CHECK(d.level() == lightLevelCount - 1 && !d.take(), "the last visit's level is where the next one starts");
    }

    // The row in Settings.
    {
        const Course hill(CourseId::BunnyHill);
        State state;
        Tuning tune;
        ui::RideView view;
        view.state = &state; view.tune = &tune; view.course = &hill;
        ui::GameUi menu;
        menu.load("met=1\ntold=1\n");
        menu.startRide(1);
        const auto press = [&](const char* key) { ui::MenuInput in; in.keys = {key}; const ui::Commands c = menu.update(in, view, 1.0 / 60); menu.draw(view, 16.0 / 9); return c; };
        press("Escape");
        for (int i = 0; i < 7; ++i) press("Down");  // Carry on, Start again, Practice a spot, Campaign, Lessons, Levels, Missions, Settings
        press("Enter");
        press("Down"); press("Enter"); press("Down"); press("Down");  // Picture: On screen, Camera, Light
        CHECK(press("Right").settingsChanged && menu.settings.light == 1 && menu.lightLevel() == 0, "the third row of Picture is the light");
        press("Left"); press("Left");
        CHECK(menu.settings.light == 3 && menu.lightLevel() == 2, "it goes round");
        press("Enter");
        CHECK(menu.settings.light == 0, "a plain press too");
        menu.autoLight = 1; menu.settings.light = 0;
        ui::GameUi other;
        other.load(menu.save());
        CHECK(other.settings.light == 0 && other.lightLevel() == 1, "what automatic picked is kept");
        menu.settings.light = 3;
        other.load(menu.save());
        CHECK(other.settings.light == 3 && other.autoLight == 1, "beside what the player picked");
        other.load("light=99\nlit=-4\n");
        CHECK(other.settings.light == lightLevelCount && other.autoLight == 0, "nonsense in the file does no harm");
        press("Escape"); press("Down"); press("Down"); press("Enter"); for (int i = 0; i < 3; ++i) press("Down");
        press("Enter");  // Controls, Keyboard keys
        CHECK(menu.paused(), "the other parts open and close");
        press("Escape"); press("Down"); press("Enter"); press("Down"); press("Down"); press("Enter"); press("Escape");  // past New features
        CHECK(!menu.paused(), "and Back goes back");
    }

    // The shadows that never move, on every course.
    double longest = 0;
    int widest = 0;
    bool same = true;
    for (const Level& level : someLevels()) {
        const int id = int(level.id);
        const Course course{CourseId(id)};
        if (course.mountain) continue;
        const Scenery s(course);
        const ShadeMap before = s.shadows(daylights[0]), now = s.shadows(daylights[0], 110, first.shadeCell);
        same = same && before.light == now.light && before.cell == now.cell && before.columns == now.columns;
        for (const LightLevel& l : lightLevels) {
            const auto began = std::chrono::steady_clock::now();
            const ShadeMap map = s.shadows(daylights[lightFor(course.id)], 110, l.shadeCell);
            longest = std::max(longest, std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count());
            widest = std::max({widest, map.columns, map.rows});
        }
    }
    CHECK(same, "the first level makes the same shadows as before");
    CHECK(widest <= 8192, "every map fits a graphics card: %d", widest);
    std::printf("      the slowest of them took %.2f s\n", longest);
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
