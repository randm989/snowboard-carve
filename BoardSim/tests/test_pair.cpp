// Two riders on one computer: the memory between the halves, who gets which controls, and whole machines that ride
// together through it, alone and with friends far off. Run from the repository root.
#include "../core/PadSeats.h"
#include "../core/Pair.h"
#include "../core/LevelFile.h"
#include "LoopPiece.h"
#include "Machine.h"
#include <atomic>
#include <cstdio>
#include <thread>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static std::unique_ptr<Pair> made() { auto p = std::unique_ptr<Pair>(new Pair()); p->begin(); return p; }

static void memory() {
    std::printf("The memory between the halves:\n");
    const auto pair = made();
    CHECK(pair->good(), "it says when it is made");
    std::atomic<bool> done{false};
    int sent = 0;
    std::thread writer([&] {
        for (int i = 0; i < 200000; ++i) {
            Bytes b(4 + size_t(i * 7919 % 1150));
            for (size_t k = 0; k < b.size(); ++k) b[k] = uint8_t(i >> (8 * (k % 4)));
            if (pair->ways[0].put(b)) ++sent;
        }
        done = true;
    });
    int got = 0, wrong = 0, last = -1;
    Bytes b;
    const auto all = [&] {
        while (pair->ways[0].take(b)) {
            const int i = b[0] | b[1] << 8 | b[2] << 16 | b[3] << 24;
            bool good = i > last && b.size() == 4 + size_t(i * 7919 % 1150);
            for (size_t k = 0; k < b.size(); ++k) good = good && b[k] == uint8_t(i >> (8 * (k % 4)));
            wrong += !good; last = i; ++got;
        }
    };
    while (!done) all();
    writer.join();
    all();
    CHECK(wrong == 0 && got == sent && got > 1000, "%d packets come through whole and in order while both work at once", got);
    int fits = 0;
    while (pair->ways[1].put(Bytes(1000, 1))) ++fits;
    CHECK(fits > 900 && !pair->ways[1].put(Bytes(1000, 1)), "a full one takes no more (%d)", fits);
    while (pair->ways[1].take(b)) --fits;
    CHECK(fits == 0 && pair->ways[1].put(Bytes(1000, 1)), "and is empty once read");
}

static void shares() {
    std::printf("Who gets what:\n");
    const int64_t red = 1001, blue = 1002, spare = 1003;
    PadSeats seats;
    const auto are = [&](int64_t a, int64_t b) { return seats.of(0) == a && seats.of(1) == b; };
    seats.begin(Pair::Nothing); seats.see({});
    CHECK(are(Pair::Nothing, Pair::Keys), "with none, the first waits for one");
    seats.see({red});
    CHECK(are(red, Pair::Keys), "one controller is the first player's, and the second has the keyboard");
    seats.swap();
    CHECK(are(red, Pair::Keys), "and stays so");
    seats.see({blue, red});
    CHECK(are(red, blue), "a second one goes to the second, in whatever order they are found");
    seats.see({blue});
    CHECK(are(Pair::Keys, blue), "when the first's runs flat, the second keeps theirs, and the first can use the keyboard");
    seats.see({blue, red});
    CHECK(are(red, blue), "and has it again once it is back");
    seats.see({red});
    CHECK(are(red, Pair::Keys), "without theirs the second has the keyboard");
    seats.see({});
    CHECK(are(Pair::Nothing, Pair::Keys), "both can go");
    seats.see({blue});
    CHECK(are(Pair::Keys, blue), "and the one that is back first is still the second's");
    seats.see({blue, spare});
    CHECK(are(spare, blue), "a spare one takes the place of the one that is gone");
    seats.see({blue, spare, red});
    CHECK(are(spare, blue), "and keeps it");
    seats.swap();
    CHECK(are(blue, spare), "two can be swapped");
    seats.see({spare}); seats.swap();
    CHECK(are(spare, Pair::Keys), "and the only one left handed to the first");
    seats.begin(blue); seats.see({red, blue});
    CHECK(are(blue, red), "who splits the screen keeps the one in their hands");
    const auto pair = made();
    pair->x = 10; pair->y = 20; pair->wide = 1601; pair->tall = 901;
    Pair::Place l = pair->place(0), r = pair->place(1);
    CHECK(l.x == 10 && l.x + l.wide == r.x && r.x + r.wide == 1611 && l.tall == 901, "side by side they fill it without a gap");
    pair->stacked = 1;
    l = pair->place(0); r = pair->place(1);
    CHECK(l.y == 20 && l.y + l.tall == r.y && r.y + r.tall == 921 && l.wide == 1601, "one above the other too");
}

