// When the host leaves or falls silent, somebody else hosts, and nobody's own ride notices. And nobody is taken to
// another hill before all are ready. Run from the repository root.
#include "Machine.h"

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

struct Group {
    Air air;
    std::vector<std::unique_ptr<AirLink>> links;
    std::vector<std::unique_ptr<Machine>> all;
    int k = 0;
    Group(int count, const Weather& w, unsigned luck, int hill) {
        air.weather = w;
        air.luck = luck;
        air.now = 1000;
        for (int i = 0; i < count; ++i) {
            links.push_back(std::make_unique<AirLink>(air, uint64_t(i + 1)));
            all.push_back(std::make_unique<Machine>(0.4 * i - 0.6));
            all.back()->longest = 45;
            all.back()->most = 1 << 30;
        }
        all[0]->go(hill);
        all[0]->with.host(*links[0], "Rider 0", hill, *all[0]->course, air.now);
        for (int i = 1; i < count; ++i) { join(i); run(1); }
        run(5);
    }
    Machine& operator[](int i) { return *all[size_t(i)]; }
    void join(int i, int to = 0) { (*this)[i].with.join(*links[size_t(i)], uint64_t(to + 1), "Rider " + std::to_string(i), air.now); }
    void run(double seconds) {
        for (const int until = k + int(seconds * 120); k < until; ++k, air.now += dt)
            for (auto& m : all) { m->step(air.now); if (k % 2 == 0) m->frame(air.now); }
    }
    // Everybody ends their ride and rests, and the snow is compared.
    bool settle(const std::vector<int>& who) {
        for (int i : who) (*this)[i].most = 0;
        bool still = false;
        for (int n = 0; n < 40 && !still; ++n) { run(5); still = true; for (int i : who) still = still && (*this)[i].resting && (*this)[i].with.settled(); }
        run(2);
        for (int i : who) still = still && (*this)[i].with.pressed() == (*this)[who[0]].with.pressed() && (*this)[i].digest() == (*this)[who[0]].digest();
        return still;
    }
};

enum How { Leaves, Dies, TwoDie, LeavesDeaf };
static void handOver(How how, const Weather& w, unsigned luck) {
    static const char* const names[] = {"the host leaves", "the host's game dies", "the first two die together", "the host leaves and the next one doesn't hear it"};
    std::printf("Four on the mountain over the %s connection, and %s:\n", w.name, names[how]);
    Group g(4, w, luck, mountain);
    g.run(50);  // some have finished a ride and are on the next
    std::vector<int> stay = how == TwoDie ? std::vector<int>{2, 3} : std::vector<int>{1, 2, 3};
    std::map<int, unsigned> turns;
    std::map<int, int> ids, colors;
    for (int i : stay) { turns[i] = g[i].with.turn(); ids[i] = g[i].with.me(); colors[i] = g[i].with.color(); g[i].jolt = 0; g[i].shifted = 0; }
    const double began = g.air.now;
    if (how == LeavesDeaf) g.air.cut[2] = true;
    if (how == Leaves || how == LeavesDeaf) g[0].with.leave(); else g.air.cut[1] = true;
    if (how == TwoDie) g.air.cut[2] = true;
    if (how == LeavesDeaf) { g.run(1); g.air.cut[2] = false; }
    const int heir = stay[0];
    const auto whole = [&] { for (int i : stay) if (!g[i].with.together() || g[i].with.moving() || g[i].with.people().size() != stay.size() || g[i].with.people()[0].id != ids[heir]) return false; return true; };
    while (!whole() && g.air.now < began + 60) g.run(0.25);
    const double took = g.air.now - began, most = how == Leaves ? 4 : how == Dies ? 20 : how == TwoDie ? 27 : 8;
    CHECK(whole() && g[heir].with.stage() == Together::Hosting && took < most, "the one who came next hosts and all are back after %.1f s", took);
    if (!whole()) for (int i : stay) std::printf("      %d: stage %d, moving %d, %zu people: %s\n", i, g[i].with.stage(), g[i].with.moving(), g[i].with.people().size(), g[i].with.note.c_str());
    g.run(30);
    bool same = true, kept = true, seen = true;
    double shifted = 0, jolt = 0;
    for (int i : stay) {
        same = same && g[i].with.turn() == turns[i];
        kept = kept && g[i].with.me() == ids[i] && g[i].with.color() == colors[i];
        shifted = std::max(shifted, g[i].shifted);
        jolt = std::max(jolt, g[i].jolt);
        for (int j : stay) if (i != j) { const auto f = g[i].with.company.members().find(ids[j]); seen = seen && f != g[i].with.company.members().end() && f->second.ride.here(); }
    }
    CHECK(same && shifted < 0.003, "nobody was put anywhere, and nobody's ground moved (%.1f mm)", shifted * 1000);
    CHECK(kept && seen && jolt < 0.25, "they keep their scarves, see each other and never jump (%.1f cm)", jolt * 100);
    if (how != TwoDie) {  // whoever was gone can come again, and may only know the first host's address
        if (how == LeavesDeaf || how == Leaves) { g.join(0, 2); }
        else { g.air.cut[1] = false; g.all[0] = std::make_unique<Machine>(-0.6); g[0].longest = 45; g.join(0, 3); }
        g.run(10);
        CHECK(g[0].with.together() && g[heir].with.people().size() == 4 && g[heir].with.stage() == Together::Hosting, "somebody who asks a guest is sent on to the new host");
        stay.push_back(0);
    }
    CHECK(g.settle(stay), "and the snow is the same for all, to the last bit (%u rides)", g[heir].with.pressed());
}

