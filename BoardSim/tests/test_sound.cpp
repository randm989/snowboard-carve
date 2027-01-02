#include "../core/Courses.h"
#include "../core/RiderSnow.h"
#include "../core/Snow.h"
#include "../core/SoundFeel.h"
#include <cstdio>
#include <memory>
#include <string>
using namespace board;
static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

struct Heard {
    double last[SoundFeel::LoopCount] = {}, most[SoundFeel::LoopCount] = {}, hit[SoundFeel::HitCount] = {};
    double warnedAt = -1, fellAt = -1, groundInAir = 0;  // s, s, loudest board sound well into a jump
    Fall fall = Fall::None;
};
template <class F> static Heard ride(CourseId id, double y, double speed, double secs, F input) {
    Course c(id); BoardSim sim; SoundFeel sound; Heard h;
    const Ground start = c.sample(0, y);
    sim.reset(start.point, onPlane({1, 0, 0}, start.normal), speed * ridePace);
    for (int i = 0; i < int(secs * 120); ++i) {
        const Ground g = c.sample(sim.s.pos.x, sim.s.pos.y);
        sim.step(input(sim.s, i / 120.0), g, 1.0 / 120);
        sound.update(sim.s, g.surface, 1.0 / 120);
        for (int k = 0; k < SoundFeel::LoopCount; ++k) {
            h.last[k] = sound.level[k]; h.most[k] = std::max(h.most[k], sound.level[k]);
            if (k != SoundFeel::Wind && k != SoundFeel::Rush && sim.s.airborne && sim.s.airTime > 0.25) h.groundInAir = std::max(h.groundInAir, sound.level[k]);
        }
        for (int k = 0; k < SoundFeel::HitCount; ++k) h.hit[k] = std::max(h.hit[k], sound.hit[k]);
        if (h.warnedAt < 0 && std::max(sound.level[SoundFeel::Slipping], sound.level[SoundFeel::Biting]) > 0.4) h.warnedAt = i / 120.0;
        if (h.fellAt < 0 && sim.s.fall != Fall::None) h.fellAt = i / 120.0;
    }
    h.fall = sim.s.fall;
    return h;
}

