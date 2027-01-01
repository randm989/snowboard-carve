// Run from the repository root: it reads BoardSim/data/mountain.bin.
#include "../core/Courses.h"
#include "../core/Scenery.h"
#include "../core/TrailRider.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <thread>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

struct Down { int falls = 0; double seconds = 0, off = 0, top = 0; };

// Top to bottom, getting up after a fall.
static Down ride(const Mountain& m, const Trail& t, double offset) {
    Down d;
    double from = 0;
    while (from < double(t.points.size()) - 25 && d.falls < 25) {
        BoardSim sim;
        TrailRider rider;
        rider.start(t, from);
        rider.offset = offset;
        const auto &a = t.points[size_t(from)], &b = t.points[size_t(from) + 6];
        const Ground g = m.sample(a.x, a.y);
        sim.reset(g.point, onPlane({b.x - a.x, b.y - a.y, 0}, g.normal), 5);
        for (int i = 0; i < 120 * 400 && !rider.finished() && sim.s.fall == Fall::None; ++i) {
            sim.step(rider.ride(sim.s, sim.tune, 1.0 / 120), m.sample(sim.s.pos.x, sim.s.pos.y), m, 1.0 / 120);
            d.off += rider.away / 120;
            d.seconds += 1.0 / 120;
            d.top = std::max(d.top, length(sim.s.vel));
            if (i > 600 && length(sim.s.vel) < 0.3) break;
        }
        if (rider.finished()) break;
        ++d.falls;
        from = rider.at + 8;
    }
    d.off /= d.seconds;
    return d;
}

