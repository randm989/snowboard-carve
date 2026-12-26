// Rides the campaign's class with scripted players of every level, both stances, and some who fall, and checks that they learn
// it all, that only their own time slows down, and that the ride is what it was when nobody is being taught.
// Run from the repository root.
//   test_school             all of it
//   test_school trace <level> <goofy> <seed>   one player, twice a second
#include "../core/Missions.h"
#include "../core/Pupil.h"
#include "../core/LiftRide.h"
#include "../core/RiderPose.h"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <set>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++failed; std::printf("%s  ", ok_ ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static const double DT = 1.0 / 120;

struct Outcome { bool passed = false, slowed = false, mateSlowed = false, seen = false, apart = false; int runs = 0, falls = 0, stars = 0, mate = 0, stray = 0, early = 0, wrong = 0, stuck = 0, hasty = 0, flips = 0; double time = 0, fastest = 0, longest = 0; std::string left; };

// `stray`: 1 or -1 for somebody who goes right or left between moves, all the way until they stand, whatever they are told for 4 s.
// `asleep`: how many runs they only glide down before they try anything. `two`: somebody else plays the partner, and learns as slowly as that.
static Outcome ride(int level, bool goofy, unsigned seed, double shaky, bool trace = false, int asleep = 0, int two = -1, int stray = 0) {
    Missions m, n;  // the second player's copy
    int at = 0;
    for (int i = 0; i < Missions::count(); ++i) if (missions()[size_t(i)].school) at = i;
    m.duo = n.duo = two >= 0; n.seat = 1;
    n.choose(at); n.stand(Scene::Before);
    m.choose(at);
    const Course c(m.start().course);
    Riders riders(c), crowd(c);
    BoardSim me;
    Snow snow;
    BoardSim them;
    Helper helper, theirs;
    Pupil other{level, !goofy, std::mt19937(seed + 40), shaky};
    LiftRide lift;
    lift.clock = seed * 7.3;
    rider::Animator body(goofy);
    Pupil hands{level, goofy, std::mt19937(seed), shaky};
    State seen[19];
    std::string last, tip, turn;
    double away = 4, still = 0, tipFor = 0;
    const auto place = [&] {
        const LessonStart from = m.start();
        const Ground g = c.sample(from.x, from.y);
        me.reset(g.point, onPlane(from.heading, g.normal), from.speed);
        snow.reset(g.point);
        lift.cancel();
        riders.reset(me.s, true);
        m.begin(riders, c, me.s);
        rider::Outfit wears; bool stands = false;
        if (m.chair() > 0 && m.partner(wears, stands)) lift.board(me.s, goofy, c, m.chair(), wears, stands);
        helper.reset();
        body.reset();
        for (State& s : seen) s = me.s;
    };
    const auto put = [&] {
        const LessonStart next = n.start();
        const Ground h = c.sample(next.x, next.y);
        them.reset(h.point, onPlane(next.heading, h.normal), next.speed);
        crowd.reset(them.s, true);
        n.begin(crowd, c, them.s);
        theirs.reset();
    };
    place();
    Outcome r;
    m.school.goofy = goofy; m.school.level = level;
    double slowFor = 0, down = 0;
    std::set<std::string> said;
    int i = 0;
    for (; i < 600 * 120 && !m.view().passed; ++i) {
        if (m.moves()) { place(); if (m.view().passed) break; }
        r.time += DT;
        r.stray += m.view().chair && !lift.on();
        if (lift.on()) {
            lift.step(me.s, {}, goofy, me.tune, c, DT);
            riders.step(me.s, me.tune, c.sample(me.s.pos.x, me.s.pos.y), snow, DT);
            m.update(me.s, riders, c, DT);
            continue;
        }
        m.school.goofy = goofy; m.school.level = level; m.school.speaking = false;
        const double slow = m.slow();
        const Ground g = c.sample(me.s.pos.x, me.s.pos.y);
        seen[i % 19] = me.s;
        Input asked = hands.play(seen[(i + 1) % 19], m.view().chair || m.runs() <= asleep ? "" : m.school.key(), m.school.way());
        const std::string key = m.school.key();
        const double pace = length(me.s.vel) / ridePace, turned = std::atan2(me.s.heading.y * me.s.travel, me.s.heading.x * me.s.travel);
        if (key != last) {
            if (!key.empty() && key != "stop" && !m.view().chair && slow > 0.95) {  // nothing is asked that they can't do from there
                r.early += pace < 2.4;
                r.wrong += turned * m.school.way() > (level == Helper::Expert && key.find("turn") != std::string::npos ? 0.95 : 0.45) && key != "lean" && key != "heels" && key != "toes";
            }
            if (key.empty()) away = 4;
            last = key;
        }
        if (stray && (away -= DT) > 0 && key.empty()) asked = Input{level == Helper::Beginner ? 0 : 0.3 * stray, level == Helper::Expert && stray < 0 ? 0.3 : 0, level == Helper::Expert && stray > 0 ? 0.3 : 0, double(stray), 0};
        // Advice on getting going that is gone again before anybody could read it.
        const std::string& brief = m.school.brief();
        const std::string now = key.empty() ? brief : "";
        if (now != tip) { r.hasty += !tip.empty() && !now.empty() && tipFor < 0.7; tip = now; tipFor = 0; }
        tipFor += DT;
        // And which way to turn stays the same through a move.
        const size_t cut = brief.find("wist ");
        const std::string side = key.empty() || key == "stop" || cut == std::string::npos ? "" : brief.substr(cut + 5, 4);
        r.flips += !side.empty() && !turn.empty() && side != turn;
        turn = side;
        // Standing still while a turn is asked for, and not told how to get going.
        still = !m.view().chair && me.s.fall == Fall::None && pace < 1 && !key.empty() && key != "stop" && key != "brake" && key != "twist" && slow > 0.95 && m.view().brief.find("get moving") == std::string::npos ? still + DT : 0;
        r.stuck += still > 1.5 && still < 1.5 + DT;
        helper.level = level;
        me.tune.assist = Helper::assistOf(level);
        const Input in = helper.help(asked, asked, me.s, g, me.tune, DT);
        m.prepare(me.tune, me.s);
        const Vec3 was = me.s.pos;
        const bool up = me.s.fall == Fall::None;
        me.step(up ? in : Input{}, g, c, slow * DT);
        if (up && me.s.fall != Fall::None) { ++r.falls; down = 0; if (trace) std::printf("      fell %d in %s\n", int(me.s.fall), m.school.key()); }
        if (!up) {
            if ((down += DT) > 1.5) me.s.rising = true;
            body.update(me.s, {}, me.tune, DT, false, &c);
            body.holdBack(me.s, DT);
        }
        if (slow < 0.25 && up) r.fastest = std::max(r.fastest, length(me.s.pos - was) / DT / std::max(1.0, length(me.s.vel)));
        slowFor = slow < 0.5 ? slowFor + DT : 0;
        r.longest = std::max(r.longest, slowFor);
        r.slowed |= slow < 0.25;
        riders.step(me.s, me.tune, g, snow, DT);
        riders.struck = false;
        me.s.leanRate += riders.nudge; riders.nudge = 0;
        m.update(me.s, riders, c, DT);
        if (two >= 0) {
            if (n.moves()) put();
            n.school.goofy = !goofy; n.school.level = level;
            const Ground h = c.sample(them.s.pos.x, them.s.pos.y);
            const Input want = other.play(them.s, n.runs() <= two ? "" : n.school.key(), n.school.way());
            theirs.level = level;
            them.tune.assist = Helper::assistOf(level);
            const Input hold = theirs.help(want, want, them.s, h, them.tune, DT);
            n.prepare(them.tune, them.s);
            them.step(hold, h, c, n.slow() * DT);
            if (them.s.fall != Fall::None && length(them.s.vel) < 0.1) them.reset(h.point, onPlane({1, 0, 0}, h.normal), 1);
            crowd.step(them.s, them.tune, h, snow, DT);
            n.update(them.s, crowd, c, DT);
            if (i % 12 == 0) { m.hear(n.packed()); n.hear(m.packed()); }  // ten times a second, as over the wire
            r.apart |= n.slow() < 0.25 && m.slow() > 0.95 && n.view().close > 0.5 && m.view().close == 0;
        }
        if (*m.school.key()) said.insert(m.school.key());
        if (const auto* w = riders.person(m.idOf(1))) if (w->part && w->part->pace < 0.25) { r.mateSlowed = true; if (slow > 0.95) r.seen = true; }
        if (trace && i % 60 == 0) {
            const auto* t = riders.person(m.idOf(0)); const auto* w = riders.person(m.idOf(1));
            std::printf("%5.1f x%4.0f y%4.0f v%4.1f slow %.2f %-9s %.2f  edge%5.2f lean%5.2f bal%5.2f str%.2f ang%4.0f  walt %+4.0f mate %+4.0f %.2f  %s | %s\n", r.time, me.s.pos.x, me.s.pos.y, length(me.s.vel), slow, m.school.key(), m.school.progress(), me.s.edge, me.s.lean, me.s.balancedLean, me.s.strain,
                std::atan2(me.s.heading.y, me.s.heading.x) * 57, t ? t->sim.s.pos.x - me.s.pos.x : 0, w ? w->sim.s.pos.x - me.s.pos.x : 0, w && w->part ? w->part->pace : 0, m.view().brief.c_str(), m.view().warning.c_str());
        }
    }
    r.passed = m.view().passed;
    r.stars = m.view().stars;
    if (two >= 0) for (int k = 0; k < 240 && !n.view().passed; ++k) { n.hear(m.word()); if (n.moves()) put(); else n.update(them.s, crowd, c, DT); }
    if (two >= 0) r.passed &= n.view().passed && n.runs() == m.runs();
    r.runs = m.runs();
    r.left = m.school.key();
    return r;
}

