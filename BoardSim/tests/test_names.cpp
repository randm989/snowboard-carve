// What the menus do in company: names over friends, where a reset leads, and friends on the map.
#include "../core/GameUi.h"
#include "../core/Scarves.h"
#include <cstdio>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

int main() {
    const Course hill(CourseId::BunnyHill);
    State state;
    state.pos = hill.sample(100, 0).point;
    Tuning tune;
    RideCamera camera;
    camera.eye = state.pos + Vec3{-3, 0, 2.5};
    camera.target = camera.eye + Vec3{10, 0, -1};
    camera.fov = 56;
    ui::FriendsView friends;
    ui::RideView view;
    view.state = &state; view.tune = &tune; view.course = &hill; view.camera = &camera;
    ui::GameUi menu;
    menu.settings.view = ui::Settings::Calm;
    const auto step = [&](uint32_t pad = 0, const char* key = nullptr) {
        ui::MenuInput in;
        in.hasPad = !key; in.pressed = pad;
        if (key) in.keys = {key};
        return menu.update(in, view, 1.0 / 60);
    };
    // Circle held down until it means a reset, not getting up.
    const auto reset = [&] {
        ui::Commands did;
        for (int i = 0; i < 60 && !did.back && !did.restart && !menu.paused(); ++i) {
            ui::MenuInput in;
            in.hasPad = true; in.held = ui::Circle; in.pressed = i ? 0u : uint32_t(ui::Circle);
            did = menu.update(in, view, 1.0 / 60);
        }
        return did;
    };
    const auto fresh = [&] { menu.startRide(1); for (int i = 0; i < 400; ++i) step(); };
    // Where something of this colour is drawn: the middle of it, and how much.
    struct Found { double x = 0, y = 0; int count = 0; };
    const auto find = [&](int color) {
        Found f;
        const float* c = scarf::of(color).shown;
        double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
        for (const ui::Vertex& v : menu.draw(view, 16.0 / 9))
            if (std::fabs(v.color.r - c[0]) + std::fabs(v.color.g - c[1]) + std::fabs(v.color.b - c[2]) < 1e-4f) { x0 = std::min(x0, double(v.x)); x1 = std::max(x1, double(v.x)); y0 = std::min(y0, double(v.y)); y1 = std::max(y1, double(v.y)); ++f.count; }
        f.x = (x0 + x1) / 2; f.y = (y0 + y1) / 2;
        return f;
    };

    // ---------- alone ----------
    fresh();
    CHECK(reset().back && !menu.paused(), "with no way to connect, the reset goes straight back");
    view.friends = &friends;
    friends.ready = true;
    fresh();
    CHECK(reset().back && !menu.paused(), "alone it goes straight to the last spot");
    CHECK(step(ui::Up).restart && !menu.paused(), "and the other one straight to the top");

    // ---------- names ----------
    friends.stage = ui::FriendsView::Hosting;
    friends.here = {{1, "Ben"}, {2, "Cleo"}, {3, "Dov"}};
    for (int i = 0; i < 3; ++i) friends.here[size_t(i)].color = i + 1;
    fresh();
    CHECK(find(1).count == 0, "nobody has a name who is not on the hill");
    CHECK(reset().back && !menu.paused(), "and with nobody there the reset asks nothing");
    ui::FriendsView::Person &ben = friends.here[0], &cleo = friends.here[1], &dov = friends.here[2];
    ben.seen = true; ben.head = camera.eye + Vec3{30, 0, -3};
    cleo.seen = true; cleo.head = camera.eye + Vec3{30, 8, -3};
    dov.seen = true; dov.head = camera.eye + Vec3{-20, 1, 2};
    step();
    const Found b = find(1), c = find(2), d = find(3);
    CHECK(b.count && std::fabs(b.x - 640) < 60 && b.y < 360, "a name stands over whoever is ahead (%.0f, %.0f)", b.x, b.y);
    CHECK(c.count && c.x > b.x + 100, "to the right over somebody on the right (%.0f)", c.x);
    CHECK(d.count && d.y > 640, "and at the bottom edge for somebody behind (%.0f, %.0f)", d.x, d.y);
    ben.head = camera.eye + Vec3{600, 40, -60};
    CHECK(find(1).count > 0, "also for somebody 600 m off");
    ben.head = camera.eye + Vec3{5, -300, 0};
    CHECK(find(1).count && find(1).x < 60, "at the left edge for somebody far to the left (%.0f)", find(1).x);
    bool inside = true;
    for (int i = 0; i < 4000; ++i) {
        const double a = i * 0.7, r = 0.01 + i % 97;
        for (int k = 0; k < 3; ++k) friends.here[size_t(k)].head = camera.eye + Vec3{r * std::cos(a + k), r * std::sin(a + k), std::fmod(i * 0.37, 20) - 10};
        for (const ui::Vertex& v : menu.draw(view, 16.0 / 9)) inside = inside && std::isfinite(v.x) && std::isfinite(v.y) && v.x > -60 && v.x < 1340 && v.y > -200 && v.y < 900;
    }
    CHECK(inside, "a name never leaves the picture, wherever its owner is");
    menu.settings.view = ui::Settings::Nothing;
    CHECK(find(1).count == 0, "no names for somebody who wants nothing on the screen");
    menu.settings.view = ui::Settings::Calm;

    // ---------- where to ----------
    ben.head = state.pos + Vec3{60, 0, 0}; cleo.head = state.pos + Vec3{10, 0, 0}; dov.head = state.pos + Vec3{-50, 0, 0};
    fresh();
    ui::Commands did = reset();
    CHECK(menu.paused() && !did.back && !did.restart, "with friends on the hill the reset asks where to");
    did = step(ui::Cross);
    CHECK(!menu.paused() && did.friends == ui::Commands::GoTo && did.who == 2, "the nearest friend is offered first");
    reset(); step(ui::Down); did = step(ui::Cross);
    CHECK(did.friends == ui::Commands::GoTo && did.who == 3, "another can be picked");
    reset(); did = step(ui::Cross);
    CHECK(did.who == 3 && did.friends == ui::Commands::GoTo, "and is offered first the next time");
    reset(); step(ui::Down); did = step(ui::Cross);
    CHECK(did.back && !did.restart && did.friends == ui::Commands::NoChange, "the last spot is there too");
    reset(); step(ui::Down); did = step(ui::Cross);
    CHECK(did.restart && !did.back, "and the top");
    step(0, "BackSpace");
    did = step(0, "Enter");
    CHECK(did.restart, "the key for the top offers the top first");
    reset(); did = step(ui::Circle);
    CHECK(!menu.paused() && !did.back && !did.restart && did.friends == ui::Commands::NoChange, "circle stays here");
    // Whoever is chosen leaves while the list is up.
    step(0, "BackSpace"); step(ui::Down); step(ui::Down);
    ben.seen = false; step();
    did = step(ui::Cross);
    CHECK(did.friends != ui::Commands::GoTo || did.who != 1, "nobody is sent to a friend who has gone");
    ben.seen = true;
    view.spot = false;
    step(0, "BackSpace"); did = step(ui::Up);
    did = step(ui::Cross);
    CHECK(did.friends == ui::Commands::GoTo && did.who == 3, "without a saved spot there is none in the list");

    std::printf(failed ? "\n%d FAILED\n" : "\nall passed\n", failed);
    return failed ? 1 : 0;
}
