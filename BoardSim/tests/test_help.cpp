// Somebody near helps the player up: who may, how quickly, and that both really hold each other's hands. As a host does
// it, a fall, a wait until the body lies still, and then State::rising and State::helped from Riders::help.
//   g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_help.cpp -o test_help && ./test_help [list]
#include "Missions.h"
#include "RiderPose.h"
#include "Riders.h"
#include <cstdio>
#include <cstring>
using namespace board;
using rider::Animator;

static int bad = 0;
static void check(bool ok, const char* what) { if (!ok) { ++bad; std::printf("FAILED: %s\n", what); } }

struct Told {
    bool lay = false;               // still at some point, so that they could ask
    bool helped = false, stood = false, held = false;
    double seconds = 0;             // from asking to being back on the board
    double gap = 0;                 // widest between two hands that should hold each other, m
    double jump = 0, theirs = 0;    // furthest a hip or a head went in one frame, the player's and the helper's, m
    double popped = 0;              // how near the middle of the picture they turned up, 1 is right in it
    double under = 0;               // deepest a hip, chest or head was in the snow, m
    double moved = 0;               // m the helper rode in the 3 s after
    bool after = false;             // still riding by then
};

static Vec3 at(const Animator& a, const State& s, rider::Bone b) {
    const Vec3& p = a.pose[size_t(b)].pos;
    return s.pos + s.heading * p.x + cross(s.up, s.heading) * p.y + s.up * (p.z - a.sunk);
}

static Told once(const Course& c, double x, double aside, Fall kind, double lean, double speed, double turned, bool goofy, bool ask, const Part* part = nullptr, double twos = 0) {
    Told t;
    BoardSim b;
    Animator body(goofy, twos);
    Snow snow;
    Riders riders(c);
    const double y = c.trackCentre(x) + aside;
    const Ground g = c.sample(x, y);
    b.reset(g.point, onPlane({std::cos(turned), std::sin(turned), 0}, g.normal), speed);
    b.s.up = g.normal;
    snow.reset(b.s.pos);
    riders.reset(b.s, true);
    Part own;
    own.self = Regulars::named("Rook", Manner::Keen, 0);
    own.helps = true;
    if (part) own = *part;
    const int id = riders.bring(x - 28, c.trackCentre(x - 28) + 3, own);
    const double dt = 1.0 / 120;
    Vec3 was, wasHead, hers, hersHead, parted;
    double calm = 0, asked = -1, up = -1;
    int doing = 0;
    for (int i = 0; i < 120 * 25; ++i) {
        const Ground here = c.sample(b.s.pos.x, b.s.pos.y);
        if (i == 12) { b.s.fall = kind; b.s.lean = lean; }  // a few frames on the board first, for the body to know how it was moving
        b.step({}, here, c, dt);
        riders.step(b.s, b.tune, here, snow, dt);
        if (i % 2) continue;
        body.sunk = snow.sink;
        body.update(b.s, {}, b.tune, 2 * dt, false, &c);
        const State drawn = b.s;
        body.holdBack(b.s, 2 * dt);
        const Vec3 way = onPlane({1, 0, 0}, {0, 0, 1}) * 0.96 + Vec3{0, 0, -0.28}, eye = drawn.pos - way * 8;
        const Riders::Person* p = riders.person(id);
        const State before = p->sim.s;
        riders.draw(snow, eye, way, 2 * dt);
        calm = b.s.fall != Fall::None && length(b.s.vel) < 0.35 ? calm + 2 * dt : 0;
        if (asked < 0 && calm > 0.4) {
            asked = i * dt;
            t.lay = true;
            b.s.rising = true;
            riders.catchUp(id, std::max(5.0, b.s.pos.x - 22), 6);
            if (ask) t.helped = b.s.helped = riders.help(b.s, body);
            if (t.helped) { const Vec3 to = p->sim.s.pos + Vec3{0, 0, 0.9} - eye; t.popped = dot(to, way) / length(to); }
            was = {}; doing = 0;
        }
        const Vec3 hips = at(body, drawn, rider::Pelvis), head = at(body, drawn, rider::Head);
        if (asked >= 0 && up < 0) {
            if (length(was) > 0) t.jump = std::max({t.jump, length(hips - was), length(head - wasHead)});
            was = hips; wasHead = head;
            for (rider::Bone k : {rider::Pelvis, rider::Spine3, rider::Head}) { const Vec3 q = at(body, drawn, k); t.under = std::max(t.under, c.hill(q.x, q.y) - q.z); }
            for (const auto& k : body.pose) check(std::fabs(k.turn.w * k.turn.w + k.turn.x * k.turn.x + k.turn.y * k.turn.y + k.turn.z * k.turn.z - 1) < 1e-4, "turns are square, or Unreal stops");
        }
        if (p->doing == Riders::Doing::Help) {
            const Vec3 h = at(p->animator, before, rider::Pelvis), hh = at(p->animator, before, rider::Head);
            if (doing++ > 3) t.theirs = std::max({t.theirs, length(h - hers) - 0.17, length(hh - hersHead) - 0.17});
            hers = h; hersHead = hh;
            for (const auto& k : p->animator.pose) check(std::fabs(k.turn.w * k.turn.w + k.turn.x * k.turn.x + k.turn.y * k.turn.y + k.turn.z * k.turn.z - 1) < 1e-4, "the helper's too");
            if (body.grip.share > 0.97 && p->animator.grip.share > 0.97) {
                t.held = true;
                for (int k = 0; k < 2; ++k) t.gap = std::max(t.gap, length(at(body, drawn, k ? rider::HandR : rider::HandL) - at(p->animator, p->sim.s, k ? rider::HandL : rider::HandR)));
            }
        }
        if (asked >= 0 && up < 0 && b.s.fall == Fall::None && !b.s.airborne) { up = i * dt; parted = p->sim.s.pos; t.stood = true; t.seconds = up - asked; }
        if (up >= 0 && i * dt > up + 3) { t.moved = length(p->sim.s.pos - parted); t.after = p->doing != Riders::Doing::Help; break; }
    }
    return t;
}

