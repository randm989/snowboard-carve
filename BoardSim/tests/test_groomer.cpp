// The snowcats: they groom every run in an evening, wipe the day's tracks and leave the tree lines alone. Run from the repository root:
//   g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_groomer.cpp -o test_groomer && ./test_groomer
#include "../core/Courses.h"
#include "../core/Riders.h"
#include <chrono>
#include <cstdio>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static State at(const Course& c, double x, double y, double speed) {
    BoardSim sim;
    const Ground g = c.sample(x, y);
    sim.reset(g.point, onPlane({1, 0, 0}, g.normal), speed);
    return sim.s;
}

int main() {
    std::vector<uint8_t> data(1 << 25);
    FILE* f = std::fopen("BoardSim/data/mountain.bin", "rb");
    data.resize(f ? std::fread(data.data(), 1, data.size(), f) : 0);
    if (f) std::fclose(f);
    if (!theMountain().load(data.data(), data.size())) return 1;
    const Course c(CourseId::Mountain);
    const Mountain& m = *c.mountain;
    const double day = 24 * 1500000.0;  // hours count from a far-off date

    Groomer cats(m);
    cats.set(day + 12);
    CHECK(cats.cats({0, 0, 0}, 1e9).empty() && !cats.working(), "no cats at noon");
    cats.set(day + 18);
    const auto all = cats.cats({0, 0, 0}, 1e9);
    double off = 0, steep = 1, fastest = 0;
    for (const auto& cat : all) { off = std::max(off, 1 - m.groomed(cat.pos.x, cat.pos.y)); steep = std::min(steep, cat.up.z); }
    CHECK(all.size() >= 12 && off < 0.5 && steep > 0.8, "%zu cats at six, every one on a groomed run", all.size());
    cats.set(day + 18 + 0.4 / 60);  // 24 minutes of the mountain's take a real one at dusk, so this is a second
    const auto later = cats.cats({0, 0, 0}, 1e9);
    for (size_t i = 0; i < all.size(); ++i) fastest = std::max(fastest, length(later[i].pos - all[i].pos));
    CHECK(fastest > 3 && fastest < 10, "they drive %.1f m/s at most", fastest);

    // What the cats show and what they wipe must agree: just behind one the snow has been passed, just ahead it has not.
    int right = 0, asked = 0;
    for (const auto& cat : later) for (double d : {-9.0, 9.0}) {
        const Vec3 p = cat.pos + cat.way * d;
        if (m.groomed(p.x, p.y) < 0.9 || cats.bed(p.x, p.y).along < 0.02 || cats.bed(p.x, p.y).along > 0.98) continue;
        ++asked;
        right += (cats.passed(p.x, p.y) > cats.stamp() - 1) == (d < 0);
    }
    CHECK(asked > 20 && right > 0.9 * asked, "the snow behind a cat is groomed and ahead of it not, at %d of %d spots", right, asked);

    int runs = 0, done = 0, lines = 0, spared = 0;
    cats.set(day + 19);
    for (const Trail& t : m.trails) for (size_t i = 0; i < t.points.size(); i += 9) {
        const Trail::Point& p = t.points[i];
        const bool gone = cats.gone(p.x, p.y, float(12));
        if (t.groomed) { ++runs; done += gone; } else if (m.groomed(p.x, p.y) < 0.5) { ++lines; spared += !gone; }
    }
    CHECK(done > 0.99 * runs, "by seven all runs are groomed: %d of %d spots", done, runs);
    CHECK(lines > 1000 && spared == lines, "and no line through the trees is, at %d spots", lines);
    CHECK(!cats.gone(m.trails[0].points[300].x, m.trails[0].points[300].y, cats.stamp()), "a track laid after them stays");

    // The day's tracks, in the fine snow and as lines, on a run and beside it.
    Riders riders(c);
    Snow snow;
    const Trail& run = m.trails[0];
    size_t spot = 600;  // where it goes straight down, so that a line down the hill stays on it
    while (std::fabs(run.points[spot + 25].y - run.points[spot - 25].y) > 4) ++spot;
    const double x = run.points[spot].x, y = run.points[spot].y;
    double wood = y;
    while (m.groomed(x, wood) > 0) wood += 0.5;
    State s = at(c, x, y, 0);
    s.pos = c.sample(x, y + 6).point;
    snow.reset(s.pos);
    riders.hours = day + 16;
    riders.reset(s, true);
    riders.draw(snow, s.pos, {1, 0, 0}, 1 / 60.0);
    std::vector<TrackMark> ride;
    for (double line : {y + 2.0, wood + 1}) for (int i = 0; i < 100; ++i) {
        TrackMark t;
        t.pos = c.sample(x - 15 + i * 0.45, line).point;
        t.wide = 0.2f, t.deep = 0.06f, t.ink = 0.5f, t.joined = i > 0, t.born = riders.groomer->stamp();
        ride.push_back(t);
    }
    oldTracks().add(ride, [](double, double) { return true; });
    riders.draw(snow, s.pos, {1, 0, 0}, 0.2);
    CHECK(snow.heightAt(x, y + 2) < -0.01 && snow.heightAt(x, wood + 1) < -0.01, "tracks of the day are cut in, %.0f mm on the run and %.0f beside it", -1000 * snow.heightAt(x, y + 2), -1000 * snow.heightAt(x, wood + 1));
    double worst = 0;
    int left = 0;
    for (double h = 16; h < 19.05; h += 0.4 / 60 / 30) {  // 30 pictures a second
        const auto begun = std::chrono::steady_clock::now();
        riders.hours = day + h;
        riders.draw(snow, s.pos, {1, 0, 0}, 1 / 30.0);
        worst = std::max(worst, std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count() * 1000);
    }
    for (const TrackMark& t : oldTracks().rides.back()) left += !t.wiped();
    CHECK(snow.heightAt(x, y + 2) == 0 && snow.heightAt(x, wood + 1) < -0.01, "after the evening the run is smooth and the snow beside it as it was");
    CHECK(left == 100, "the line on the run is gone and the one beside it is not, %d marks", left);
    CHECK(worst < 6, "an evening costs %.1f ms in its worst frame", worst);

    // Riding into one is a fall. Somebody who lies in the way is driven round.
    riders.hours = day + 18;
    riders.draw(snow, s.pos, {1, 0, 0}, 0);
    const auto near = riders.groomer->cats(s.pos, 1e9);
    State in = at(c, near[4].pos.x - 1, near[4].pos.y, 8);
    riders.reset(in, true);
    riders.draw(snow, in.pos, {1, 0, 0}, 0);
    CHECK(riders.groomer->hit(in), "riding into a cat is noticed");
    in.pos = in.pos + near[4].way * 30;
    in.vel = {};
    riders.reset(in, true);
    int hits = 0;
    for (int i = 0; i < 12 * 30; ++i) { riders.hours += 0.4 / 60 / 30; riders.draw(snow, in.pos, {1, 0, 0}, 1 / 30.0); hits += riders.groomer->hit(in); }
    CHECK(hits == 0, "a cat drives round somebody who stands in its way");
    // Wherever that is: in bends too, and a little to either side of its middle.
    int over = 0, tried = 0;
    for (size_t k = 0; k < near.size(); k += 2) for (double aside : {-1.5, 0.0, 1.5}) {
        riders.hours = day + 18;
        riders.draw(snow, in.pos, {1, 0, 0}, 0);
        const auto& cat = near[k];
        for (const auto& later : [&] { riders.groomer->set(day + 18 + 5.0 * 0.4 / 60); return riders.groomer->cats(s.pos, 1e9); }()) if (later.run == cat.run && later.part == cat.part && later.lane == cat.lane) {
            State who = at(c, later.pos.x, later.pos.y + aside, 0);
            riders.hours = day + 18;
            riders.reset(who, true);
            ++tried;
            bool caught = false;
            for (int i = 0; i < 9 * 30; ++i) { riders.hours += 0.4 / 60 / 30; riders.groomer->set(riders.hours); riders.groomer->update(who, snow, 1 / 30.0); caught = caught || riders.groomer->hit(who); }
            over += caught;
        }
    }
    CHECK(tried > 30 && over == 0, "nor over anybody else, in bends or beside its middle: %d of %d", over, tried);
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
