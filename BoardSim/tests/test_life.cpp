#include "../core/Life.h"
#include "some_levels.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
using namespace board;
static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

// A rider pulled down the middle of a course at a steady speed, which is all that Life looks at.
struct Outing {
    Course course; Scenery scenery; Life life; std::unique_ptr<Snow> snow = std::make_unique<Snow>(); BoardSim sim;
    int flights = 0, lumps = 0, hares = 0, mostCorners = 0; double ms = 0, worst = 0, prints = 0, loudest[Life::SoundCount] = {};
    Outing(CourseId id) : course(id), scenery(course), life(course, scenery) {
        const Ground g = course.sample(0, 0); sim.reset(g.point, onPlane({1, 0, 0}, g.normal), 5); snow->reset(g.point); life.setLight(daylights[0], nullptr); life.reset(sim.s);
    }
    void ride(double seconds, double speed, double y = 0, double sway = 0) {
        int flying = life.flying(), falling = life.falling(); bool hare = life.hareAbout(); const double from = sim.s.pos.x;
        const int frames = int(seconds * 60);
        for (int i = 0; i < frames; ++i) {
            const double x = from + speed * i / 60, at = y + course.trackCentre(x) + sway * std::sin(x / 9); const Ground g = course.sample(x, at);
            sim.s.vel = (g.point - sim.s.pos) * 60; if (speed == 0) sim.s.vel = {}; sim.s.pos = g.point; sim.s.airborne = true;  // no board in the snow, only what Life does to it
            snow->step(sim.s, sim.tune, g, course, 1.0 / 60);
            const auto t = std::chrono::steady_clock::now();
            life.update(sim.s, *snow, 1.0 / 60); life.draw(*snow, i / 60.0);
            const double ms1 = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); ms += ms1 / frames; worst = std::max(worst, ms1);
            flights += std::max(0, life.flying() - flying); flying = life.flying(); lumps += std::max(0, life.falling() - falling); falling = life.falling();
            hares += life.hareAbout() && !hare; hare = life.hareAbout(); mostCorners = std::max(mostCorners, int(life.mesh.vertices.size())); prints += double(life.printCount()) / frames;
            for (int k = 0; k < Life::SoundCount; ++k) loudest[k] = std::max(loudest[k], life.heard[k]);
            for (const Shape::Vertex& v : life.mesh.vertices) if (!std::isfinite(v.x + v.y + v.z + v.nx + v.ny + v.nz)) { CHECK(false, "a corner is not a number"); return; }
        }
    }
};

