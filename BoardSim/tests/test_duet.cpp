// Two players in one mission, each with their own menus: scenes that both see from start to end, a skip that takes both, one
// talk at a time over a split screen, and sounds that only one of its halves plays. Run from the repository root.
#include "../core/Ears.h"
#include "../core/GameUi.h"
#include <cstdio>
#include <cstring>
#include <deque>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

struct Player {
    ui::GameUi menu;
    State state;
    Tuning tune;
    MissionView mission;
    ui::FriendsView friends;
    ui::RideView view;
    std::deque<std::vector<uint8_t>> coming;  // on their way here
    uint32_t held = 0, was = 0;
    ui::Commands did;
    int skips = 0;

    void begin(const Course& hill, const Mission& m, int number, int half) {
        state.pos = hill.sample(100, 0).point;
        mission.active = true; mission.mission = &m; mission.time = 1;
        friends.half = half; friends.stage = half == 2 ? ui::FriendsView::Joined : ui::FriendsView::Hosting; friends.canSwap = true;
        view.state = &state; view.tune = &tune; view.course = &hill; view.mission = &mission; view.friends = &friends;
        menu.duet.on = true;
        menu.startMission(number);
    }
    void frame() {
        ui::MenuInput in;
        in.hasPad = true; in.held = held; in.pressed = held & ~was;
        was = held;
        did = menu.update(in, view, 1.0 / 60);
        skips += did.skip;
        menu.draw(view, 8.0 / 9);
    }
};
struct Two {
    Player a, b;
    int late = 3;  // frames on the way
    void run(int frames) {
        for (int i = 0; i < frames; ++i) {
            const auto carry = [&](Player& from, Player& to) { to.coming.push_back(from.menu.duet.packed()); if (int(to.coming.size()) > late) { to.menu.duet.hear(to.coming.front()); to.coming.pop_front(); } };
            carry(a, b); carry(b, a);
            a.frame(); b.frame();
            sounds = std::max(sounds, int(!a.menu.voiceClip().empty()) + int(!b.menu.voiceClip().empty()));
            letters = std::max(letters, int(a.menu.blip() > 0) + int(b.menu.blip() > 0));
        }
    }
    void press(Player& p, uint32_t what) { p.held = what; run(2); p.held = 0; run(late + 3); }
    int sounds = 0, letters = 0;
};

static void ears() {
    std::printf("What the two halves of a screen play:\n");
    static Ears shared;
    Listener one, two;
    one.share(&shared, 1); two.share(&shared, 2);
    double talk[2] = {}, away[2] = {30, 5};
    const auto run = [&](int frames) { for (int i = 0; i < frames; ++i) { one.ask(talk[0] > 0, away[0]); two.ask(talk[1] > 0, away[1]); one.update(1.0 / 60); two.update(1.0 / 60); } };
    one.hear(Ears::Lift, 0.5); two.hear(Ears::Lift, 0.5);
    run(60);
    CHECK(one.gain(Ears::Lift) == 1 && two.gain(Ears::Lift) == 0, "what both hear alike is played once");
    two.hear(Ears::Lift, 0.8);
    run(150);
    CHECK(one.gain(Ears::Lift) == 0 && two.gain(Ears::Lift) == 1 && !one.owns(Ears::Lift) && two.owns(Ears::Lift), "by whoever is nearer");
    int turns = 0;
    for (int i = 0; i < 600; ++i) { const bool was = one.owns(Ears::Lift); one.hear(Ears::Lift, i / 20 % 2 ? 0.2 : 1.6); run(1); turns += was != one.owns(Ears::Lift); }
    CHECK(turns >= 1 && turns <= 6, "and changes sides at most every other second, %d times in ten", turns);
    one.hear(Ears::Lift, 0.1); run(150);
    one.hear(Ears::Lift, 0.85);
    run(150);
    CHECK(two.gain(Ears::Lift) == 1, "and stays there while they are about as near");
    talk[0] = talk[1] = 1;
    run(3);
    CHECK(one.floor() == Listener::Theirs && two.floor() == Listener::Mine, "of two voices at once the nearer one is heard");
    away[1] = 40; talk[0] = 0; run(2); talk[0] = 1;
    run(30);
    CHECK(two.floor() == Listener::Mine, "to the end of the line");
    talk[1] = 0;
    run(8);
    CHECK(one.floor() == Listener::Mine, "and then the other may talk");
    talk[0] = 0; run(3); talk[1] = 1; run(8);
    CHECK(two.floor() == Listener::Mine, "a voice that only one of them hears is heard, too");
    one.share(nullptr, 0);
    run(30);
    CHECK(one.gain(Ears::Lift) == 1 && one.floor() == Listener::Mine, "alone again everything is played");
}

