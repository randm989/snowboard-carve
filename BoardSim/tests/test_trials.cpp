// The switches in Trials.h: each really puts back the old way, any mix of them rides, falls and gets up,
// and the menu, the keys and company set them.
//   BoardSim/check.sh trials
#include "../core/GameUi.h"
#include "../core/RiderPose.h"
#include "../core/Snow.h"
#include "Pilot.h"
#include "rides.h"
#include <algorithm>
#include <atomic>
#include <thread>
#include <vector>
#include <cstdio>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static const double DT = 1.0 / 120;

// The reference rides from before the quick weight shift. They go when that switch does.
static const Ride slowFeet[] = {
#include "rides_slow_feet.inc"
};

struct Host {
    Course hill{CourseId::BunnyHill};
    BoardSim sim;
    StickLean stick;
    Snow snow;
    rider::Animator animator;
    double knock = 0;   // most that tracks moved the ground, m

    Host() { const Ground g = hill.sample(60, 0); sim.reset(g.point, onPlane({1, 0, 0}, g.normal), 7); snow.reset(g.point); stick.reset({1, 0, 0}); }
    void step(const Trials& t, const Input& in) {
        t.apply(sim, stick, snow, animator);
        const Ground g = snow.under(hill.sample(sim.s.pos.x, sim.s.pos.y), sim.s, sim.tune, DT);
        knock = std::max(knock, std::fabs(g.rut));
        sim.step(in, g, hill, DT);
        snow.step(sim.s, sim.tune, g, hill, DT);
    }
    void draw() { animator.update(sim.s, {}, sim.tune, 1.0 / 60, false, &hill); animator.holdBack(sim.s, 1.0 / 60); }
    bool sound() const {
        for (const auto& b : animator.pose) if (!std::isfinite(b.pos.x + b.pos.y + b.pos.z + b.turn.w) || length(b.pos) > 6) return false;
        return std::isfinite(length(sim.s.pos) + length(sim.s.vel) + sim.s.lean);
    }
};
static Trials mixed(int bits) { Trials t; for (int i = 0; i < Trials::Count; ++i) if (bits >> i & 1) t.on[i] = !t.on[i]; return t; }

