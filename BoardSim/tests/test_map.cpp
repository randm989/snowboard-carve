// The map of the open mountain and starting from it. Run from the repository root.
#include "../core/GameUi.h"
#include "../core/LevelFile.h"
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

    const Course hill(CourseId::Mountain), easy(CourseId::BunnyHill);
    State state;
    Tuning tune;
    ui::RideView view;
    view.state = &state; view.tune = &tune; view.course = &hill;
    ui::GameUi menu;
    menu.settings.everything = true;  // test_progress opens them one after the other
    const auto press = [&](uint32_t pad, const char* key = nullptr) {
        ui::MenuInput in;
        in.hasPad = !key; in.pressed = pad;
        if (key) in.keys = {key};
        const ui::Commands c = menu.update(in, view, 1.0 / 60);
        menu.draw(view, 16.0 / 9);
        return c;
    };
    const int number = int(CourseId::Mountain) + 1;

    menu.startRide(int(CourseId::BunnyHill) + 1);
    press(ui::Down);
    CHECK(!menu.paused(), "no button opens the map during a ride on the other hills");
    menu.startRide(number);
    CHECK(!menu.drop(), "a ride starts at the top");
    press(ui::Down);
    CHECK(menu.paused(), "down on the d-pad opens the map");
    press(ui::Circle);
    CHECK(!menu.paused(), "and Circle goes back to the ride");
    press(0, "Tab");
    CHECK(menu.paused(), "so does Tab");
    press(0, "Tab");
    CHECK(!menu.paused(), "and again");

    const size_t open = m.drops().size();
    size_t runs = 0;
    for (const Trail& t : m.trails) runs += t.groomed && !Mountain::leadsIn(t.name);  // two of them are the ways into an area and go by its name
    CHECK(open == runs + 6, "before anything is found there are %zu starts: the top, the groomed runs, the bowl, the peak and the four lower areas", open);
    press(ui::Down);
    const auto drawn = [&] { std::vector<double> all; for (const ui::Vertex& v : menu.draw(view, 16.0 / 9)) for (double n : {double(v.x), double(v.y), double(v.u), double(v.v)}) all.push_back(n); return all; };
    const std::vector<double> before = drawn();
    const std::vector<Place> places = m.places;
    for (Place& p : m.places) { p.x += 300; p.name = "Somewhere else"; }
    CHECK(drawn() == before, "what is not found yet leaves no trace on the map");
    m.places = places;
    m.places.back().found = true;
    CHECK(drawn() != before, "and what is found does");
    m.places = places;
    const TrailMap picture(m);
    bool inside = true;
    for (const Trail& t : m.trails) for (const Trail::Point& p : t.points) { const auto at = picture.at(p.x, p.y); inside = inside && at.x > 30 && at.x < TrailMap::width - 5 && at.y > 75 && at.y < TrailMap::height; }
    CHECK(inside, "every way down lies on the painting");
    for (const Level& l : levels) if (l.id != CourseId::Mountain && !l.story) {
        bool lies = TrailMap::site(l.id).size() > 1;
        for (const TrailMap::Spot& p : TrailMap::site(l.id)) lies = lies && p.x > 40 && p.x < TrailMap::width - 5 && p.y > 62 && p.y < 700;
        CHECK(lies, "%s has its run on the painting", l.name);
    }
    press(ui::Circle);
    press(ui::Down); press(ui::Down);
    CHECK(menu.choosing() == m.drops()[runs].name, "the starts without a groomed run stand under Freeride: %s", menu.choosing().c_str());
    const ui::Commands go = press(ui::Cross);
    CHECK(go.restart && !go.course && !menu.paused() && menu.drop() && menu.drop()->name == m.drops()[runs].name, "a start is picked: %s", menu.drop() ? menu.drop()->name.c_str() : "none");
    press(ui::Options);
    const ui::Commands back = (press(ui::Down), press(ui::Cross));
    CHECK(back.restart && menu.drop(), "starting again starts there again");
    ui::GameUi other;
    other.load(menu.save());
    CHECK(other.course() == number && !other.drop(), "the next visit starts at the top");

    // From the title and from the levels: the map comes up without a ride there, and picking a start begins one.
    const auto tap = [&](ui::GameUi& g, uint32_t pad) {
        ui::MenuInput in;
        in.hasPad = true; in.pressed = pad;
        const ui::Commands c = g.update(in, view, 1.0 / 60);
        g.draw(view, 16.0 / 9);
        return c;
    };
    ui::GameUi title;
    title.load("met=1\n");
    for (int i = 0; i < 60; ++i) tap(title, 0);
    for (int i = 0; i < 9 && title.choosing() != "Trail map"; ++i) tap(title, ui::Down);
    CHECK(title.choosing() == "Trail map", "the main menu has the trail map");
    tap(title, ui::Cross);
    CHECK(title.choosing() == "Bunny Hill", "it opens at the level last ridden");
    tap(title, ui::Circle);
    CHECK(title.choosing() == "Trail map", "it can be left again");
    tap(title, ui::Cross);
    std::vector<std::string> listed;
    for (int tab = 0; tab < 6; ++tab, tap(title, ui::Right)) {
        const std::string first = title.choosing();
        do { listed.push_back(title.choosing()); tap(title, ui::Down); } while (title.choosing() != first && listed.size() < 200);
    }
    std::vector<std::string> ways;
    for (const Level& l : levels) if (!l.story && !isZany(l.id)) ways.push_back(l.name);
    for (size_t i = 1; i < m.drops().size(); ++i) ways.push_back(m.drops()[i].name);
    std::sort(listed.begin(), listed.end()); std::sort(ways.begin(), ways.end());
    CHECK(listed == ways, "all %zu levels and starts are on it, each once", ways.size());
    tap(title, ui::Left);  // the last part is next to the first
    CHECK(title.choosing() == "The Mountain", "the mountain leads Freeride");
    tap(title, ui::Down);
    ui::Commands c = tap(title, ui::Cross);
    CHECK(c.course == number && title.drop() && title.drop()->name == m.drops()[runs].name, "a start picked there begins a ride on the mountain, at %s", title.drop() ? title.drop()->name.c_str() : "none");

    // Runs that are only their structure so far have a part of the list for themselves, beside the player's own.
    LevelFile::give("plain", "{\"format\": 1, \"name\": \"Plain\", \"length\": 400, \"whitebox\": true}");
    LevelFile::give("mine", "{\"format\": 1, \"name\": \"Mine\", \"length\": 400}");
    ui::GameUi both;
    both.load("met=1\n");
    for (int i = 0; i < 60; ++i) tap(both, 0);
    for (int i = 0; i < 9 && both.choosing() != "Trail map"; ++i) tap(both, ui::Down);
    tap(both, ui::Cross); tap(both, ui::Left);
    CHECK(both.choosing() == "Mine", "the player's own are the last part: %s", both.choosing().c_str());
    tap(both, ui::Left);
    CHECK(both.choosing() == "Plain", "and the whiteboxes come before them: %s", both.choosing().c_str());
    tap(both, ui::Cross);
    CHECK(both.loading() == firstOwn + 1, "one can be ridden from there");  // its painting goes up first
    ownLevels().clear();

    ui::GameUi old;
    old.load("met=1\ncourse=25\n");  // no level has that number
    CHECK(old.course() == int(CourseId::BunnyHill) + 1, "a save from a level that is gone opens on the Bunny Hill");

    // With the mouse, on the painting itself.
    ui::GameUi clicked;
    clicked.load("met=1\n");
    const auto point = [&](double x, double y, bool click) {
        ui::MenuInput in;
        in.mouseX = x; in.mouseY = y; in.click = click;
        const ui::Commands told = clicked.update(in, view, 1.0 / 60);
        clicked.draw(view, 16.0 / 9);
        return told;
    };
    for (int i = 0; i < 60; ++i) tap(clicked, 0);
    for (int i = 0; i < 9 && clicked.choosing() != "Trail map"; ++i) tap(clicked, ui::Down);
    tap(clicked, ui::Cross);
    const TrailMap::Spot spot = TrailMap::site(CourseId::BoarderCross)[20];
    point(280 + spot.x, spot.y, false);
    CHECK(clicked.choosing() == "Bunny Hill", "pointing at a run of another kind changes nothing yet");
    CHECK(!point(280 + spot.x, spot.y, true).course && clicked.choosing() == "Boarder Cross", "a click on its run chooses it: %s", clicked.choosing().c_str());
    int ridden = point(280 + spot.x, spot.y, true).course;
    for (int i = 0; i < 9 && !ridden; ++i) ridden = point(280 + spot.x, spot.y, false).course;  // its painting comes first
    CHECK(ridden == int(CourseId::BoarderCross) + 1, "and a second one rides it");

    // In company the host picks the hill, and a guest only where to start on it.
    ui::GameUi guest;
    guest.load("met=1\n");
    ui::FriendsView friends;
    friends.stage = ui::FriendsView::Joined;
    ui::RideView company = view;
    company.friends = &friends;
    const auto visit = [&](uint32_t pad) {
        ui::MenuInput in;
        in.hasPad = true; in.pressed = pad;
        const ui::Commands told = guest.update(in, company, 1.0 / 60);
        guest.draw(company, 16.0 / 9);
        return told;
    };
    guest.startRide(number);
    visit(0);
    visit(ui::Down);
    bool levelless = true;
    for (int i = 0; i < 12; ++i, visit(i % 4 ? ui::Down : ui::Right)) for (const Level& l : levels) levelless = levelless && (l.id == CourseId::Mountain || guest.choosing() != l.name);
    CHECK(levelless, "a guest finds no levels on it, only starts on the mountain");
    CHECK(visit(ui::Cross).restart, "and can pick one of them");
    bool stands = true;
    for (Place& p : m.places) p.found = true;
    for (const auto& d : m.drops()) if (d.trail >= 0) {
        Vec3 at, way;
        m.dropAt(d.trail, d.point, at, way);
        BoardSim sim;
        const Ground g = m.sample(at.x, at.y);
        sim.reset(g.point, onPlane(way, g.normal), Mountain::dropSpeed);
        for (int i = 0; i < 60; ++i) sim.step({}, m.sample(sim.s.pos.x, sim.s.pos.y), m, 1.0 / 120);
        stands = stands && way.x > 0 && sim.s.fall == Fall::None && sim.s.pos.x > at.x;
    }
    CHECK(stands && m.drops().size() == open + size_t(std::count_if(m.trails.begin(), m.trails.end(), [](const Trail& t) { return !t.groomed && t.name != peak::name; })), "with everything found there are %zu, and the rider is on their feet and going down from each", m.drops().size());
    press(0, "Tab");
    size_t last = 0;
    for (int tab = 0; tab < 6; ++tab, press(ui::Right)) for (int i = 0; i < 12; ++i) { press(ui::Down); last = std::max(last, menu.draw(view, 16.0 / 9).size()); }
    CHECK(last < 65000, "the whole map takes %zu corners to draw", last);
    menu.startRide(number, 0);
    CHECK(!menu.drop(), "a lesson keeps its own start");
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
