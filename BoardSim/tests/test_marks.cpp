// The marks beside the runs on the trail map: finished, and changed since. Run from the repository root.
#include "../core/GameUi.h"
#include <cstdio>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

int main() {
    std::vector<uint8_t> data(1 << 25);
    FILE* f = std::fopen("BoardSim/data/mountain.bin", "rb");
    data.resize(f ? std::fread(data.data(), 1, data.size(), f) : 0);
    if (f) std::fclose(f);
    Mountain& m = theMountain();
    CHECK(m.load(data.data(), data.size()), "the mountain loads");
    using G = ui::GameUi;

    // What counts as a change to a run.
    const Layout park = levelOf(CourseId::Park).layout();
    const double was = RunDesign::of(park);
    CHECK(was > 0 && was == std::floor(was) && was == RunDesign::of(levelOf(CourseId::Park).layout()), "a run has the same number every time: %.0f", was);
    const auto differs = [&](const char* what, auto change) { Layout l = park; change(l); CHECK(RunDesign::of(l) != was, "it changes with %s", what); };
    differs("a box 10 cm further on", [](Layout& l) { for (Feature& b : l.features) if (b.kind == Feature::Box) { b.x0 += 0.1; b.x1 += 0.1; break; } });
    differs("the pitch", [](Layout& l) { l.pitch = 9.0; });
    differs("one more bump", [](Layout& l) { l.bits.push_back({Bit::Hump, 50, 0}); });
    differs("its snow", [](Layout& l) { l.snow = surfaces::powder; });
    Layout worded = park;
    for (Section& s : worded.sections) s.hint = "Something else";
    CHECK(RunDesign::of(worded) == was, "but not with its words");
    bool own = true;
    for (const Level& a : levels) for (const Level& b : levels) own = own && (a.id >= b.id || RunDesign::of(a.layout()) != RunDesign::of(b.layout()));
    CHECK(own, "no two levels have the same number");

    State state;
    Tuning tune;
    // Rides a level over its line, as the menu sees it.
    const auto finish = [&](G& g, const Course& on, int returns = 0) {
        ui::RideView v;
        v.state = &state; v.tune = &tune; v.course = &on;
        g.startRide(int(on.id) + 1);
        g.update({}, v, 1.0 / 60);
        v.time = v.finish = 50; v.returns = returns;
        return g.update({}, v, 1.0 / 60).settingsChanged;
    };
    const Course gully(CourseId::Gully);
    G game;
    game.load("met=1\n");
    CHECK(game.markOf("gully") == G::Unfinished, "a run nobody rode has no mark");
    CHECK(finish(game, gully) && game.markOf("gully") == G::Finished && game.markOf("park") == G::Unfinished, "one that was finished has, and no other");
    G later;
    later.load(game.save());
    CHECK(later.markOf("gully") == G::Finished && later.save() == game.save(), "it is there on the next visit, to the last digit");
    G spots;
    spots.load("met=1\n");
    CHECK(finish(spots, gully, 2) && spots.markOf("gully") == G::Finished && spots.save().find("=50.000") == std::string::npos, "going back to a saved spot on the way sets no time, but finishes it");
    std::string text = game.save();
    const size_t at = text.find("done.gully=") + 11;
    G changed;
    changed.load(text.substr(0, at) + "12345.000" + text.substr(text.find('\n', at)));
    CHECK(changed.markOf("gully") == G::Changed, "a run that was different when it was finished says so");
    finish(changed, gully);
    CHECK(changed.markOf("gully") == G::Finished, "until it is finished again, also with no better time");

    // Saves from before.
    const std::string before = "met=1\ntime.big-park-two@Medium=71.500\ntime.boarder-cross=70.000\ntime.park#2@Beginner=50.000\ntime.spines#1=90.000\nstar.Gliding=2.000\nmission.race=1.000\n";
    G old;
    old.load(before);
    CHECK(old.markOf("big-park-two") != G::Unfinished && old.markOf("park") != G::Unfinished, "a best time from before marks its run, whatever the difficulty");
    CHECK(old.markOf("big-park") == G::Unfinished, "and no other whose name begins the same");
    CHECK(old.markOf("boarder-cross") == G::Changed, "a time on a level that was remade after it means that it changed");
    CHECK(old.markOf("spines") == G::Changed, "and so does one on a run that changed since the version that was played");
    const std::string kept = old.save();
    for (const char* line : {"time.big-park-two@Medium=71.500\n", "time.boarder-cross=70.000\n", "time.park#2@Beginner=50.000\n", "time.spines#1=90.000\n", "star.Gliding=2.000\n", "mission.race=1.000\n"}) CHECK(kept.find(line) != std::string::npos, "kept as it was: %.*s", int(std::strlen(line)) - 1, line);
    old.finishedBefore("mountain/" + m.trails.back().name);
    CHECK(old.markOf("mountain/" + m.trails.back().name) != G::Unfinished, "a line that a best ride got to the end of is marked");
    old.finishedBefore("mountain/No such line");
    CHECK(old.markOf("mountain/No such line") == G::Unfinished, "one that is gone is not");

    // On the mountain.
    const Course hill(CourseId::Mountain);
    const auto follow = [&](G& g, const Trail& t, double from, double to, double aside) {
        ui::RideView v;
        v.state = &state; v.tune = &tune; v.course = &hill;
        g.startRide(int(CourseId::Mountain) + 1);
        const size_t n = t.points.size();
        for (size_t i = size_t(from * double(n)); i < size_t(to * double(n)); ++i) {
            state.pos = {t.points[i].x, t.points[i].y + aside, 0};
            g.update({}, v, 0.1);
            v.time += 0.1;
        }
    };
    int whole = 0, half = 0;
    for (const Trail& t : m.trails) {
        G g;
        g.load("met=1\n");
        follow(g, t, 0, 0.6, 0);
        half += g.markOf("mountain/" + t.name) != G::Unfinished;
        follow(g, t, 0.5, 1, 0);
        half += g.markOf("mountain/" + t.name) != G::Unfinished;
        follow(g, t, 0, 1, t.groomed ? 6 : 1);
        if (g.markOf("mountain/" + t.name) == G::Finished) ++whole; else std::printf("      not finished: %s\n", t.name.c_str());
    }
    CHECK(whole == int(m.trails.size()), "riding any of the %zu runs and lines from top to end finishes it (%d)", m.trails.size(), whole);
    CHECK(half == 0, "and half of one doesn't (%d)", half);
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