static void last() {
    std::printf("Only one is left:\n");
    Group g(2, weathers[1], 1, bunny);
    const unsigned turn = g[1].with.turn();
    g[0].with.leave();
    g.run(1);
    CHECK(g[1].with.stage() == Together::Alone && g[1].with.turn() == turn && g[1].with.note == "The host called it a day", "they ride on alone");
}

// One loses the host, who is still there for the others.
static void lone() {
    std::printf("Only one loses the host:\n");
    struct Half : Link {  // a way that is cut in one direction, to one address
        AirLink& on; bool deaf = false;
        explicit Half(AirLink& l) : on(l) {}
        void send(uint64_t to, const Bytes& b) override { if (!deaf || to != 1) on.send(to, b); }
        bool receive(uint64_t& from, Bytes& b) override { while (on.receive(from, b)) if (!deaf || from != 1) return true; return false; }
    };
    Group g(4, weathers[1], 1, bunny);
    Half half(*g.links[3]);
    g[3].with.join(half, 1, "Rider 3", g.air.now);
    g.run(5);
    half.deaf = true;
    g.run(30);
    CHECK(g[3].with.stage() == Together::Alone && g[0].with.stage() == Together::Hosting && g[0].with.people().size() == 3 && g[1].with.stage() == Together::Joined && g[2].with.stage() == Together::Joined, "they go on alone and the rest stay as they are");
}

static void ready() {
    std::printf("Another hill:\n");
    Group g(3, weathers[2], 3, bunny);
    Together &a = g[0].with, &b = g[1].with, &c = g[2].with;
    const unsigned turn = b.turn();
    CHECK(a.propose(3) && !a.agreed(), "the host has to ask");
    g.run(5);
    CHECK(b.plan().number == 3 && c.plan().number == 3 && b.plan().ready == 1 && b.plan().all == 3 && !b.plan().said && b.turn() == turn && b.course() == bunny, "everybody is asked, and nobody moves");
    b.agree();
    b.agree();
    g.run(2);
    CHECK(a.plan().ready == 2 && c.plan().ready == 2 && b.plan().said && !a.agreed(), "all hear that one is ready");
    CHECK(a.propose(5), "the host can think again");
    g.run(2);
    CHECK(c.plan().number == 5 && b.plan().ready == 1 && !b.plan().said, "and then everybody is asked again");
    a.withdraw();
    g.run(2);
    CHECK(!b.plan().number && !a.plan().number && !a.agreed(), "or stay after all");
    a.propose(3);
    g.run(2);
    b.agree();
    c.leave();
    g.run(2);
    CHECK(a.agreed(), "nobody waits for somebody who has left");
    g[0].go(3);
    a.choose(3, *g[0].course);
    g.run(3);
    CHECK(b.course() == 3 && b.turn() == turn + 1 && !b.plan().number && !a.plan().number && g[1].number == 3, "once all are ready they go");
    a.propose(4);
    g.join(2);
    g.run(3);
    CHECK(c.plan().number == 4 && c.course() == 3 && a.plan().all == 3, "somebody who joins meanwhile is asked too");
    a.agree();
    CHECK(a.agreed(), "the host can go without waiting");
    b.agree();
    g[0].with.leave();
    g.run(5);
    CHECK(b.stage() == Together::Hosting && !b.plan().number && !c.plan().number && c.course() == 3, "a plan goes with the host who made it");
    CHECK(!b.propose(3) && b.propose(6), "and the new one can make their own");
    a.host(*g.links[0], "Ada", 3, *g[0].course, g.air.now);
    CHECK(!a.propose(4), "alone there is nobody to ask");
}

int main() {
    if (!readMountain()) { std::printf("FAIL  no mountain\n"); return 1; }
    ready();
    last();
    lone();
    handOver(Leaves, weathers[1], 1);
    handOver(Dies, weathers[3], 2);
    handOver(TwoDie, weathers[2], 3);
    handOver(LeavesDeaf, weathers[3], 4);
    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    return failed != 0;
}