int main(int count, char** given) {
    const int only = count > 1 ? std::atoi(given[1]) : -1;  // 0 to 2: a third of the levels, to run three at once
    int number = 0;
    // What lands in the snow is real snow.
    {
        Course c(CourseId::BunnyHill); Snow snow; const Ground g = c.sample(40, 0); snow.reset(g.point); State s; s.pos = g.point; s.airborne = true;
        snow.land(g.point, 0.1, {0, 0, -8}, 0.0018, c);
        double low = 0, high = 0; for (double x = 39.5; x < 40.5; x += 0.04) for (double y = -0.5; y < 0.5; y += 0.04) { low = std::min(low, snow.heightAt(x, y)); high = std::max(high, snow.heightAt(x, y)); }
        CHECK(low < -0.03 && low > -0.13 && high > 0.003, "a lump leaves a dent %.1f cm deep with a rim %.1f cm high", -low * 100, high * 100);
        for (int i = 0; i < 240; ++i) snow.step(s, Tuning{}, g, c, 1.0 / 120);
        CHECK(std::fabs(snow.heapedVolume() + snow.flyingVolume() + snow.packedVolume + snow.lostVolume - snow.addedVolume) < 1e-6, "and no snow is made or lost by it");
        snow.reset(g.point); snow.print(40, 0, 0.4, 0.1, 0.055, 0.045, c); const double once = snow.heapedVolume(); snow.print(40, 0, 0.4, 0.1, 0.055, 0.045, c);
        CHECK(once < 0 && snow.heapedVolume() == once && std::fabs(once + snow.packedVolume) < 1e-9, "pressing a print twice is the same as once");
        Course park(CourseId::Park); for (const Feature& f : park.features) if (f.kind == Feature::Box) { const double x = (f.x0 + f.x1) / 2, y = (f.y0 + f.y1) / 2; snow.reset({x, y, 0}); snow.print(x, y, 0, 0.1, 0.05, 0.04, park); CHECK(snow.heapedVolume() == 0, "no prints on metal"); break; }
    }
    // Something happens on every level, and never much.
    if (FILE* f = std::fopen("BoardSim/data/mountain.bin", "rb")) { std::vector<uint8_t> all; uint8_t part[65536]; for (size_t n; (n = std::fread(part, 1, sizeof part, f)) > 0;) all.insert(all.end(), part, part + n); std::fclose(f); theMountain().load(all.data(), all.size()); }
    for (const Level& l : someLevels()) {
        if (only >= 0 && number++ % 3 != only) continue;
        Outing o(l.id); o.ride(std::min(60.0, o.course.length / 8), 8, l.id == CourseId::TreeRun ? 3 : 0, 2);
        std::printf("%-14s %3.0f s: %3d bird flights, %3d lumps, %d hares, %4.0f prints near, %.3f ms a frame, worst %.2f, %d corners at most\n", l.name, std::min(60.0, o.course.length / 8), o.flights, o.lumps, o.hares, o.prints, o.ms, o.worst, o.mostCorners);
        CHECK(o.ms < 0.5 && o.mostCorners < 40000, "cheap enough");
    }
    // Gusts grow on open runs, and trees end them.
    if (only <= 0) {
        struct Blown { double share = 0, haze = 0, most = 0, start = 0; int grew = 0; };
        const auto blown = [](CourseId id, double speed) {
            Blown b; int frames = 0;
            for (int k = 0; k < 4; ++k) {
                Outing o(id);
                o.life.gusts.tune.every = 13; o.life.gusts.clear();  // more often than in the game, to compare them in less time
                o.ride(1 + k, speed);  // another run of luck
                for (double t = 0; t < std::min(60.0, o.course.length / speed); t += 0.25) {
                    o.ride(0.25, speed, id == CourseId::TreeRun ? 3 : 0, 2);
                    double strongest = 0; for (const Gusts::Gust& g : o.life.gusts.gusts) strongest = std::max(strongest, g.strongest());
                    ++frames; b.share += strongest > 0.4; b.haze += double(o.life.gusts.haze.size()); b.most = std::max(b.most, double(o.life.gusts.haze.size()));
                }
                b.grew += o.life.gusts.started;
            }
            b.share /= frames; b.haze /= frames; return b;
        };
        const Blown open = blown(CourseId::BunnyHill, 6), wood = blown(CourseId::TreeRun, 8);
        std::printf("gusts: open run %d grew, blowing %.0f%% of the time, %.0f bits of haze, %.0f at most; tree run %d, %.0f%%, %.0f, %.0f\n", open.grew, open.share * 100, open.haze, open.most, wood.grew, wood.share * 100, wood.haze, wood.most);
        CHECK(open.grew >= 4 && open.share > 2.5 * wood.share && open.haze > 2.5 * wood.haze, "open runs get far more of them than tree runs");
        // One sent into a row of trees comes out with little left, and one beside it goes on.
        Course flat(CourseId::BunnyHill);
        const auto sent = [&](bool trees) {
            Gusts g; g.clear(); Gusts::Gust one; one.at = {60, -30, 0}; one.way = {0, 1, 0}; one.peak = 1; one.life = 30; one.power.fill(0.8); g.gusts.push_back(one); g.tune.most = g.tune.mostWide = 0; int hits = 0;
            for (int i = 0; i < 60 * 4; ++i) g.update(flat, {60, 0, 0}, {1, 0, 0}, 0, 1 / 60.0, [&](double, double y) { return trees && y > -14 && y < -2 ? 0.6 : 0.0; },
                [&](double x, double y, double within, auto use) { struct T { double x, y, tall, wide; }; if (trees) for (int k = 0; k < 30; ++k) { const T t{48.0 + k % 10 * 2.6, -12.0 + 3 * (k / 10), 7, 1.5}; if (std::hypot(t.x - x, t.y - y) < within) use(t); } },
                [&](const auto&, double, const Vec3&) { ++hits; });
            return std::pair<double, int>{g.gusts.empty() ? 0 : g.gusts[0].strongest(), hits};
        };
        const auto stopped = sent(true), on = sent(false);
        // The ink in one is redrawn twelve times a second, at any frame rate, and is soon gone.
        for (int rate : {30, 60, 144}) {
            Gusts g; g.clear(); Gusts::Gust one; one.at = {60, -30, 0}; one.way = {0, 1, 0}; one.peak = 1; one.life = 30; one.power.fill(0.8); g.gusts.push_back(one); g.tune.most = g.tune.mostWide = 0;
            int drawings = 0; size_t most = 0; double last = -1, oldest = 0;
            for (int i = 0; i < rate * 4; ++i) {
                g.update(flat, {60, 0, 0}, {1, 0, 0}, 0, 1.0 / rate, [](double, double) { return 0.0; }, [](double, double, double, auto) {}, [](const auto&, double, const Vec3&) {});
                if (g.drawing() != last) { last = g.drawing(); ++drawings; }
                most = std::max(most, g.swirls.size()); for (const Gusts::Swirl& s : g.swirls) oldest = std::max(oldest, g.drawing() - s.born);
            }
            CHECK(drawings >= 47 && drawings <= 49 && most >= 2 && oldest < 1.2, "ink swirls at %d frames a second: %d drawings in 4 s, up to %d at once, gone within %.1f s", rate, drawings, int(most), oldest);
        }
        CHECK(stopped.first < 0.05 && stopped.second > 4 && on.first > 0.6, "three rows of trees stop one (%.2f left, %d trees hit), open snow does not (%.2f)", stopped.first, stopped.second, on.first);
    }
    // Birds sit still for someone who does, and leave for someone who comes close.
    {
        Outing o(CourseId::TreeRun); o.ride(3, 0); const int sat = o.life.sitting();
        CHECK(sat >= 4, "birds are about at the start: %d", sat);
        o.ride(40, 9); CHECK(o.flights >= 4, "riding past sends them off: %d", o.flights);
        o.ride(12, 0); CHECK(o.life.flying() <= 1, "and they all find somewhere to sit again, %d still flying", o.life.flying());
    }
    // The hare sits until you are near, then runs and leaves prints.
    {
        Outing o(CourseId::TreeRun); o.ride(1, 6); double ran = 0;
        for (int k = 0; k < 40 && ran < 8; ++k) { o.life.hareNow(); o.ride(0.5, 6); if (o.life.hareAbout()) { const Vec3 a = o.life.harePlace(); o.ride(4, 6); if (o.life.hareAbout()) ran = std::max(ran, length(o.life.harePlace() - a)); } }
        CHECK(ran > 8, "a hare runs %.0f m from the rider", ran);
    }
    // Bears keep off the way ahead, whichever they are doing, and leave tracks. None come to the bunny hill.
    if (only <= 0) {
        int came = 0, tries = 0; double nearest = 1e9, farthest = 0; int prints = 0; bool seen[6] = {};
        for (CourseId id : {CourseId::TreeRun, CourseId::Gully, CourseId::LongCarve, CourseId::Mountain}) for (int k = 0; k < 3; ++k) {
            Outing o(id); ++tries; o.ride(1 + k, 8); o.life.bearNow(); bool here = false; Vec3 first;
            for (int i = 0; i < 80; ++i) { o.ride(0.25, 8, 0, 2); if (!o.life.bearCount()) { if (here) break; o.life.bearNow(); continue; }
                const Vec3 at = o.life.bearPlace(); if (!here) { first = at; ++came; } here = true; seen[o.life.bearDoing()] = true;
                nearest = std::min(nearest, std::hypot(at.x - o.sim.s.pos.x, at.y - o.sim.s.pos.y)); farthest = std::max(farthest, length(at - first)); }
            prints = std::max(prints, o.life.printCount());
        }
        CHECK(came >= tries * 2 / 3, "a bear can be found on most wild hills: %d of %d", came, tries);
        CHECK(nearest > 4, "and none comes closer than %.1f m", nearest);
        CHECK(farthest > 15 && seen[4] && seen[5], "they walk and run, up to %.0f m", farthest);
        Outing o(CourseId::BunnyHill); o.life.bearNow(); o.ride(20, 8); CHECK(o.life.bearCount() == 0, "none on the bunny hill");
    }
    // Riding through the snowman scatters it, and a restart puts it back.
    if (only <= 0) {
        Outing o(CourseId::BunnyHill); CHECK(o.life.thingCount() == 1, "a snowman stands by the bunny hill");
        const Vec3 at = o.life.thingPlace(0); const double off = at.y - o.course.trackCentre(at.x); CHECK(std::fabs(off) > 7, "%.1f m off the middle", off);
        o.ride(at.x / 8 + 0.1, 8, off); CHECK(o.life.thingCount() == 0 && o.lumps > 6, "riding into it scatters it: %d lumps", o.lumps);
        o.life.reset(o.sim.s); CHECK(o.life.thingCount() == 1, "and it is back next time");
    }
    // Snowballs start on steep, sunny snow, grow as they roll and leave a trail. Flat and packed ground has none.
    if (only <= 0) {
        int rolled = 0, old = 0, dented = 0; double small = 1, big = 0;
        for (CourseId id : {CourseId::TopToBottom, CourseId::Knuckles, CourseId::Mountain}) {
            Outing o(id); o.ride(id == CourseId::Mountain ? 40 : 10, 9, id == CourseId::Mountain ? 30 : 9);
            for (int k = 0; k < 70; ++k) {
                if (!o.life.rolling()) { o.life.rollNow(); o.ride(0.05, 0); if (!o.life.rolling()) { o.ride(0.5, 8, id == CourseId::Mountain ? 30 : 9); continue; } ++rolled; }
                const Vec3 a = o.life.rollPlace(); small = std::min(small, o.life.rollSize()); o.ride(1.5, 0); big = std::max(big, o.life.rollSize());
                double low = 0; for (double x = -0.5; x < 1; x += 0.04) for (double y = -0.5; y < 0.5; y += 0.04) low = std::min(low, o.snow->heightAt(a.x + x, a.y + y)); dented += low < -0.004;
            }
            old += o.life.rested();
        }
        CHECK(rolled > 2 && dented > 5 && big > small + 0.02, "%d snowballs roll, mark the snow and grow from %.1f to %.1f cm", rolled, small * 100, big * 100);
        CHECK(old > 5, "%d lie where they came to rest", old);
        Outing o(CourseId::BunnyHill); o.ride(5, 5); for (int k = 0; k < 20; ++k) { o.life.rollNow(); o.ride(0.5, 5); }
        CHECK(o.life.rolling() == 0, "none on the bunny hill");
    }
    // The ride is the same with all of it going on: Life takes a const State, so there is nothing to test beyond that.
    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    return failed != 0;
}