// Straight down over the middle of a thing, or beside it, without touching the controls.
static BoardSim over(const Mountain& m, const Thing& t, double back, double speed, double right) {
    BoardSim sim;
    const double c = std::cos(t.yaw), s = std::sin(t.yaw);
    const Ground g = m.sample(t.x - c * back - s * right, t.y - s * back + c * right);
    sim.reset(g.point, onPlane({c, s, 0}, g.normal), speed);
    return sim;
}
static void places(const Course& c, Mountain& m) {
    size_t lines = 0;
    for (const Place& p : m.places) lines += p.trail >= 0;
    CHECK(m.places.size() - lines == 72 && lines == 19, "%zu places to find, and %zu lines", m.places.size() - lines, lines);
    size_t inGame = m.trails.size() - 3;  // the mountain counts as its runs, Sidewinder belongs to the story, and Lopsided has the place of a run that was only there to try its moves
    for (const Level& l : levels) inGame += !l.story && l.id != CourseId::KennysRun;  // that one comes on top of the fifty
    CHECK(inGame <= 50, "%zu runs in the game, and no more than fifty beside Kenny's Run", inGame);
    double far = 0;
    bool named = true;
    for (size_t i = 0; i < m.places.size(); ++i) {
        const Place& p = m.places[i];
        double near = 1e9;
        for (const Trail& t : m.trails) for (const auto& q : t.points) near = std::min(near, std::hypot(q.x - p.x, q.y - p.y));
        if (p.name != "The Tarn" && p.name != "Three Walls Down") far = std::max(far, near);  // a lake in open ground is seen from afar, and so are the walls
        m.forgetFinds();
        for (int found = m.visit(p.x, p.y); found >= 0 && !p.found; ) found = m.visit(p.x, p.y);  // two may be in reach at once
        named = named && p.found && p.radius > 0 && p.pull > 0 && p.z > m.bare(p.x, p.y);
    }
    CHECK(far < 400 && named, "each is found by standing at it, and none is more than %.0f m from a line", far);

    m.forgetFinds();
    const int hut = int(std::find_if(m.places.begin(), m.places.end(), [](const Place& p) { return p.name == "Trapper's Hut"; }) - m.places.begin());
    const Place at = m.places[size_t(hut)];
    const int first = m.visit(at.x, at.y);
    CHECK(first == hut && m.tell(hut) == "Trapper's Hut, 1 of 72 places" && m.visit(at.x, at.y) != hut, "it is found once: %s", m.tell(hut).c_str());
    m.forgetFinds();

    double run = 0, runs = 0, wood = 0, woods = 0, easy = 0, expert = 0;
    for (const Trail& t : m.trails) for (size_t i = 0; i < t.points.size(); i += 40) {
        const Terrain at = m.terrainAt(t.points[i].x, t.points[i].y);
        (t.groomed ? run : wood) += at.crowd; (t.groomed ? runs : woods) += 1; (t.groomed ? easy : expert) += at.hard;
    }
    CHECK(run / runs > 0.4 && wood / woods < 0.2 && easy / runs + 0.2 < expert / woods, "groomed runs are busy (%.2f) and easy (%.2f), lines are quiet (%.2f) and hard (%.2f)", run / runs, easy / runs, wood / woods, expert / woods);
    double close = 1e9;
    for (const Quiet& q : m.quiet) close = std::min(close, m.nearest(q.x, q.y, 200, true).away);
    CHECK(m.quiet.size() >= 20 && close >= 35, "%zu quiet clearings, the nearest %.0f m from a run or line", m.quiet.size(), close);

    const Scenery around(c);
    size_t drawn = 0, empty = 0;
    for (int k = 0; k < Scenery::KindCount; ++k) { if (k != Scenery::Tower && k < Scenery::Station) for (const Placement& q : around.placements[k]) drawn += std::none_of(m.bits.all().begin(), m.bits.all().end(), [&](const Bit& b) { return (b.kind == Bit::Rock || b.kind == Bit::Ledge) && std::hypot(b.x - q.x, b.y - q.y) < b.half + 3.5; }); empty += !around.placements[k].empty() && around.shapes[k].vertices.empty(); }
    for (const Thing& t : m.things) drawn += t.kind == Thing::Tower;  // among those of the lifts
    CHECK(drawn == m.things.size() && empty == 0, "all %zu things standing there are drawn", drawn);

    size_t trunks = 0;
    for (const Solid& s : m.solids)
        for (int tx = Mountain::treeSquare(s.x - 12); tx <= Mountain::treeSquare(s.x + 12); ++tx)
            for (int ty = Mountain::treeSquare(s.y - 12); ty <= Mountain::treeSquare(s.y + 12); ++ty)
                for (const Tree& tree : m.treesIn(tx, ty)) { if (s.covers(tree.x, tree.y)) std::printf("      a tree at %.1f, %.1f\n", double(tree.x), double(tree.y)); trunks += s.covers(tree.x, tree.y); }
    CHECK(trunks == 0, "no tree grows through anything");

    for (const Thing& t : m.things) {
        if (t.kind == Thing::Hut || t.kind == Thing::Log) {
            BoardSim sim = over(m, t, t.kind == Thing::Hut ? 24 : 14, 7, t.kind == Thing::Hut ? -0.8 : 0);
            bool on = false;
            double air = 0, landed = 0;  // riding with no hands ends at some tree, so look only a second past the landing
            for (int i = 0; i < 120 * 7 && landed < 1 && sim.s.fall == Fall::None; ++i) {
                sim.step({}, m.sample(sim.s.pos.x, sim.s.pos.y), m, 1.0 / 120);
                on = on || (!sim.s.airborne && m.solidAt(sim.s.pos.x, sim.s.pos.y));
                air += sim.s.airborne / 120.0;
                if (air > 0.2 && !sim.s.airborne) landed += 1.0 / 120;
            }
            CHECK(on && landed >= 1 && sim.s.fall == Fall::None, "you can ride over the %s at 7 m/s and land it (%.1f s of air)", t.kind == Thing::Hut ? "hut" : "log", air);
        }
        if (t.kind == Thing::Snowman && &t == &*std::find_if(m.things.begin(), m.things.end(), [](const Thing& o) { return o.kind == Thing::Snowman; })) {
            BoardSim sim = over(m, t, 6, 6, 0);
            for (int i = 0; i < 240 && sim.s.fall == Fall::None; ++i) sim.step({}, m.sample(sim.s.pos.x, sim.s.pos.y), m, 1.0 / 120);
            std::printf("      riding into a snowman: %s\n", sim.s.fall == Fall::None ? "goes through" : "you fall");
        }
    }
    double ice = 0;
    for (const Place& p : m.places) if (p.name == "Still Pond") ice = m.iceAt(p.x, p.y);
    CHECK(ice > 0.95 && m.iceAt(m.trails[0].points[200].x, m.trails[0].points[200].y) == 0, "the pond is ice and a groomed run is not");
}