int main() {
    ears();
    scenes().readCast("Rook\nIsa\nAna\nWalt");
    CHECK(scenes().read("loser-buys", "scene before\nRook: One.\nIsa: Two, two.\nwait 1\nRook: Four.\nscene during after=2\nIsa: Go go go.\nscene during after=2.1\nRook: No way.\nscene after\nRook: Three.\nIsa: Over.").empty(), "the tried scenes can be read");
    CHECK(scenes().read("welcome", "scene before\nWalt: Hi.\nscene during lesson=toes\nWalt: Start with your toes.\nscene during lesson=heels\nWalt: Now your heels.").empty(), "and a class");
    // One line that somebody has recorded.
    for (const Scene& s : scenes().all) if (s.when == Scene::Before) for (const Scene::Beat& b : s.beats) if (b.what == Scene::Beat::Say && b.words == "One.") scenes().recorded[b.clip()] = {1.0, "0101"};
    const auto numberOf = [](const char* key) { int n = 0; for (int i = 0; i < Missions::count(); ++i) if (!std::strcmp(missions()[size_t(i)].key, key)) n = i; return n; };
    const int number = numberOf("loser-buys"), class_ = numberOf("welcome");
    const Mission& m = missions()[size_t(number)];
    const Course hill(m.course);

    for (const int half : {1, 0}) {
        std::printf("%s\n", half ? "On a split screen:" : "Far from each other:");
        Two t;
        t.a.begin(hill, m, number, half);
        t.run(30);
        CHECK(t.a.menu.telling() && t.a.menu.scene().empty(), "whoever is first in a scene waits");
        t.b.begin(hill, m, number, half ? 2 : 0);
        t.run(60);
        CHECK(t.a.menu.scene() == "Rook: One." && t.b.menu.scene() == t.a.menu.scene(), "and it begins for both (%s)", t.a.menu.scene().c_str());
        CHECK(t.a.menu.duet.mine.idle && t.b.menu.duet.mine.idle, "neither has anything else to do");
        CHECK(t.sounds == (half ? 1 : 2), "%d of them sounds the voice", t.sounds);
        t.press(t.a, ui::Cross); t.press(t.a, ui::Cross); t.press(t.a, ui::Cross);
        CHECK(t.a.menu.scene() == "Rook: One.", "one of them can't go on alone (%s)", t.a.menu.scene().c_str());
        t.press(t.b, ui::Cross);
        t.run(60);
        CHECK(t.a.menu.scene() == "Isa: Two, two." && t.b.menu.scene() == t.a.menu.scene(), "both together can (%s)", t.b.menu.scene().c_str());
        if (half) CHECK(t.letters == 1, "%d of them sounds the letters", t.letters);
        t.a.held = ui::Circle; t.run(120);
        CHECK(t.a.menu.telling() && t.b.menu.telling() && t.a.menu.holders() == "    1 of 2" && t.b.menu.holders() == "    1 of 2", "one of them can't skip it, and both see who wants to");
        t.a.held = 0; t.b.held = ui::Circle; t.run(60);
        CHECK(t.a.menu.telling() && t.b.menu.telling(), "nor the other one");
        t.a.held = ui::Circle; t.run(20);
        CHECK(t.a.menu.telling() && t.b.menu.telling(), "nor both with a short press");
        t.run(30);
        CHECK(!t.a.menu.telling() && !t.b.menu.telling(), "but both together, after a moment");
        t.a.held = t.b.held = 0;
        t.run(10);
        CHECK(!t.a.menu.paused() && !t.b.menu.paused() && !t.a.menu.duet.mine.idle, "and then they ride");

        // The talk over the ride. They start it at different times.
        t.sounds = t.letters = 0;
        t.a.mission.time = 1.9; t.b.mission.time = 1.95;
        int apart = 0, both = 0;
        std::string last;
        std::vector<std::string> said;
        for (int i = 0; i < 1200; ++i) {
            t.a.mission.time += 1.0 / 60; t.b.mission.time += 1.0 / 60;
            t.run(1);
            const std::string x = t.a.menu.scene(), y = t.b.menu.scene();
            apart += x.substr(0, 4) != y.substr(0, 4);
            both += !x.empty() && !y.empty();
            if (x.substr(0, 4) != last && !x.empty()) said.push_back(x.substr(0, 4));
            last = x.substr(0, 4);
        }
        CHECK(both > 60 && said.size() == 2, "%zu talks on the way, each of them once", said.size());
        if (half) CHECK(apart < 20, "the same for both halves, %d frames apart", apart);
        if (half) CHECK(t.letters == 1, "%d of them sounds it", t.letters);

        // And the end, which one of them reaches a little later.
        t.a.mission.passed = true;
        t.run(120);
        CHECK(t.a.menu.telling() && t.a.menu.scene().empty(), "the first at the bottom waits");
        t.b.mission.passed = true;
        t.run(120);
        CHECK(t.a.menu.scene() == "Rook: Three." && t.b.menu.scene() == t.a.menu.scene(), "and both see the last scene");
        for (int i = 0; i < 2; ++i) { t.press(t.a, ui::Cross); t.press(t.b, ui::Cross); t.run(30); }
        CHECK(!t.a.menu.telling() && !t.b.menu.telling(), "to its end");
    }
    {
        std::printf("When one of them doesn't come:\n");
        Two t;
        t.a.begin(hill, m, number, 1);
        t.run(int(60 * Duet::patience) + 90);
        CHECK(!t.a.menu.scene().empty() && !t.a.menu.duet.mine.idle, "the other one goes on alone after a while, on their own half");
        t.press(t.a, ui::Cross);
        CHECK(t.a.menu.scene() == "Isa: Two, two." || t.a.menu.scene().substr(0, 3) == "Isa", "and reads at their own pace (%s)", t.a.menu.scene().c_str());
        t.a.menu.duet.on = false;
        t.run(30);
        t.press(t.a, ui::Circle);
        CHECK(!t.a.menu.telling(), "without a partner a press skips it, as ever");
    }
    {
        std::printf("In a class:\n");
        const Mission& c = missions()[size_t(class_)];
        const Course slope(c.course);
        Two t;
        t.a.begin(slope, c, class_, 1); t.b.begin(slope, c, class_, 2);
        t.a.mission.chair = t.b.mission.chair = true;
        t.a.view.lifted = t.b.view.lifted = true; t.a.view.idle = t.b.view.idle = true;
        t.run(30);
        CHECK(t.a.menu.duet.mine.idle && t.b.menu.duet.mine.idle, "both sit in the chair and only look");
        t.a.held = ui::Cross; t.run(90);
        CHECK(t.a.skips == 0 && t.b.skips == 0, "one can't skip the way up");
        t.b.held = ui::Cross; t.run(90);
        CHECK(t.a.skips == 1 && t.b.skips == 1, "both can, once (%d, %d)", t.a.skips, t.b.skips);
        t.a.held = t.b.held = 0;
        for (Player* p : {&t.a, &t.b}) { p->mission.chair = false; p->view.lifted = p->view.idle = false; }
        t.run(10);
        t.a.mission.lesson = "toes"; t.b.mission.lesson = "heels";
        t.run(20);
        const std::string x = t.a.menu.scene(), y = t.b.menu.scene();
        CHECK(!x.empty() && x.substr(0, 12) == y.substr(0, 12), "with a lesson each, one is told at a time (%s / %s)", x.c_str(), y.c_str());
        CHECK(t.a.menu.talking() && !t.b.menu.talking(), "and the other one's lesson doesn't wait for it");
        bool heels = false;
        for (int i = 0; i < 400; ++i) { t.run(1); heels |= t.b.menu.scene() == "Walt: Now your heels." && !t.b.menu.hushed() && t.a.menu.hushed(); }
        CHECK(heels, "then it is the other one's turn");
        t.b.mission.lesson = "toes";
        t.run(20);
        CHECK(t.b.menu.scene().substr(0, 11) == "Walt: Start", "who also gets the first one when it is due (%s)", t.b.menu.scene().c_str());
    }
    std::printf(failed ? "%d failed\n" : "All good\n", failed);
    return failed != 0;
}
