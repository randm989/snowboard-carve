// The moments between people (Riders::Moment), each asked for on some hills, and what came of it.
//   moments                 a table
//   moments <n> <level>     one of them, told step by step
#include "../core/Life.h"
#include "../core/Riders.h"
#include "../tests/some_levels.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace board;
using M = Riders::Moment;

int main(int argc, char** argv) {
    const int only = argc > 1 ? std::atoi(argv[1]) : 0;
    static const char* const events[] = {"fell", "got up", "startled", "passed player", "player passed", "sat", "set off", "waits", "friend came", "waved", "jumped", "landed", "bumped", "LENDS", "THANKS", "SNAPS", "CHEERED", "FELL OUT", "IS OKAY", "PIZZA", "GIRAFFE", "TOO FAST", "EARL", "HYPE", "STUCK", "GROAN", "MEH"};
    for (const CourseId id : {CourseId::BunnyHill, CourseId::Sidewinder, CourseId::LongCarve, CourseId::TopToBottom, CourseId::BigPark, CourseId::BigParkTwo}) {
        if (argc > 2 && std::strcmp(argv[2], levelOf(id).key)) continue;
        const Course c(id);
        const Scenery scenery(c);
        for (int m = 1; m <= int(M::Bros); ++m) {
            if (only && m != only) continue;
            Snow snow;
            BoardSim me;
            const Ground g = c.start();
            me.reset(g.point, onPlane({1, 0, 0}, g.normal), 2);
            Pilot pilot(c, skills::expert, 3);
            snow.reset(g.point);
            Riders riders(c);
            Life life(c, scenery);
            riders.reset(me.s);
            life.reset(me.s);
            int counts[Riders::Event::WhatCount] = {}, falls = 0;
            double near = 1e9, began = -1, ended = -1;
            size_t cast = 0, flashes = 0, before = 0;
            for (int i = 0; i < 120 * 75 && me.s.pos.x < c.length - 40; ++i) {
                const State& s = me.s;
                const Ground under = c.sample(s.pos.x, s.pos.y);
                if (s.fall != Fall::None) { ++falls; const Vec3 at = s.pos; me.reset(at, onPlane({1, 0, 0}, under.normal), 4); }
                me.step(pilot(s, 1 / 120.0), under, c, 1 / 120.0);
                if (i == 120 * 5) riders.wish = M(m);
                riders.step(me.s, me.tune, under, snow, 1 / 120.0);
                if (i % 2) continue;
                riders.draw(snow, me.s.pos + Vec3{-4.6, 0, 2.2}, {1, 0, 0}, 1 / 60.0);
                life.update(me.s, snow, 1 / 60.0);
                life.draw(snow, i / 120.0);
                const bool on = riders.playing() == M(m);
                if (on && began < 0) began = i / 120.0;
                if (began >= 0 && !on && ended < 0) ended = i / 120.0;
                if (on) {
                    cast = std::max(cast, riders.cast_of().size());
                    for (int who : riders.cast_of()) if (const auto* p = riders.person(who)) {
                        near = std::min(near, length(p->sim.s.pos - s.pos));
                        if (argc > 2 && i % 120 == 0) std::printf("   %5.1f who %d doing %d at %.0f,%.1f from player, v %.1f, aims %.1f, %s\n", i / 120.0, who, int(p->doing), p->sim.s.pos.x - s.pos.x, p->sim.s.pos.y - s.pos.y, length(p->sim.s.vel), p->aims, p->gliding ? "glides" : "");
                    }
                }
                if (riders.flashes().size() > before) ++flashes;
                before = riders.flashes().size();
                for (const auto& e : riders.events) {
                    ++counts[e.what];
                    if (argc > 2 && (e.what >= Riders::Event::Lends || e.what == Riders::Event::Jumped)) std::printf("   %5.1f %s by %d, %.0f m away (%.0f ahead)\n", i / 120.0, events[e.what], e.who, e.away, e.where.x - s.pos.x);
                }
                riders.events.clear();
            }
            std::printf("%-14s %-10s %5.1f to %5.1f s, %zu people, nearest %4.1f m, %zu flashes, falls %d:", levelOf(id).key, Riders::nameOfMoment(M(m)), began, ended, cast, near, flashes, falls);
            for (int e = Riders::Event::Lends; e < Riders::Event::WhatCount; ++e) if (counts[e]) std::printf(" %s %d", events[e], counts[e]);
            std::printf(riders.played[m] ? "\n" : "  (never)\n");
        }
    }
}
