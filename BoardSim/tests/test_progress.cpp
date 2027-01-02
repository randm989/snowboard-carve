// What a player earns: runs, boards and menus that open one after the other, the two goals of a run, and the three ways on after each
// ride. Plays the menus the way people would and sees that nobody gets stuck. Run from the repository root.
#include "../core/GameUi.h"
#include "../core/LevelFile.h"
#include "../core/Pilot.h"
#include "../core/Riders.h"
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <thread>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++failed; std::printf("%s  ", ok_ ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static const Course& courseOf(int number) {
    static std::map<int, std::unique_ptr<Course>> all;
    auto& c = all[number];
    if (!c) c = std::make_unique<Course>(CourseId(number - 1));
    return *c;
}

// A game without a hill: whoever plays it says how each ride went.
struct Game {
    ui::GameUi menu;
    State state;
    Tuning tune;
    LessonView lesson;
    MissionView mission;
    ui::RideView view;
    bool explores = false;  // takes every side trail
    int at = 1;  // the hill that stands, from 1
    ui::Commands last;

    explicit Game(const std::string& saved = "told=1\nmet=0\n") {
        theMountain().forgetFinds();
        menu.load(saved);
        view.state = &state; view.tune = &tune; view.lesson = &lesson; view.mission = &mission; view.time = 5;
        for (int i = 0; i < 8; ++i) tick();
        press(ui::Circle);
    }
    void tick(uint32_t pad = 0, double dt = 1 / 20.0) {
        view.course = &courseOf(at);
        ui::MenuInput in;
        in.hasPad = true; in.pressed = pad;
        last = menu.update(in, view, dt);
        menu.draw(view, 16.0 / 9);
        if (last.course > 0) { at = last.course; begin(); }
        if (last.lesson >= 0) { at = int(Lessons::courseOf(last.lesson)) + 1; begin(); lesson.active = true; lesson.title = Lessons::titleOf(last.lesson); }
        if (last.mission >= 0) { at = int(missions()[size_t(last.mission)].course) + 1; begin(); mission.active = true; mission.mission = &missions()[size_t(last.mission)]; }
        if (last.restart) { const bool l = lesson.active, m = mission.active; const Mission* which = mission.mission; const char* title = lesson.title; begin(); lesson.active = l; lesson.title = title; mission.active = m; mission.mission = which; }
    }
    void begin() { view.finish = 0; view.time = 0; lesson = {}; mission = {}; state.fall = Fall::None; }
    void press(uint32_t pad) { tick(pad); for (int i = 0; i < 3; ++i) tick(); }
    bool pick(const std::string& words) {  // in the menu that is up
        const std::string first = menu.choosing();
        for (int i = 0; i < 90; ++i) { if (menu.choosing() == words) { press(ui::Cross); return true; } press(ui::Down); if (menu.choosing() == first) break; }
        return false;
    }
    std::vector<std::string> rows() {
        std::vector<std::string> all;
        const std::string first = menu.choosing();
        do { all.push_back(menu.choosing()); press(ui::Down); } while (menu.choosing() != first && all.size() < 90);
        return all;
    }
    void settle() {  // past the painting, the first look at the run and whatever is said before it
        for (int i = 0; i < 20; ++i) tick();
        for (int i = 0; i < 300 && (menu.telling() || menu.opening() || (menu.paused() && mission.active)); ++i) press(menu.telling() ? ui::Circle : ui::Cross);
        for (int i = 0; i < 5; ++i) tick();
    }
    // Gets down whatever is being ridden.
    void ride(double seconds, int falls) {
        settle();
        view.time = 0; tick(); view.time = 5; tick();
        for (int i = 0; i < falls; ++i) { state.fall = Fall::WashedOut; tick(); tick(); state.fall = Fall::None; tick(); }
        if (lesson.active) { lesson.passed = true; lesson.stars = 1; }
        else if (mission.active) { mission.passed = true; mission.stars = 1; mission.result = "Done."; }
        else if (at == int(CourseId::Mountain) + 1) {  // along the line, and past a place nobody has found
            const Trail& t = theMountain().trails[size_t(menu.drop() ? menu.drop()->trail : 0)];
            for (Place& p : theMountain().places) if (!p.found && p.trail < 0) { p.found = true; break; }
            view.time = 0;
            for (size_t i = 0; i < t.points.size(); i += 90, view.time += 0.1) { state.pos = {t.points[i].x, t.points[i].y, 0}; tick(); }
            state.pos = {t.points.back().x, t.points.back().y, 0};
        } else {
            for (const Way& w : courseOf(at).ways()) if (explores) { const double x = (w.x0 + w.x1) / 2; state.pos = {x, w.line(x), 0}; tick(); }
            view.finish = seconds;
        }
        for (int i = 0; i < 30; ++i) tick();
        for (int i = 0; i < 200 && menu.telling(); ++i) press(ui::Circle);
        for (int i = 0; i < 30; ++i) tick();
    }
    bool has(const std::string& record) { return menu.save().find(record + "=") != std::string::npos; }
    int open() { int n = 0; const std::string all = menu.save(); for (size_t i = all.find("open."); i != std::string::npos; i = all.find("\nopen.", i + 1)) ++n; return n; }
    void title() { if (!menu.paused()) press(ui::Options); while (!pick("Main menu")) press(ui::Circle); }
    std::set<std::string> map() {  // from the title: every run that has a name
        std::set<std::string> all;
        pick("Trail map");
        std::string first = menu.choosing();
        for (int tab = 0; tab < 10; ++tab) { for (const std::string& name : rows()) all.insert(name); press(ui::Right); if (menu.choosing() == first) break; }
        press(ui::Circle);
        return all;
    }
};

// How many of these riders get down a run standing, and in which times.
static std::vector<double> times(const char* key, Skill skill, int riders) {
    std::vector<double> all(size_t(riders), 0);
    std::vector<std::thread> work;
    const Level* l = nullptr;
    for (const Level& it : levels) if (std::string(it.key) == key) l = &it;
    const Course c(l->id);
    for (int i = 0; i < riders; ++i) work.emplace_back([&, i] {
        BoardSim b;
        Pilot pilot(c, skill, unsigned(i + 1));
        const Ground g = c.sample(0, c.startY);
        b.reset(g.point, onPlane({1, 0, 0}, g.normal), 3);
        int k = 0;
        for (; k < 120 * 300 && b.s.fall == Fall::None && b.s.pos.x < c.length; ++k) { const Input in = pilot(b.s, 1 / 120.0); b.step(in, c.beneath(b.s.pos), c, 1 / 120.0); }
        if (b.s.pos.x >= c.length) all[size_t(i)] = k / 120.0;
    });
    for (auto& w : work) w.join();
    return all;
}

int main() {
    std::vector<uint8_t> data(1 << 25);
    FILE* f = std::fopen("BoardSim/data/mountain.bin", "rb");
    data.resize(f ? std::fread(data.data(), 1, data.size(), f) : 0);
    if (f) std::fclose(f);
    CHECK(theMountain().load(data.data(), data.size()), "the mountain loads");
    using P = Progress;

    // ---------- the table ----------
    {
        ui::GameUi names;
        std::set<std::string> keys;
        bool once = true, real = true;
        for (const P::Gate& g : P::runs()) {
            once = once && keys.insert(g.key).second && !P::first(g.key);
            const std::string key = g.key;
            bool is = key == "mountain" || key.rfind("own-", 0) == 0;
            for (const Level& l : levels) is = is || (key == l.key && !l.story);
            for (const Trail& t : theMountain().trails) is = is || key == "mountain/" + t.name;
            if (!is) std::printf("      no run called %s\n", g.key);
            real = real && is;
            if (g.ask.kind == P::Errand) { bool m = false; for (const Mission& it : missions()) m = m || (!it.story && std::string(it.key) == g.ask.on); real = real && m; }
            if (g.ask.kind == P::Fast || g.ask.kind == P::Clean) real = real && P::hasGoals(g.ask.on);
        }
        CHECK(once && real, "%zu runs open one after the other, each for one thing that there is", keys.size());
        bool fits = true;
        for (const P::Pace& p : P::paces()) { bool is = false; for (const Level& l : levels) is = is || std::string(l.key) == p.run; if (std::string(p.run).rfind("own-", 0) == 0) is = std::ifstream("Levels/" + std::string(p.run).substr(4) + ".json").good(); fits = fits && is; }
        CHECK(fits, "every run with a time limit is there");
        CHECK(P::limit("bunny-hill", 400) == 32 && P::limit("bunny-hill", 800) == 64 && P::limit("mountain", 0) == 0, "a limit goes along with the length of its run");
    }

    // ---------- the front door ----------
    {
        Game g;
        CHECK((g.rows() == std::vector<std::string>{"Start riding", "I already ride", "Settings", "Quit"}), "somebody new has few choices");
        g.pick("Start riding"); g.press(ui::Cross); g.press(ui::Cross);
        CHECK(g.menu.mission() >= 0 && std::string(missions()[size_t(g.menu.mission())].key) == "welcome", "and two questions later they are in the first class");
        g.ride(0, 0);
        CHECK(g.has("open.mountain/Homeward"), "which opens a first run");
        g.title();
        const auto rows = g.rows();
        const auto lists = [&](const char* name) { return std::find(rows.begin(), rows.end(), name) != rows.end(); };
        CHECK(lists("Campaign") && lists("Trail map") && !lists("Lessons") && !lists("Missions"), "after that there is a map, and not yet everything else");
        const std::set<std::string> runs = g.map();
        std::printf("      on the map: "); for (const auto& r : runs) std::printf("%s, ", r.c_str()); std::printf("\n");
        CHECK(runs.size() == 8 && runs.count("Bunny Hill") && runs.count("Knuckles") && runs.count("Homeward") && runs.count("East Ridge") && !runs.count("The Keyhole"), "it names %zu runs: what is open, and the next three", runs.size());
        g.pick("Trail map"); while (g.menu.choosing() != "East Ridge") g.press(ui::Down);
        g.press(ui::Cross);
        CHECK(!g.menu.paused() && g.menu.course() == int(CourseId::MineRoad) + 1, "choosing a locked one goes to what opens it");
        g.ride(200, 1);
        CHECK(g.has("open.mountain/East Ridge") && !g.has("goal.clean.mine-road") && !g.has("goal.fast.mine-road"), "getting down that, slowly and with a fall, opens it, and no goal is met");
        g.title();
        const auto now = g.rows(); CHECK(std::find(now.begin(), now.end(), "Lessons") != now.end(), "and whoever has fallen finds the lessons");
        Game again(g.menu.save());
        CHECK(again.has("open.mountain/East Ridge") && again.map() == g.map(), "all of it is kept");
    }

    // ---------- whoever can ride already ----------
    for (const int falls : {4, 3}) {
        Game g;
        g.pick("I already ride"); CHECK(g.menu.choosing() == "Expert", "who says they can ride is offered all of it"); g.press(ui::Cross); g.press(ui::Cross); g.press(ui::Cross);
        CHECK(!g.menu.paused() && g.menu.course() == int(CourseId::Knuckles) + 1, "and goes straight to the test run");
        g.ride(70, falls);
        const bool all = g.has("open.bottomless") && g.has("open.goat-path") && g.has("open.mountain") && g.has("open.park-avenue") && g.has("open.board.3") && !g.has("open.board.4");
        CHECK(all == (falls <= P::testFalls) && !g.has("open.keyhole") && !g.has("open.spines"), "with %d falls it opens %s", falls, all ? "everything up to black" : "nothing like that");
    }

    // ---------- whoever has played before ----------
    {
        Game g("course=3\ntime.bunny-hill=30\n");
        const auto rows = g.rows();
        CHECK(std::find(rows.begin(), rows.end(), "Lessons") != rows.end() && std::find(rows.begin(), rows.end(), "Missions") != rows.end(), "a save from before this has every menu");
        const size_t before = g.map().size();
        CHECK(before > 35 && g.menu.settings.everything, "and %zu runs", before);
        g.pick("Settings"); g.pick("Riding"); g.pick("Open everything"); g.press(ui::Circle); g.press(ui::Circle);
        const std::set<std::string> fewer = g.map();
        CHECK(!g.menu.settings.everything && fewer.size() < 9 && fewer.count("Bunny Hill"), "which they can turn off, for %zu", fewer.size());
        Game kept(g.menu.save());
        CHECK(!kept.menu.settings.everything, "and that is kept");
        // Handing over the game.
        Game owner("course=3\ntime.bunny-hill=30\ntime.spines=60\n");
        owner.pick("Pass to a friend"); owner.press(ui::Cross); owner.press(ui::Cross);
        CHECK(!owner.menu.settings.everything && owner.menu.mission() >= 0 && owner.menu.save().find("everything=1") != std::string::npos, "a friend starts from nothing, and what is saved stays the owner's");
        owner.title();
        CHECK(owner.menu.settings.everything, "who has it all back after that");
    }

    // ---------- goals ----------
    {
        Game g;
        g.menu.startRide(1); g.at = 1; g.begin();
        g.ride(60, 0);
        CHECK(g.has("goal.clean.bunny-hill") && !g.has("goal.fast.bunny-hill"), "slow and standing is Clean");
        g.press(ui::Up); g.ride(25, 1);
        CHECK(g.has("goal.fast.bunny-hill") && g.has("open.boarder-cross"), "quick is Fast, with a fall too, and opens what wants that");
        const auto dot = [](Game& of) { return int(of.menu.dotOf("bunny-hill")); };
        CHECK(!g.has("goal.both.bunny-hill") && dot(g) == ui::GameUi::Half, "a Fast ride and a Clean one are half a dot");
        g.press(ui::Up); g.ride(25, 0);
        CHECK(g.has("goal.both.bunny-hill") && dot(g) == ui::GameUi::Full, "one ride that is both fills it");
        Game again(g.menu.save()), old("told=1\ndone.bunny-hill=1\ngoal.fast.bunny-hill=1\ngoal.clean.bunny-hill=1\n"), plain("told=1\ndone.bunny-hill=1\n"), never;
        CHECK(dot(again) == ui::GameUi::Full && dot(old) == ui::GameUi::Half && dot(plain) == ui::GameUi::Empty && dot(never) == ui::GameUi::NoDot, "and it's still full the next day. An older save has half of it, and a run that was never finished none");
        Game saved;
        saved.menu.startRide(1); saved.at = 1; saved.begin(); saved.view.returns = 1;
        saved.ride(20, 0);
        CHECK(!saved.has("goal.clean.bunny-hill") && !saved.has("goal.fast.bunny-hill"), "from a saved spot neither counts");
    }

    // ---------- the same for the story ----------
    for (const Mission& m : missions()) {
        const std::string key = std::string("story/") + m.key;
        const int i = int(&m - missions().data());
        Game g("told=1\nmet=1\neverything=1\n");
        // In s on the board, falls, and how it was otherwise: whether a class needed one run only, and nobody had to wait.
        const auto ride = [&](double took, int spills, bool well) {
            g.menu.startMission(i); g.at = int(m.course) + 1; g.begin(); g.mission.active = true; g.mission.mission = &m;
            g.mission.ridden = took; g.mission.spills = spills; g.mission.once = well; g.mission.waited = well ? 0 : 2;
            g.ride(60, 0);
            return int(g.menu.dotOf(key));
        };
        const double limit = P::limit(key, 0), quick = limit > 0 ? limit - 1 : 20, slow = limit + 9;
        if (!m.story) { ride(quick, 0, true); CHECK(!g.has("goal.clean." + key), "%s has its stars, and no dot", m.title); continue; }
        const int none = ride(slow, 2, false), fast = ride(quick, 1, true), both = ride(slow, 0, false), one = ride(quick, 0, true);
        CHECK(none == ui::GameUi::Empty && fast == ui::GameUi::Half && both == ui::GameUi::Half && one == ui::GameUi::Full && (limit > 0 || m.school || m.credits), "%s: empty, half with one or with both from two rides, and full for one that was both", m.title);
        CHECK(g.menu.save().find("open.stiff") == std::string::npos, "and it opens no board");
    }

    // ---------- where going back would cost the ride ----------
    {
        const auto tries = [](Game& g) {  // a hold, the d-pad and the keyboard, on the board and lying in the snow
            bool back = false, up = false;
            for (const bool down : {false, true}) {
                g.state.fall = down ? Fall::WashedOut : Fall::None;
                for (int i = 0; i < 20; ++i) { ui::MenuInput in; in.hasPad = true; in.held = ui::Circle; in.pressed = i == 0 ? uint32_t(ui::Circle) : 0; g.view.course = &courseOf(g.at); g.last = g.menu.update(in, g.view, 0.05); back = back || g.last.back || g.last.restart; up = up || g.last.getUp; if (back) break; }
                if (!back) { g.tick(ui::Up); back = g.last.back || g.last.restart; }
            }
            g.state.fall = Fall::None; g.tick();
            return std::make_pair(back, up);
        };
        int races = 0; bool held = true, upright = true, others = true;
        for (const Level& l : levels) if (!l.story && l.id != CourseId::Mountain && (l.race || l.id == CourseId::BunnyHill || l.id == CourseId::Gully)) {
            Game g("told=1\nmet=1\neverything=1\n");
            g.menu.startRide(int(l.id) + 1); g.at = int(l.id) + 1; g.begin(); g.settle(); g.view.time = 5; g.tick();
            const auto did = tries(g);
            if (l.race) { ++races; held = held && !did.first; upright = upright && did.second; g.press(ui::Options); bool is = g.pick("Restart"); held = held && is; }
            else others = others && did.first;
        }
        CHECK(races >= 1 && held && upright, "in a race (%d of them) no button goes back. A tap gets them up, and the menu restarts", races);
        CHECK(others, "and on other runs they all still do");
        Game g("told=1\nmet=1\neverything=1\n");
        g.menu.startMission(8); g.at = int(missions()[8].course) + 1; g.begin(); g.mission.active = true; g.mission.mission = &missions()[8]; g.settle(); g.view.time = 5; g.mission.time = 20; g.tick();
        const auto did = tries(g);
        CHECK(!did.first && did.second, "nor on a mission");
    }

    // ---------- the buttons at an end ----------
    {
        Game g;
        g.menu.startRide(1); g.at = 1; g.begin(); g.ride(60, 0);
        g.press(ui::Right);
        const std::string marked = g.menu.ahead();
        g.view.time = 50; g.tick(ui::Triangle);
        CHECK(g.last.restart && g.menu.lesson() < 0 && g.menu.course() == 1, "the top button rides the same again");
        g.ride(60, 0); g.press(ui::Right);
        g.tick(ui::Cross);
        CHECK(!g.last.restart && g.menu.lesson() >= 0 && marked == Lessons::titleOf(g.menu.lesson()), "the bottom one goes to what is marked: %s", marked.c_str());
        g.settle(); g.lesson.failed = true;
        for (int i = 0; i < 30; ++i) g.tick();
        const int same = g.menu.lesson();
        g.tick(ui::Cross);
        CHECK(g.last.restart && g.menu.lesson() == same, "and tries again where that is all there is");
    }

    // ---------- boards ----------
    {
        Game g;
        g.menu.settings.board = Boards::Race;
        CHECK(g.menu.board() == Boards::AllMountain, "a board that isn't earned can't be ridden");
        g.menu.startRide(1); g.at = 1; g.begin(); g.ride(60, 0);
        CHECK(g.has("open.board.1") && !g.has("open.board.4"), "a clean run earns the soft one");
        g.title(); g.press(ui::Cross); g.settle(); g.press(ui::Options);
        bool found = false; for (const auto& r : g.rows()) found = found || r.rfind("Board: ", 0) == 0;
        CHECK(found, "and with two of them the pause menu asks which");
    }

    // The race board is for the winner of the hardest race, and its times are a list of their own.
    {
        std::ifstream in("Levels/cross-mind-the-gap.json");
        std::stringstream text;
        text << in.rdbuf();
        const CourseId id = LevelFile::give("cross-mind-the-gap", text.str());
        Game g;
        g.at = int(id) + 1;
        Riders riders(courseOf(g.at));
        State s;
        s.pos = courseOf(g.at).sample(0, courseOf(g.at).trackCentre(0)).point;
        riders.reset(s);
        g.view.riders = &riders;
        CHECK(riders.race().size() == 3, "three rivals stand at the gate of %s", P::hardestRace);
        g.menu.startRide(g.at); g.begin();
        g.ride(100, 0);
        CHECK(g.has("win.own-cross-mind-the-gap") && g.has("open.board.4"), "whoever wins there has the race board");
        g.view.riders = nullptr;
        g.at = 1; g.menu.startRide(1); g.begin(); g.ride(31, 0);
        g.menu.settings.board = Boards::Race;
        g.press(ui::Up); g.ride(28, 0);
        g.menu.settings.board = Boards::AllMountain;
        g.press(ui::Up); g.ride(30, 0);
        CHECK(g.menu.save().find("time.bunny-hill=30") != std::string::npos && g.menu.save().find("time.bunny-hill~race=28") != std::string::npos, "its best times stand beside the others");
        Game back(g.menu.save());
        CHECK(back.menu.save().find("time.bunny-hill~race=28") != std::string::npos && back.has("win.own-cross-mind-the-gap"), "and both are kept");
        ownLevels().clear();
    }

    // ---------- nobody gets stuck ----------
    // Three players who only ever take the first, the second or the third card, and one who takes turns.
    for (int way = 0; way < 4; ++way) {
        Game g;
        g.pick("Start riding"); if (way == 1 || way == 3) { g.press(ui::Down); g.press(ui::Down); } g.press(ui::Cross); g.press(ui::Cross);
        g.explores = way >= 2;
        int rides = 0, least = 9, still = 0, most = 0;
        std::string log;
        for (; rides < 90; ++rides) {
            g.ride(way == 2 ? 500 : 20, 0);
            const int now = g.open();
            still = now > most ? 0 : still + 1; most = std::max(most, now);
            if ((g.lesson.active || (g.at == int(CourseId::Mountain) + 1 && !g.mission.active)) && !g.menu.ahead().empty()) g.press(g.lesson.active ? ui::Cross : ui::Triangle);  // no finish there, so they ask
            int cards = 0;
            const std::string before = g.menu.ahead();
            if (!before.empty()) {
                do { g.press(ui::Right); ++cards; } while (g.menu.ahead() != before && cards < 5);
                least = std::min(least, cards);
                for (int i = 0; i < 5 && g.menu.aheadAt() != (way == 3 ? rides % cards : std::min(way, cards - 1)); ++i) g.press(ui::Right);
            } else if (g.at == int(CourseId::Mountain) + 1 && !g.mission.active) { g.title(); g.pick("Trail map"); g.press(ui::Cross); continue; }  // off the line: they look at the map
            if (rides < 12 || (way == 3 && std::getenv("LOUD"))) log += g.menu.ahead() + "; ";
            g.press(ui::Cross);
            if (g.menu.paused() && !g.mission.active) { CHECK(false, "the card %s leads nowhere", g.menu.ahead().c_str()); break; }
        }
        std::printf("      %s\n", log.c_str());
        g.ride(20, 0);
        size_t runs = 0; for (const P::Gate& p : P::runs()) runs += g.has(std::string("open.") + p.key);
        size_t there = 0; for (const P::Gate& p : P::runs()) there += std::string(p.key).rfind("own-", 0) != 0;
        static const char* who[] = {"rides", "learns", "looks around", "does a bit of everything"};
        CHECK(least >= 2 && (way < 3 ? runs >= 7 : runs == there), "who only %s has at least %d ways on, and %zu of %zu runs open in %d rides", who[way], least, runs, there, rides);
    }

    // ---------- the limits pull against care ----------
    for (const char* key : {"bunny-hill", "high-wire", "top-to-bottom", "gully"}) {
        Skill careful = skills::intermediate, quick = skills::expert;
        careful.noise = 0.01; quick.noise = 0.01; quick.speed = 17; quick.lateral = 1; quick.maxEdge = 0.95;
        const double limit = P::limit(key, 0);
        const auto slow = times(key, careful, 6), fast = times(key, quick, 12);
        int down = 0, missed = 0, made = 0; double best = 1e9;
        for (double t : slow) if (t > 0) { ++down; missed += t > limit; best = std::min(best, t); }
        double first = 1e9;
        for (double t : fast) if (t > 0) { made += t <= limit; first = std::min(first, t); }
        CHECK(missed == down, "%s in %.0f s: %d of 6 careful riders get down and %d miss it, the best in %.1f; quick ones: %d make it, the best in %.1f", key, limit, down, missed, down ? best : 0.0, made, first);
    }

    std::printf("%d failed\n", failed);
    return failed > 0;
}