int main(int argc, char** argv) {
    if (argc > 4) { const Outcome r = ride(std::atoi(argv[2]), std::atoi(argv[3]) != 0, unsigned(std::atoi(argv[4])), 0.05, true, 0, -1, argc > 5 ? std::atoi(argv[5]) : 0); std::printf("%s, %d runs, %d falls, %.0f s\n", r.passed ? "passed" : "not passed", r.runs, r.falls, r.time); return 0; }
    for (int level = 0; level < Helper::LevelCount; ++level) for (const bool goofy : {false, true}) for (const double shaky : {0.02, 0.12}) {
        int passed = 0, slowed = 0, mates = 0, runs = 0, falls = 0;
        double time = 0, longest = 0, fastest = 0;
        std::string stuck;
        for (unsigned seed = 1; seed <= 6; ++seed) {
            const Outcome r = ride(level, goofy, seed, shaky);
            passed += r.passed; slowed += r.slowed; mates += r.seen; runs += r.runs; falls += r.falls; time += r.time / 6;
            longest = std::max(longest, r.longest); fastest = std::max(fastest, r.fastest);
            if (!r.passed) stuck += " " + r.left;
        }
        const std::string who = std::string(Helper::nameOf(level)) + (goofy ? ", goofy" : "") + (shaky > 0.05 ? ", shaky" : "");
        CHECK(passed == 6, "%s: %d of 6 learn it all, in %.1f runs, %.0f s and %.1f falls%s%s", who.c_str(), passed, runs / 6.0, time, falls / 6.0, stuck.empty() ? "" : ". Stuck at", stuck.c_str());
        CHECK(slowed == 6 && fastest < 0.35, "%s: slowed down each time, to %.0f%% of their speed, for %.0f s at most", who.c_str(), 100 * fastest, longest);
        CHECK(mates == 6, "%s: the partner has slow moments too, seen at full speed: %d of 6", who.c_str(), mates);
    }
    // Nobody is kept in slow time for not doing what they are asked.
    for (int level = 0; level < Helper::LevelCount; ++level) {
        const Outcome r = ride(level, false, 3, 0.02, false, 1);
        CHECK(r.stray == 0, "%s: the player never has the ride between the lift and the welcome", Helper::nameOf(level));
        CHECK(r.passed && r.longest < 13, "%s: time goes on by itself for somebody who doesn't do the move, after %.1f s", Helper::nameOf(level), r.longest);
    }
    // Somebody who turns away and stops between moves is never asked for what can't be done from there.
    for (int level = 0; level < Helper::LevelCount; ++level) for (const int stray : {-1, 1}) {
        int passed = 0, early = 0, wrong = 0, stuck = 0, hasty = 0, flips = 0, runs = 0;
        std::string at;
        for (unsigned seed = 1; seed <= 3; ++seed) {
            const Outcome r = ride(level, seed == 2, seed, 0.05, false, 0, -1, stray);
            passed += r.passed; early += r.early; wrong += r.wrong; stuck += r.stuck; hasty += r.hasty; flips += r.flips; runs += r.runs;
            if (!r.passed) at += " " + r.left;
        }
        CHECK(passed == 3 && !early && !wrong && !stuck && !hasty && !flips, "%s, going %s to a stop between moves: %d of 3 learn it in %.1f runs, asked %d times without speed, %d times for a turn already made, left standing %d times, advice too short to read %d times, side changed %d times%s", Helper::nameOf(level), stray > 0 ? "right" : "left", passed, runs / 3.0, early, wrong, stuck, hasty, flips, at.c_str());
    }
    // Whoever needs another run gets one, with what they know already behind them.
    for (int level = 0; level < Helper::LevelCount; ++level) {
        const Outcome r = ride(level, false, 3, 0.02, false, 2);
        CHECK(r.passed && r.runs == 3, "%s: somebody who only glides for two runs learns it on the third (%d)", Helper::nameOf(level), r.runs);
        const Outcome d = ride(level, false, 3, 0.02, false, 0, 1);
        CHECK(d.passed && d.runs == 2 && d.apart, "%s: with a second player it ends once both know it all, each with their own slow time: %d runs", Helper::nameOf(level), d.runs);
    }
    // Two players in one chair, each in their own copy of the game with the same clock, a moment apart.
    for (double clock = 0; clock < 40; clock += 7.3) {
        const Course c(CourseId::BunnyHill);
        LiftRide lifts[2];
        BoardSim sims[2];
        lifts[0].clock = clock; lifts[1].clock = clock + 0.03;
        for (int i = 0; i < 2; ++i) lifts[i].boardWith(sims[i].s, i == 1, c, 60, i ? -1 : 1);
        const bool same = lifts[0].chair() == lifts[1].chair() && lifts[0].companionChair() == lifts[0].chair() && !lifts[0].companion();
        const double apart = length(sims[0].s.pos - sims[1].s.pos);
        double t = 0, least = 9;
        for (; t < 60 && (lifts[0].on() || lifts[1].on()); t += DT) {
            for (int i = 0; i < 2; ++i) lifts[i].step(sims[i].s, Input(), i == 1, sims[i].tune, c, DT);
            least = std::min(least, length(sims[0].s.pos - sims[1].s.pos));
        }
        CHECK(same && apart > 0.4 && apart < 1.2 && least > 0.35 && t < 50, "two players sit in one chair, %.2f m apart, and are off it after %.0f s, never closer than %.2f m", apart, t, least);
    }
    // The move that is shown goes at its own speed while the rest is slow.
    {
        const Course c(CourseId::BunnyHill);
        const auto after = [&](double slow, double quick) {
            BoardSim b;
            const Ground g = c.sample(30, 0);
            b.reset(g.point, onPlane({1, 0, 0}, g.normal), 6);
            b.tune.quickEdge = quick;
            for (int i = 0; i < 18; ++i) b.step({0, 0, 0.6, 0, 0}, c.sample(b.s.pos.x, b.s.pos.y), c, slow * DT);
            return b.s;
        };
        const State full = after(1, 1), held = after(0.2, 5), dull = after(0.2, 1);
        CHECK(std::fabs(held.edge - full.edge) < 0.02 && dull.edge < 0.8 * full.edge, "an edge being shown rolls in as fast as ever: %.2f against %.2f, and %.2f without that", held.edge, full.edge, dull.edge);
        CHECK(held.pos.x - 30 < 0.25 * (full.pos.x - 30), "while the rider hardly moves: %.2f m against %.2f", held.pos.x - 30, full.pos.x - 30);
    }
    std::printf(failed ? "%d failed\n" : "All good\n", failed);
    return failed != 0;
}