struct Two {  // a computer with a split screen
    std::unique_ptr<Pair> pair = made();
    PairLink left{*pair, 0}, right{*pair, 1};
    Junction junction;
    Machine first{-0.4}, second{0.5};
    explicit Two(Link* far) { junction.near_ = &left; junction.far = far; first.with.close = second.with.close = Pair::partner; }
};

// How far from where they really are the partner is drawn, on average, in m.
struct Off { double sum = 0; int many = 0; double mean() const { return many ? sum / many : 1e9; } };
static void compare(Off& off, const Machine& sees, const Machine& is) {
    const auto f = sees.with.company.members().find(is.with.me());
    if (f == sees.with.company.members().end() || f->second.ride.strength() < 1 || is.sim.s.fall != Fall::None || length(is.sim.s.vel) < 3) return;
    const double d = length(f->second.ride.state().pos - is.sim.s.pos) / length(is.sim.s.vel);
    if (d < 1) { off.sum += d; ++off.many; }
}

static void alone(int hill) {
    std::printf("Two halves on hill %d:\n", hill);
    Two two(nullptr);
    Machine &a = two.first, &b = two.second;
    double now = 1000;
    int k = 0;
    Off ab, ba;
    const auto run = [&](double seconds) {
        for (const int until = k + int(seconds * 120); k < until; ++k, now += dt) { a.step(now); b.step(now); if (k % 2 == 0) { a.frame(now); b.frame(now); } compare(ab, a, b); compare(ba, b, a); }
    };
    a.longest = b.longest = 40;
    a.go(hill);
    a.with.host(two.junction, "Player 1", hill, *a.course, now);
    b.with.join(two.right, Pair::partner, "Player 2", now);
    run(0.5);
    CHECK(b.with.together() && b.number == hill && !b.with.wrongHill(), "the second half joins within half a second");
    run(60);
    CHECK(ab.mean() < 0.05 && ba.mean() < 0.05, "each sees the other %.0f and %.0f ms late", ab.mean() * 1000, ba.mean() * 1000);
    CHECK(a.jolt < 0.05 && b.jolt < 0.05, "and never jumping (%.1f and %.1f cm)", a.jolt * 100, b.jolt * 100);
    for (int i = 0; i < 30 && !(a.resting && b.resting && a.with.settled() && b.with.settled()); ++i) run(10);
    run(2);
    CHECK(a.with.pressed() == b.with.pressed() && a.digest() == b.digest(), "and the snow is the same to the last bit (%u rides)", a.with.pressed());
    // A scene begins where neither has been yet, and nobody rides for a while. The camera has to know where the other one stands.
    const Friend& other = a.with.company.members().at(b.with.me()).ride;
    run(5);
    CHECK(other.strength() == 0, "who says nothing is gone");
    a.start(); b.start();
    a.watching = b.watching = true;
    run(1);
    double least = 1, far = 0;
    for (int i = 0; i < 100; ++i) { run(0.1); least = std::min(least, other.strength()); far = std::max(far, length(other.state().pos - b.sim.s.pos)); }
    CHECK(least == 1 && far < 0.3, "in a scene each stands where they are, whole (%.2f), %.2f m off at most", least, far);
    a.watching = b.watching = false;
    a.with.leave();
    run(0.2);
    CHECK(b.with.stage() == Together::Alone, "when the first stops, the second knows at once");
}

