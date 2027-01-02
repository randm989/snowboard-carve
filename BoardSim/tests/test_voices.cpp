// Who speaks, when and how often. From the repository root:
//   g++ -std=c++20 -O2 -pthread BoardSim/tests/test_voices.cpp -o test_voices && ./test_voices
#include "../core/Voices.h"
#include <cstdio>
#include <set>
using namespace board;

static int failed = 0;
static void check(bool ok, const char* what) { std::printf("%s  %s\n", ok ? "pass" : "FAIL", what); failed += !ok; }
static constexpr double DT = 1.0 / 120;

struct Hill {
    Course course;
    Riders riders;
    Voices voices;
    Snow snow;
    BoardSim sim;
    Pilot pilot;
    int said[int(Say::Count)] = {}, lines = 0, over = 0, repeats = 0;
    int serial[Voices::slotCount] = {};
    double clock = 0, longest = 0, lastAt = 0;
    std::map<int, double> when;
    bool tell = false;

    Hill(CourseId id, unsigned seed, double speed = 8) : course(id, 1), riders(course), voices(seed * 7919), pilot(course, Skill{"p", 0.12, 0.010, 6, 0.85, 0.8, speed, 1.1, 2, 0}, seed) {
        const Ground g = course.sample(20, course.startY);
        sim.reset(g.point, onPlane({1, 0, 0}, g.normal), 5);
        for (unsigned k = 0; k <= seed % 12; ++k) riders.reset(sim.s);  // the same people, but not in the same places
        voices.reset();
    }
    void listen() {
        for (int i = 0; i < Voices::slotCount; ++i) {
            const Voices::Slot& s = voices.slots[i];
            if (s.serial == serial[i]) continue;
            serial[i] = s.serial;
            const VoiceLine& l = voiceLines[s.line];
            ++lines; ++said[int(l.say)];
            over += voices.slots[1 - i].left > 0;
            if (when.count(s.line) && clock - when[s.line] < 20) ++repeats;
            when[s.line] = clock;
            if (tell) std::printf("    %5.1f s  %-8s %-9s %4.1f m, loud %.2f, side %+.1f  %s\n", clock, nameOf(l.manner), nameOf(l.say), length(find(s.who) - sim.s.pos), s.loud, s.pan, l.words);
        }
    }
    Vec3 find(int id) { for (auto& p : riders.people()) if (p->id == id) return p->sim.s.pos; return {}; }
    // Rides on by itself, or holds still where `me` was put.
    void go(double seconds, bool ride = true) {
        for (int i = 0; i < int(seconds / DT); ++i) {
            const Ground g = course.sample(sim.s.pos.x, sim.s.pos.y);
            if (ride) sim.step(pilot(sim.s, DT), g, DT);
            riders.step(sim.s, sim.tune, g, snow, DT);
            riders.nudge = 0;
            riders.struck = false;
            clock += DT;
            if (i % 2) continue;
            riders.draw(snow, sim.s.pos, {1, 0, 0}, 2 * DT);
            voices.update(riders, sim.s, 2 * DT);
            riders.events.clear();
            listen();
        }
    }
};