int main(int argc, char** argv) {
    const bool list = argc > 1 && !std::strcmp(argv[1], "list");
    static const char* const kinds[] = {"none", "washed out", "over-edged", "caught edge", "crumpled", "collided", "over the nose"};
    double alone = 0, helped = 0, gap = 0, twos = 0, slowest = 0;
    int n = 0, came = 0, quicker = 0;
    for (const CourseId id : {CourseId::BunnyHill, CourseId::LongCarve, CourseId::Sidewinder, CourseId::TopToBottom}) {
        const Course c(id);
        for (int k = 1; k <= 6; ++k) for (const double lean : {0.7, -0.7}) for (const double speed : {1.5, 9.0}) {
            const double turned = lean * k, x = 90 + 23 * k + 5 * speed;
            const bool goofy = k % 2, on = k == 3 || k == 5;  // some with the figure on twos
            const Told a = once(c, x, lean, Fall(k), lean, speed, turned, goofy, false), h = once(c, x, lean, Fall(k), lean, speed, turned, goofy, true, nullptr, on ? 12 : 0);
            if (!a.lay) continue;  // still sliding at the bottom of the wall
            ++n;
            if (list) std::printf("%-14s %-13s %4.1f %4.1f  alone %.2f  helped %d %.2f  hands %.3f  jumps %.3f %.3f  seen %.2f  under %.2f  gone %.1f\n", levelOf(id).name, kinds[k], lean, speed, a.seconds, h.helped, h.seconds, h.gap, h.jump, h.theirs, h.popped, h.under, h.moved);
            check(a.stood && h.stood, "gets up either way");
            if (!h.helped) continue;
            ++came;
            check(h.held, "takes their hands");
            check(h.popped < 0.6, "turns up out of the picture");
            check(h.after && h.moved > 1, "the helper rides on");
            alone += a.seconds; helped += h.seconds; quicker += h.seconds < a.seconds; (on ? twos : gap) = std::max(on ? twos : gap, h.gap); slowest = std::max(slowest, h.seconds);
        }
    }
    std::printf("%d falls, somebody came to %d: %.2f s to get up, %.2f alone, quicker in %d, slowest %.2f, hands at most %.3f m apart, %.3f on twos\n", n, came, helped / came, alone / came, quicker, slowest, gap, twos);
    check(came > 0.9 * n, "somebody nearly always gets there");
    check(helped < 0.8 * alone, "it is clearly quicker than alone");
    check(quicker == came, "every time, not only on average");
    check(gap < 0.16 && twos < 0.25, "hands hold each other");
    const Course c(CourseId::BunnyHill);
    Part rival;
    rival.self = Regulars::named("Rook", Manner::Keen, 0);
    check(!once(c, 120, 0, Fall::WashedOut, -0.7, 3, 1, false, true, &rival).helped, "nobody who races or is chased helps");
    std::printf(bad ? "%d failed\n" : "all good\n", bad);
    return bad != 0;
}
