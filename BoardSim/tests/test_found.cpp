// Rides the mission that finds something halfway, from the top to the last scene: the teacher gets away in the trees, the ride
// stops at the cabin, the stone is picked up there, and it goes on without the teacher until the end. Run from the repository root.
//   test_found          all of it
//   test_found talk     and where everybody is, every 5 s
#include "../core/Cabin.h"
#include "../core/GameUi.h"
#include "../core/Missions.h"
#include "../core/Pilot.h"
#include <cstdio>
#include <memory>
#include <thread>
#include <vector>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++failed; std::printf("%s  ", ok_ ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static const double DT = 1.0 / 120;

struct Pace { const char* name; Skill skill; double speed; unsigned seed; bool scene; };
struct Told {
    double upper = 0, lower = 0, least = 9, alone = 0, ahead = 0, gone = -1, lastSeen = 0, thawed = -1, onOnes = -1, dark = -1, apart = 1e9;
    int falls = 0, stood = 0;
    bool found = false, stands = true, hung = false, inside = false, ended = false, passed = false, late = false, ones = true;
};

static Told ride(const Pace& way, int at, bool talk) {
    Told told;
    Missions m;
    m.choose(at);
    const Course c(m.mission().course);
    Riders riders(c);
    BoardSim me;
    Snow snow;
    std::unique_ptr<Pilot> pilot;
    const auto put = [&] {
        const LessonStart from = m.start();
        const Ground g = c.sample(from.x, from.y);
        me.reset(g.point, onPlane(from.heading, g.normal), from.speed);
        riders.reset(me.s, !m.crowd());
        snow.reset(me.s.pos);
        m.begin(riders, c, me.s);
        PilotOptions o;
        if (way.speed > 0) o.speed = way.speed;
        pilot = std::make_unique<Pilot>(c, way.skill, way.seed, o);
    };
    put();
    int leg = 0;  // down to the cabin, at it, on from there, at the end
    double since = 0, say = 0, still = 0;
    const int walt = 0;
    for (double t = 0; t < 420 && leg < 3; t += DT) {
        since += DT;
        if (m.moves()) {
            (leg == 0 ? told.upper : told.lower) = since;
            put(); ++leg; since = 0;
        }
        // The scene, as the menus would play it.
        m.act.clear();
        if (leg == 1 && way.scene && since < 34) m.act = since < 3 ? "on" : since < 5 ? "in" : since < 7 ? "reach" : since < 14 ? "lift" : since < 20 ? "out" : "thaw";
        const Input in = m.plays() ? m.play(me.s, c, DT) : (*pilot)(me.s, DT);
        m.prepare(me.tune, me.s);
        const Ground g = c.beneath(me.s.pos);
        me.step(in, g, c, DT);
        snow.still.of[Stillness::Place] = m.hush();
        riders.step(me.s, me.tune, g, snow, DT);
        // Out of speed on the way, a player pushes along or goes back to a saved spot. The Pilot does neither, so it is set going again.
        still = (leg == 0 || leg == 2) && length(me.s.vel) < 0.3 ? still + DT : 0;
        const bool fell = me.s.fall != Fall::None && length(me.s.vel) < 0.3;
        if (fell || still > 4) {
            const Ground up = c.sample(me.s.pos.x, c.trackCentre(me.s.pos.x));
            me.reset(up.point, onPlane({1, 0, 0}, up.normal), fell ? 2 : 6);
            told.falls += fell;
            still = 0;
        }
        m.update(me.s, riders, c, DT);
        const MissionView& v = m.view();
        const auto* teacher = riders.person(m.idOf(walt));
        double nearest = 1e9, front = -1e9;
        for (size_t i = 0; i < m.mission().cast.size(); ++i) if (const auto* p = riders.person(m.idOf(int(i)))) {
            const double gap = p->sim.s.pos.x - me.s.pos.x;
            nearest = std::min(nearest, std::fabs(gap));
            if (p != teacher) front = std::max(front, gap);
        }
        if (leg == 0 || leg == 2) {
            if (since > 15) { told.ahead = std::max(told.ahead, front); if (nearest > 50) told.alone += DT; }
            if (leg == 0 && told.gone < 0) { if (teacher) told.lastSeen = teacher->sim.s.pos.x - me.s.pos.x; else told.gone = me.s.pos.x; }
            if (leg == 2 && teacher) told.late = true;
            const Riders::Person* mate = riders.person(m.idOf(1));
            told.ones = told.ones && v.ones == (leg == 0 ? 2 : 1) && mate && riders.partOf(mate->id)->ones == v.ones;
            if (leg == 0 && me.s.pos.x > 700) told.hung = told.hung || snow.still.pace(me.s.pos + Vec3{0, 4, 1}) < 0.6;
        }
        if (leg == 1) {
            told.found = v.amid;
            if (since > 0.1) told.stands = told.stands && me.s.fall == Fall::None && length(me.s.vel) < 0.1;
            told.inside = told.inside || c.cabin.inside;
            const double pace = snow.still.pace(c.cabin.at);
            if (told.onOnes < 0 && v.ones == 1) told.onOnes = since;
            if (told.dark < 0 && v.cue == 1) told.dark = since;
            if (told.thawed < 0 && pace > 0.95) told.thawed = since;
            if (since > 1) for (size_t i = 0; i < riders.people().size(); ++i) {
                const Vec3 a = riders.people()[i]->sim.s.pos;
                told.apart = std::min(told.apart, std::hypot(a.x - me.s.pos.x, a.y - me.s.pos.y));
                for (size_t k = 0; k < i; ++k) told.apart = std::min(told.apart, std::hypot(a.x - riders.people()[k]->sim.s.pos.x, a.y - riders.people()[k]->sim.s.pos.y));
            }
        }
        if (leg == 3) { told.ended = true; told.passed = v.passed; told.stood = int(riders.people().size()); told.ones = told.ones && riders.partOf(m.idOf(walt)) && riders.partOf(m.idOf(walt))->ones == 2 && riders.partOf(m.idOf(1))->ones == 1; }
        if (talk && (say -= DT) <= 0) {
            say = 10;
            std::printf("      %s leg %d %5.1f s  at %6.1f %+5.1f  %4.1f m/s ", way.name, leg, t, me.s.pos.x, me.s.pos.y - c.trackCentre(me.s.pos.x), length(me.s.vel));
            for (size_t i = 0; i < m.mission().cast.size(); ++i) if (const auto* p = riders.person(m.idOf(int(i)))) std::printf(" %s %+.0f", m.mission().cast[i].name, p->sim.s.pos.x - me.s.pos.x);
            std::printf("\n");
        }
    }
    return told;
}

