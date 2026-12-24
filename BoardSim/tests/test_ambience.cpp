#include "../core/Nearby.h"
#include <cstdio>
#include <memory>
#include <string>
using namespace board;
static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

// A rider pulled down a course at a steady speed, which is all that Ambience looks at.
struct Outing {
    Course course; Scenery scenery; Ambience air; SoundFeel board; State s; double lift = 0;
    double mean[Ambience::BedCount] = {}, woods = 0; int said[Ambience::VoiceCount] = {}; double lowest = 9, highest = 0;
    explicit Outing(CourseId id) : course(id), scenery(course), air(course, scenery) { air.setLight(daylights[lightFor(id)]); }
    void ride(double from, double seconds, double speed, bool menu = false, double y = 0) {
        const int frames = int(seconds * 60);
        for (double& m : mean) m = 0;
        woods = 0;
        for (int i = 0; i < frames; ++i) {
            const double x = from + speed * i / 60;
            s.pos = {x, y + course.trackCentre(x), 0}; s.vel = {speed, 0, 0};
            air.update(s, board, lift += 1.0 / 60, menu, 1.0 / 60);
            for (int k = 0; k < Ambience::BedCount; ++k) mean[k] += air.level[k] / frames;
            woods += air.woods / frames;
            for (const auto& h : air.heard) {
                ++said[h.what];
                if (h.what == Ambience::Pluck) { lowest = std::min(lowest, h.pitch); highest = std::max(highest, h.pitch); }
                if (!(h.loud > 0 && h.loud <= 1 && std::fabs(h.pan) <= 1)) CHECK(false, "a sound of %.2f at %.2f", h.loud, h.pan);
            }
            air.heard.clear();
        }
    }
};

