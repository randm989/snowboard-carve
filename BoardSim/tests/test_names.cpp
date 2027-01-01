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
    // Circle held down until something comes of it.
    const auto hold = [&] {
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
    CHECK(hold().back && !menu.paused(), "with no way to connect, the reset goes straight back");
    view.friends = &friends;
    friends.ready = true;
    fresh();
    CHECK(hold().back && !menu.paused(), "alone it goes straight to the last spot");
    CHECK(step(ui::Up).restart && !menu.paused(), "and the other one straight to the top");

    // ---------- names ----------
    friends.stage = ui::FriendsView::Hosting;
    friends.here = {{1, "Ben"}, {2, "Cleo"}, {3, "Dov"}};
    for (int i = 0; i < 3; ++i) friends.here[size_t(i)].color = i + 1;
    fresh();
    CHECK(find(1).count == 0, "nobody has a name who is not on the hill");
    CHECK(hold().back && !menu.paused(), "and with nobody there the reset asks nothing");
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
    ui::Commands did = hold();
    CHECK(menu.paused() && !did.back && !did.restart, "with friends on the hill the reset asks where to");
    did = step(ui::Cross);
    CHECK(!menu.paused() && did.friends == ui::Commands::GoTo && did.who == 2, "the nearest friend is offered first");
    hold(); step(ui::Down); did = step(ui::Cross);
    CHECK(did.friends == ui::Commands::GoTo && did.who == 3, "another can be picked");
    hold(); did = step(ui::Cross);
    CHECK(did.who == 3 && did.friends == ui::Commands::GoTo, "and is offered first the next time");
    hold(); step(ui::Down); did = step(ui::Cross);
    CHECK(did.back && !did.restart && did.friends == ui::Commands::NoChange, "the last spot is there too");
    hold(); step(ui::Down); did = step(ui::Cross);
    CHECK(did.restart && !did.back, "and the top");
    step(0, "BackSpace");
    did = step(0, "Enter");
    CHECK(did.restart, "the key for the top offers the top first");
    hold(); did = step(ui::Circle);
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

    // ---------- a code for somebody else's hill ----------
    const auto pick = [&](const char* words) { for (int i = 0; i < 12 && menu.choosing() != words; ++i) step(ui::Down); return menu.choosing() == words; };
    friends = {};
    friends.ready = friends.codes = true;
    const auto toCode = [&] { fresh(); step(ui::Options); pick("Friends"); step(ui::Cross); pick("Join with a code"); step(ui::Cross); };
    toCode();
    CHECK(menu.atFriends(), "Steam is still listened to while a code is put in");
    for (const char* k : {"Four", "NumPadEight", "Nine", "BackSpace", "Two", "One", "Three"}) did = step(0, k);
    CHECK(did.friends == ui::Commands::NoChange, "typing it does nothing yet");
    did = step(0, "Enter");
    CHECK(did.friends == ui::Commands::JoinCode && did.who == 48213 && menu.atFriends(), "Enter goes there");
    toCode(); step(ui::Up); step(ui::Left); step(ui::Right); step(ui::Down); step(ui::Down); did = step(ui::Cross);
    CHECK(did.friends == ui::Commands::JoinCode && did.who == 56213, "a controller turns the digits, which were kept");
    toCode(); did = step(ui::Circle);
    CHECK(did.friends == ui::Commands::NoChange && menu.choosing() == "Join with a code", "and circle leaves it");

    // ---------- a new version of the game ----------
    board::Update newer;
    CHECK(!newer.read("{\"version\":239,\"file\":\"Heelside-Setup-239.exe\",\"size\":5}", 239) && !newer.read("<html>", 1) && !newer.read("{\"version\":240,\"file\":\"https://elsewhere.com/a.exe\",\"size\":5}", 239), "the same version, nonsense and files from elsewhere are no news");
    CHECK(newer.read("{\"version\":240,\"file\":\"Heelside-Setup-240.exe\",\"size\":200,\"previous\":\"Heelside-Setup-239.exe\"}", 239) && newer.version == 240, "a newer one is");
    view.update = &newer;
    const auto toTitle = [&] { fresh(); step(ui::Options); pick("Main menu"); return step(ui::Cross); };
    toTitle();
    CHECK(pick("Update the game"), "the title screen has a line for it");
    did = step(ui::Cross);
    CHECK(did.update, "the title screen offers it");
    newer.stage = board::Update::Fetching; newer.got = 85;
    did = step(ui::Cross);
    CHECK(!did.update && menu.choosing() == "Updating, 42%", "and says how far it is");
    fresh(); newer.stage = board::Update::Fetched;
    did = step();
    CHECK(!did.update, "one that arrives during a ride waits");
    did = toTitle();
    CHECK(did.update || step().update, "for the title screen");
    view.update = nullptr;

    // ---------- half a screen each ----------
    friends = {};
    friends.ready = friends.canSplit = friends.canSwap = true;
    const auto friendsMenu = [&] { fresh(); step(ui::Options); return pick("Friends") && (step(ui::Cross), true); };
    CHECK(friendsMenu() && pick("Split screen"), "alone, the Friends menu offers a split screen");
    did = step(0, "Enter");
    CHECK(did.friends == ui::Commands::NoChange && menu.paused() && menu.choosing() == "Split screen (needs a controller)", "but not with only a keyboard");
    CHECK(friendsMenu() && pick("Split screen"), "and does again with a controller");
    const int alone = menu.settings.level = board::Helper::Beginner;
    const std::string kept = "level=" + std::to_string(alone) + ".000";
    did = step(ui::Cross);
    CHECK(did.friends == ui::Commands::Split && menu.paused() && menu.choosing() == board::Helper::nameOf(menu.settings.level), "picking it asks the first player how much they want to do");
    friends.half = 1;
    CHECK(pick("Medium") && (did = step(ui::Cross)).settingsChanged && !menu.paused() && !did.restart && menu.settings.level == board::Helper::Medium, "and then they ride on");
    step(ui::Options);
    CHECK(pick("Difficulty: Medium") && (step(ui::Cross), true) && pick("Expert") && (step(ui::Cross), true) && menu.settings.level == board::Helper::Expert && menu.choosing() == "Difficulty: Expert", "the pause menu says what they ride on and changes it");
    pick("Difficulty: Expert"); step(ui::Cross); pick("Beginner"); step(ui::Circle);
    CHECK(menu.settings.level == board::Helper::Expert && menu.choosing() == "Difficulty: Expert", "or leaves it");
    friends.stage = ui::FriendsView::Hosting; friends.homely = true;
    CHECK(friendsMenu() && !pick("Split screen") && pick("Ride with friends") && pick("Swap controllers") && pick("End split screen"), "then it can be opened to friends far off too, and ended");
    CHECK(pick("Put halves top and bottom"), "or turned");
    did = step(ui::Cross);
    CHECK(menu.settings.stacked && did.settingsChanged && menu.choosing() == "Put halves side by side", "which is kept as a setting");
    CHECK(menu.save().find("stacked=1") != std::string::npos, "and saved");
    CHECK(alone != menu.settings.level && menu.save().find(kept) != std::string::npos, "what is saved is how the first player rides alone");
    friends = {};
    friends.ready = friends.canSplit = friends.canSwap = true;
    step();
    CHECK(menu.settings.level == alone && menu.save().find(kept) != std::string::npos, "and they have that back once the split has ended");
    CHECK(friendsMenu() && pick("Split screen") && (step(ui::Cross), true) && pick("Medium") && (step(ui::Cross), true) && menu.settings.level == board::Helper::Medium, "asked again the next time");
    for (int i = 0; i < 90; ++i) step();
    CHECK(menu.settings.level == alone, "also if the other half never starts");
    friends.half = 2; friends.stage = ui::FriendsView::Joined; friends.homely = false;
    fresh();
    menu.startSecond();
    menu.arrive(3);
    CHECK(menu.paused() && pick("Beginner"), "whoever sits down second is asked how they ride, also when the hill changes meanwhile");
    step(ui::Cross);
    did = step(ui::Cross);
    CHECK(did.restart && !menu.paused() && menu.settings.level == board::Helper::Beginner, "and then rides from the top");
    step(ui::Options);
    CHECK(!pick("Main menu"), "their half has no main menu of its own");
    CHECK(pick("Difficulty: Beginner"), "and changes its own difficulty");
    const int story = int(std::find_if(board::missions().begin(), board::missions().end(), [](const board::Mission& m) { return m.story; }) - board::missions().begin());
    fresh();
    menu.startSecond();
    menu.arriveMission(story);
    CHECK(menu.paused() && pick("Medium"), "a campaign that starts meanwhile leaves the question up");
    step(ui::Cross);
    did = step(ui::Cross);
    CHECK(menu.settings.level == board::Helper::Medium && !did.restart, "and goes on after the answer");
    fresh();
    step(ui::Options);
    const auto widest = [&](double aspect) { double x = 0; for (const ui::Vertex& v : menu.draw(view, aspect)) x = std::max(x, double(v.x)); return x; };
    CHECK(widest(8.0 / 9) <= 640.5, "a menu keeps inside half a screen (%.0f of 640)", widest(8.0 / 9));
    CHECK(RideCamera::lens(50.5, 16.0 / 9) > 50.49 && RideCamera::lens(50.5, 16.0 / 9) < 50.51 && RideCamera::lens(50.5, 8.0 / 9) > 55 && RideCamera::lens(50.5, 32.0 / 9) < 40, "and the lens suits the shape");
    const int below = int(board::missions()[size_t(story)].course) + 1, before = below == 3 ? 4 : 3;
    menu.arrive(before);
    menu.arriveMission(story);
    CHECK(menu.loading() == below && menu.course() == before, "a mission that starts shows the painting of its own hill, and the hill from before is kept for afterwards");
    // ---------- on to another hill ----------
    const int other = int(CourseId::TreeRun) + 1;
    friends = {};
    friends.ready = true;
    friends.stage = ui::FriendsView::Joined;
    friends.here = {{1, "Ada"}, {2, "Ben"}};
    friends.plan = {other, -1, 1, 3, false, 5};
    fresh();
    const auto choose = [&](const char* words) { step(ui::Options); return pick(words) ? step(ui::Cross).friends : -1; };
    CHECK(choose("Ready for Tree Run") == ui::Commands::Agree && !menu.paused(), "a guest finds the host's plan in the pause menu too");
    CHECK(step(ui::Triangle).friends == ui::Commands::Agree && !menu.paused(), "and says they are ready with one button, on the way down");
    friends.plan.said = true;
    CHECK(step(ui::Triangle).friends == ui::Commands::NoChange && choose("Ready for Tree Run") == -1, "once is enough");
    friends.stage = ui::FriendsView::Hosting;
    friends.plan = {};
    friends.asks = true;
    fresh();
    view.finish = 30;
    for (int i = 0; i < 90; ++i) step();
    did = step(ui::Triangle);
    CHECK(did.course > 0 && did.course != 1 && menu.course() == 1, "a host with friends picks the next hill and stays on this one");
    friends.plan = {other, -1, 1, 3, true, 5};
    did = step(ui::Triangle);
    CHECK(did.course == 0 && did.friends == ui::Commands::NoChange, "while they wait the button picks nothing else");
    friends.plan.age = 20;
    CHECK(step(ui::Triangle).friends == ui::Commands::Agree, "after a while it goes without waiting");
    view.finish = 0;
    CHECK(choose("Go to Tree Run now") == ui::Commands::Agree && choose("Stay on this run") == ui::Commands::Stay, "the pause menu can do either at any time");
    menu.arrive(other);
    CHECK(menu.course() == other && !menu.paused(), "and then the hill is there");

    std::printf(failed ? "\n%d FAILED\n" : "\nall passed\n", failed);
    return failed ? 1 : 0;
}
