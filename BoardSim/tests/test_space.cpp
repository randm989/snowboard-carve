#include "../core/Ambience.h"
#include <cstdio>
#include <memory>
using namespace board;
static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

// Carries the ears along and says what the place did.
struct Walk {
    Space space; double most[Space::RoomCount] = {}, mean[Space::RoomCount] = {}, echo = 0, inside = 0, bend = 0; int n = 0;
    void at(const Course& c, const Vec3& p, const Vec3& way, double woods = 0, double give = 1, double dt = 1.0 / 60) {
        const double was = space.echo[0].delay, loud = space.echo[0].loud;
        space.update(c, p, way, woods, give, dt);
        ++n;
        for (int i = 0; i < Space::RoomCount; ++i) { most[i] = std::max(most[i], space.room[i]); mean[i] += (space.room[i] - mean[i]) / n; }
        echo += ((space.echo[0].loud + space.echo[1].loud) / 2 - echo) / n;
        inside = std::max(inside, space.inside);
        if (loud > 0.05) bend = std::max(bend, std::fabs(space.echo[0].delay - was) / dt);
    }
};

int main() {
    if (FILE* f = std::fopen("BoardSim/data/mountain.bin", "rb")) {
        std::vector<uint8_t> all; uint8_t part[65536];
        for (size_t n; (n = std::fread(part, 1, sizeof part, f)) > 0;) all.insert(all.end(), part, part + n);
        std::fclose(f); theMountain().load(all.data(), all.size());
    } else { std::printf("run it from the top of the repository\n"); return 1; }

    for (const Level& l : levels) if (l.id != CourseId::Mountain) {
        const Course c(l.id);
        Walk w;
        for (double x = 0; x < c.length; x += 0.2) { const double y = c.trackCentre(x); w.at(c, {x, y, c.bare(x, y) + 1}, {1, 0, 0}); }
        if (c.paths.empty() && l.id != CourseId::EasyStreet) CHECK(w.echo == 0 && w.inside == 0, "%s is in the open", l.name); // Part of that one runs under a roof.
    }
    { // Each path of the sandbox, from end to end.
      int tunnels = 0, open = 0;
      const Course c(CourseId::Impossible);
      for (size_t i = 0; i < c.paths.count(); ++i) {
          const Path& p = c.paths.at(i);
          Walk w;
          double before = -1, last = 0;
          int roofed = 0;
          for (double s = 0; s < p.length; s += 0.25) {
              Vec3 at, along, right, up;
              c.paths.frameAt(i, s, at, along, right, up);
              w.at(c, at + up, along);
              const bool roof = std::min(p.left(s), p.right(s)) > 170;
              if (roof) { ++roofed; if (before < 0) before = w.space.room[Space::Tunnel]; last = w.space.room[Space::Tunnel]; }
          }
          if (roofed) { ++tunnels; CHECK(w.most[Space::Tunnel] > 0.8 * Space::ring, "path %d rings: %.2f, already %.2f as the roof closes, %.2f at its end", int(i), w.most[Space::Tunnel], before, last); }
          else { ++open; CHECK(w.most[Space::Tunnel] < 0.1 * Space::ring, "path %d does not: %.2f", int(i), w.most[Space::Tunnel]); }
      }
      CHECK(tunnels > 0, "%d with a roof, %d without", tunnels, open); }
    { // The mountain: a ravine answers, a groomed run does not, and trees take it away.
      const Course c(CourseId::Mountain);
      const Mountain& m = theMountain();
      const auto along = [&](const char* name, double woods, double give = 1) { Walk w; for (const Trail& t : m.trails) if (t.name == name) for (size_t i = 0; i + 1 < t.points.size(); i += 2) {
          const auto a = t.points[i], b = t.points[i + 1]; const double off = std::max(1e-6, std::hypot(b.x - a.x, b.y - a.y));
          for (int k = 0; k < 10; ++k) w.at(c, {a.x, a.y, m.hill(a.x, a.y)}, {(b.x - a.x) / off, (b.y - a.y) / off, 0}, woods, give); } return w; };
      const Walk gorge = along("Meltwater", 0), narrow = along("The Narrows", 0), run = along("Homeward", 0), deep = along("Meltwater", 1), tense = along("Meltwater", 0, 0.2);
      CHECK(gorge.echo > 0.2 && narrow.echo > 0.2, "the gorge throws sounds back: %.2f, a narrow one %.2f", gorge.echo, narrow.echo);
      CHECK(gorge.mean[Space::Valley] > 0.1, "and they linger: %.2f", gorge.mean[Space::Valley]);
      CHECK(run.echo < 0.02, "a wide run does not: %.3f", run.echo);
      CHECK(deep.echo < 0.6 * gorge.echo, "and trees take some of it away: %.2f", deep.echo);
      CHECK(tense.echo < 0.21 * gorge.echo, "all of it steps back for a warning: %.2f", tense.echo);
      CHECK(gorge.bend <= 0.041, "the walls move no faster than would bend the sound: %.3f", gorge.bend);
      CHECK(m.sheds.size() == 1, "one barn to ride through");
      for (const Shed& s : m.sheds) { Walk w; double far = 0;
          for (double u = -30; u < 30; u += 0.15) { w.at(c, {s.x + u * std::cos(s.yaw), s.y + u * std::sin(s.yaw), s.z}, {std::cos(s.yaw), std::sin(s.yaw), 0}); if (u < -14) far = std::max(far, w.space.room[Space::Barn]); }
          CHECK(w.most[Space::Barn] > 0.7 * Space::box && far == 0 && w.space.room[Space::Barn] < 0.05, "it sounds like a box inside, and only there: %.2f", w.most[Space::Barn]); } }
    { // What goes in.
      Space s;
      CHECK(s.send(SoundFeel::Slipping) == 0 && s.send(SoundFeel::Biting) == 0, "the warnings stay out of it"); }
    { // The sound itself.
      for (int i = 0; i < Space::RoomCount; ++i) for (double rate : {44100.0, 48000.0}) {
          const std::vector<float> a = SpaceEffect::clicked(Space::Room(i), rate);
          double sum = 0, end = 0;
          for (size_t k = 0; k < a.size(); ++k) { sum += a[k] * a[k] / 2; if (k % (a.size() / 2) > 0.95 * a.size() / 2) end = std::max(end, std::fabs(double(a[k]))); }
          CHECK(sum > 0.8 && sum < 1.25 && end < 1e-4, "room %d gives back as much as it gets at %.0f Hz, and ends: %.2f", i, rate, sum); }
      SpaceEffect e; e.prepare(48000);
      SpaceEffect::Setting to; to.echo[0].loud = 0.5f; to.echo[0].delay = 0.25f; to.echo[0].pan = -0.7f; to.echo[1] = {0.5f, 0.4f, 0.7f};
      e.set(to);
      std::vector<float> in(96000, 0.0f), l(96000, 0.0f), r(96000, 0.0f);
      e.process(in.data(), l.data(), r.data(), 48000);  // settle
      in[0] = 1; std::fill(l.begin(), l.end(), 0.0f); std::fill(r.begin(), r.end(), 0.0f);
      for (int k = 0; k < 96000; k += 480) e.process(in.data() + k, l.data() + k, r.data() + k, 480);
      const auto peak = [&](const std::vector<float>& v, double from, double until) { int best = int(from * 48000); for (int k = best; k < int(until * 48000); ++k) if (std::fabs(v[size_t(k)]) > std::fabs(v[size_t(best)])) best = k; return best / 48000.0; };
      CHECK(std::fabs(peak(l, 0, 0.3) - 0.25) < 0.002 && std::fabs(peak(r, 0.3, 0.5) - 0.4) < 0.002, "a clap comes back from the left after %.2f s and from the right after %.2f s", peak(l, 0, 0.3), peak(r, 0.3, 0.5));
      CHECK(std::fabs(peak(l, 0.55, 0.75) - 0.65) < 0.002, "and from wall to wall after that: %.2f s", peak(l, 0.55, 0.75));
      uint32_t seed = 5; double loud = 0; bool sound = true;
      for (int k = 0; k < 2000; ++k) {  // a minute of the loudest noise while everything changes
          float x[1440], a[1440] = {}, b[1440] = {};
          for (float& v : x) { seed = seed * 1664525u + 1013904223u; v = float(seed >> 8) / 8388608.0f - 1; }
          for (float& v : to.room) v = float((seed >> 9) % 100) / 180;
          to.echo[k % 2].delay = 0.16f + float((seed >> 7) % 100) / 140;
          e.set(to); e.process(x, a, b, 1440);
          for (float v : a) { loud = std::max(loud, std::fabs(double(v))); sound &= std::isfinite(v); }
      }
      CHECK(sound && loud < 8, "it never runs away: %.1f", loud); }
    std::printf("\n%d failed\n", failed);
    return failed;
}