int main() {
    std::vector<uint8_t> data(1 << 25);
    FILE* f = std::fopen("BoardSim/data/mountain.bin", "rb");
    data.resize(f ? std::fread(data.data(), 1, data.size(), f) : 0);
    if (f) std::fclose(f);
    Mountain& m = theMountain();
    const auto begun = std::chrono::steady_clock::now();
    const bool loaded = m.load(data.data(), data.size());
    CHECK(loaded, "the saved mountain loads (%.2f s)", std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count());
    if (!loaded) return 1;
    CHECK(m.save() == data, "saving it again gives the same file");
    CHECK(!Mountain().load(data.data(), data.size() / 2), "half a file is refused");

    const Course c(CourseId::Mountain);
    CHECK(std::fabs(c.start().point.z) < 0.5 && c.sample(100, 5).point.z == m.sample(100, 5).point.z, "the course hands over to the mountain");
    {
        double kink = 0;
        // Walls, lips and pipes are sharp on purpose. The Long Swing goes on far past its middle.
        const auto made = [&](double x, double y) {
            for (const Place& p : m.places) if (p.trail < 0 && std::hypot(x - p.x, y - p.y) < (p.name == "The Long Swing" ? 150 : p.x > Mountain::shelf || p.name == "Giant's Stairs" ? 60 : 0)) return true;
            if (std::fabs(peak::uOf(x, y) - peak::edge(peak::vOf(x, y))) < 6 && std::fabs(peak::vOf(x, y)) < 60) return true;  // the cornice
            for (const Solid& s : m.solids) if (s.x > Mountain::shelf && std::hypot(x - s.x, y - s.y) < s.halfLong + 8) return true;  // old field walls have no name
            return false;
        };
        const auto land = [&](double x, double y) { return m.broad(x, y) + m.wear.at(x, y).height; };  // tree wells and pillows are bumps on purpose: see test_shapes
        for (double x = 5; x < 5990; x += 3.7) for (double y = -2950; y < 2950; y += 41.3) if (!made(x, y)) kink = std::max(kink, std::fabs(land(x - 1, y) + land(x + 1, y) - 2 * land(x, y)));
        CHECK(kink < 0.5, "the ground is smooth: sharpest bend %.2f per m", kink);
    }

    int lines = 0, kickers = 0, sent = 0, back = 0;
    double least = 1e9, banked = 0, turns = 0, walled = 0, straights = 0, seen = 0;
    std::vector<Down> worn(m.trails.size()), fresh(m.trails.size());
    const int rides = 20;  // one unlucky line through the trees says little
    std::vector<int> falls(m.trails.size());
    Mountain untouched = m;
    untouched.wear = Wear{};
    std::vector<std::thread> crew;
    for (size_t w = 0; w < 4; ++w)
        crew.emplace_back([&, w] {
            for (size_t i = w; i < m.trails.size(); i += 4) {
                worn[i] = ride(m, m.trails[i], 0);
                for (int n = 0; n < rides; ++n) falls[i] += ride(m, m.trails[i], 1.2 * (double(n) / (rides - 1) - 0.5)).falls;
                fresh[i] = ride(untouched, m.trails[i], 0);
            }
        });
    for (auto& t : crew) t.join();
    // Tree runs lie beside a groomed run, last two minutes at most and have several ways out to it (Josh, 2026-12-27).
    for (size_t i = 0; i < m.trails.size(); ++i) {
        const Trail& t = m.trails[i];
        if (!glades::has(t.name)) continue;
        double most = 0, ways = 0, walks = 0;
        for (size_t k = 0; k < t.points.size(); k += 10) {
            double near = 1e9;
            for (const Trail& g : m.trails) if (g.groomed) for (const auto& q : g.points) near = std::min(near, std::hypot(q.x - t.points[k].x, q.y - t.points[k].y));
            most = std::max(most, near);
        }
        for (const Trail& c : m.cuts) if (c.name == t.name) { ++ways; walks += m.groomed(c.points.back().x, c.points.back().y) > 0.6; }
        CHECK(worn[i].seconds < 130 && most < 70 && ways >= 3 && walks == ways, "%-13s  %3.0f s, never more than %.0f m from the middle of a groomed run, %.0f ways out to it, %.0f of them get there", t.name.c_str(), worn[i].seconds, most, ways, walks);
    }
    {   // Nothing marks them, and no tower of a lift is in the way.
        double least = 1e9;
        for (const Lift& l : m.lifts) for (const auto& w : l.towers) for (const Trail& t : m.trails) if (!t.groomed) for (const auto& p : t.points) least = std::min(least, std::hypot(p.x - w.x, p.y - w.y));
        CHECK(least > 2.5, "no line passes within %.1f m of a lift tower", least);
    }
    {   // No boulder hides one from a rider 12 or 20 m before the fork.
        int hidden = 0;
        for (const Trail& c : m.cuts) {
            const Trail* t = nullptr;
            for (const Trail& all : m.trails) if (all.name == c.name) t = &all;
            const auto away = [&](const auto& p) { return std::hypot(p.x - c.points[0].x, p.y - c.points[0].y); };
            const auto fork = std::min_element(t->points.begin(), t->points.end(), [&](const auto& a, const auto& b) { return away(a) < away(b); });
            const Trail::Point& mouth = c.points[std::min<size_t>(10, c.points.size() - 1)];
            for (int back : {12, 20}) {
                const Trail::Point eye = *(fork - back);
                const double dx = mouth.x - eye.x, dy = mouth.y - eye.y, l = std::hypot(dx, dy);
                hidden += std::any_of(m.things.begin(), m.things.end(), [&](const Thing& r) {
                    const double along = ((r.x - eye.x) * dx + (r.y - eye.y) * dy) / l, off = std::fabs((r.x - eye.x) * dy - (r.y - eye.y) * dx) / l;
                    return r.kind == Thing::RockTall && along > 0 && along < l && off < r.scale + 0.8;
                });
            }
        }
        CHECK(hidden == 0, "%d ways out hide behind a boulder", hidden);
    }
    {   // and somebody who takes a way out gets to the run
        int out = 0;
        for (const Trail& c : m.cuts) {
            BoardSim sim;
            TrailRider rider;
            rider.start(c);
            const Ground g = m.sample(c.points[0].x, c.points[0].y);
            sim.reset(g.point, onPlane({c.points[6].x - c.points[0].x, c.points[6].y - c.points[0].y, 0}, g.normal), 7);
            for (int k = 0; k < 120 * 30 && !rider.finished() && sim.s.fall == Fall::None; ++k) sim.step(rider.ride(sim.s, sim.tune, 1.0 / 120), m.sample(sim.s.pos.x, sim.s.pos.y), m, 1.0 / 120);
            out += rider.finished();
            if (!rider.finished()) std::printf("      no way out of %s at %.0f, %.0f: fall %d\n", c.name.c_str(), sim.s.pos.x, sim.s.pos.y, int(sim.s.fall));
        }
        CHECK(out >= int(0.95 * double(m.cuts.size())), "%d of %zu ways out bring a rider to the run", out, m.cuts.size());
    }
    CHECK(m.links.size() == 7, "%zu groomed ways from run to run or round a stand of firs", m.links.size());
    for (const Mountain::Link& l : m.links) {
        const std::vector<Trail::Point>& p = l.points;
        const std::string name = m.trails[size_t(l.from)].name + " to " + m.trails[size_t(l.to)].name;
        double least = 1, most = 0, tilt = 0, close = 1e9;
        for (size_t i = 20; i + 20 < p.size(); i += 5) {
            const double d = std::hypot(p[i + 10].x - p[i - 10].x, p[i + 10].y - p[i - 10].y), fx = (p[i + 10].x - p[i - 10].x) / d, fy = (p[i + 10].y - p[i - 10].y) / d;
            const double fall = (m.hill(p[i - 10].x, p[i - 10].y) - m.hill(p[i + 10].x, p[i + 10].y)) / d;
            least = std::min(least, fall); most = std::max(most, fall);
            if (i > 70 && i + 70 < p.size()) tilt = std::max(tilt, std::fabs(m.hill(p[i].x - 5 * fy, p[i].y + 5 * fx) - m.hill(p[i].x + 5 * fy, p[i].y - 5 * fx)) / 10);
        }
        for (const Solid& o : m.solids) for (size_t i = 0; i < p.size(); i += 3) close = std::min(close, std::hypot(o.x - p[i].x, o.y - p[i].y) - std::hypot(o.halfLong, o.halfWide));
        CHECK(p.size() > 210 && p.size() < 520 && least > (l.from == l.to ? 0.03 : 0.04) && most < 0.33 && tilt < 0.12 && close > 6.2, "%s: %zu m, falls %.2f to %.2f, tilts %.2f to the side, nothing solid within %.1f m", name.c_str(), p.size(), least, most, tilt, close);
        int trunks = 0, there = 0;
        for (const Trail::Point& q : p) trunks += m.trunkAt(q.x, q.y) != nullptr;
        // Down the run, over, and on down the other.
        const auto beside = [&](int trail, const Trail::Point& q) { const auto& r = m.trails[size_t(trail)].points; return std::min_element(r.begin(), r.end(), [&](const auto& a, const auto& b) { return std::hypot(a.x - q.x, a.y - q.y) < std::hypot(b.x - q.x, b.y - q.y); }); };
        Trail whole;
        whole.groomed = true;
        const auto off = beside(l.from, p.front()), join = beside(l.to, p.back());
        whole.points.assign(off - 80, off);
        whole.points.insert(whole.points.end(), p.begin(), p.end());
        whole.points.insert(whole.points.end(), join + 1, join + 90);
        const std::vector<Trail::Point> sharp = whole.points;  // nobody turns on the spot where the two meet
        for (size_t i = 12; i + 12 < sharp.size(); ++i) {
            Trail::Point& q = whole.points[i] = {0, 0};
            for (size_t k = i - 12; k <= i + 12; ++k) { q.x += sharp[k].x / 25; q.y += sharp[k].y / 25; }
        }
        for (double speed : {4.0, 5.0, 6.5, 8.0, 9.5, 11.0}) {
            BoardSim sim;
            TrailRider rider;
            rider.start(whole);
            const Trail::Point &a = whole.points[0], &b = whole.points[6];
            const Ground g = m.sample(a.x, a.y);
            sim.reset(g.point, onPlane({b.x - a.x, b.y - a.y, 0}, g.normal), speed);
            int k = 0;
            for (; k < 120 * 120 && !rider.finished() && sim.s.fall == Fall::None; ++k) sim.step(rider.ride(sim.s, sim.tune, 1.0 / 120), m.sample(sim.s.pos.x, sim.s.pos.y), m, 1.0 / 120);
            there += rider.finished();
            std::printf("      from %.0f m/s: %s after %.0f s at %.0f, %.0f, fall %d\n", speed, rider.finished() ? "over" : "stopped", k / 120.0, sim.s.pos.x, sim.s.pos.y, int(sim.s.fall));
        }
        CHECK(trunks == 0 && there >= (l.from == l.to ? 5 : 6), "%s: %d of 6 get over, %d trees in the way", name.c_str(), there, trunks);
        const bool signs = std::any_of(m.guides.begin(), m.guides.end(), [&](const Mountain::Guide& g) { return g.runs.size() == 2 && std::hypot(g.x - p[0].x, g.y - p[0].y) < 130 && (g.runs[0].trail == l.to || g.runs[1].trail == l.to); });
        CHECK(signs || l.from == l.to, "%s: a sign says so", name.c_str());
    }
    // The woods are as thick as real ones for 50 m beside the groomed runs, wherever those go.
    { double most = 0, all = 0; int spots = 0;
      for (const Trail& t : m.trails) if (t.groomed) for (size_t p = 20; p + 20 < t.points.size(); p += 6) for (int side : {-1, 1}) for (double out = 10; out < 50; out += 8) {
          const auto &a = t.points[p], &b = t.points[p + 4];
          const double l = std::hypot(b.x - a.x, b.y - a.y), off = side * (m.groomedHalf(a.x) + out), x = a.x - (b.y - a.y) / l * off, y = a.y + (b.x - a.x) / l * off, here = 100 * m.treesNear(x, y, 5);
          if (m.groomed(x, y) > 0.02) continue;
          all += here; most = std::max(most, here); ++spots; }
      CHECK(all / spots > 330 && all / spots < 620, "%.0f trees a hectare beside the groomed runs, %.0f at the thickest", all / spots, most); }
    double wornOff = 0, freshOff = 0, wornTime = 0, freshTime = 0;
    for (size_t i = 0; i < m.trails.size(); ++i) {
        const Trail& t = m.trails[i];
        double climb = 0;
        for (size_t p = 10; p < t.points.size(); ++p) climb = std::max(climb, m.bare(t.points[p].x, t.points[p].y) - m.bare(t.points[p - 10].x, t.points[p - 10].y));
        const double each = double(falls[i]) / rides;
        // This rider brakes by swinging wide, which nobody survives on a black. test_peak has one who can ride it.
        CHECK(climb < 1.0 && (each <= 1.5 || t.name == peak::name), "%-13s  %4.0f m, %3.0f s, top %4.1f m/s, %.2f falls a ride, steepest climb %.1f m; untouched: %3.0f s, %d falls", t.name.c_str(), double(t.points.size()), worn[i].seconds, worn[i].top, each, climb, fresh[i].seconds, fresh[i].falls);
        if (t.groomed) continue;
        ++lines;
        wornOff += worn[i].off; freshOff += fresh[i].off; wornTime += worn[i].seconds; freshTime += fresh[i].seconds;
        const Mountain::Ends ends = m.endsOf(t.points);
        if (ends.lip > 24) {
            const auto snow = [&](int i) { return m.bare(t.points[size_t(i)].x, t.points[size_t(i)].y) - m.broad(t.points[size_t(i)].x, t.points[size_t(i)].y); };
            ++kickers;
            sent += snow(ends.lip - 1) - snow(ends.lip - 9) > 0.45;
            back += m.groomed(t.points.back().x, t.points.back().y) > 0.9;
        }
        for (int p = 60; p + 60 < int(t.points.size()); ++p) {
            const auto &a = t.points[size_t(p - 1)], &b = t.points[size_t(p + 1)], &q = t.points[size_t(p)];
            const double l = std::hypot(b.x - a.x, b.y - a.y), rx = -(b.y - a.y) / l, ry = (b.x - a.x) / l, k = Mountain::bend(t, p, 3);
            for (int tx = Mountain::treeSquare(q.x - 4); tx <= Mountain::treeSquare(q.x + 4); ++tx)
                for (int ty = Mountain::treeSquare(q.y - 4); ty <= Mountain::treeSquare(q.y + 4); ++ty)
                    for (const Tree& tree : m.treesIn(tx, ty)) least = std::min(least, std::hypot(double(tree.x) - q.x, double(tree.y) - q.y));
            if (m.carvedAt(q.x, q.y) < 0.5) continue;
            const double out = k > 0 ? -1 : 1;
            // Of the firm snow, which carries a board: the powder beside the line stands higher, but a rider sinks into it.
            const auto firm = [&](double x, double y) { return m.bare(x, y) - m.surfaceAt(x, y).depth - m.broad(x, y); };
            // Half a metre further out than it was: the packed floor is a metre to each side now.
            const auto rise = [&](double way) { return firm(q.x + rx * way * 2.5, q.y + ry * way * 2.5) - firm(q.x, q.y); };
            if (std::fabs(k) > 0.06) { ++turns; banked += rise(out) > 0.25; }
            if (std::fabs(k) < 0.015) { ++straights; walled += rise(1) + rise(-1) > 0.4; seen += m.bare(q.x + rx * 3.5, q.y + ry * 3.5) + m.bare(q.x - rx * 3.5, q.y - ry * 3.5) - 2 * m.bare(q.x, q.y) > 0.3; }  // both sides, as a track across a hillside is cut level
        }
    }
    CHECK(lines == 19 && least > 2.0, "%d lines through the trees, no trunk closer than %.1f m", lines, least);
    CHECK(banked / turns > 0.6 && walled / straights < 0.2, "the outside of %.0f%% of the bends between trees is banked, and %.0f%% of the straights are walled in", 100 * banked / turns, 100 * walled / straights);
    CHECK(seen / straights > 0.7, "on %.0f%% of the straights the untouched powder stands above the line, which is how a rider sees it", 100 * seen / straights);
    CHECK(sent >= kickers - 2 && back >= 10, "%d of %d lines end in a kicker, %d of them back on a groomed run", sent, kickers, back);  // two may end on top of another line
    CHECK(wornTime < freshTime, "worn lines run faster than the same lines untouched (%.0f s against %.0f), and riders stray %.2f m from them against %.2f", wornTime, freshTime, wornOff / lines, freshOff / lines);
    places(c, m);
    {
        const auto start = std::chrono::steady_clock::now();
        const auto& t = m.trails[2];
        double sum = 0;
        for (int i = 0; i < 200000; ++i) sum += m.sample(t.points[size_t(i % 800)].x, t.points[size_t(i % 800)].y).point.z;
        const double each = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() / 200000 * 1e6;
        CHECK(each < 10 && sum < 0, "reading the ground on a worn line takes %.2f microseconds", each);
        const auto again = std::chrono::steady_clock::now();
        for (int i = 0; i < 20000; ++i) sum += m.terrainAt(t.points[size_t(i % 800)].x, t.points[size_t(i % 800)].y).trees;
        const double asking = std::chrono::duration<double>(std::chrono::steady_clock::now() - again).count() / 20000 * 1e6;
        CHECK(asking < 50 && sum != 0, "and asking what the terrain is like %.1f", asking);
    }
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
