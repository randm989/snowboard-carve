// Rides with the other people on every hill and checks that they behave. Run from the repository root.
//   test_riders            all of it
//   test_riders <key>      one level, and what everybody does on it
#include "../core/Riders.h"
#include "some_levels.h"
#include <chrono>
#include <cstdio>
#include <set>
#include <cstring>
#include <map>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++failed; std::printf("%s  ", ok_ ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static const double DT = 1.0 / 120;

struct Report {
    double people = 0, minutes = 0, moving = 0, resting = 0, down = 0, off = 0, millis = 0, worst = 0, marks = 0, corners = 0;
    int events[Riders::Event::WhatCount] = {};
    int struck = 0, frames = 0;
    std::map<std::string, int> falls;
    bool finished = false;
};

// The player rides down like anybody else, and gets up again after a fall.
static Report ride(CourseId id, unsigned seed, double seconds, bool tell = false, int trail = -1) {
    const Course c(id);
    Report r;
    Snow snow;
    BoardSim me;
    Ground g = c.start();
    std::unique_ptr<Pilot> pilot;
    TrailRider guide;
    if (c.mountain) {
        const Trail& t = c.mountain->trails[size_t(trail)];
        g = c.sample(t.points[40].x, t.points[40].y);
        me.reset(g.point, onPlane({1, 0, 0}, g.normal), 3);
        guide.start(t, 40);
    } else {
        me.reset(g.point, onPlane({1, 0, 0}, g.normal), 2);
        pilot = std::make_unique<Pilot>(c, skills::expert, seed);
    }
    snow.reset(g.point);
    auto riders = std::make_unique<Riders>(c);
    for (unsigned i = 0; i < seed; ++i) riders->reset(me.s);  // another set of people each time
    for (int i = 0; i < seconds * 120; ++i) {
        const State& s = me.s;
        const auto from = std::chrono::steady_clock::now();
        const Ground under = c.sample(s.pos.x, s.pos.y);
        if (s.fall == Fall::None) {
            if (s.pos.x < c.length + 5 && !(c.mountain && guide.finished())) me.step(c.mountain ? guide.ride(s, me.tune, DT) : (*pilot)(s, DT), under, c, DT); else { r.finished = true; me.s.vel = {}; }
        }
        else { const Vec3 at = s.pos; me.reset(at, onPlane({1, 0, 0}, under.normal), 2); }
        snow.step(me.s, me.tune, under, c, DT);
        const auto start = std::chrono::steady_clock::now();
        (void)from;
        riders->step(me.s, me.tune, under, snow, DT);
        if (i % 2 == 1) { riders->draw(snow, me.s.pos + Vec3{-4.6, 0, 2.2}, {1, 0, 0}, 2 * DT); ++r.frames; r.corners += double(riders->mesh.vertices.size()); }
        const double took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        r.millis += took;
        r.worst = std::max(r.worst, took);
        if (riders->struck) { ++r.struck; riders->struck = false; }
        for (const Riders::Event& e : riders->events) {
            ++r.events[e.what];
            const Riders::Person* who = nullptr;
            for (auto& p : riders->people()) if (p->id == e.who) who = p.get();
            if (e.what == Riders::Event::Fell && who) for (Trait t : who->traits) ++r.falls[nameOf(t)];
            static const char* const what[] = {"fell", "got up", "startled", "passed the player", "was passed", "sat down", "set off", "waits for a friend", "friend arrived", "waved", "jumped", "landed", "bumped"};
            if (tell && who) std::printf("%6.1f s  #%-3d x %5.0f y %5.0f %4.0f m off  %-19s %s\n", i * DT, e.who, e.where.x, e.where.y, e.away, what[e.what], who->describe().c_str());
        }
        riders->events.clear();
        for (auto& p : riders->people()) {
            r.minutes += DT / 60;
            r.moving += p->doing == Riders::Doing::Ride ? DT / 60 : 0;
            r.down += p->doing == Riders::Doing::Fallen ? DT / 60 : 0;
            r.resting += p->doing == Riders::Doing::Sit || p->doing == Riders::Doing::Stand ? DT / 60 : 0;
            if (!std::isfinite(p->sim.s.pos.x + p->sim.s.pos.z + p->sim.s.lean)) { ++failed; std::printf("FAIL  a rider flew off the numbers\n"); return r; }
        }
        r.people += double(riders->people().size()) * DT / seconds;
    }
    return r;
}

// Going back to a spot keeps the people who are about, so nobody may gain speed for as long as they last.
// The fastest anybody went, over eight returns.
static double fastest(CourseId id) {
    const Course course(id, 1);
    Riders riders(course);
    Snow snow;
    const Tuning ride;
    State me;
    double top = 0;
    const auto put = [&](double x) {
        const Ground g = course.sample(x, course.startY);
        me.pos = g.point;
        me.up = g.normal;
        me.vel = onPlane({8, 0, 0}, g.normal);
        return g;
    };
    put(20);
    riders.reset(me);
    for (int round = 0; round < 9; ++round) {
        for (int i = 0; i < 12 * 120; ++i) {
            const Ground g = put(20 + (round ? 40 : 0) + i * 8 * DT);
            riders.step(me, ride, g, snow, DT);
            if (i % 4 == 0) riders.draw(snow, me.pos, {1, 0, 0}, 4 * DT);
            riders.events.clear();
            for (auto& p : riders.people()) top = std::max(top, length(p->sim.s.vel));
        }
        put(60);
        riders.restored(me);
    }
    return top;
}