int main(int argc, char** argv) {
    const bool tell = argc > 1;
    // The table.
    std::set<std::string> names;
    for (int i = 0; i < voiceLineCount; ++i) names.insert(Voices::clip(i, 0));
    check(int(names.size()) == voiceLineCount, "every line has a file name of its own");
    bool all = true;
    for (int m = 0; m < int(Manner::Teacher); ++m) for (int s = 0; s < int(Say::Lesson); ++s) {
        bool any = false;
        for (const VoiceLine& l : voiceLines) any = any || (int(l.manner) == m && int(l.say) == s && l.feel == Feel::Any);
        if (!any) std::printf("    %s has nothing for %s\n", nameOf(Manner(m)), nameOf(Say(s)));
        all = all && any;
    }
    check(all, "everybody has something to say about everything, whatever their mood");

    // How much talk there is on an ordinary ride.
    int lines = 0, over = 0, repeats = 0;
    double minutes = 0, most = 0;
    int said[int(Say::Count)] = {};
    std::printf("\n  level           lines a minute\n");
    for (CourseId id : {CourseId::BunnyHill, CourseId::LongCarve, CourseId::TopToBottom, CourseId::TreeRun}) {
        double here = 0, time = 0;
        for (unsigned seed = 1; seed <= 4; ++seed) {
            Hill h(id, seed);
            h.tell = tell && seed == 1;
            if (h.tell) std::printf("  %s\n", levelOf(id).name);
            while (h.clock < 90 && h.sim.s.pos.x < h.course.length - 5 && h.sim.s.fall == Fall::None) h.go(1);
            here += h.lines; time += h.clock / 60;
            lines += h.lines; over += h.over; repeats += h.repeats;
            for (int s = 0; s < int(Say::Count); ++s) said[s] += h.said[s];
        }
        std::printf("  %-14s  %.1f\n", levelOf(id).name, here / time);
        minutes += time;
        most = std::max(most, here / time);
    }
    for (int s = 0; s < int(Say::Count); ++s) if (said[s]) std::printf("  %s %d", nameOf(Say(s)), said[s]);
    std::printf("\n");
    check(lines > 0, "people speak on an ordinary ride");
    check(most < 11, "and not all the time");  // with the moments between people, which are there to be heard
    check(repeats == 0, "nobody says the same thing twice within 20 s");

    // A fall with somebody near.
    int asked = 0, answered = 0, stopped = 0, tries = 0;
    for (unsigned seed = 1; seed <= 180; ++seed) {
        Hill h(seed % 2 ? CourseId::BunnyHill : CourseId::LongCarve, seed);
        h.tell = tell;
        h.go(6 + seed % 24);
        // Somebody a little way up the hill, on the way down.
        bool near = false;
        for (auto& p : h.riders.people()) near = near || (p->doing != Riders::Doing::Fallen && length(p->sim.s.pos - h.sim.s.pos) < 14 && p->sim.s.pos.x < h.sim.s.pos.x + 7);
        if (!near || h.sim.s.fall != Fall::None) continue;
        ++tries;
        if (tell) std::printf("  a fall\n");
        h.sim.s.fall = Fall::WashedOut;
        h.sim.s.vel = {};
        h.go(6, false);
        asked += h.said[int(Say::Fell)] > 0;
        if (!h.said[int(Say::Fell)]) continue;
        bool there = false;
        for (auto& p : h.riders.people()) there = there || (length(p->sim.s.vel) < 3 && length(p->sim.s.pos - h.sim.s.pos) < 25);
        stopped += there;
        h.sim.s.fall = Fall::None;
        h.go(1.5, false);
        answered += h.said[int(Say::Up)] > 0;
    }
    std::printf("  of %d falls with somebody near, %d were asked about, %d times somebody stopped, %d times they said something when the player got up\n", tries, asked, stopped, answered);
    check(tries >= 12 && asked >= tries * 0.7, "somebody near asks after a fallen player");
    check(asked && answered >= asked * 0.15 && stopped >= asked * 0.15, "now and then they stop, and say something when the player is up");

    // Tricks. Turned by hand, in front of whoever is there.
    const auto jump = [&](double turn, bool falls) {
        int cheers = 0, seen = 0;
        for (unsigned seed = 1; seed <= 10; ++seed) {
            Hill h(CourseId::BunnyHill, seed);
            h.go(7);
            h.go(3 + seed % 4, false);
            for (Say s : {Say::Spin, Say::Half, Say::Air}) h.said[int(s)] = 0;
            // Somebody rests at the side.
            Riders::Person& p = *h.riders.people()[seed % h.riders.people().size()];
            const Ground g = h.course.sample(h.sim.s.pos.x + 3, h.sim.s.pos.y + 6);
            p.sim.reset(g.point, onPlane({0, 1, 0}, g.normal), 0);
            p.sim.s.up = g.normal;
            p.doing = Riders::Doing::Stand;
            p.wait = 60;
            ++seen;
            const Vec3 way = h.sim.s.heading;
            h.sim.s.airborne = true;
            for (int i = 1; i <= 40; ++i) {
                const double a = turn * i / 40;
                h.sim.s.heading = {way.x * std::cos(a) - way.y * std::sin(a), way.x * std::sin(a) + way.y * std::cos(a), way.z};
                h.go(1.0 / 60, false);
            }
            h.sim.s.airborne = false;
            if (falls) h.sim.s.fall = Fall::WashedOut;
            h.go(1, false);
            cheers += h.said[int(Say::Spin)];
        }
        std::printf("  turned %.0f degrees%s: %d of %d cheered\n", turn * 57.3, falls ? " and fell" : "", cheers, seen);
        return seen ? double(cheers) / seen : 0.0;
    };
    check(jump(6.28, false) >= 0.6, "a landed 360 gets a cheer");
    check(jump(-6.28, false) >= 0.6, "either way round");
    check(jump(6.28, true) == 0, "not one that ends in a fall");
    check(jump(1.0, false) == 0, "nor a small turn");

    // Nothing in the way of the warnings, and nothing left ringing after a return.
    {
        Hill h(CourseId::BunnyHill, 3);
        h.go(5);
        const int before = h.lines;
        h.sim.s.strain = 0.9;
        h.riders.quiet = true;  // those who shout for all the hill to hear don't wait for that
        h.go(20, false);
        check(h.lines == before, "nobody starts to talk while the player fights for balance");
        const int stops = h.voices.stopped;
        const Ground g = h.course.sample(20, h.course.startY);
        h.sim.s.strain = 0;
        h.sim.s.pos = g.point;
        h.go(0.1, false);
        check(h.voices.stopped == stops + 1, "going back to a spot stops them");
    }
    std::printf(failed ? "\n%d FAILED\n" : "\nall good\n", failed);
    return failed != 0;
}
