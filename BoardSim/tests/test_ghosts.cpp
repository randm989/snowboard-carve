// Rides kept as moments, and the ghost of the best one. Run from the repository root.
#include "../core/Ghosts.h"
#include "../core/Pilot.h"
#include "../core/TrailRider.h"
#include <cstdio>
#include <functional>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
constexpr double dt = 1.0 / 120;

static double degrees(const Vec3& a, const Vec3& b) { return std::acos(std::max(-1.0, std::min(1.0, dot(a, b)))) * 57.3; }

int main() {
    FILE* f = std::fopen("BoardSim/data/mountain.bin", "rb");
    std::vector<uint8_t> data(1 << 25);
    data.resize(f ? std::fread(data.data(), 1, data.size(), f) : 0);
    if (f) std::fclose(f);
    if (!theMountain().load(data.data(), data.size())) { std::printf("FAIL  the saved mountain loads\n"); return 1; }

    std::printf("How closely ten moments a second follow the ride they came from:\n");
    for (int i = 0; i < levelCount; ++i) {
        const Course c(levels[i].id);
        BoardSim sim;
        const Ground g = c.sample(0, c.startY);
        Vec3 way = {1, 0, 0};
        TrailRider guide;
        double x = 0, y = c.startY;
        if (c.mountain) {
            size_t t = 0;
            while (c.mountain->trails[t].groomed) ++t;
            const auto& p = c.mountain->trails[t].points;
            guide.start(c.mountain->trails[t]);
            x = p[0].x; y = p[0].y; way = {p[6].x - x, p[6].y - y, 0};
        }
        const Ground from = c.sample(x, y);
        (void)g;
        sim.reset(from.point, onPlane(way, from.normal), 3);
        Pilot pilot(c, skills::expert, 3);
        Tape tape;
        tape.clear();
        std::vector<State> truth;
        for (int k = 0; k < 120 * 90 && sim.s.pos.x < c.length && !guide.finished(); ++k) {
            const Input in = c.mountain ? guide.ride(sim.s, sim.tune, dt) : pilot(sim.s, dt);
            sim.step(in, c.sample(sim.s.pos.x, sim.s.pos.y), dt);
            tape.note(sim.s, in, false);
            truth.push_back(sim.s);
            if (sim.s.fall != Fall::None && length(sim.s.vel) < 0.1) break;
        }
        double sum = 0, most = 0, jump = 0, lean = 0, turn = 0;
        std::vector<double> off;
        Vec3 last;
        for (size_t k = 0; k + 12 < truth.size(); ++k) {
            Moment shown = tape.play(double(k) / 120);
            shown.settle(c, false);
            const State& s = shown.s;
            const double d = length(s.pos - truth[k].pos);
            off.push_back(d); sum += d;
            // Whoever hits a rock is put back out of it, up to half a metre. The ghost glides to that place in the last tenth of a second.
            const bool hits = truth[k].fall == Fall::None && truth[k + 12].fall == Fall::Collided;
            if (!hits || d > 0.6) most = std::max(most, d);
            if (truth[k].fall == Fall::None) { lean = std::max(lean, std::fabs(s.lean - truth[k].lean)); turn = std::max(turn, degrees(s.heading, truth[k].heading)); }
            // Off a steep edge at a walk the board stands clear of the snow before it is in the air. How far, `most` sees to.
            const bool leaves = k && truth[k].airborne && !truth[k - 1].airborne;
            if (k && !hits && !leaves) jump = std::max(jump, length(s.pos - last) - length(truth[k].pos - truth[k - 1].pos));
            last = s.pos;
        }
        std::sort(off.begin(), off.end());
        const double usual = off[off.size() * 99 / 100];
        std::printf("      %-14s %4.0f s, %3.0f KB: off by %.1f cm on average, 99%% within %.1f, most %.1f; lean %.1f deg, heading %.1f deg\n", levels[i].key, double(truth.size()) / 120, double(tape.moments.size() * Moment::size) / 1024, sum / double(off.size()) * 100, usual * 100, most * 100, lean * 57.3, turn);
        CHECK(usual < 0.05 && most < 0.3 && jump < 0.15, "%s plays back smoothly and in the right place", levels[i].key);
    }

    // Any bytes at all must be safe to draw.
    {
        uint32_t luck = 5;
        bool sound = true;
        for (int k = 0; k < 200000; ++k) {
            uint8_t b[Moment::size];
            for (uint8_t& v : b) { luck = luck * 1664525u + 1013904223u; v = uint8_t(luck >> 24); }
            const State s = Moment::unpack(b).s;
            sound = sound && std::isfinite(s.pos.x + s.vel.y + s.up.z + s.heading.x + s.heading.z + s.lean) && std::fabs(length(s.up) - 1) < 1e-6 && std::fabs(length(s.heading) - 1) < 1e-6 && int(s.fall) <= int(Fall::OverNose);
        }
        CHECK(sound, "nonsense makes a harmless moment");
        bool kept = true;
        for (int k = 0; k <= int(Fall::OverNose); ++k) {
            Moment m;
            m.s.fall = Fall(k); m.s.trim = 0.2; m.s.sink = 0.3;
            const State s = Moment::unpack(m.pack().data()).s;
            kept = kept && s.fall == m.s.fall && std::fabs(s.trim - 0.2) < 0.01 && std::fabs(s.sink - 0.3) < 0.01;
        }
        CHECK(kept, "every kind of fall is kept, and how the board lies in deep snow");
    }

    // The ghost on a level: none the first time, then the best one, a little ahead.
    const auto ride = [](Ghosts& ghosts, const Course& c, const Skill& skill, unsigned seed, double stop, const std::function<void(const State&)>& watch) {
        BoardSim sim;
        const Ground g = c.sample(0, c.startY);
        sim.reset(g.point, onPlane({1, 0, 0}, g.normal), 2);
        Pilot pilot(c, skill, seed);
        ghosts.begin(c);
        int k = 0;
        for (; k < 120 * 150 && sim.s.pos.x < std::min(stop, c.length + 20) && sim.s.fall == Fall::None; ++k) {
            const Input in = pilot(sim.s, dt);
            sim.step(in, c.sample(sim.s.pos.x, sim.s.pos.y), dt);
            ghosts.step(sim.s, in, false, dt);
            if (watch) watch(sim.s);
        }
        ghosts.over();
        return k * dt;
    };
    const Course hill(CourseId::BunnyHill);
    Ghosts ghosts;
    int seen = 0;
    const auto count = [&](const State&) { seen += ghosts.out(); };
    const double part = ride(ghosts, hill, skills::intermediate, 1, 150, count);
    CHECK(seen == 0 && ghosts.bests().size() == 1, "nobody comes out on the first ride, and it is kept (%.0f s)", part);
    ride(ghosts, hill, skills::intermediate, 1, 90, nullptr);
    CHECK(ghosts.bests().begin()->second.reach > 140, "a shorter ride does not replace it");
    const double slow = ride(ghosts, hill, skills::beginner, 2, 1e9, nullptr);
    CHECK(ghosts.bests().begin()->second.finished, "a finished one does");
    const double quick = ride(ghosts, hill, skills::expert, 3, 1e9, nullptr);
    CHECK((quick < slow) == (std::fabs(ghosts.bests().begin()->second.seconds() - quick) < std::fabs(ghosts.bests().begin()->second.seconds() - slow)), "and then the quicker one stays (%.0f s and %.0f s)", slow, quick);
    double nearest = 1e9, ahead = 0, jump = 0;
    int out = 0, falls = 0;
    Vec3 last;
    bool was = false;
    Shape mesh;
    seen = 0;
    ride(ghosts, hill, skills::expert, 4, 1e9, [&](const State& s) {
        const bool now = ghosts.out();
        if (now && !was) { ++out; ahead = ghosts.state().pos.x - s.pos.x; }
        if (now && was) jump = std::max(jump, length(ghosts.state().pos - last));
        if (now) { ++seen; last = ghosts.state().pos; falls += ghosts.state().fall != Fall::None; nearest = std::min(nearest, length(last - s.pos)); }
        was = now;
        if (seen % 2 == 0) { mesh.vertices.clear(); mesh.indices.clear(); ghosts.draw(mesh, s.pos + Vec3{-4, 0, 2}, dt * 2); }
    });
    CHECK(out > 0 && ahead > 1 && ahead < 30, "the ghost comes out %.0f m ahead, %d times, in sight for %.0f s", ahead, out, seen * dt);
    CHECK(jump < 0.25 && falls == 0, "it never jumps (%.2f m in a step) or falls", jump);

    const std::vector<uint8_t> kept = ghosts.save();
    Ghosts again;
    CHECK(again.load(kept.data(), kept.size()) && again.save() == kept, "%zu KB saved and loaded the same", kept.size() / 1024);
    bool safe = !again.load(kept.data(), kept.size() - 5);
    for (size_t n = 0; n < kept.size(); n += 97) again.load(kept.data(), n);
    CHECK(safe, "a cut-off file is turned down");
    again.load(kept.data(), kept.size());
    again.on = false;
    seen = 0;
    ride(again, hill, skills::expert, 5, 1e9, [&](const State&) { seen += again.out(); });
    CHECK(seen == 0, "switched off, nobody comes out");
    const Course steep(CourseId::BunnyHill, 1.3);
    again.on = true;
    ride(again, steep, skills::expert, 5, 200, [&](const State&) { seen += again.out(); });
    CHECK(seen == 0, "nobody rides on ground that has changed shape");

    // On the mountain: ride a line once, then meet it again half way down.
    {
        const Course c(CourseId::Mountain);
        Ghosts g;
        int longest = 0;
        for (size_t t = 0; t < c.mountain->trails.size(); ++t) {
            const Trail& line = c.mountain->trails[t];
            if (line.groomed) continue;
            BoardSim sim;
            for (int pass = 0; pass < 2; ++pass) {
                int shown = 0;
                double first = 0, k = 0;
                TrailRider guide;
                const double from = pass ? double(line.points.size()) * 0.3 : 0;
                guide.start(line, from);
                guide.offset = pass ? 0.5 : 0;
                const auto &a = line.points[size_t(from)], &b = line.points[size_t(from) + 6];
                const Ground at = c.sample(a.x, a.y);
                g.begin(c);
                sim.reset(at.point, onPlane({b.x - a.x, b.y - a.y, 0}, at.normal), 5);
                for (; k < 120 * 200 && !guide.finished() && sim.s.fall == Fall::None; ++k) {
                    const Input in = guide.ride(sim.s, sim.tune, dt);
                    sim.step(in, c.sample(sim.s.pos.x, sim.s.pos.y), dt);
                    g.step(sim.s, in, false, dt);
                    if (g.out() && !shown++) first = length(g.state().pos - sim.s.pos);
                }
                if (pass && shown) { ++longest; if (longest == 1) std::printf("      on %s the ghost came out %.0f m ahead and stayed %.0f of %.0f s\n", line.name.c_str(), first, shown * dt, k * dt); }
            }
        }
        g.over();
        CHECK(longest >= 8, "it leads the way down %d lines in the trees", longest);
        std::printf("      %zu rides kept for the mountain, %zu KB\n", g.bests().size(), g.save().size() / 1024);
    }

    // The same line again, straight down: the ghost is drawn beside the player and not behind them.
    {
        const Course c(CourseId::BunnyHill);
        Ghosts g;
        for (int pass = 0; pass < 2; ++pass) {
            BoardSim sim;
            const Ground at = c.start();
            sim.reset(at.point, onPlane({1, 0, 0}, at.normal), 2.5);
            g.begin(c);
            double least = 1e9, step = 0, was = 0;
            int seen = 0;
            Input in;
            for (int k = 0; k < 120 * 14; ++k) {
                sim.step(in, c.sample(sim.s.pos.x, sim.s.pos.y), dt);
                sim.s.fall = Fall::None;
                g.step(sim.s, in, false, dt);
                if (k % 2) continue;
                const Vec3 eye = sim.s.pos + Vec3{-5, 0, 1.5};
                Shape mesh;
                g.draw(mesh, eye, 2 * dt);
                if (mesh.vertices.empty() || g.strength() < 0.5) continue;
                double x = 0, y = 0;
                for (const auto& v : mesh.vertices) { x += v.x; y += v.y; }
                x = x / double(mesh.vertices.size()) - eye.x; y = y / double(mesh.vertices.size()) - eye.y;
                if (seen++) step = std::max(step, std::fabs(y - was));
                was = y;
                least = std::min(least, std::fabs(y) * 5 / x);  // where the player is
            }
            if (pass) CHECK(seen > 100 && least > 0.4 && step < 0.1, "on the player's own line the ghost keeps %.1f m clear of them as seen, moving %.1f cm a frame at most (%d frames)", least, step * 100, seen);
        }
    }

    // A friend who has a go is faster, and the owner's best ride is still there afterwards.
    {
        const Course c(CourseId::BunnyHill);
        Ghosts g;
        const auto ride = [&](double speed) {
            g.begin(c);
            State s;
            for (int k = 0; s.pos.x <= c.length + 1; ++k) { s.pos.x = k * dt * speed; s.vel = {speed, 0, 0}; g.step(s, {}, false, dt); }
            g.over();
        };
        const auto best = [&] { return g.bests().empty() ? 0 : g.bests().begin()->second.seconds(); };
        ride(10);
        const double mine = best();
        const auto kept = g.save();
        g.changed = false;
        g.visit(true);
        const bool blank = g.bests().empty();
        ride(20);
        const double theirs = best();
        const bool quiet = !g.changed && g.save() == kept;
        g.visit(false);
        CHECK(mine > 0 && blank && theirs > 0 && theirs < mine && quiet && best() == mine && g.save() == kept, "a friend's ride of %.1f s leaves the owner's of %.1f s as it was", theirs, mine);
        ride(20);
        CHECK(g.changed && best() < mine, "and the owner can still beat it");
    }

    // Going back to a saved spot leaves one unbroken ride.
    {
        Tape t;
        t.clear();
        State s;
        for (int k = 0; k < 1200; ++k) { s.pos.x = k * 0.05; s.vel = {6, 0, 0}; if (k > 1000) s.fall = Fall::WashedOut; t.note(s, {}, false); }
        t.rewind(5);
        s = State();
        for (int k = 600; k < 1500; ++k) { s.pos.x = k * 0.05; s.vel = {6, 0, 0}; t.note(s, {}, false); }
        bool whole = true;
        for (int k = 0; k < 1490; ++k) { const Moment m = t.play(k * dt); whole = whole && std::fabs(m.s.pos.x - k * 0.05) < 0.06 && m.s.fall == Fall::None; }
        CHECK(whole, "a fall that was taken back is not in the ride");
    }
    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    return failed != 0;
}
