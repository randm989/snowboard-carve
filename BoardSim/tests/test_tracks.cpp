// The player's own marks on the open mountain. Run from the repository root: it reads BoardSim/data/mountain.bin.
#include "../core/TrailRider.h"
#include "../core/Tracks.h"
#include <chrono>
#include <cstdio>
#include <thread>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

struct Down { int falls = 0; double seconds = 0; };

// Top to bottom, getting up after a fall, noting the ride.
static Down ride(const Mountain& m, const Trail& t, double offset, Tracks& tracks) {
    Down d;
    double from = 0;
    while (from < double(t.points.size()) - 25 && d.falls < 25) {
        BoardSim sim;
        TrailRider rider;
        rider.start(t, from);
        rider.offset = offset;
        const auto &a = t.points[size_t(from)], &b = t.points[size_t(from) + 6];
        const Ground g = m.sample(a.x, a.y);
        sim.reset(g.point, onPlane({b.x - a.x, b.y - a.y, 0}, g.normal), 5);
        for (int i = 0; i < 120 * 400 && !rider.finished() && sim.s.fall == Fall::None; ++i) {
            sim.step(rider.ride(sim.s, sim.tune, 1.0 / 120), m.sample(sim.s.pos.x, sim.s.pos.y), m, 1.0 / 120);
            tracks.note(sim.s);
            d.seconds += 1.0 / 120;
            if (i > 600 && length(sim.s.vel) < 0.3) break;
        }
        if (rider.finished()) break;
        ++d.falls;
        from = rider.at + 8;
    }
    return d;
}

static double packedAlong(const Mountain& m, const Trail& t) {
    double sum = 0;
    int n = 0;
    for (const auto& p : t.points) if (m.groomed(p.x, p.y) < 0.05) { sum += m.packed(p.x, p.y); ++n; }
    return sum / std::max(1, n);
}

int main() {
    std::vector<uint8_t> data(1 << 25);
    FILE* f = std::fopen("BoardSim/data/mountain.bin", "rb");
    data.resize(f ? std::fread(data.data(), 1, data.size(), f) : 0);
    if (f) std::fclose(f);
    Mountain m;
    if (!m.load(data.data(), data.size())) { std::printf("FAIL  the saved mountain loads\n"); return 1; }

    struct Result { Down first, last; double once = 0, five = 0, all = 0; int falls = 0; };
    std::vector<size_t> lines;
    for (size_t i = 0; i < m.trails.size(); ++i) if (!m.trails[i].groomed && m.trails[i].name != peak::name) lines.push_back(i);  // this rider can't get down the black: test_peak has one who can
    std::vector<Result> own(lines.size()), more(lines.size());  // a new line in untouched snow, and more rides on a worn one
    const int rides = 20;
    std::vector<std::thread> crew;
    for (size_t w = 0; w < 4; ++w)
        crew.emplace_back([&, w] {
            for (size_t job = w; job < lines.size() * 2; job += 4) {
                const Trail& t = m.trails[lines[job / 2]];
                Mountain mine = m;
                if (job % 2 == 0) mine.wear = Wear{};
                Tracks tracks;
                Result& r = (job % 2 == 0 ? own : more)[job / 2];
                for (int n = 0; n < rides; ++n) {
                    r.last = ride(mine, t, 1.2 * (grow::chance(n, 1, 7) - 0.5), tracks);
                    if (n == 0) r.first = r.last;
                    r.falls += r.last.falls;
                    tracks.press(mine);
                    if (n == 0) r.once = packedAlong(mine, t);
                    if (n == 4) r.five = packedAlong(mine, t);
                }
                r.all = packedAlong(mine, t);
            }
        });
    for (auto& t : crew) t.join();
    for (size_t i = 0; i < lines.size(); ++i) {
        const Result &o = own[i], &p = more[i];
        const char* name = m.trails[lines[i]].name.c_str();
        CHECK((o.once > 0.08 && o.five > 0.3 && o.five > o.once) || o.once > 0.9, "%s from untouched snow: packed %.2f after one ride, %.2f after five, %.2f after twenty", name, o.once, o.five, o.all);
        const double allowed = 2.6 * std::max(1.0, double(m.trails[lines[i]].points.size()) / 1500);  // a longer line has more places to fall
        const double fresh = double(o.falls) / rides, old = double(p.falls) / rides;
        CHECK(fresh <= allowed && old <= allowed, "  and stays rideable: %.2f falls a ride on a new line, %.2f on the old one; %.0f s then %.0f s", fresh, old, p.first.seconds, p.last.seconds);
    }

    // One ride, saved and laid on a fresh mountain.
    const Trail& t = m.trails[lines[0]];
    Mountain mine = m, again = m;
    Tracks tracks, kept;
    ride(mine, t, 0.8, tracks);
    const size_t passes = tracks.ride().size();
    const std::vector<Pass> sent = tracks.ride();
    const std::vector<uint8_t> before = mine.save();
    CHECK(before == m.save(), "the snow does not change during a ride");
    const auto begun = std::chrono::steady_clock::now();
    tracks.press(mine);
    std::printf("      pressing %zu moments took %.0f ms\n", passes, std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count() * 1000);
    CHECK(mine.save() != before && !tracks.press(mine), "it changes once the ride is over, and only once");
    const std::vector<uint8_t> saved = tracks.save(mine);
    CHECK(kept.load(again, saved.data(), saved.size()), "a ride of %.0f m is kept in %.0f kB", double(t.points.size()), double(saved.size()) / 1000);
    double off = 0;
    for (const auto& p : t.points) for (double s = -3; s <= 3; s += 0.5) off = std::max(off, std::fabs(mine.hill(p.x, p.y + s) - again.hill(p.x, p.y + s)));
    CHECK(off < 0.0025, "loaded marks lie within %.1f mm of the ones saved", off * 1000);
    CHECK(kept.save(again) == saved, "and save to the same file");
    CHECK(!kept.load(again, saved.data(), saved.size() - 5), "a damaged file is refused");
    Mountain friends = m;
    Tracks other;
    other.press(friends, sent);
    CHECK(friends.save() == mine.save(), "a friend who presses the same ride gets the same snow");
    tracks.clear(mine);
    CHECK(mine.save() == before, "clearing brings the old mountain back");

    std::printf("%d failed\n", failed);
    return failed != 0;
}
