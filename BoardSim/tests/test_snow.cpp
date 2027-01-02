#include "../core/RiderSnow.h"
#include <chrono>
#include <cstdio>
#include <memory>
using namespace board;
static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

struct Run { BoardSim sim; std::unique_ptr<Snow> snow = std::make_unique<Snow>(); double deepest = 0; size_t most = 0; double ms = 0; };
template <class F> static Run ride(CourseId id, double y, double speed, double secs, F input, bool withSnow = true) {
    Course c(id); Run r; Ground g = c.sample(0, y);
    r.sim.reset(g.point, onPlane({1, 0, 0}, g.normal), speed); r.snow->reset(g.point);
    for (int i = 0; i < int(secs * 120); ++i) {
        g = c.sample(r.sim.s.pos.x, r.sim.s.pos.y);
        r.sim.step(input(r.sim.s, i / 120.0), g, 1.0 / 120);
        if (!withSnow) continue;
        const auto t = std::chrono::steady_clock::now();
        r.snow->step(r.sim.s, r.sim.tune, g, c, 1.0 / 120);
        r.ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
        r.deepest = std::max(r.deepest, r.snow->sink); r.most = std::max(r.most, r.snow->grains.size());
    }
    return r;
}
// Mean height either side of the board's line, `across` metres to its right.
static double beside(const Run& r, double back, double across) {
    const State& s = r.sim.s; const Vec3 right = cross(s.up, s.heading); double sum = 0; int n = 0;
    for (double b = back; b < back + 0.6; b += 0.04) for (double a = -0.02; a <= 0.02; a += 0.02) { const Vec3 p = s.pos - s.heading * b + right * (across + a); sum += r.snow->heightAt(p.x, p.y); ++n; }
    return sum / n;
}
int main() {
    auto flat = [](const State&, double) { return Input{}; };
    auto carve = [](double side, double trig) { return [=](const State& s, double) { return Input{s.balancedLean / 0.9, side < 0 ? trig : 0, side > 0 ? trig : 0}; }; };
    auto glide = ride(CourseId::BunnyHill, 0, 5, 1.5, flat);
    auto light = ride(CourseId::BunnyHill, 0, 6, 1.0, carve(1, 0.3)), deep = ride(CourseId::BunnyHill, 0, 6, 1.0, carve(1, 0.6)), fast = ride(CourseId::BunnyHill, 0, 11, 1.0, carve(1, 0.6)), left = ride(CourseId::BunnyHill, 0, 6, 1.0, carve(-1, 0.6));
    std::printf("depth: flat %.1f cm, light edge %.1f, firm edge %.1f, firm edge fast %.1f\n", glide.snow->sink * 100, light.snow->sink * 100, deep.snow->sink * 100, fast.snow->sink * 100);
    CHECK(glide.snow->sink < 0.035 && light.snow->sink > glide.snow->sink && deep.snow->sink > light.snow->sink && fast.snow->sink > deep.snow->sink, "more edge and more load both cut deeper");
    { Run over = ride(CourseId::BunnyHill, 0, 11, 1.0, carve(1, 0.6)); Course c(CourseId::BunnyHill); const double held = over.snow->sink; double jump = 0; over.sim.s.fall = Fall::WashedOut;
      for (int i = 0; i < 60; ++i) { const double was = over.snow->sink; const Ground g = c.sample(over.sim.s.pos.x, over.sim.s.pos.y); over.sim.step({}, g, 1.0 / 120); over.snow->step(over.sim.s, over.sim.tune, g, c, 1.0 / 120); jump = std::max(jump, was - over.snow->sink); }
      CHECK(held > 0.03 && jump < 0.015 && over.snow->sink < 0.001, "a rider who falls comes up out of the snow smoothly: %.1f cm deep, %.1f at a step", held * 100, jump * 100); }
    { Course c(CourseId::Powder); BoardSim b; Snow s; Ground g = c.sample(310, 0); b.reset(g.point, onPlane({1, 0, 0}, g.normal), 8); s.reset(g.point); double jump = 0, least = 1, over = 0;
      const auto go = [&](double drop) { g = c.sample(b.s.pos.x, b.s.pos.y); g.point.z -= drop; const Vec3 was = b.s.pos - b.s.up * s.sink, v = b.s.vel; b.step({0, 0, 0, 0, -0.5}, g, 1.0 / 120); s.step(b.s, b.tune, g, c, 1.0 / 120);
          jump = std::max(jump, std::fabs(dot(b.s.pos - b.s.up * s.sink - was - v * (1.0 / 120), b.s.up))); };
      for (int i = 0; i < 90; ++i) go(0);
      const double deep = s.sink; jump = 0; for (int i = 0; i < 6; ++i) go(1);
      CHECK(deep > 0.08 && b.s.airborne && jump < 0.03, "a board leaving deep snow is not dropped by it: %.1f cm deep, %.1f cm at a step", deep * 100, jump * 100);
      b.s = State(); g = c.sample(310, 0); b.reset(g.point, onPlane({1, 0, 0}, g.normal), 8); s.reset(g.point); for (int i = 0; i < 90; ++i) go(0);
      b.s.fall = Fall::OverNose; rider::Animator a; for (int i = 0; i < 480; ++i) { go(0); a.update(b.s, {}, b.tune, 1.0 / 120, false, &c); a.holdBack(b.s, 1.0 / 120); rider::tumble(a, b.s, c, s, 1.0 / 120); least = std::min(least, s.sink); }
      Vec3 low; over = 1;  // whichever part of the body lies deepest: thrown over the nose, one may come to rest kneeling
      for (rider::Bone part : {rider::Pelvis, rider::Spine3, rider::Head}) {
          const Vec3 at = a.pose[part].pos, w = b.s.pos + b.s.heading * at.x + cross(b.s.up, b.s.heading) * at.y + b.s.up * (at.z - s.sink);
          if (w.z - c.hill(w.x, w.y) < over) low = w, over = w.z - c.hill(w.x, w.y);
      }
      CHECK(least > 0.08 && over < 0.05 && s.heightAt(low.x, low.y) < over - 0.05, "a fallen rider lies in deep snow: %+.2f m from its top, in a hollow of %.2f", over, s.heightAt(low.x, low.y)); }
    double bankL = 0, bankR = 0; for (double a = 0.0; a < 0.4; a += 0.02) { bankL = std::max(bankL, beside(deep, 0.9, -a)); bankR = std::max(bankR, beside(left, 0.9, a)); }
    CHECK(bankL > 0.005 && bankR > 0.005, "a carve leaves a bank on the outside of the turn: %.1f cm right turn, %.1f cm left turn", bankL * 100, bankR * 100);
    auto stop = ride(CourseId::BunnyHill, 0, 8, 2.5, [](const State& s, double t) { const double e = s.slipAngle > 1.0 ? 0.6 : 0.25; return Input{std::min(-0.2, s.balancedLean * s.travel / 0.9), e, 0, t < 0.2 || s.slipAngle > 1.2 ? 0.0 : -1.0}; });
    CHECK(stop.most > fast.most && stop.sim.s.fall == Fall::None, "a skidding stop throws more than a carve: %zu grains against %zu", stop.most, fast.most);
    // Mean sideways speed of what is in the air, to the board's right.
    const auto drift = [](const Run& r) { double sum = 0, all = 1e-12; const Vec3 right = cross(r.sim.s.up, r.sim.s.heading); for (const Grain& g : r.snow->grains) { sum += dot(g.vel, right) * g.volume; all += g.volume; } return sum / all; };
    CHECK(drift(fast) < -0.5 && drift(left) > 0.2 && drift(stop) * stop.sim.s.slip > 0, "a carve sprays out of the turn (%.1f, %.1f m/s), a skid the way it slides (%.1f)", drift(fast), drift(left), drift(stop));
    { Snow soft, hard; for (auto [snow, fall] : {std::pair{&soft, 1.0}, std::pair{&hard, 4.0}}) { // dropped flat
        Course c(CourseId::BunnyHill); BoardSim b; Ground g = c.sample(0, 0); b.reset(g.point + g.normal * 0.05, onPlane({1, 0, 0}, g.normal), 6); b.s.airborne = true; b.s.load = 0; b.s.vel = b.s.vel - g.normal * fall; snow->reset(g.point);
        for (int i = 0; i < 30; ++i) { g = c.sample(b.s.pos.x, b.s.pos.y); b.step({}, g, 1.0 / 120); snow->step(b.s, b.tune, g, c, 1.0 / 120); } }
      int l = 0, r = 0; for (const Grain& g : hard.grains) ++(g.pos.y < 0 ? l : r);
      CHECK(hard.flyingVolume() > 4 * soft.flyingVolume() && l > 20 && r > 20, "a hard landing throws snow both ways, a soft one little: %.2f against %.2f litres", hard.flyingVolume() * 1000, soft.flyingVolume() * 1000); }
    for (bool metal : {false, true}) { Course c(metal ? CourseId::Park : CourseId::BunnyHill); BoardSim b; Snow s; rider::Animator a; Ground g = metal ? c.sample(48, -6) : c.sample(0, 0); b.reset(g.point, onPlane({1, 0, 0}, g.normal), metal ? 0.1 : 6); s.reset(g.point); double flew = 0;
      b.s.lean = 1.3; b.s.fall = Fall::CaughtEdge;
      for (int i = 0; i < 60; ++i) { g = c.sample(b.s.pos.x, b.s.pos.y); b.step({}, g, 1.0 / 120); s.step(b.s, b.tune, g, c, 1.0 / 120); a.update(b.s, {}, b.tune, 1.0 / 120); rider::tumble(a, b.s, c, s, 1.0 / 120); flew = std::max(flew, s.flyingVolume()); }
      if (metal) std::printf("      (on a box: %.2f litres)\n", flew * 1000); else CHECK(flew > 5e-4 && std::fabs(s.heapedVolume() + s.flyingVolume() + s.packedVolume + s.lostVolume) < 1e-5, "a slam throws snow, none made or lost: %.2f litres", flew * 1000); }
    { Course c(CourseId::BunnyHill); Snow s; const double r = 0.08; s.reset(c.sample(0, 0).point); int bare = 0; // a hand dragged along, drawn 60 times a second
      for (int i = 0; i < 20; ++i) { const double x = i * 0.2; s.tumble({{{x, 0, c.hill(x, 0) + r - 0.05}, r}}, c, 1.0 / 60); }
      for (double x = 0.2; x < 3.6; x += 0.04) bare += s.heightAt(x, 0) > -0.02;
      CHECK(bare == 0, "a body sliding at 12 m/s leaves a groove, not dots: %d bare spots", bare); }
    { Course c(CourseId::Park); BoardSim b; Snow s; Ground g = c.sample(48, -6); b.reset(g.point, onPlane({1, 0, 0}, g.normal), 6); s.reset(g.point);
      for (int i = 0; i < 60; ++i) { g = c.sample(b.s.pos.x, b.s.pos.y); b.step({0, 0, 0.3}, g, 1.0 / 120); s.step(b.s, b.tune, g, c, 1.0 / 120); }
      CHECK(s.heapedVolume() == 0 && s.grains.empty(), "a metal box is not marked"); }
    { Course c(CourseId::BunnyHill); double d[3]; int k = 0; for (Surface u : {surfaces::powder, surfaces::groomed, surfaces::ice()}) { BoardSim b; Snow s; Ground g = c.sample(0, 0); g.surface = u; b.reset(g.point, onPlane({1, 0, 0}, g.normal), 6); s.reset(g.point);
        for (int i = 0; i < 30; ++i) { b.step({0.2, 0, 0.3}, g, 1.0 / 120); g.point = b.s.pos; s.step(b.s, b.tune, g, c, 1.0 / 120); } d[k++] = s.sink * 100; }
      CHECK(d[0] > 1.5 * d[1] && d[2] < 0.3 * d[1], "powder %.1f cm, groomed %.1f cm, ice %.1f cm", d[0], d[1], d[2]); }
    { Course c(CourseId::BunnyHill); double worn[2]; int k = 0; for (double tilt : {0.0, 0.3}) { BoardSim b; Snow s; Ground g = c.sample(0, 0); g.surface = surfaces::ice(); b.reset(g.point, onPlane({1, 0, 0}, g.normal), 6); s.reset(g.point);
      b.s.load = 1; b.s.edge = tilt; s.step(b.s, b.tune, g, c, 1.0 / 240); worn[k] = 0; for (const Snow::Cell& e : s.cells) worn[k] = std::max(worn[k], double(e.worn)); ++k; }
      CHECK(worn[0] > 0.1 && worn[1] > 2 * worn[0], "an edge scratches ice (%.2f), a flat base only dulls it (%.2f)", worn[1], worn[0]); }
    for (const Run* r : {&glide, &deep, &fast, &stop}) { const double off = r->snow->heapedVolume() + r->snow->flyingVolume() + r->snow->packedVolume + r->snow->lostVolume;
      CHECK(std::fabs(off) < 2e-3 * r->snow->packedVolume + 1e-6, "no snow made or lost: off by %.4f of %.1f litres", off * 1000, r->snow->packedVolume * 1000); }
    { auto a = ride(CourseId::BoarderCross, 0, 2, 12, carve(1, 0.2)), b = ride(CourseId::BoarderCross, 0, 2, 12, carve(1, 0.2), false);
      CHECK(a.sim.s.pos.x == b.sim.s.pos.x && a.sim.s.pos.y == b.sim.s.pos.y && a.sim.s.fall == b.sim.s.fall, "the ride is identical with and without it"); }
    CHECK(stop.ms / 2.5 < 60, "cost: %.1f ms per second of a hard stop, %.1f of a carve", stop.ms / 2.5, fast.ms);
    auto trees = ride(CourseId::TreeRun, 0, 8, 3, [](const State&, double t) { return Input{std::sin(t * 3) * 0.3, 0.3 * std::max(0.0, -std::sin(t * 3)), 0.3 * std::max(0.0, std::sin(t * 3))}; });
    CHECK(trees.ms / 3 < 60, "cost among the trees: %.1f ms per second", trees.ms / 3);
    { double worst = 0; // over a track 3 cm deep, on snow that leans ever further until it hangs overhead, as round a loop
      for (int lean = 0; lean <= 180; lean += 5) { const double a = lean / 57.29578 + 1e-3; const Vec3 n{-std::sin(a), 0, std::cos(a)}, way{std::cos(a), 0, std::sin(a)};
        Snow s; s.reset({}); for (Snow::Cell& e : s.cells) e.height = -0.03f; BoardSim b; b.reset({}, way, 15); b.s.up = n; b.s.airborne = false; b.s.load = 20;
        for (int i = 0; i < 40; ++i) { Ground g; g.point = b.s.pos; g.normal = n; g.surface = surfaces::groomed; const Ground u = s.under(g, b.s, b.tune, 1.0 / 120); worst = std::max(worst, length(u.point - g.point)); b.s.pos = b.s.pos + way * 0.125; } }
      CHECK(worst > 0.01 && worst < 0.07, "a track in snow that stands upright is no deeper than on the flat: %.3f m at most", worst); }
    { double came[4]; int k = 0; for (Surface u : {surfaces::ice(), surfaces::groomed, surfaces::medium, surfaces::deep}) { // a second on it, then half a second in the air
        Course c(CourseId::BunnyHill); BoardSim b; Snow s; Ground g = c.sample(0, 0); g.surface = u; b.reset(g.point, onPlane({1, 0, 0}, g.normal), 8); b.s.load = 9.81;
        Snow::Cargo on; for (int i = 0; i < 120; ++i) s.stream(on, b.s, g, 1.0 / 120);
        b.s.airborne = true; s.grains.clear(); for (int i = 0; i < 60; ++i) { b.s.pos = b.s.pos + b.s.vel * (1.0 / 120); s.stream(on, b.s, g, 1.0 / 120); }
        came[k++] = double(s.grains.size()); }
      CHECK(came[0] < 8 && came[1] < 8 && came[2] > 5 * came[1] && came[3] > 1.5 * came[2] && came[3] < 400, "the deeper the snow at the takeoff, the more trails off the board: %.0f grains off ice, %.0f off a groomed run, %.0f off soft snow, %.0f off deep", came[0], came[1], came[2], came[3]); }
    { const auto held = [](Surface u, double edge, bool rocky, bool down) { // an edge held for a second on one kind of ground, or a hard landing on it. Litres in the air at most, grains, the biggest in ml, and how high they get
        struct Seen { double litres = 0, biggest = 0, high = 0; size_t grains = 0; double off = 0; } seen;
        Course c(CourseId::BunnyHill); BoardSim b; Snow s; Ground g = c.sample(0, 0); g.surface = u; b.reset(g.point, onPlane({1, 0, 0}, g.normal), 10); s.reset(g.point);
        if (rocky) { auto all = std::make_shared<Stones>(); for (double x = -2; x < 14; x += 0.06) for (double y = -2; y < 2; y += 0.06) all->spots.insert(Stones::key(x, y)); s.stones = all; }
        for (int i = 0; i < 120; ++i) { b.s.pos = b.s.pos + b.s.vel * (1.0 / 120); b.s.pos.z = c.hill(b.s.pos.x, b.s.pos.y); b.s.edge = edge; b.s.load = 14; b.s.stomp = down && i == 1 ? 1 : 0; if (down && i == 0) b.s.spring = 4; else b.s.spring = 0;
            g = c.sample(b.s.pos.x, b.s.pos.y); g.surface = u; s.step(b.s, b.tune, g, c, 1.0 / 120);
            double all = 0; for (const Grain& k : s.grains) { all += k.volume; seen.biggest = std::max(seen.biggest, k.volume * 1e6); seen.high = std::max(seen.high, k.pos.z - c.hill(k.pos.x, k.pos.y)); }
            seen.litres = std::max(seen.litres, all * 1000); seen.grains = std::max(seen.grains, s.grains.size()); }
        seen.off = s.heapedVolume() + s.flyingVolume() + s.packedVolume + s.lostVolume - s.addedVolume;
        return seen; };
      for (bool down : {false, true}) {
        const auto snow = held(surfaces::groomed, 0.6, false, down), ice = held(surfaces::ice(), 0.6, false, down), steep = held(surfaces::lying(surfaces::ice(), 0.5), 0.6, false, down), rock = held(surfaces::rock, 0.6, false, down), shown = held(surfaces::groomed, 0.6, true, down);
        std::printf("      %s: snow %zu grains, %.3f l, biggest %.2f ml; ice %zu, %.5f l, %.3f ml, %.2f m high\n", down ? "landing" : "edge", snow.grains, snow.litres, snow.biggest, ice.grains, ice.litres, ice.biggest, ice.high);
        CHECK(snow.grains > 20 && ice.grains > 20 && ice.biggest < 1 && ice.litres < 0.02 * snow.litres, "ice gives a fine spray and no snow");
        CHECK(steep.grains > 20 && steep.biggest < 1, "and so does ice on a steep wall: %zu", steep.grains);
        CHECK(rock.grains == 0 && shown.grains == 0, "rock gives nothing, also where it is only drawn: %zu, %zu", rock.grains, shown.grains);
        CHECK(std::fabs(ice.off) < 1e-5 && std::fabs(shown.off) < 1e-5, "none made or lost: %.4f, %.4f l", ice.off * 1000, shown.off * 1000); }
      // Half icy ground is drawn as sheets with snow between them. The ground is snow where the sheets aren't, and the spray goes by what is drawn.
      { Course c(CourseId::BunnyHill); BoardSim b; Snow s; Surface half = mix(surfaces::groomed, surfaces::ice(), 0.38); Ground g = c.sample(0, 0); b.reset(g.point, onPlane({1, 0, 0}, g.normal), 10); s.reset(g.point); int wrong = 0, lumps = 0, specks = 0, on = 0; uint32_t last = 0;
        for (int i = 0; i < 480; ++i) { b.s.pos = b.s.pos + b.s.vel * (1.0 / 120); b.s.pos.z = c.hill(b.s.pos.x, b.s.pos.y); b.s.edge = 0.6; b.s.load = 14; g = c.sample(b.s.pos.x, b.s.pos.y); g.surface = half; s.step(b.s, b.tune, g, c, 1.0 / 120); on += Sheets::at(b.s.pos.x, b.s.pos.y, 0.38);
            uint32_t newest = last; for (const Grain& k : s.grains) if (k.id > last) { newest = std::max(newest, k.id); const Vec3 from = k.pos - k.vel * (1.0 / 120); const bool speck = k.volume < 9.5e-7; ++(speck ? specks : lumps);
                const bool edge = Sheets::at(from.x + 0.06, from.y, 0.38) != Sheets::at(from.x - 0.06, from.y, 0.38) || Sheets::at(from.x, from.y + 0.06, 0.38) != Sheets::at(from.x, from.y - 0.06, 0.38); wrong += !edge && Sheets::at(from.x, from.y, 0.38) != speck; } last = newest; }
        CHECK(lumps > 50 && specks > 50 && wrong == 0, "half icy: %d lumps off the snow, %d specks off the sheets, %d the wrong way round; %d of 480 steps on a sheet", lumps, specks, wrong, on); }
      const auto flat_ = held(surfaces::ice(), 0, false, false);
      CHECK(flat_.grains == 0, "a flat board on ice stirs up nothing: %zu", flat_.grains); }
    std::printf("%d failed\n", failed); return failed != 0;
}
