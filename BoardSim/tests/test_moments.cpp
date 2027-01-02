// The moments between people (Riders::Moment): each one plays (on the easy hill, or where there are jumps), says what it should when it should, and leaves the player alone.
//   g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_moments.cpp -o test_moments && ./test_moments
#include "../core/Life.h"
#include "../core/Riders.h"
#include <cmath>
#include <cstdio>
using namespace board;
using M = Riders::Moment;
using E = Riders::Event;

static int failed = 0;
static void check(bool ok, const char* of, const char* what) { if (!ok) ++failed; std::printf("%s  %s: %s\n", ok ? "pass" : "FAIL", of, what); }

int main() {
    const Course hill(CourseId::BunnyHill), jumps(CourseId::TopToBottom);
    const Scenery around(hill), about(jumps);
    for (int m = 1; m <= int(M::Bros); ++m) {
        const Course& c = m == int(M::Bros) ? jumps : hill;
        const Scenery& scenery = m == int(M::Bros) ? about : around;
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
        const char* name = Riders::nameOfMoment(M(m));
        double when[E::WhatCount], at[E::WhatCount];
        for (int i = 0; i < E::WhatCount; ++i) when[i] = -1, at[i] = 0;
        bool played = false, struck = false, wild = false;
        double landed = -1, flump = 0, spread = 0, held = 0, least = 1e9;
        size_t cast = 0, flashes = 0, before = 0;
        int falls = 0, after = 60;
        for (int i = 0; i < 120 * 45 && me.s.pos.x < c.length - 40 && (!played || riders.playing() == M(m) || --after > 0); ++i) {
            const State& s = me.s;
            const Ground under = c.sample(s.pos.x, s.pos.y);
            const double t = i / 120.0;
            if (s.fall != Fall::None) { ++falls; const Vec3 spot = s.pos; me.reset(spot, onPlane({1, 0, 0}, under.normal), 4); }
            me.step(pilot(s, 1 / 120.0), under, c, 1 / 120.0);
            if (i == 240) riders.wish = M(m);
            riders.step(me.s, me.tune, under, snow, 1 / 120.0);
            struck = struck || riders.struck;
            if (i % 2) continue;
            riders.draw(snow, me.s.pos + Vec3{-4.6, 0, 2.2}, {1, 0, 0}, 1 / 60.0);
            if (!c.moments.flumps.empty()) landed = t;
            life.hush();
            life.update(me.s, snow, 1 / 60.0);
            life.draw(snow, t);
            if (landed == t) flump = life.heard[Life::Flump];
            wild = wild || c.moments.lifted.wild > 0.5;
            if (riders.flashes().size() > before) ++flashes;
            before = riders.flashes().size();
            if (riders.playing() == M(m)) {
                played = true;
                cast = std::max(cast, riders.cast_of().size());
                const auto* first = riders.cast_of().empty() ? nullptr : riders.person(riders.cast_of()[0]);
                for (int id : riders.cast_of()) if (const auto* p = riders.person(id)) {
                    if (first && first->sim.s.pos.x > me.s.pos.x) spread = std::max(spread, std::hypot(p->sim.s.pos.x - first->sim.s.pos.x, p->sim.s.pos.y - first->sim.s.pos.y));
                    if (p->doing == Riders::Doing::Help) held = std::max(held, p->animator.grip.share);
                    least = std::min(least, length(p->sim.s.pos - me.s.pos));
                    for (const auto& k : p->animator.pose) if (std::fabs(k.turn.w * k.turn.w + k.turn.x * k.turn.x + k.turn.y * k.turn.y + k.turn.z * k.turn.z - 1) > 1e-4) { check(false, name, "turns are square, or Unreal stops"); return 1; }
                }
            }
            for (const E& e : riders.events) if (when[e.what] < 0) when[e.what] = t, at[e.what] = e.where.x - me.s.pos.x;
            riders.events.clear();
        }
        check(played, name, "plays");
        check(falls == 0 && !struck, name, "nobody knocks the player over");
        switch (M(m)) {
        case M::HandUp: check(when[E::Lends] > 0 && when[E::Thanks] > when[E::Lends] && held > 0.9, name, "takes their hands, and is thanked"); check(at[E::Thanks] > 0, name, "before the player has gone by"); break;
        case M::Portrait: check(cast == 4 && flashes >= 2, name, "three friends and a flash"); break;
        case M::Friends: check(cast >= 4 && spread < 22, name, "stay together"); break;
        case M::Class: check(cast == 6, name, "a teacher and five children"); break;
        case M::FallsOut: check(wild && flump > 0.1, name, "rocks about, falls, and is heard to land"); check(std::fabs(when[E::IsOkay] - landed - 1) < 0.25, name, "a second later they are okay"); check(at[E::IsOkay] > 0, name, "while the player can still see it"); break;
        case M::Cheer: check(when[E::Cheered] > 0, name, "somebody jumps and they cheer"); break;
        case M::Pizza: check(when[E::Pizza] > 0 && when[E::IsOkay] > when[E::Pizza] && spread < 20, name, "a parent right behind, and a kid who is fine"); break;
        case M::Giraffe: check(at[E::Giraffe] < -10 && least > 1.5, name, "starts to shout behind the player, and goes round them"); break;
        case M::Earl: check(at[E::TooFast] < -10 && when[E::Earl] > when[E::TooFast], name, "Earl can't slow down, and a friend calls"); break;
        case M::Bros: check(cast == 2 && when[E::Hype] > 0 && (when[E::Stuck] > when[E::Hype] || when[E::Groan] > when[E::Hype] || when[E::Meh] > when[E::Hype]), name, "yell before the jump, and have something to say after it"); break;
        default: break;
        }
    }
    std::printf(failed ? "%d failed\n" : "all good\n", failed);
    return failed != 0;
}