int main(int argc, char**) {
    int at = -1;
    for (int i = 0; i < Missions::count(); ++i) if (missions()[size_t(i)].finds && !missions()[size_t(i)].returns) at = i;
    CHECK(at >= 0, "there is a mission that finds something");
    if (at < 0) return 1;
    CHECK(Course(missions()[size_t(at)].course).cabin.there, "and its course has the cabin");
    // The option is a surprise that this mission lets out.
    // Whether the fourth row of Settings, Graphics turns ones on, as a player would find it. Without it that press lands on the first row.
    const auto offers = [](const char* saved) {
        const Course hill(CourseId::BunnyHill);
        State state;
        Tuning tune;
        ui::RideView view;
        view.state = &state; view.tune = &tune; view.course = &hill;
        ui::GameUi menu;
        menu.load(saved);
        menu.startRide(1);
        for (const char* key : {"Escape", "Down", "Down", "Down", "Down", "Down", "Down", "Down", "Enter", "Down", "Enter", "Down", "Down", "Down", "Right"}) {
            ui::MenuInput in;
            in.keys = {key};
            menu.update(in, view, 1.0 / 60);
            menu.draw(view, 16.0 / 9);
        }
        return menu.ones(MissionView{});
    };
    CHECK(!offers("met=1\ntold=1\nmission.sidewinder=3\n"), "before it is passed no option speaks of ones");
    CHECK(offers("met=1\ntold=1\nmission.clearing=1\n"), "after it the option is there");
    ui::GameUi early;
    early.load("drawn=0\n");
    CHECK(!early.ones(MissionView{}), "and an old choice to move smoothly doesn't give it away");
    // The hand is on the stone in one picture and has it in the next, and nothing moves in between.
    for (const bool goofy : {false, true}) {
        const Course c(missions()[size_t(at)].course);
        Riders riders(c);
        AtCabin scene;
        rider::Animator body;
        body.goofy = goofy; body.posesPerSecond = 12; body.afoot = true;
        double apart = 0, slips = 0, high = 0, stirs = 0, lives = 0, early = 0;
        int jumps = 0;
        Vec3 was, head, end;
        for (int i = 0; i < 420; ++i) {
            const double t = i / 60.0;
            const char* act = t < 1 ? "in" : t < 3 ? "reach" : "lift";
            scene.update(act, {}, {}, 0, goofy, riders, c, 1.0 / 60);
            State s;
            s.pos = scene.at; s.heading = Riders::standing(scene.faces, goofy); s.up = {0, 0, 1};
            rider::strike(body.panel, *rider::poseCalled(t < 1 ? "stands" : t < 3 ? "reaches" : "carries"));
            body.panel.on = true; body.panel.change = t < 1 ? 1 : t < 3 ? 2 : 3; body.panel.flutters = scene.ones == 1;
            body.panel.looks = true; body.panel.look = scene.eyes;
            body.manner = scene.manner; body.offer = scene.offer;
            body.update(s, Input{}, Tuning{}, 1.0 / 60, false, &c);
            const Vec3 stone = carried(c.gem, body, s), p = body.palm(), hand = s.pos + s.heading * p.x + cross(s.up, s.heading) * p.y + s.up * p.z, now = body.pose[rider::Head].pos, tail = body.pose[rider::ScarfA3].pos;
            if (t >= 1 && t < 3) apart = std::max(apart, length(hand - stone));
            if (t >= 3) slips = std::max(slips, length(hand - stone)), high = std::max(high, stone.z - c.gem.at.z);
            if (i) {
                const double moved = std::max(length(hand - was), length(now - head));
                if (moved > 0.01) { ++jumps; if (argc > 1) std::printf("      jump of %.3f m at %.2f s\n", moved, t); } else { stirs = std::max(stirs, moved); (scene.ones == 1 ? lives : early) = std::max(scene.ones == 1 ? lives : early, length(tail - end)); }
            }
            was = hand; head = now; end = tail;
        }
        CHECK(apart < 0.015 && slips < 0.015 && high > 0.2, "%s: the hand is %.1f cm from the stone before it is taken and %.1f cm after, and lifts it %.0f cm", goofy ? "goofy" : "regular", apart * 100, slips * 100, high * 100);
        CHECK(jumps == 2 && stirs == 0, "%s: %d jumps, and between them they are still (%.4f m)", goofy ? "goofy" : "regular", jumps, stirs);
        CHECK(early == 0 && lives > 0.0001 && lives < 0.02, "%s: only once the light is out the scarf moves (%.4f m a picture, %.4f before)", goofy ? "goofy" : "regular", lives, early);
    }
    const std::vector<Pace> ways = {{"good", skills::expert, 0, 5, true}, {"middling", skills::intermediate, 7, 6, true}, {"middling, no scene", skills::intermediate, 0, 7, false}};
    std::vector<Told> all(ways.size());
    std::vector<std::thread> riding;
    for (size_t i = 0; i < ways.size(); ++i) riding.emplace_back([&, i] { all[i] = ride(ways[i], at, argc > 1); });
    for (auto& one : riding) one.join();
    for (size_t i = 0; i < ways.size(); ++i) {
        const Told& t = all[i];
        const char* n = ways[i].name;
        std::printf("--- %s: %.0f s to the cabin and %.0f s on from there, %d falls, group %.0f m ahead at most, %.0f s alone\n", n, t.upper, t.lower, t.falls, t.ahead, t.alone);
        CHECK(t.found && t.ended && t.passed, "%s: comes to the cabin and to the end", n);
        CHECK(t.gone > 300 && t.gone < 640, "%s: the teacher gets away in the trees (last seen %+.0f m away, %.0f m down)", n, t.lastSeen, t.gone);
        CHECK(!t.late && t.stood == 6, "%s: and is at the end again, not before (%d there)", n, t.stood);
        CHECK(t.alone < 8 && t.ahead < 90, "%s: the rest stay near", n);
        CHECK(t.stands, "%s: stands still at the cabin, whatever the stick does", n);
        CHECK(t.hung, "%s: the snow slows on the way there", n);
        CHECK(t.apart > 0.55, "%s: nobody stands in anybody else (%.2f m)", n, t.apart);
        CHECK(t.ones, "%s: all on twos before, on ones after, but for the teacher", n);
        if (!ways[i].scene) continue;
        CHECK(t.inside && t.onOnes > 7 && t.dark > t.onOnes && t.dark < 14, "%s: the stone goes dark at %.1f s and they move on ones from %.1f s", n, t.dark, t.onOnes);
        CHECK(t.thawed > 23 && t.thawed < 32, "%s: time comes back slowly, by %.1f s", n, t.thawed);
    }
    std::printf("%s\n", failed ? "FAILED" : "All good");
    return failed != 0;
}
