// The map of the open mountain and starting from it. Run from the repository root.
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

    const Course hill(CourseId::Mountain), easy(CourseId::BunnyHill);
    State state;
    Tuning tune;
    ui::RideView view;
    view.state = &state; view.tune = &tune; view.course = &hill;
    ui::GameUi menu;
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
    CHECK(!menu.paused(), "there is no map of the other hills");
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
    for (const Trail& t : m.trails) runs += t.groomed;
    CHECK(open == runs + 5, "before anything is found there are %zu starts: the top, the groomed runs, the bowl and the four lower areas", open);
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
    for (const Trail& t : m.trails) for (const Trail::Point& p : t.points) { const auto at = picture.at(p.x, p.y); inside = inside && at.x > 30 && at.x < TrailMap::width - 5 && at.y > 90 && at.y < TrailMap::height; }
    CHECK(inside, "every way down lies on the painting");
    press(ui::Circle);
    press(ui::Down); press(ui::Down); press(ui::Down);
    const ui::Commands go = press(ui::Cross);
    CHECK(go.restart && !menu.paused() && menu.drop() && menu.drop()->name == m.drops()[2].name, "a start is picked: %s", menu.drop() ? menu.drop()->name.c_str() : "none");
    press(ui::Options);
    const ui::Commands back = (press(ui::Down), press(ui::Cross));
    CHECK(back.restart && menu.drop(), "starting again starts there again");
    ui::GameUi other;
    other.load(menu.save());
    CHECK(other.course() == number && !other.drop(), "the next visit starts at the top");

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
    CHECK(stands && m.drops().size() == open + m.trails.size() - runs, "with everything found there are %zu, and the rider is on their feet and going down from each", m.drops().size());
    press(0, "Tab");
    size_t last = 0;
    for (size_t i = 0; i < m.drops().size(); ++i) { press(ui::Up); last = std::max(last, menu.draw(view, 16.0 / 9).size()); }
    CHECK(last < 60000, "the whole map takes %zu corners to draw", last);
    menu.startRide(number, 0);
    CHECK(!menu.drop(), "a lesson keeps its own start");
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
