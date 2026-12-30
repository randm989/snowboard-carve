// The run where the mountain puts up kickers and landings: each lies flat until the rider is near and stands still before they are on it,
// the snow is drawn as high as it is ridden, whoever keeps going is carried over every hole, and whoever stops on the way up isn't.
//   test_once_more
#include "../core/Blasts.h"
#include "../core/GameUi.h"
#include "../core/Lost.h"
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

struct Told { bool down = false; int falls = 0, words = 0; std::string log; };
// In the mission, first try, put back above a hole as in the game.
static Told ride(const Skill& skill, unsigned seed) {
    Told told;
    Missions m; m.play(missions_::oneMore()); m.stand(Scene::Before);
    Course c(m.mission().course); Riders riders(c); BoardSim me; Snow snow; Blasts blasts; Lost lost;
    blasts.reset(c, false);
    const LessonStart from = m.start(); const Ground g0 = c.sample(from.x, from.y);
    me.reset(g0.point, onPlane(from.heading, g0.normal), from.speed);
    riders.reset(me.s, !m.crowd()); snow.reset(me.s.pos); m.begin(riders, c, me.s);
    Pilot pilot(c, skill, seed);
    double lying = 0;
    for (double t = 0; t < 400 && !told.down; t += DT) {
        const Input in = m.plays() ? m.play(me.s, c, DT) : pilot(me.s, DT);
        m.prepare(me.tune, me.s);
        blasts.step(c, me.s, snow, DT);
        const Ground g = c.beneath(me.s.pos);
        const bool up = me.s.fall == Fall::None;
        me.step(in, g, c, DT);
        riders.step(me.s, me.tune, g, snow, DT);
        m.update(me.s, riders, c, DT);
        if (up && me.s.fall != Fall::None) ++told.falls;
        if (m.gone.due()) { m.taught[int(m.gone.kind)] = true; const LessonStart to = m.gone.back(c); const Ground u = c.sample(to.x, to.y); m.putBack(); me.reset(u.point, onPlane(to.heading, u.normal), to.speed); lying = 0; }
        if (m.view().failed) break;
        if (m.gone.on()) continue;
        lying = me.s.fall != Fall::None ? lying + DT : 0;
        if (lying > 2) { lost.clear(); lost.step(me.s, c, DT); const LessonStart to = lost.back(c); const Ground u = c.sample(to.x, to.y); me.reset(u.point, onPlane(to.heading, u.normal), to.speed); }
        told.down = m.moves();
    }
    for (double w : m.view().odd) told.words += w >= 0;
    return told;
}

