#include "Machine.h"

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

// Each player's own machine has the last word on their own ride. A guest rides to the last bit as they would alone, whatever
// becomes of the host, and the host's snow never moves the ground close to them.
int main() {
    readMountain();
    struct Case { const char* what; Weather weather; double cut, leaves; bool marks; };
    Weather awful{"awful", 0.4, 0.4, 0.3, 0.01, 1.0};
    for (const Case& c : {Case{"hardly any connection", awful, 0, 0, false},
                          Case{"host unplugged after 8 s", weathers[1], 8, 0, false}, Case{"host leaves after 8 s", weathers[1], 0, 8, false},
                          Case{"host's snow comes late", awful, 0, 0, true}}) {
        Air air;
        air.weather = weathers[0];
        AirLink a(air, 1), b(air, 2);
        Machine host(0), guest(0), alone(0);
        host.most = 0;  // they only watch, so that no fresh track of theirs is there to be felt
        host.go(mountain);
        guest.firstLine = alone.firstLine = 1;
        if (c.marks) {  // somebody has often gone where the guest is about to ride
            std::vector<int> lines;
            for (size_t i = 0; i < host.m.trails.size(); ++i) if (!host.m.trails[i].groomed) lines.push_back(int(i));
            const Trail& t = host.m.trails[size_t(lines[1])];
            std::vector<Pass> old;
            for (size_t i = 0; i + 1 < t.points.size(); ++i) { const auto &p = t.points[i], &q = t.points[i + 1]; old.push_back({p.x, p.y, 4 * (q.x - p.x), 4 * (q.y - p.y), 0.5, 0.1, std::hypot(q.x - p.x, q.y - p.y)}); }
            for (int n = 0; n < 3; ++n) host.tracks.press(host.m, old);
        }
        host.with.host(a, "Ada", mountain, *host.course, 0);
        guest.with.join(b, 1, "Ben", 0);
        if (c.marks) guest.longest = 30;
        long frames = 0, same = 0;
        bool begun = false, came = false;
        double arrived = 0, now = 0;
        for (long k = 0; now < 40; ++k) {
            now = double(k) * dt;
            air.now = now;
            if (begun) air.weather = c.weather;
            if (begun) for (auto& w : air.ways) w.second->weather = c.weather;
            if (c.cut > 0 && now > c.cut) air.cut[1] = true;
            if (c.leaves > 0 && now > c.leaves && host.with.stage() == Together::Hosting) host.with.leave();
            host.step(now);
            guest.step(now);
            if (guest.course && !begun) { begun = true; alone.go(mountain); alone.step(now); }
            else if (begun) alone.step(now);
            if (k % 2) {
                host.frame(now);
                const uint32_t had = guest.with.pressed();
                guest.frame(now);
                if (!came && guest.with.pressed() > had) { came = true; arrived = now; }
            }
            if (begun && guest.rides == 0 && alone.rides == 0) {
                ++frames;
                const State &g = guest.sim.s, &o = alone.sim.s;
                same += g.pos.x == o.pos.x && g.pos.y == o.pos.y && g.pos.z == o.pos.z && g.vel.x == o.vel.x && g.lean == o.lean && g.fall == o.fall;
            }
            if (begun && (guest.rides > 0 || alone.rides > 0) && !(c.marks && !came)) break;
        }
        if (c.marks) CHECK(came && guest.shifted < 0.003, "%s: it was laid down at %.1f s, and the ground near the guest moved %.1f mm at most while they rode", c.what, arrived, guest.shifted * 1000);
        else CHECK(frames > 2400 && same == frames, "%s: the same as alone in %ld of %ld steps (%.0f s)", c.what, same, frames, double(frames) * dt);
    }
    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    return failed != 0;
}