int main() {
    using A = Ambience;
    bool loaded = false;
    if (FILE* f = std::fopen("BoardSim/data/mountain.bin", "rb")) {
        std::vector<uint8_t> all; uint8_t part[65536];
        for (size_t n; (n = std::fread(part, 1, sizeof part, f)) > 0;) all.insert(all.end(), part, part + n);
        std::fclose(f); theMountain().load(all.data(), all.size()); loaded = true;
    }
    for (const Level& l : levels) {
        Outing o(l.id); o.air.music = 1; o.ride(0, 120, o.course.length / 120);
        std::printf("%-14s breeze %.2f pines %.2f lift %.2f woods %.2f | rumble %d creak %d peck %d bell %d clack %d notes %d\n", l.name, o.mean[0], o.mean[1], o.mean[2], o.woods, o.said[0], o.said[1], o.said[2], o.said[3], o.said[4], o.said[5]);
        CHECK(o.said[A::Rumble] + o.said[A::Creak] + o.said[A::Peck] + o.said[A::Bell] <= 8 && o.said[A::Pluck] <= 30, "it stays sparse");
    }
    Outing top(CourseId::LongCarve), foot(CourseId::LongCarve);
    top.ride(0, 20, 0.5); foot.ride(top.course.length, 20, 0.5);
    CHECK(top.mean[A::Breeze] > 1.4 * foot.mean[A::Breeze], "the wind is stronger up high: %.2f, %.2f", top.mean[A::Breeze], foot.mean[A::Breeze]);
    { // Into the trees on the mountain and out again.
      Outing o(CourseId::Mountain); const Mountain& m = theMountain();
      double thick = -1, bare = -1, most = 0;
      for (double x = 600; x < 2400 && thick < 0; x += 16) for (double y = -800; y < 800; y += 16) if (m.treesIn(Mountain::treeSquare(x), Mountain::treeSquare(y)).size() >= 4) { thick = x; most = y; break; }
      for (double x = 600; x < 2400 && bare < 0; x += 16) if (m.groomed(x, o.course.trackCentre(x)) > 0.5) bare = x;
      if (thick > 0) { o.ride(thick, 30, 0.1, false, most); CHECK(o.woods > 0.4 && o.mean[A::Pines] > o.mean[A::Breeze], "the woods hush the wind and sigh instead: %.2f over %.2f", o.mean[A::Pines], o.mean[A::Breeze]); } }
    { // A warning quiets everything at once, and it comes back slowly.
      Outing o(CourseId::BunnyHill); o.air.music = 1; o.ride(50, 10, 4); const double calm = o.air.level[A::Breeze];
      o.board.level[SoundFeel::Biting] = 1; o.ride(90, 0.3, 4); const double tense = o.air.level[A::Breeze];
      CHECK(tense < 0.35 * calm, "a warning is given room within 0.3 s: %.2f to %.2f", calm, tense);
      for (int& n : o.said) n = 0;
      o.ride(91, 60, 1); CHECK(o.said[A::Pluck] == 0 && o.said[A::Rumble] + o.said[A::Peck] + o.said[A::Creak] == 0, "no music or far-off sounds while it lasts");
      o.board.level[SoundFeel::Biting] = 0; o.ride(150, 0.5, 4); const double soon = o.air.level[A::Breeze]; o.ride(152, 6, 4);
      CHECK(soon < 0.75 * calm && o.air.level[A::Breeze] > 0.6 * calm, "then it eases back: %.2f, %.2f", soon, o.air.level[A::Breeze]); }
    { Outing o(CourseId::BunnyHill); o.ride(20, 200, 1); CHECK(o.said[A::Pluck] == 0 && o.said[A::Clack] > 5, "no music unless it is wanted, and the lift rattles: %d", o.said[A::Clack]);
      for (int& n : o.said) n = 0;
      o.air.music = 1; o.ride(20, 200, 0, true);
      CHECK(o.said[A::Pluck] > 5 && o.said[A::Clack] + o.said[A::Peck] + o.said[A::Rumble] == 0 && o.mean[A::Breeze] > 0.05, "in a menu only wind and music: %d notes", o.said[A::Pluck]);
      CHECK(o.lowest >= 0.49 && o.highest <= 3.6, "notes from %.2f to %.2f times the string", o.lowest, o.highest); }
    if (loaded) {  // Standing still in different places: a ridge, a hollow at the same height, deep in the trees, and a tree well with the open deep snow beside it.
      Outing o(CourseId::Mountain); const Course& c = o.course; const Mountain& m = theMountain();
      const auto stands = [&](double x, double y) { double wide = 0; for (int i = 0; i < 8; ++i) wide += c.hill(x + 80 * std::cos(i * 0.785398), y + 80 * std::sin(i * 0.785398)) / 8; return c.hill(x, y) - wide; };
      const auto trees = [&](double x, double y) { size_t n = 0; for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) n += m.treesIn(Mountain::treeSquare(x) + i, Mountain::treeSquare(y) + j).size(); return n; };
      Vec3 ridge, hollow; double top = 0, low = 0;
      for (double x = 300; x < 1500; x += 20) for (double y = -900; y <= 900; y += 20) if (trees(x, y) <= 2) { const double e = stands(x, y); if (e > top) top = e, ridge = {x, y, 0}; if (e < low) low = e, hollow = {x, y, 0}; }
      Vec3 well; double deepest = 0;
      for (double x = 600; x < 1500; x += 16) for (double y = -600; y < 600; y += 16) for (const Tree& t : m.treesIn(Mountain::treeSquare(x), Mountain::treeSquare(y)))
          for (int k = 0; k < 4; ++k) { const double a = double(t.x) + 0.8 * std::cos(k * 1.5708), b = double(t.y) + 0.8 * std::sin(k * 1.5708); double rim = 0; for (int i = 0; i < 8; ++i) rim += c.hill(a + 2 * std::cos(i * 0.785398), b + 2 * std::sin(i * 0.785398)) / 8; if (rim - c.hill(a, b) > deepest) deepest = rim - c.hill(a, b), well = {a, b, 0}; }
      struct Place { double breeze, pines, cutoff, muffled, woods; int sifts; };
      const auto still = [&](const Vec3& p) { for (int& n : o.said) n = 0; const double y = p.y - c.trackCentre(p.x); o.ride(p.x, 5, 0, false, y); for (int& n : o.said) n = 0; o.ride(p.x, 90, 0, false, y); return Place{o.mean[A::Breeze], o.mean[A::Pines], o.air.cutoff, o.air.muffled, o.air.woods, o.said[A::Sift]}; };
      const Place r = still(ridge), h = still(hollow), w = still(well);
      CHECK(r.breeze > 1.8 * h.breeze && r.breeze < 1, "a ridge %.0f m proud is windier than a hollow %.0f m deep: %.2f, %.2f", top, -low, r.breeze, h.breeze);
      CHECK(w.muffled > 0.6 && w.cutoff < 4000 && w.breeze + w.pines < 0.5 * r.breeze && r.cutoff > 2 * w.cutoff, "a well %.1f m deep is quiet and dull: %.2f, nothing above %.0f Hz, against %.0f on the ridge", deepest, w.breeze + w.pines, w.cutoff, r.cutoff);
      CHECK(w.woods < 0.3 || (w.sifts >= 2 && w.sifts <= 16), "snow slides off a branch now and then: %d times in 90 s", w.sifts); }
    { // Somebody rides past, from behind on the left to ahead, 4 m off, and falls. Then a crowd.
      Outing o(CourseId::LongCarve); Ambience& air = o.air; State me; me.pos = {200, 0, 0}; me.vel = {4, 0, 0};
      double most = 0, far = 0, step = 0, was = 0, left = 0; int falls = 0; double side = 0;
      for (int i = 0; i < 60 * 20; ++i) {
          const double x = -60 + i / 60.0 * 10; Other they; they.id = 3; they.pos = me.pos + Vec3{x, -4, 0}; they.vel = {10, 0, 0}; they.down = i > 480;
          air.hear({they}); air.update(me, o.board, 0, false, 1.0 / 60);
          double loud = 0; for (const auto& p : air.passing) loud += p.loud;
          if (std::fabs(x) < 3) most = std::max(most, loud), left = air.passing[0].pan;
          if (std::fabs(x) > 50) far = std::max(far, loud);
          step = std::max(step, std::fabs(loud - was)); was = loud;
          for (const auto& h : air.heard) if (h.what == A::Tumbled) ++falls, side = h.pan;
          air.heard.clear();
      }
      CHECK(most > 0.15 && far < 0.01 && std::fabs(left) > 0.3 && step < 0.05, "a rider going by swells to %.2f on one side (%.2f) and fades to %.3f, with no jumps (%.3f)", most, left, far, step);
      CHECK(falls == 1 && side * left > 0, "their fall is heard once, from the same side: %d", falls);
      double jump = 0; double before[A::passers] = {}; int ids[A::passers] = {-1, -1, -1};
      for (int i = 0; i < 60 * 20; ++i) {
          std::vector<Other> all;
          for (int k = 0; k < 12; ++k) { Other they; they.id = k; const double a = k * 0.52 + i / 60.0 * (0.2 + 0.05 * k); they.pos = me.pos + Vec3{std::cos(a), std::sin(a), 0} * (6 + 5 * std::sin(i / 90.0 + k)); they.vel = {6, 0, 0}; all.push_back(they); }
          air.hear(all); air.update(me, o.board, 0, false, 1.0 / 60); air.heard.clear();
          for (int k = 0; k < A::passers; ++k) { if (air.passing[k].id != ids[k]) jump = std::max(jump, before[k]); ids[k] = air.passing[k].id; before[k] = air.passing[k].loud; for (int q = 0; q < k; ++q) if (ids[k] >= 0 && ids[k] == ids[q]) jump = 9; }
      }
      CHECK(jump < 0.02, "in a crowd a loop is silent before it goes to somebody else: %.3f", jump);
      air.hear({}); for (int i = 0; i < 120; ++i) air.update(me, o.board, 0, true, 1.0 / 60);
      double loud = 0; for (const auto& p : air.passing) loud += p.loud;
      CHECK(loud < 0.01, "and nobody is left behind"); }
    { // Snowcats at work across the hill at dusk, then close by, then with a warning.
      Outing o(CourseId::LongCarve); Ambience& air = o.air; State me; me.pos = {200, 0, 0}; me.vel = {8, 0, 0};
      const auto team = [&](double off, double secs, double side = -1) { for (int i = 0; i < 60 * secs; ++i) { air.hearEngines({{me.pos + Vec3{off * 0.6, side * off * 0.8, 0}, 1}, {me.pos + Vec3{off * 0.6 + 13, side * off * 0.8, 0}, 1}}); air.update(me, o.board, 0, false, 1.0 / 60); air.heard.clear(); } return air.engines.loud; };
      const double gone = team(900, 4), far = team(400, 4), dull = air.engines.cutoff, farTreads = air.treads.loud, close = team(12, 4), pan = air.engines.pan, pitch = air.engines.pitch, treads = air.treads.loud, other = (team(12, 3, 1), air.engines.pan);
      CHECK(gone < 0.002 && far > 0.06 && far < 0.4 * close && dull < 2500, "snowcats carry across the hill, dull: %.3f at 900 m, %.2f at 400 m, %.2f beside them, nothing above %.0f Hz", gone, far, close, dull);
      CHECK(farTreads == 0 && treads > 0.2, "their tracks only close to: %.2f", treads);
      CHECK(pan * other < 0 && std::fabs(pan) > 0.2 && pitch > 1.005 && pitch < 1.05, "from their side, %.2f and %.2f, and a touch higher on the way to them: %.3f", pan, other, pitch);
      o.board.level[SoundFeel::Slipping] = 1; const double tense = team(12, 0.5);
      CHECK(tense < 0.35 * close, "a warning is given room: %.2f", tense);
      const Groomer g(theMountain()); CHECK(engines(nullptr, me.pos).empty() && engines(&g, me.pos).empty(), "nobody works when nobody says it is dusk");
      if (loaded) { Groomer d(theMountain()); d.set(18); CHECK(!engines(&d, {1500, 0, 0}).empty(), "and at dusk %d are near enough", int(engines(&d, {1500, 0, 0}).size())); } }
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