int main() {
    const Course c(CourseId::OnceMore);
    const auto& up = c.heaves();
    const std::vector<Notch>& holes = c.notches();
    CHECK(up.size() >= 16 && holes.size() >= 6, "%zu things rise and there are %zu holes", up.size(), holes.size());
    double early = 1e9, late = 1e9, flat_ = 0, off = 0, sag = 0;
    const auto drawn = [&](double x) { return c.fold.seen({x, c.trackCentre(x), c.sample(x, c.trackCentre(x)).point.z}).z - c.sample(x, c.trackCentre(x)).point.z; };
    for (size_t i = 0; i < up.size(); ++i) {
        const Heave& h = up[i];
        CHECK(h.sharp && h.up.last() - h.up.first() < 60, "number %zu has an edge and is %.0f m long", i, h.up.last() - h.up.first());
        const double foot = up[i - i % 2].up.first();
        early = std::min(early, h.up.first() - h.from);
        if (i % 2 == 0) late = std::min(late, foot - h.to);
        c.fold.rows(h.from - 1, 0);
        for (double x = h.up.first() + 0.3; x < h.up.last(); x += 0.23) {
            const double all = c.heaved(x, c.trackCentre(x));
            flat_ = std::max(flat_, std::fabs(all + drawn(x)));
        }
        c.fold.rows(h.to + 0.1, 0);  // drawn as it is ridden, once it is up
        if (i % 2 == 0) for (double x = h.up.first() + 0.3; x < h.up.first() + 14; x += 0.4) sag = std::max(sag, std::fabs(drawn(x)));
        c.fold.rows((h.from + h.to) / 2, 0);
        for (double x = h.up.first() + 0.3; x < h.up.last(); x += 0.4) off = std::max(off, drawn(x));
    }
    CHECK(early > 45, "each begins to rise when the rider is at least %.0f m away", early);
    CHECK(late > 7, "a kicker stands still when the rider is at least %.1f m from its foot", late);
    CHECK(flat_ < 0.35, "until then the snow is drawn plain, to %.2f m", flat_);
    CHECK(sag < 0.02, "and a kicker that is up is drawn as it is ridden, to %.3f m", sag);
    CHECK(off < 0.02, "nothing is ever drawn higher than it will be (%.3f m)", off);
    CHECK(holes[0].gap <= 6.5 && holes[0].x - up[size_t(2)].up.first() > 100, "the first hole is small, %.1f m", holes[0].gap);
    double least = 1e9;
    for (const Heave& h : up) if (h.up.last() < holes[0].x - 20) least = std::min(least, holes[0].x - h.up.last());
    CHECK(least > 80, "with %.0f m of plain snow above it", least);

    std::vector<Told> all(16);
    std::vector<std::thread> crew;
    for (size_t k = 0; k < 4; ++k) crew.emplace_back([&, k] { for (size_t i = k; i < all.size(); i += 4) all[i] = ride(i < 8 ? skills::expert : skills::intermediate, unsigned(i + 1)); });
    for (auto& one : crew) one.join();
    int good = 0, fine = 0, words = 1000;
    for (size_t i = 0; i < all.size(); ++i) { (i < 8 ? good : fine) += all[i].down; if (all[i].down) words = std::min(words, all[i].words); }
    CHECK(good == 8 && fine >= 5, "in the mission %d of 8 good and %d of 8 average riders get to the bottom", good, fine);
    CHECK(words == int(missions_::oneMore().odd.size()), "and all of its %d words happen", words);

    // Straight at the first hole, at a pace nobody has to work for, and far too slow.
    for (double v : {12.0, 1.0}) {
        BoardSim me; Lost lost;
        const double x = v > 5 ? holes[0].x - 40 : holes[0].x - 6;
        const Ground g = c.sample(x, c.trackCentre(x));
        me.reset(g.point, onPlane({1, 0, 0}, g.normal), v);
        bool in = false;
        for (double t = 0; t < 8 && me.s.pos.x < holes[0].x + 30; t += DT) { me.step({}, c.beneath(me.s.pos), c, DT); in = in || c.under(me.s.pos.x, me.s.pos.y, me.s.pos.z) > lost.deep; }
        CHECK(v > 5 ? !in && me.s.fall == Fall::None && me.s.pos.x > holes[0].x + 29 : me.s.pos.x < holes[0].x + 9, "at %.0f m/s, %s (%.0f m from the lip)", v, v > 5 ? "hands off, the first hole is cleared" : "it isn't", me.s.pos.x - holes[0].x);
    }
    // The cut in the last scene: from one step to the next they all stand at the top of the next mission's run.
    for (const Mission& m0 : missions()) if (*m0.top) {
        Missions m; m.play(m0); m.stand(Scene::After);
        std::unique_ptr<Course> hill; std::unique_ptr<Riders> riders;
        BoardSim me; Snow snow;
        const auto put = [&] {  // as the hosts do
            const LessonStart from = m.start();
            if (!hill || hill->id != from.course) { riders.reset(); hill = std::make_unique<Course>(from.course); riders = std::make_unique<Riders>(*hill); }
            const Ground g = hill->sample(from.x, from.y);
            me.reset(g.point, onPlane(from.heading, g.normal), from.speed);
            riders->reset(me.s, true); snow.reset(me.s.pos); m.begin(*riders, *hill, me.s);
        };
        const auto run = [&](double seconds) { for (double t = 0; t < seconds; t += DT) { const Ground g = hill->beneath(me.s.pos); me.step(m.plays() ? m.play(me.s, *hill, DT) : Input{}, g, *hill, DT); riders->step(me.s, me.tune, g, snow, DT); m.update(me.s, *riders, *hill, DT); if (m.moves()) put(); } };
        put(); m.act = "on"; run(8);
        const CourseId was = hill->id;
        const bool down = me.s.pos.x > hill->length - (m0.avalanche.lost >= 0 ? 60 : 0) && m.view().passed;  // who looks for somebody stands a little up the hill
        m.act = "moved"; run(DT * 2);
        double next = 0;
        for (const Mission& n : missions()) if (!std::strcmp(n.key, m0.top)) next = n.from.at;
        int near_ = 0; double apart = 1e9, fastest = length(me.s.vel);
        const CourseId is = hill->id;
        const bool sharp = m.view().cover < 0.01;
        run(4);
        std::vector<Vec3> all{me.s.pos};
        for (const auto& p : m.view().people) all.push_back(p.pos);
        for (size_t i = 0; i < all.size(); ++i) { near_ += std::fabs(all[i].x - next - 8) < 16; for (size_t k = 0; k < i; ++k) apart = std::min(apart, length(all[i] - all[k])); }
        for (const auto& p : m.view().people) fastest = std::max(fastest, length(p.vel));
        CHECK(down && was == m0.course && is != was && sharp && m.view().passed, "%s: from the bottom of %s to the top of %s in one cut", m0.key, levelOf(was).key, levelOf(is).key);
        CHECK(near_ == 6 && int(all.size()) == 6 && apart > 1 && fastest < 0.4, "%d of 6 stand there, %.1f m apart, and nobody slides (%.2f m/s)", near_, apart, fastest);
        m.stand(Scene::Before); put();
        CHECK(hill->id == m0.course && me.s.pos.x < m0.from.at + 24, "and the ride again is on its own hill");
    }
    std::printf("%s\n", failed ? "FAILED" : "All good");
    return failed != 0;
}
