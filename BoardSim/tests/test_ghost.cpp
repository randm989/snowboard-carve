// Records rides, races them against each other and checks the ghost that comes back. Run from the repository root.
#include "../core/Riders.h"
#include <cstdio>
#include <memory>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++failed; std::printf("%s  ", ok_ ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static const double DT = 1.0 / 120;

struct Ride { double seconds = 0, worst = 0, apart = 0; std::vector<double> splits; bool fell = false; };

// A scripted rider down the course beside whatever ghost there is. `like` is the ride the ghost was made from.
static Ride ride(const Course& c, Ghost& ghost, const Skill& skill, unsigned seed, std::vector<State>* kept = nullptr, const std::vector<State>* like = nullptr) {
    Ride r;
    BoardSim sim;
    const Ground g = c.start();
    sim.reset(g.point, onPlane({1, 0, 0}, g.normal), 2);
    Pilot pilot(c, skill, seed);
    ghost.reset(sim.s, true);
    double age = 1e9;
    for (int i = 0; i < 200 * 120 && sim.s.pos.x <= c.length && sim.s.fall == Fall::None; ++i) {
        sim.step(pilot(sim.s, DT), c.sample(sim.s.pos.x, sim.s.pos.y), DT);
        ghost.step(sim.s, DT);
        if (kept) kept->push_back(sim.s);
        State s;
        if (like && size_t(i) < like->size() && ghost.now(s)) {
            const State& was = (*like)[size_t(i)];
            r.apart = std::max(r.apart, length(s.pos - was.pos));
            r.worst = std::max(r.worst, std::max(length(s.heading - was.heading), length(s.up - was.up)));
        }
        if (ghost.splitAge() < age) r.splits.push_back(ghost.split());
        age = ghost.splitAge();
    }
    r.seconds = ghost.time();
    r.fell = sim.s.fall != Fall::None;
    return r;
}

int main() {
    for (const Level& l : levels) {
        if (l.id == CourseId::Mountain) continue;
        const Course c(l.id);
        std::printf("%s\n", l.name);
        Ghost ghost(c);
        std::vector<State> slowRide, again;
        const Ride slow = ride(c, ghost, skills::intermediate, 3, &slowRide);
        if (slow.fell) { CHECK(!ghost.fresh && ghost.pack().empty(), "a fall leaves no ghost"); continue; }
        CHECK(ghost.fresh, "the first ride down, %.1f s, is kept", slow.seconds);
        const std::string text = ghost.pack();
        CHECK(text.find('\n') == std::string::npos && text.size() < 200000, "it is one line of %.0f KB", text.size() / 1000.0);
        Ghost other(c);
        CHECK(other.load(text) && other.pack() == text && std::fabs(other.seconds() - slow.seconds) < 0.001, "it comes back the same from text");
        const Ride same = ride(c, other, skills::intermediate, 3, &again, &slowRide);
        CHECK(same.apart < 0.05, "ridden again it stays within %.0f mm of the ride", same.apart * 1000);
        bool level = same.splits.size() == size_t(Ghost::splits);
        for (double s : same.splits) level = level && std::fabs(s) < 0.05;
        CHECK(level, "the same ride is level at all %d splits", int(same.splits.size()));
        const Ride fast = ride(c, other, skills::expert, 3);
        if (!fast.fell) {
            CHECK(fast.seconds < slow.seconds && other.fresh && std::fabs(fast.splits.back() - (fast.seconds - slow.seconds)) < 0.05, "a faster ride ends %.1f s ahead and is kept", -fast.splits.back());
            other.fresh = false;
            const Ride behind = ride(c, other, skills::intermediate, 3);
            CHECK(!other.fresh && behind.splits.back() > 0 && std::fabs(other.seconds() - fast.seconds) < 0.001, "a slower one ends %.1f s behind and is not", behind.splits.back());
        }
    }
    std::printf("What is not kept\n");
    const Course frost(CourseId::Frost), gully(CourseId::Gully), steeper(CourseId::Frost, 1.2);
    Ghost ghost(frost);
    ride(frost, ghost, skills::expert, 1);
    const std::string text = ghost.pack();
    CHECK(!text.empty(), "there is a ride to spoil");
    Ghost elsewhere(gully), steep(steeper), torn(frost);
    CHECK(!elsewhere.load(text), "a ghost from another course is refused");
    CHECK(!steep.load(text), "and one from before the hill changed");
    CHECK(!torn.load(text.substr(0, text.size() / 2)) && !torn.load(text + "*") && !torn.load("") && !torn.load("1 2 3") && !torn.any(), "and damaged text");
    // Through Riders, as both hosts use it.
    auto riders = std::make_unique<Riders>(frost);
    CHECK(riders->ghost.load(text), "the riders take a ghost");
    BoardSim sim;
    const Ground g = frost.start();
    Snow snow;
    snow.reset(g.point);
    const auto start = [&](bool alone) { sim.reset(g.point, onPlane({1, 0, 0}, g.normal), 2); riders->reset(sim.s, alone); };
    State s;
    start(true);
    CHECK(!riders->ghost.now(s), "a lesson has no ghost");
    start(false);
    CHECK(riders->ghost.now(s) && length(s.pos - sim.s.pos) < 0.05, "a ride has one, from the same place");
    Shape mesh;
    riders->ghost.draw(mesh, sim.s.pos, sim.s.pos + Vec3{-5, 0, 2}, {1, 0, 0}, DT);
    CHECK(mesh.vertices.empty(), "it is not drawn inside the player");
    for (int i = 0; i < 120 * 6; ++i) riders->ghost.step(sim.s, DT);  // the player waits at the top
    riders->ghost.draw(mesh, sim.s.pos, sim.s.pos + Vec3{-5, 0, 2}, {1, 0, 0}, DT);
    CHECK(!mesh.vertices.empty() && mesh.vertices.size() == mesh.indices.size(), "and is once it has gone ahead, in %d corners", int(mesh.vertices.size()));
    riders->restored(sim.s);
    CHECK(!riders->ghost.now(s), "going back to a saved spot ends the race");
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
