#include "../core/Courses.h"
#include "../core/RiderSnow.h"
#include "../core/SoundFeel.h"
#include <cstdio>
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
    sim.reset(start.point, onPlane({1, 0, 0}, start.normal), speed);
    for (int i = 0; i < int(secs * 120); ++i) {
        const Ground g = c.sample(sim.s.pos.x, sim.s.pos.y);
        sim.step(input(sim.s, i / 120.0), g, 1.0 / 120);
        sound.update(sim.s, g.surface, 1.0 / 120);
        for (int k = 0; k < SoundFeel::LoopCount; ++k) {
            h.last[k] = sound.level[k]; h.most[k] = std::max(h.most[k], sound.level[k]);
            if (k != SoundFeel::Wind && sim.s.airborne && sim.s.airTime > 0.25) h.groundInAir = std::max(h.groundInAir, sound.level[k]);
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
      sim.reset(start.point, onPlane({1, 0, 0}, start.normal), 11);
      for (double t = 0; t < 2.5 && sim.s.fall == Fall::None; t += 1.0 / 120) {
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
    CHECK(box.most[S::Hard] > 0.3 && flat.most[S::Hard] == 0, "metal has its own sound: %.2f", box.most[S::Hard]);
    { // The same drop onto different ground.
      const Surface grounds[] = {surfaces::groomed, surfaces::powder, surfaces::metal};
      const int heard[] = {S::Landed, S::Puffed, S::Clapped};
      for (int k = 0; k < 3; ++k) {
          SoundFeel sound; State s; s.vel = {5, 0, -5}; s.airborne = true; s.airTime = 0.6; sound.update(s, grounds[k], 1.0 / 120);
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
      double thrown = 0;
      for (int kind = 1; kind <= int(Fall::OverNose); ++kind) for (double speed : {5.0, 11.0}) {
          Course c(CourseId::LongCarve); BoardSim sim; SoundFeel sound; rider::Animator body; const Input in;
          const Ground start = c.sample(60, 0); sim.reset(start.point, onPlane({1, 0, 0}, start.normal), speed);
          double off = 0, stray = 0, slid = 0, hitAt = -1, metAt = -1; int blows = 0;
          for (int f = 0; f < 240; ++f) {
              if (f == 30) sim.s.fall = Fall(kind), sim.s.lean = 0.3;
              for (int k = 0; k < 2; ++k) {
                  const Ground g = c.sample(sim.s.pos.x, sim.s.pos.y); sim.step(in, g, 1.0 / 120); sound.update(sim.s, g.surface, 1.0 / 120);
                  for (int i = S::WashedOut; i <= S::Collided; ++i) if (sound.hit[i] > 0) { ++blows; hitAt = f / 60.0; }
              }
              const double loud = sound.level[S::Scrub] + sound.level[S::Glide] + sound.level[S::Hold] + sound.level[S::Slipping] + sound.level[S::Biting] + sound.level[S::Powder];
              if (f > 30 && off > 0.15) stray = std::max(stray, loud);
              if (f > 30) slid = std::max(slid, loud);
              body.update(sim.s, in, sim.tune, 1.0 / 60, false, &c); body.holdBack(sim.s, 1.0 / 60);
              const Touching t = rider::touching(body, sim.s, c); sound.touch(t);
              off = t.board + t.body == 0 ? off + 1.0 / 60 : 0; if (f >= 30) thrown = std::max(thrown, off);
              if (f >= 30 && metAt < 0 && t.body > 0.5) metAt = f / 60.0;
          }
          const bool onTime = kind == int(Fall::Collided) ? hitAt < 0.55 : std::fabs(hitAt - metAt) < 0.04;
          CHECK(stray < 0.03 && slid > 0.2 && blows == 1 && onTime, "%s at %.0f m/s: silent in the air (%.3f), slides (%.2f), one blow at %.2f s when the body lands at %.2f s", names[kind], speed, stray, slid, hitAt - 0.5, metAt - 0.5);
      }
      CHECK(thrown > 0.3, "and some of those falls do leave the snow, for %.2f s", thrown); }
    { SoundFeel sound; State s; s.vel = {8, 0, 0}; double on[2];
      for (int k = 0; k < 2; ++k) { sound.reset(); for (int i = 0; i < 60; ++i) sound.update(s, k ? surfaces::powder : surfaces::groomed, 1.0 / 120); on[k] = sound.level[S::Powder]; }
      CHECK(on[0] == 0 && on[1] > 0.2 && sound.level[S::Glide] < on[1], "deep snow has its own sound: %.2f, %.2f on packed snow", on[1], on[0]);
      const auto rings = [&](const Surface& g) { sound.reset(); for (int i = 0; i < 60; ++i) sound.update(s, g, 1.0 / 120); return sound.level[S::Hard]; };
      CHECK(rings(surfaces::deep) == 0 && rings(surfaces::groomed) == 0 && rings(surfaces::ice()) > 0.2, "and never a ring of ice, which has %.2f", rings(surfaces::ice())); }
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