int main() {
    // ---------- the feet ----------
    Trials all = mixed(0), slow = mixed(1 << Trials::Weight | 1 << Trials::Stance | 1 << Trials::Speed | 1 << Trials::Follow | 1 << Trials::Calm | 1 << Trials::Slopes);
    Tuning now, before;
    all.ride(now);
    slow.ride(before);
    int same = 0, old = 0, count = 0, near_ = 0;
    Tuning flat = now;
    flat.rears = 0;
    for (const Ride& r : rides) {
        const BoardSim a = play(r), b = play(r, flat), c = play(r, now);
        same += a.s.pos.x == b.s.pos.x && a.s.pos.y == b.s.pos.y && a.s.fall == b.s.fall;
        near_ += std::fabs(a.s.pos.x - c.s.pos.x) < 0.5 && std::fabs(a.s.pos.y - c.s.pos.y) < 0.5 && a.s.fall == c.s.fall;
        ++count;
    }
    CHECK(near_ == count, "the balance on one end leaves %d of %d reference rides to end as they did", near_, count);
    CHECK(same == count, "with everything else on, %d of %d reference rides are the game's own to the last bit", same, count);
    count = 0;
    for (const Ride& r : slowFeet) {
        const BoardSim a = play(r, before);
        const bool good = std::fabs(a.s.pos.x - r.endX) < 0.01 && std::fabs(a.s.pos.y - r.endY) < 0.01 && a.s.fall == r.fall;
        if (!good) std::printf("      %s: ends at %.3f, %.3f, not %.3f, %.3f\n", r.name, a.s.pos.x, a.s.pos.y, r.endX, r.endY);
        old += good; ++count;
    }
    CHECK(old == count, "without the quick weight shift, the low stance and the faster ride, %d of %d old reference rides end where they used to", old, count);

    // ---------- tracks ----------
    for (int off = 0; off < 2; ++off) {
        Host h;
        const Trials t = mixed(off << Trials::Tracks);
        for (int k = 0; k < 8; ++k) { const double x = 64 + 2 * k; h.snow.groove(h.hill.sample(x, -3).point, h.hill.sample(x, 3).point, 0.3, 0.09, 1); }
        for (int i = 0; i < 240; ++i) h.step(t, {});
        CHECK(off ? h.knock == 0 : h.knock > 0.01, "tracks %s: the ground under the board moved by up to %.1f cm", off ? "off" : "on", h.knock * 100);
    }

    // ---------- every mix: ride, fall, get up ----------
    // Each mix is a world of its own, so all the processors share them. What they found is told in order afterwards.
    std::vector<int> mixes;
    for (int bits = 0; bits < 1 << Trials::Count; ++bits) {
        if (bits >> Trials::Triggers & 1) continue;  // only felt in the hand, so the ride is the same
        if (bits >> Trials::Flips & 1 && bits != 1 << Trials::Flips) continue;  // nobody here flips
        if (bits >> Trials::Legs & 1 && bits != 1 << Trials::Legs) continue;  // only for hard landings and steep walls, and there are none here
        if (bits >> Trials::Air & 1 && bits != 1 << Trials::Air) continue;  // and nobody here jumps
        if (bits >> Trials::Rolls & 1 && bits != 1 << Trials::Rolls) continue;  // so nobody rolls either, tested in test_jump
        if (bits >> Trials::Slopes & 1 && bits != 1 << Trials::Slopes) continue;  // for hills that bend, tested in test_helper
        if (bits >> Trials::Follow & 1 && bits != 1 << Trials::Follow) continue;  // only how the hands get there
        if (bits >> Trials::Calm & 1 && bits != 1 << Trials::Calm) continue;  // the same ride with less to spare
        if (bits >> Trials::Hands & 1 && bits != 1 << Trials::Hands) continue;  // nobody here puts one down, tested in test_hands
        if (bits >> Trials::Push & 1 && bits != 1 << Trials::Push) continue;  // nobody here stops, tested in test_push
        if (bits >> Trials::Rails & 1 && bits != 1 << Trials::Rails) continue;  // no metal here, tested in test_rails
        if (bits >> Trials::Swing & 1 && bits != 1 << Trials::Swing) continue;  // and only one board, tested in test_boards
        if (bits >> Trials::Fast & 1 && bits != 1 << Trials::Fast) continue;  // nobody here gets that fast
        if (const int tries = 1 << Trials::Ends | 1 << Trials::Level | 1 << Trials::Saves | 1 << Trials::Pump; bits & tries && bits != (bits & tries)) continue;  // tested in test_tryouts and test_pump
        mixes.push_back(bits);
    }
    struct Found { int up = 0, tries = 0; bool sound = true; };
    std::vector<Found> found(mixes.size());
    std::atomic<size_t> next{0};
    const auto work = [&] { for (size_t m; (m = next++) < mixes.size();) {
        const Trials t = mixed(mixes[m]);
        int up = 0, tries = 0;
        bool sound = true;
        for (int kind = 0; kind < 4; ++kind) for (int wait : {4, 200}) {  // asking to get up while still falling, and once down
            Host h;
            int down = -1;
            bool stood = false;
            const double side = kind & 1 ? -1 : 1, lean = kind & 2 ? 1 : 0.1;
            for (int i = 0; i < 60 * 20 && !stood; ++i) {
                for (int k = 0; k < 2; ++k) h.step(t, down >= 0 || i < 30 ? Input{} : Input{lean * side, side < 0 || lean > 0.5 ? 0.0 : 1.0, side < 0 && lean < 0.5 ? 1.0 : 0.0});
                if (h.sim.s.fall != Fall::None && down < 0) down = i;
                if (down >= 0 && i == down + wait) h.sim.s.rising = true;
                h.draw();
                sound = sound && h.sound();
                stood = down >= 0 && i > down + wait && h.sim.s.fall == Fall::None;
            }
            ++tries;
            up += stood;
        }
        found[m] = {up, tries, sound};
    } };
    std::vector<std::thread> workers;
    for (unsigned i = 0; i < std::max(1u, std::thread::hardware_concurrency()); ++i) workers.emplace_back(work);
    for (std::thread& w : workers) w.join();
    for (size_t m = 0; m < mixes.size(); ++m) {
        const Trials t = mixed(mixes[m]);
        const auto [up, tries, sound] = found[m];
        std::string name;
        for (int i = 0; i < Trials::Count; ++i) if (mixes[m] >> i & 1) name += std::string(name.empty() ? "" : ", ") + (t.on[i] ? "with " : "without ") + Trials::about(i).key;
        CHECK(up == tries && sound, "%s: %d of %d fell and got up again", name.empty() ? "as the game starts" : name.c_str(), up, tries);
    }
    {
        Host h;
        Pilot pilot(h.hill, skills::expert, 3);
        bool sound = true;
        for (int i = 0; i < 120 * 20; ++i) { h.step(mixed((i / 37) % 8), pilot(h.sim.s, DT)); if (i % 2) h.draw(); sound = sound && h.sound(); }
        CHECK(sound, "switching all the time while riding breaks nothing");
    }

    // ---------- the menu ----------
    State state;
    const Course hill(CourseId::BunnyHill);
    ui::FriendsView friends;
    ui::RideView view;
    view.state = &state; view.course = &hill; view.friends = &friends;
    ui::GameUi menu;
    const int out = Trials().off();  // whatever is not ready yet starts switched off
    const auto step = [&](uint32_t pad, const char* key = nullptr) { ui::MenuInput in; in.hasPad = !key; in.pressed = pad; if (key) in.keys = {key}; return menu.update(in, view, 1.0 / 60); };
    menu.startRide(1);
    for (int i = 0; i < 60; ++i) step(0);
    CHECK(menu.trials().off() == out, "they start as the game is meant to be");
    const std::string kept = menu.save();
    for (const char* key : {"One", "Two", "Three", "Four", "Five", "Six", "Seven", "Eight", "Nine", "Zero", "V", "M"}) step(0, key);
    step(ui::Triangle);
    CHECK(menu.trials().off() == out && menu.save() == kept && !menu.paused(), "no key or button changes a setting while riding");
    step(ui::Options);
    step(ui::Up); step(ui::Up); step(ui::Up); step(ui::Up); step(ui::Cross);  // round to Main menu, How to ride, the board, and Settings above them
    step(ui::Up); step(ui::Up); step(ui::Cross);                // Back, and New features above it
    step(ui::Cross);
    CHECK(!menu.trials().on[Trials::Ends] && menu.trials().off() == out + 1, "it opens on what is being tried out, and switches that off");
    step(ui::Cross);
    for (int i = Trials::Ends; i > Trials::Falls; --i) step(ui::Up);
    step(ui::Cross);
    CHECK(menu.paused() && menu.trials().on[Trials::Weight] && !menu.trials().on[Trials::Falls], "Settings switches the second, from the pause menu");
    menu.draw(view, 16.0 / 9);
    friends.stage = ui::FriendsView::Hosting;
    step(0);
    CHECK(menu.trials().off() == out, "in company they are as they start");
    friends.stage = ui::FriendsView::Alone;
    step(0);
    CHECK(menu.trials().off() == out + 1, "and alone again they are as they were");
    ui::GameUi later;
    later.load(menu.save());
    CHECK(later.trials().off() == out, "the next start of the game has them as they were made");

    std::printf(failed ? "\n%d FAILED\n" : "\nall passed\n", failed);
    return failed != 0;
}