int main() {
    using S = SoundFeel;
    // `off` is how far the lean misses the balanced one, as a share of full stick.
    auto carve = [](double trigger, double off) { return [=](const State& s, double) { return Input{s.balancedLean / 0.9 + off, 0, trigger, 0}; }; };
    const auto none = [](const State&, double) { return Input{}; };
    const auto bunny = CourseId::BunnyHill;

    auto flat = ride(bunny, 0, 5, 1.5, none);
    CHECK(flat.last[S::Glide] > 0.3 && flat.last[S::Hold] + flat.last[S::Scrub] + flat.most[S::Slipping] + flat.most[S::Biting] < 0.05, "a flat board only glides: %.2f", flat.last[S::Glide]);
    auto light = ride(bunny, 0, 6, 2, carve(0.3, 0)), firm = ride(bunny, 0, 8, 2, carve(0.6, 0));
    CHECK(firm.last[S::Hold] > light.last[S::Hold] + 0.2 && firm.last[S::Hold] > 3 * firm.last[S::Glide], "a held edge is louder the firmer it is: %.2f, %.2f", light.last[S::Hold], firm.last[S::Hold]);
    CHECK(firm.last[S::Slipping] + firm.last[S::Biting] < 0.05, "a matched carve settles with no warning");
    auto over = ride(bunny, 0, 8, 2, carve(0.4, 0.42)), under = ride(bunny, 0, 8, 2, carve(0.5, -0.65));
    CHECK(over.last[S::Slipping] > 0.4 && over.last[S::Biting] < 0.1, "leaning too far for the edge slips: %.2f", over.last[S::Slipping]);
    CHECK(under.most[S::Biting] > 0.8 && under.most[S::Slipping] < 0.2, "too much edge for the lean bites: %.2f", under.most[S::Biting]);
    CHECK(under.fall != Fall::None && under.hit[S::OverEdged] > 0 && under.fellAt - under.warnedAt > 0.5, "that warning comes %.2f s before the fall", under.fellAt - under.warnedAt);

    auto stopping = [](const State& s, double t) { return Input{std::min(-0.2, s.balancedLean * s.travel / 0.9), s.slipAngle > 1.0 ? 0.6 : 0.25, 0, t < 0.2 || s.slipAngle > 1.2 ? 0.0 : -1.0}; };
    auto stop = ride(bunny, 0, 8, 1.8, stopping);
    CHECK(stop.last[S::Scrub] > 0.6 && stop.last[S::Hold] < 0.05 && stop.fall == Fall::None, "a stop scrubs: %.2f", stop.last[S::Scrub]);
    auto caught = ride(bunny, 0, 8, 1.8, [=](const State& s, double t) { return t < 1 ? stopping(s, t) : Input{-0.3, 0, 0.6, 0}; });
    CHECK(caught.hit[S::Caught] > 0.5 && caught.most[S::Biting] > 0.9 && caught.hit[S::CaughtEdge] > 0, "a catch hits hard: %.2f", caught.hit[S::Caught]);
    CHECK(stop.last[S::Biting] < 0.05, "a stop on a firm edge gives no false warning");
    { // The same skid, but the edge is slowly let go. The board trips once it is flat.
      Course c(bunny); BoardSim sim; SoundFeel sound; double warned = -1, tripped = -1;
      const Ground start = c.sample(0, 0);
      sim.reset(start.point, onPlane({1, 0, 0}, start.normal), 11 * ridePace);
      for (double t = 0; t < 3.5 && sim.s.fall == Fall::None; t += 1.0 / 120) {
          const Ground g = c.sample(sim.s.pos.x, sim.s.pos.y);
          sim.step(t < 0.8 ? stopping(sim.s, t) : Input{0.3 * sim.s.balancedLean * sim.s.travel / 0.9, std::max(0.0, 0.3 - 0.6 * (t - 0.8)), 0, 0}, g, 1.0 / 120);
          sound.update(sim.s, g.surface, 1.0 / 120);
          if (t > 0.8 && warned < 0 && sound.level[S::Biting] > 0.4) warned = t;
          if (t > 0.8 && tripped < 0 && sim.s.catching) tripped = t;
      }
      CHECK(sim.s.fall != Fall::None && warned > 0 && tripped - warned > 0.2, "easing off an edge in a fast skid warns %.2f s before it catches", tripped - warned); }
    auto jump = ride(CourseId::Park, 4, 9, 8, none);
    CHECK(jump.hit[S::Landed] > 0 && jump.groundInAir < 0.02, "a jump is quiet but for the wind, then lands: %.2f", jump.hit[S::Landed]);
    auto box = ride(CourseId::Park, -6, 6, 9, none);
    CHECK(box.most[S::Waxed] > 0.4 && box.most[S::Whet] + box.most[S::Grind] < 0.05 && flat.most[S::Waxed] == 0, "a flat board glides over metal: %.2f", box.most[S::Waxed]);
    { // The same drop onto different ground.
      const Surface grounds[] = {surfaces::groomed, surfaces::powder, surfaces::metal};
      const int heard[] = {S::Landed, S::Puffed, S::Clapped};
      for (int k = 0; k < 3; ++k) {
          SoundFeel sound; State s; s.vel = Vec3{5, 0, -5} * ridePace; s.airborne = true; s.airTime = 0.6; sound.update(s, grounds[k], 1.0 / 120);
          s.airborne = false; s.vel = {5, 0, 0}; sound.update(s, grounds[k], 1.0 / 120);
          double all = 0; for (int i = S::Landed; i <= S::Clapped; ++i) all += sound.hit[i];
          CHECK(sound.hit[heard[k]] > 0.75 * all && all > 0.5, "landing %d sounds like its ground: %.2f of %.2f", k, sound.hit[heard[k]], all);
      } }
    { // Unsteady hands: the strain comes and goes several times a second.
      SoundFeel sound; State s; s.vel = {8, 0, 0}; s.lean = 0.4; s.balancedLean = 0.2; int starts = 0; bool on = false;
      for (int i = 0; i < 480; ++i) {
          s.strain = 0.6 + 0.6 * std::sin(i / 120.0 * 6.2832 * 4); sound.update(s, surfaces::groomed, 1.0 / 120);
          const double w = sound.level[S::Slipping]; if (!on && w > 0.25) on = true, ++starts; else if (on && w < 0.15) on = false;
      }
      CHECK(starts == 1, "a wobble is one warning, not a string of chirps: %d", starts); }
    { // The same fall speed after a hop and after a jump, then an edge that catches twice in quick succession.
      const auto land = [](double air) { SoundFeel sound; State s; s.vel = {8, 0, -1}; s.airborne = true; s.airTime = air; sound.update(s, surfaces::groomed, 1.0 / 120); s.airborne = false; sound.update(s, surfaces::groomed, 1.0 / 120); return sound.hit[S::Landed]; };
      CHECK(land(0.5) > 2 * land(0.12), "a hop is quieter than a jump: %.2f, %.2f", land(0.12), land(0.5));
      SoundFeel sound; State s; s.vel = {8, 0, 0}; int thuds = 0;
      for (int i = 0; i < 180; ++i) { s.catching = i % 30 < 10 && (i < 60 || i > 140); sound.update(s, surfaces::groomed, 1.0 / 120); thuds += sound.hit[S::Caught] > 0; }
      CHECK(thuds == 2, "a stuttering catch thuds once, a later one again: %d", thuds); }
    { // Every kind of fall, on the real snow. What is heard has to be touching it.
      const char* names[] = {"", "washed out", "over-edged", "caught edge", "crumpled", "collided", "over the nose"};
      for (int kind = 1; kind <= int(Fall::OverNose); ++kind) for (double speed : {5.0, 11.0}) {
          Course c(CourseId::LongCarve); BoardSim sim; SoundFeel sound; rider::Animator body; const Input in;
          const Ground start = c.sample(60, 0); sim.reset(start.point, onPlane({1, 0, 0}, start.normal), speed * ridePace);
          double off = 0, stray = 0, slid = 0, hitAt = -1, metAt = -1; int blows = 0;
          for (int f = 0; f < 240; ++f) {
              if (f == 30) sim.s.fall = Fall(kind), sim.s.lean = 0.3;
              for (int k = 0; k < 2; ++k) {
                  const Ground g = c.sample(sim.s.pos.x, sim.s.pos.y); sim.step(in, g, 1.0 / 120); sound.update(sim.s, g.surface, 1.0 / 120);
                  for (int i = S::WashedOut; i <= S::Collided; ++i) if (sound.hit[i] > 0) { ++blows; hitAt = f / 60.0; }
              }
              const double loud = sound.level[S::Scrub] + sound.level[S::Glide] + sound.level[S::Hold] + sound.level[S::Slipping] + sound.level[S::Biting] + sound.level[S::Powder] + sound.level[S::Dragging];
              if (f > 30 && off > 0.15) stray = std::max(stray, loud);
              if (f > 30) slid = std::max(slid, loud);
              body.update(sim.s, in, sim.tune, 1.0 / 60, false, &c); body.holdBack(sim.s, 1.0 / 60);
              const Touching t = rider::touching(body, sim.s, c); sound.touch(t);
              off = t.board + t.body == 0 ? off + 1.0 / 60 : 0;
              if (f >= 30 && metAt < 0 && t.body > 0.5) metAt = f / 60.0;
          }
          const bool onTime = kind == int(Fall::Collided) ? hitAt < 0.55 : std::fabs(hitAt - metAt) < 0.04;
          CHECK(stray < 0.03 && slid > 0.2 && blows == 1 && onTime, "%s at %.0f m/s: silent in the air (%.3f), slides (%.2f), one blow at %.2f s when the body lands at %.2f s", names[kind], speed, stray, slid, hitAt - 0.5, metAt - 0.5);
      } }
    { SoundFeel sound; State s; s.vel = {8, 0, 0}; double on[2];
      for (int k = 0; k < 2; ++k) { sound.reset(); for (int i = 0; i < 60; ++i) sound.update(s, k ? surfaces::powder : surfaces::groomed, 1.0 / 120); on[k] = sound.level[S::Powder]; }
      CHECK(on[0] == 0 && on[1] > 0.2 && sound.level[S::Glide] < on[1], "deep snow has its own sound: %.2f, %.2f on packed snow", on[1], on[0]);
      const auto rings = [&](const Surface& g) { sound.reset(); for (int i = 0; i < 60; ++i) sound.update(s, g, 1.0 / 120); return sound.level[S::Skim]; };
      CHECK(rings(surfaces::deep) == 0 && rings(surfaces::groomed) == 0 && rings(surfaces::ice()) > 0.1, "and never a ring of ice, which has %.2f", rings(surfaces::ice())); }
    { // The same ground under a flat board and under more and more of an edge, at 10 m/s.
      const auto on = [](const Surface& g, double edge, double skid = 0) { SoundFeel sound; State s; s.vel = {10, 0, 0}; s.edge = edge; s.skid = skid; for (int i = 0; i < 120; ++i) sound.update(s, g, 1.0 / 120); return sound; };
      const SoundFeel ice = on(surfaces::ice(), 0), iced = on(surfaces::ice(), 0.5);
      CHECK(ice.level[S::Skim] < 0.3 && ice.level[S::Slice] == 0 && iced.level[S::Slice] > 3 * ice.level[S::Skim], "ice is quiet flat, %.2f, and an edge in it isn't, %.2f", ice.level[S::Skim], iced.level[S::Slice]);
      // Partly icy ground is drawn as sheets with snow between. A board sounds like the one it is on.
      const Surface patchy = mix(surfaces::groomed, surfaces::ice(), 0.38);
      double most[2][3] = {}; bool met[2] = {};
      for (double x = 0; x < 60; x += 1.5) { SoundFeel sound; State s; s.vel = {10, 0, 0}; s.pos = {x, 7, 0}; s.edge = 0.5; s.sideForce = 0.5; s.skid = 0.5; s.slip = 3;
        for (int i = 0; i < 120; ++i) sound.update(s, patchy, 1.0 / 120);
        const int black = Sheets::at(x, 7, patchy.icy); met[black] = true;
        int k = 0; for (int loop : {S::Slice, S::Scrub, S::Biting}) most[black][k++] = sound.level[loop]; }
      CHECK(met[0] && met[1] && most[1][0] > 0.5 && most[1][0] > 2 * most[1][1] && most[0][0] < most[0][1], "a sheet of ice on a patchy hill cuts, %.2f over %.2f of scrubbing, and the snow beside it scrubs, %.2f over %.2f", most[1][0], most[1][1], most[0][1], most[0][0]);
      CHECK(most[0][2] == most[1][2], "and the warnings are the same on both");
      double last = 0, sharp = 0; bool rises = true;
      for (double e : {0.2, 0.4, 0.6, 0.8, 1.0}) { const SoundFeel m = on(surfaces::metal, e); const double harsh = 0.5 * m.level[S::Whet] + m.level[S::Grind]; rises = rises && harsh > last && m.edgePitch >= sharp; last = harsh; sharp = m.edgePitch; }
      CHECK(rises && last > 0.9, "metal gets harsher with every bit of edge, up to %.2f", last);
      const SoundFeel across = on(surfaces::metal, 0, 1);
      CHECK(across.level[S::Waxed] > 0.4 && across.level[S::Whet] + across.level[S::Grind] == 0, "a board flat across a rail only glides");
      CHECK(on(surfaces::wood, 0).level[S::Hard] > 0.2 && on(surfaces::rock, 0).level[S::Hard] > 0.2 && on(surfaces::wood, 0.5).level[S::Whet] == 0, "wood and rock are no steel");
      for (const Surface& g : {surfaces::groomed, surfaces::firm, surfaces::powder, surfaces::chopped}) for (double e : {0.0, 0.6}) { const SoundFeel m = on(g, e); double hard = 0; for (int i = S::Skim; i <= S::Grind; ++i) hard += m.level[i]; if (hard + m.level[S::Hard] > 0) CHECK(false, "snow sounds of something hard: %.2f", hard); } }
    { // A tap that pays, one that doesn't, and a wobble at the same time.
      const auto tap = [](double worked, double strain) {
          SoundFeel sound; State s; s.vel = {14, 0, 0}; s.strain = strain; s.lean = 0.4; s.balancedLean = 0.2; struct { double before, least = 9, warned = 9, bass = 0, bassFor = 0, slap = 0; } h;
          for (int i = 0; i < 240; ++i) {
              s.beat = i < 120 ? 0 : i < 132 ? 1 : i < 156 ? 2 : 0; s.worked = s.beat == 2 ? worked : 0;
              sound.update(s, surfaces::groomed, 1.0 / 120);
              if (i == 119) h.before = sound.level[S::Glide];
              if (i > 119) h.least = std::min(h.least, sound.level[S::Glide]), h.warned = std::min(h.warned, sound.level[S::Slipping]), h.bass = std::max(h.bass, sound.level[S::Weight]), h.bassFor += sound.level[S::Weight] > 0.3 ? 1.0 / 120 : 0, h.slap = std::max(h.slap, sound.hit[S::Clapped]);
          }
          return h; };
      const auto good = tap(0.2, 0), bad = tap(-0.2, 0), shaky = tap(0.2, 1);
      CHECK(good.least < 0.6 * good.before && good.bass > 0.6 && good.bassFor > 0.08 && good.bassFor < 0.2, "a pump that pays dips to %.2f of the sound, then %.2f s of bass", good.least / good.before, good.bassFor);
      CHECK(bad.bass == 0 && bad.slap > 0.1 && good.slap == 0, "one that doesn't has no bass, only a slap");
      CHECK(shaky.warned > 0.8, "and a warning stays as loud through it: %.2f", shaky.warned); }
    { SoundFeel sound; State s; s.vel = {8, 0, 0}; s.skid = 1; s.slip = 5; s.sideForce = 0.4; double rasp[2];
      for (int k = 0; k < 2; ++k) { sound.reset(); for (int i = 0; i < 60; ++i) sound.update(s, k ? surfaces::deep : surfaces::groomed, 1.0 / 120); rasp[k] = sound.level[S::Scrub]; }
      CHECK(rasp[1] < 0.3 * rasp[0] && sound.level[S::Powder] > 0.3, "a skid in deep snow is a swish, %.2f, not a rasp, %.2f", sound.level[S::Powder], rasp[1]); }
    { // Over somebody's carve, faster and slower, and over fresh snow.
      const auto crossing = [](double speed, bool track) {
          Course c(CourseId::BunnyHill); BoardSim sim; SoundFeel sound; auto snow = std::make_unique<Snow>(); Ground g = c.sample(60, 0); snow->reset(g.point);
          for (double a = -14; track && a < 14; a += 0.45) snow->groove({66 + 0.17 * a, a, 0}, {66 + 0.17 * (a + 0.45), a + 0.45, 0}, 0.13, 0.08, 1);
          sim.reset(g.point, onPlane({1, 0, 0}, g.normal), speed * ridePace);
          std::pair<int, double> heard{0, 0};
          for (int i = 0; i < 1200 && sim.s.pos.x < 72; ++i) {
              g = snow->under(c.sample(sim.s.pos.x, sim.s.pos.y), sim.s, sim.tune, 1.0 / 120); sim.step({0.01, 0, 0, 0}, g, c, 1.0 / 120); snow->step(sim.s, sim.tune, g, c, 1.0 / 120);
              sound.update(sim.s, g.surface, 1.0 / 120, snow->jolt);
              if (sound.hit[S::Crossed] > 0) ++heard.first, heard.second = std::max(heard.second, sound.hit[S::Crossed]);
          }
          return heard; };
      const auto fast = crossing(10, true), slow = crossing(4, true), fresh = crossing(10, false);
      CHECK(fast.first >= 1 && fast.first <= 4 && fast.second > slow.second && fresh.first == 0, "a track under the board is heard, %d knocks up to %.2f, softer when slow, %.2f, and fresh snow is not", fast.first, fast.second, slow.second); }
    { // The tail flick against an evenly weighted twist and against a hard carve.
      const auto turn = [](double feet) { BoardSim b; SoundFeel sound; const Ground g; b.reset({}, {1, 0, 0}, 8); double most = 0;
          for (int i = 0; i < 100; ++i) { b.step({0, 0, 0, i > 60 ? 1.0 : 0.0, 0, false, feet}, g, 1.0 / 120); sound.update(b.s, g.surface, 1.0 / 120); most = std::max(most, sound.level[S::Sweeping]); } return most; };
      CHECK(turn(1) > 0.5 && turn(0) < 0.05 && firm.most[S::Sweeping] < 0.05, "a tail swung round the front foot sweeps: %.2f, not in a carve: %.2f", turn(1), firm.most[S::Sweeping]); }
    { // Dropping into deep snow and riding on through it.
      const auto drop = [](const Surface& on) { BoardSim b; SoundFeel sound; const double tilt = 0.2; b.reset({0, 0, 0.8}, {std::cos(tilt), 0, -std::sin(tilt)}, 8); b.s.airborne = true; std::pair<double, double> heard{0, 0};
          for (int i = 0; i < 240; ++i) { const double x = b.s.pos.x; b.step({}, {{std::sin(tilt), 0, std::cos(tilt)}, {x, 0, -std::tan(tilt) * x}, on}, 1.0 / 120); sound.update(b.s, on, 1.0 / 120); heard.first = std::max(heard.first, sound.level[S::Sinking]); heard.second = sound.level[S::Sinking]; } return heard; };
      const auto deep = drop(surfaces::deep), firmly = drop(surfaces::groomed);
      CHECK(deep.first > 0.3 && deep.second < 0.1 && firmly.first == 0, "deep snow packs down under a drop, %.2f, and then is quiet, %.2f", deep.first, deep.second); }
    { // Getting up: hands, knees and board come down one after the other, whether poses are held or not. Lying still nothing is hit, but for a hand that comes down from the head.
      for (double held : {0.0, 12.0}) for (int kind : {1, 3, 6}) {
          Course c(CourseId::BunnyHill); BoardSim sim; SoundFeel sound; rider::Animator body(false, held); const Ground start = c.sample(60, 0); sim.reset(start.point, onPlane({1, 0, 0}, start.normal), 8 * ridePace);
          double pat = 0; int hands = 0, knees = 0, lying = 0, after = 0; double loud = 0, rolled = 0, high[2] = {}; bool up = false, kneels = false, fours = false;  // whether a knee comes down at all: one who lies on them already has them there
          for (int f = 0, late = 0; f < 1000 && late < 60; ++f) {
              if (f == 30) sim.s.fall = Fall(kind);
              if (f == 300) sim.s.rising = true;
              if (f > 300 && sim.s.fall == Fall::None && !sim.s.airborne) up = true, ++late;
              for (int k = 0; k < 2; ++k) {
                  const Ground g = c.sample(sim.s.pos.x, sim.s.pos.y); sim.step({}, g, 1.0 / 120); sound.update(sim.s, g.surface, 1.0 / 120);
                  const double soft[] = {sound.hit[S::Patted], sound.hit[S::Knelt], sound.hit[S::SetDown]};
                  const int n = (soft[0] > 0) + (soft[1] > 0) + (soft[2] > 0);
                  if (up) after += n; else if (f > 300) { hands += soft[0] > 0; pat = std::max(pat, soft[0]); knees += soft[1] > 0; for (double v : soft) loud = std::max(loud, v); } else if (f > 240) lying += n;
              }
              if (f > 300) rolled = std::max(rolled, sound.level[S::Dragging]);
              body.update(sim.s, {}, sim.tune, 1.0 / 60, false, &c); body.holdBack(sim.s, 1.0 / 60);
              const Touching t = rider::touching(body, sim.s, c); sound.touch(t);
              if (t.kneeling != fours) fours = t.kneeling, high[0] = high[1] = 0;  // gaps count from elsewhere now
              if (f > 300 && sim.s.fall != Fall::None) for (int i : {0, 1}) { const double gap = t.gap[Touching::KneeL + i]; high[i] = std::max(high[i], gap); if (high[i] > 0.1 && gap < 0.02) kneels = true; }
          }
          CHECK(up && hands >= 3 && hands < 20 && (knees >= 1 || !kneels) && pat > 0.05 && pat < 0.25 && loud < 0.75 && rolled > 0.05 && lying <= 1 && after == 0, "getting up from fall %d%s: %d hands up to %.2f, %d knees, at most %.2f, rolling %.2f; %d lying still, %d once up", kind, held > 0 ? " on twos" : "", hands, pat, knees, loud, rolled, lying, after);
      } }
    { // The wind of a straight run, faster and faster, then in the air, and with a warning.
      const auto blow = [](double speed, bool air, double strain, double secs) { SoundFeel sound; State s; s.vel = {speed, 0, 0}; s.airborne = air; s.airTime = 1; s.lean = 0.4; s.balancedLean = 0.2;
          std::pair<double, double> heard{0, 0};
          for (int i = 0; i < 960 + int(secs * 120); ++i) { s.strain = i < 960 ? 0 : strain; sound.update(s, surfaces::groomed, 1.0 / 120); if (i >= 480 && i < 960) heard.first += (sound.level[S::Wind] + sound.level[S::Rush]) / 480; }
          heard.second = sound.level[S::Wind] + sound.level[S::Rush]; return heard; };
      double last = 0, least = 9; std::string all;
      for (double v : {5.0, 8.0, 11.0, 14.0, 17.0, 20.0, 24.0}) { const double now = blow(v, false, 0, 0).first; if (last > 0) least = std::min(least, now / last); last = now; char one[16]; std::snprintf(one, sizeof one, " %.2f", now); all += one; }
      CHECK(least > 1.12, "the wind builds all the way:%s", all.c_str());
      CHECK(blow(12, true, 0, 0).first > 1.2 * blow(12, false, 0, 0).first, "and opens up in the air: %.2f, %.2f", blow(12, true, 0, 0).first, blow(12, false, 0, 0).first);
      const double calm = blow(18, false, 0, 0.3).second, tense = blow(18, false, 1.2, 0.3).second;
      CHECK(tense < 0.5 * calm, "a warning is given room within 0.3 s: %.2f to %.2f", calm, tense);
      SoundFeel sound; State s; double step = 0, was = 0;
      for (int i = 0; i < 2400; ++i) { s.vel = {24.0 * i / 2400, 0, 0}; s.airborne = i % 600 > 500; s.airTime = s.airborne ? (i % 600 - 500) / 120.0 : 0; sound.update(s, surfaces::groomed, 1.0 / 120); const double now = sound.level[S::Wind] + sound.level[S::Rush]; step = std::max(step, std::fabs(now - was)); was = now; }
      CHECK(step < 0.03 && sound.windPitch > 1.1 && sound.windPitch < 1.3, "with no jumps in it: %.3f", step); }
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