// A level that a player made goes by its name, as the other copy of the game may count it differently.
static void own() {
    std::printf("Two halves on a level with a piece from a 3D model:\n");
    const std::string model = looped::model();
    LevelFile::giveModel("loop-tunnel.obj", &model);
    LevelFile::give("another", "{}");
    const int hill = int(LevelFile::give("test-piece", looped::level)) + 1;
    CHECK(standing(CourseId(hill - 1)), "it can be ridden");
    Two two(nullptr);
    Machine &a = two.first, &b = two.second;
    double now = 1000;
    const auto run = [&](double seconds) { for (int k = 0; k < int(seconds * 120); ++k, now += dt) { a.step(now); b.step(now); if (k % 2 == 0) { a.frame(now); b.frame(now); } } };
    a.go(bunny);
    a.with.host(two.junction, "Player 1", bunny, *a.course, now);
    b.with.join(two.right, Pair::partner, "Player 2", now);
    run(0.5);
    a.go(hill);
    a.with.choose(hill, *a.course);
    run(0.5);
    CHECK(b.with.ownRun() == "own-test-piece" && b.with.course() == hill && b.number == hill && !b.with.wrongHill(), "the second goes there too, and has the same hill");
    const unsigned before = b.with.turn();
    a.with.choose(hill, *a.course);
    run(0.5);
    CHECK(b.with.turn() != before, "and hears when the file has changed");
    run(20);
    CHECK(b.with.together() && a.with.people().size() == 2, "they stay together there");
    LevelFile::takeAway("test-piece");
    a.go(bunny);
    a.with.choose(bunny, *a.course);
    run(0.5);
    CHECK(b.with.ownRun().empty() && b.number == bunny, "and go back to one of the game's own");
}

// The first half opens the hill to a friend far off, or is that friend's guest, with a partner of their own there too.
static void far(bool guest, const Weather& w) {
    std::printf("A split screen %s, over the %s connection:\n", guest ? "as guests of another split screen" : "with a friend far off as guest", w.name);
    Air air;
    air.weather = w;
    AirLink here(air, 1), there(air, 2);
    Two two(&here), other(&there);
    double& now = air.now;
    now = 1000;
    int k = 0;
    std::vector<Machine*> all = {&two.first, &two.second, &other.first};
    if (guest) all.push_back(&other.second);
    for (Machine* m : all) m->longest = 40;
    Off beside;
    const auto run = [&](double seconds) {
        for (const int until = k + int(seconds * 120); k < until; ++k, now += dt) { for (Machine* m : all) { m->step(now); if (k % 2 == 0) m->frame(now); } if (!guest) compare(beside, two.first, two.second); }
    };
    Two &host = guest ? other : two, &visits = guest ? two : other;
    host.first.go(mountain);
    host.first.with.host(host.junction, "Ada", mountain, *host.first.course, now);
    if (guest) other.second.with.join(other.right, Pair::partner, "Ada 2", now); else two.second.with.join(two.right, Pair::partner, "Ada 2", now);
    run(2);
    visits.first.with.join(visits.junction, guest ? 2 : 1, "Ben", now);
    run(4);
    CHECK(visits.first.with.together(), "the friend is in");
    if (guest) {
        two.junction.through = 2;
        two.second.with.close = 0;
        two.second.with.join(two.right, Pair::partner, "Ben 2", now);
        run(4);
        CHECK(two.second.with.together() && two.second.with.nameOf(two.second.with.me()) == "Ben 2", "and so is their partner, over the same connection");
    }
    bool same = true;
    run(20);
    for (Machine* m : all) same = same && m->with.people().size() == all.size() && m->with.company.members().size() == all.size() - 1 && m->number == mountain;
    CHECK(same, "all %zu see each other", all.size());
    if (!guest) CHECK(beside.mean() < 0.05, "the partner is still drawn only %.0f ms late", beside.mean() * 1000);
    for (int i = 0; i < 40; ++i) { run(10); bool rest = true; for (Machine* m : all) rest = rest && m->resting && m->with.settled(); if (rest) break; }
    run(3);
    for (Machine* m : all) { CHECK(m->digest() == all[0]->digest() && m->with.pressed() == all[0]->with.pressed(), "same snow for all (%u rides)", m->with.pressed()); CHECK(m->jolt < 0.15, "and nobody jumps (%.1f cm)", m->jolt * 100); }
    CHECK(std::max(here.longest, there.longest) <= Link::most + 2, "no packet is too long");
    if (guest) {  // Ben goes home, and both of them ride on there
        two.first.with.leave();
        two.junction.through = 0;
        two.second.with.close = Pair::partner;
        two.first.with.host(two.junction, "Ben", mountain, *two.first.course, now);
        run(1);
        CHECK(two.second.with.stage() == Together::Alone, "when the first leaves, the second is sent home too");
        two.second.with.join(two.right, Pair::partner, "Ben 2", now);
        run(1);
        CHECK(two.second.with.together() && two.first.with.people().size() == 2, "and joins the first again");
    }
}

int main() {
    readMountain();
    memory();
    shares();
    alone(bunny);
    alone(mountain);
    own();
    far(false, weathers[1]);
    far(true, weathers[1]);
    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    return failed != 0;
}