// Everything about somebody that should never change.
static std::string profile(const Riders::Person& p) {
    const rider::Outfit& o = p.outfit;
    char text[256];
    std::snprintf(text, sizeof text, "%s %d %.2f, %.3f %.3f %.3f %d %d %d %d", nameOf(p.manner), p.voice, p.pitch, o.jacket, o.trousers, o.tall, o.hat, o.cut, o.pattern, o.pack);
    std::string all = text;
    for (Trait t : p.traits) all += std::string(" ") + nameOf(t);
    return all;
}

// The same people after every restart, in a new game too, each with the same clothes, ways and voice.
static void sameFaces(CourseId id) {
    std::map<int, std::string> known;
    std::set<int> crew;
    int changed = 0, twins = 0, met = 0, strangers = 0;
    for (int game = 0; game < 2; ++game) {
        Course course(id, 1);
        Riders riders(course);
        Snow snow;
        for (int k = 0; k < 4; ++k) {
            BoardSim sim;
            const Ground at = course.sample(5, course.startY);
            sim.reset(at.point, onPlane({1, 0, 0}, at.normal), 2);
            riders.reset(sim.s);
            std::set<int> now;
            for (auto& p : riders.people()) now.insert(p->who);
            if (!game && !k) crew = now;
            for (int who : now) strangers += !crew.count(who);
            Pilot pilot(course, Skill{"p", 0.12, 0.010, 6, 0.85, 0.8, 8, 1.1, 2, 0}, unsigned(k + 1 + 10 * game));
            for (int i = 0; i < 120 * 25 * (k + 1); ++i) {  // away for longer each time, so that others come and go
                const Ground g = course.sample(sim.s.pos.x, sim.s.pos.y);
                sim.step(pilot(sim.s, 1.0 / 120), g, 1.0 / 120);
                riders.step(sim.s, sim.tune, g, snow, 1.0 / 120);
                if (i % 2) continue;
                riders.draw(snow, sim.s.pos, {1, 0, 0}, 1.0 / 60);
                riders.events.clear();
                std::set<int> here;
                for (auto& p : riders.people()) {
                    twins += !here.insert(p->who).second;
                    const auto was = known.emplace(p->who, profile(*p));
                    met += was.second;
                    changed += was.first->second != profile(*p);
                }
            }
        }
    }
    std::printf("  %s: %d people met over eight rides, %d there at the start of each\n", levelOf(id).name, met, int(crew.size()));
    CHECK(changed == 0, "everybody keeps their clothes, ways and voice");
    CHECK(twins == 0, "nobody is in two places at once");
    CHECK(strangers <= int(crew.size()), "the same people are about after a restart");
}

int main(int argc, char** argv) {
    std::vector<uint8_t> data(1 << 25);
    FILE* f = std::fopen("BoardSim/data/mountain.bin", "rb");
    data.resize(f ? std::fread(data.data(), 1, data.size(), f) : 0);
    if (f) std::fclose(f);
    CHECK(theMountain().load(data.data(), data.size()), "the mountain loads");
    std::printf("\n  level          people  rides  rests  down  falls/min jumps  passed/by  startled  hit  ms/s  worst ms  corners  (a minute is one person's minute)\n");
    for (const Level& l : someLevels()) for (int way = 0; way < (l.id == CourseId::Mountain ? 2 : 1); ++way) {
        if (argc > 1 && std::strcmp(argv[1], l.key)) continue;
        Report sum;
        const int runs = argc > 1 ? 1 : 2;
        const double seconds = argc > 2 ? std::atof(argv[2]) : 60;
        for (int k = 0; k < runs; ++k) {
            const Report r = ride(l.id, unsigned(k + 1 + (argc > 3 ? std::atoi(argv[3]) : 0)), seconds, argc > 1, way ? 2 : 0);
            sum.people += r.people / runs; sum.minutes += r.minutes; sum.moving += r.moving; sum.resting += r.resting; sum.down += r.down;
            sum.millis += r.millis / runs / seconds; sum.worst = std::max(sum.worst, r.worst); sum.struck += r.struck; sum.corners += r.corners / std::max(1, r.frames) / runs;
            for (int e = 0; e < Riders::Event::WhatCount; ++e) sum.events[e] += r.events[e];
            for (auto& a : r.falls) sum.falls[a.first] += a.second;
        }
        const double m = std::max(1e-9, sum.minutes);
        std::printf("  %-14s %5.1f  %4.0f%%  %4.0f%%  %3.0f%%  %6.2f  %6.2f  %5d %3d  %6d  %4d  %5.1f  %6.2f  %7.0f", way ? "  in the trees" : l.key, sum.people, 100 * sum.moving / m, 100 * sum.resting / m, 100 * sum.down / m,
                    sum.events[Riders::Event::Fell] / std::max(1e-9, sum.moving), sum.events[Riders::Event::Jumped] / m, sum.events[Riders::Event::PassedPlayer], sum.events[Riders::Event::PlayerPassed],
                    sum.events[Riders::Event::Startled], sum.struck, sum.millis, sum.worst, sum.corners);
        for (auto& a : sum.falls) std::printf("  %s %d", a.first.c_str(), a.second);
        std::printf("\n");
    }
    if (argc == 1) for (CourseId id : {CourseId::BunnyHill, CourseId::LongCarve, CourseId::TopToBottom}) {
        const double top = fastest(id);
        std::printf("  %s, fastest anybody went over eight returns: %.1f m/s\n", levelOf(id).name, top);
        CHECK(top < 25, "nobody gets faster and faster");
        sameFaces(id);
    }
    std::printf(failed ? "\n%d FAILED\n" : "\nall good\n", failed);
    return failed != 0;
}
