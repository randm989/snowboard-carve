// The small things along the groomed runs (Bits.h): no groomed run stays the same for much more than ten seconds, everything on it can be
// ridden over without a fall and passed without touching it, and a tunnel's roof carries whoever rides over it.
//   g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/tests/test_bits.cpp -o bits && ./bits
#include "Courses.h"
#include "Pilot.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <thread>
#include <vector>

using namespace board;

static int failed = 0;
static void check(bool good, const char* say, ...) {
    va_list all;
    va_start(all, say);
    std::printf(good ? "pass  " : "FAIL  ");
    std::vprintf(say, all);
    std::printf("\n");
    va_end(all);
    failed += !good;
}

// One of them on an even slope.
struct Slope {
    Bit bit;
    double fall;
    double z(double x, double y) const { return -fall * x + bit.height(x, y); }
    Ground sample(double x, double y) const {
        const double e = 0.02, dx = (z(x + e, y) - z(x - e, y)) / (2 * e), dy = (z(x, y + e) - z(x, y - e)) / (2 * e), k = 1 / std::sqrt(1 + dx * dx + dy * dy);
        double a, off;
        bit.place(x, y, a, off);
        const Surface s = !bit.hard(a, off) ? surfaces::groomed : bit.wooden() ? surfaces::wood : surfaces::rock;
        return {{-dx * k, -dy * k, k}, {x, y, z(x, y)}, surfaces::lying(s, k)};
    }
    Ground beneath(const Vec3& at) const { return sample(at.x, at.y); }
    const Ground& resting(const Ground& g, const State&) const { return g; }
    double rise(const Vec3& at, const Vec3&) const { return z(at.x, at.y) - at.z; }
};

// Riders who only keep their balance go over it at every pace and from every side.
static void ridden(const Bit& b) {
    int fell = 0, stuck = 0, all = 0, tipped = 0;
    for (double degrees : {6.0, 9.0, 14.0}) {
        const Slope hill{b, std::tan(degrees / 57.29578)};
        for (double v : {5.0, 8.0, 11.0, 15.0}) for (double o = -1; o <= 1.01; o += 0.25) for (double yaw : {-0.12, 0.0, 0.12}) {
            if (b.kind == Bit::Tunnel && yaw != 0) continue;
            BoardSim s;
            const double x = -b.before() - 6;
            const Ground g = hill.sample(x, o * (b.half + 0.5) + yaw * x);
            s.reset(g.point, onPlane({std::cos(yaw), std::sin(yaw), 0}, g.normal), v);
            double lean = 0;
            for (double t = 0; t < 8 && s.s.pos.x < b.after() + 12 && s.s.fall == Fall::None; t += 1 / 120.0) {
                lean += (s.s.balancedLean * s.s.travel / 0.9 - lean) / 18;
                s.step(Input{lean}, hill.beneath(s.s.pos), hill, 1 / 120.0);
            }
            ++all;
            // At a walking pace a lip is too steep to be crossed without a thought (Josh, 2026-12-28, wants to be kicked up more).
            (b.kind == Bit::Lip && v < 6 ? tipped : fell) += s.s.fall != Fall::None;
            (b.kind == Bit::Lip && v < 6 ? tipped : stuck) += s.s.fall == Fall::None && s.s.pos.x < b.after() + 12;
        }
    }
    check(fell == 0 && stuck == 0, "%s (%s), %.2f m high and %.1f m wide: of %d riders over it %d fell and %d got stuck, and %d didn't make it at a walking pace", Bit::called(b.kind), Bit::forms(b.kind)[size_t(b.form)], b.high, 2 * b.half, all, fell, stuck, tipped);
}

// Metres down the run where something is or happens.
static std::vector<double> events(const Course& c, const Layout& l) {
    std::vector<double> at = {0, l.length};
    for (const Bit& b : l.bits) at.push_back(b.x);
    for (const auto& j : l.jumps) at.push_back(j.lip);
    for (const Ledge& e : l.ledges) at.push_back(e.x);
    for (const Notch& n : l.notches) at.push_back(n.x);
    for (const Brink& b : l.brinks) at.push_back(b.x0);
    for (const Sight& s : l.sights) at.push_back(s.x - 25);  // seen before it is reached
    for (const auto& r : l.rollers) at.push_back(r.x0);
    for (const auto& m : l.mounds) at.push_back(m.x);
    for (const Snap& s : l.snaps) at.push_back(s.x);
    for (const Feature& f : l.features) if (f.ridden()) at.push_back(f.x0);
    for (const Way& w : l.cuts) at.push_back(w.x1);
    for (const Way& w : l.ways) {
        at.push_back(w.x0);
        at.push_back(w.x1);
        for (double x = w.x0 + 15; x < w.x1 - 16; ++x) if (!w.carved && (w.line(x) - l.line(x)) * (w.line(x + 1) - l.line(x + 1)) < 0) at.push_back(x);  // it crosses
    }
    for (const auto& r : c.rivers()) for (double x = 1; x < l.length; ++x) {
        const auto now = r.at(x, l.line(x)), was = r.at(x - 1, l.line(x - 1));
        if (now.out < now.half && was.out >= was.half) at.push_back(x);
    }
    // Where the creek comes out from under the snow, and has to be crossed or kept clear of.
    for (const auto& bed : l.rivers) if (std::fabs(bed.front().y - l.line(bed.front().x)) < l.half(bed.front().x)) at.push_back(bed.front().x);
    std::sort(at.begin(), at.end());
    return at;
}

static void quiet(CourseId id) {
    const Level& level = levelOf(id);
    const Course c(id);
    const Layout l = level.layout();
    const std::vector<double> at = events(c, l);
    // When riders of both kinds reach each of them, on average.
    std::vector<double> sum(at.size(), 0), count(at.size(), 0);
    for (unsigned seed = 1; seed <= 6; ++seed) {
        BoardSim b;
        const Ground g = c.start();
        b.reset(g.point, onPlane({1, 0, 0}, g.normal), 3);
        Pilot pilot(c, seed % 2 ? skills::expert : skills::intermediate, seed);
        size_t next = 0;
        for (double t = 0; t < 500 && b.s.fall == Fall::None && next < at.size(); t += 1 / 120.0) {
            b.step(pilot(b.s, 1 / 120.0), c.beneath(b.s.pos), c, 1 / 120.0);
            for (; next < at.size() && b.s.pos.x >= at[next]; ++next) { sum[next] += t; ++count[next]; }
        }
    }
    double pace = 0, longest = 0, from = 0, to = 0;
    for (size_t i = at.size(); i-- > 0 && pace == 0;) if (count[i] >= 2) pace = at[i] / (sum[i] / count[i]);
    for (size_t i = 1; i < at.size(); ++i) if (at[i] - at[i - 1] > longest) { longest = at[i] - at[i - 1]; from = at[i - 1]; to = at[i]; }
    check(pace > 5 && longest / pace < 11, "%s: at %.1f m/s, never more than %.1f s with nothing (%.0f to %.0f m)", level.name, pace, longest / pace, from, to);

    // Never the same twice in a row, and several kinds.
    std::vector<Bit> bits = l.bits;
    std::sort(bits.begin(), bits.end(), [](const Bit& a, const Bit& b) { return a.x < b.x; });
    std::set<int> kinds;
    int twice = 0, blocked = 0;
    for (size_t i = 0; i < bits.size(); ++i) {
        const Bit& b = bits[i];
        kinds.insert(b.kind);
        twice += i && bits[i - 1].kind == b.kind;
        // A way past, wide enough for a board and a wobble.
        const double off = b.y - l.line(b.x), room = l.half(b.x) + std::fabs(off) - b.half;
        if (b.kind == Bit::Rock || b.kind == Bit::Log || b.kind == Bit::Beam || b.kind == Bit::Tunnel) blocked += room < 3;
    }
    check(twice == 0 && kinds.size() >= (l.half(200) < 8 ? 3 : std::min<size_t>(4, bits.size() * 2 / 3)), "%s: %zu of them, %zu kinds, %d times the same twice in a row", level.name, bits.size(), kinds.size(), twice);
    check(blocked == 0, "%s: a way past each rock, log and tunnel (%d without)", level.name, blocked);
}

// Every small kicker gives at least half a second of air at the pace people come at one, and none more than a second and a half (Josh, 2026-12-27).
static void flown(const Bit& b) {
    double least = 9, most = 0;
    for (double degrees : {7.0, 10.0, 14.0}) for (double v : {10.0, 12.0, 14.0}) {
        const Slope hill{b, std::tan(degrees / 57.29578)};
        BoardSim s;
        const Ground g = hill.sample(-b.before() - 6, 0);
        s.reset(g.point, onPlane({1, 0, 0}, g.normal), v);
        double air = 0;
        for (double t = 0; t < 5 && s.s.pos.x < 30 && s.s.fall == Fall::None; t += 1 / 120.0) { s.step({}, hill.beneath(s.s.pos), hill, 1 / 120.0); if (s.s.airborne) air = std::max(air, s.s.airTime); }
        least = std::min(least, air);
        most = std::max(most, air);
    }
    check(least > 0.45 && most < 1.5, "%s (%s), %.2f m high: %.2f to %.2f s of air", Bit::called(b.kind), Bit::forms(b.kind)[size_t(b.form)], b.high, least, most);
}

int main() {
    // The smallest and the largest that the chooser makes of every sort.
    const auto sorts = [](Bit::Kind kind, double low, double tall, double narrow, double wide, double yaw = 0) {
        for (int form = 0; form < int(Bit::forms(kind).size()); ++form) for (const Bit& b : {Bit{kind, 0, 0, low, narrow, yaw, 1, form}, Bit{kind, 0, 0, tall, wide, -yaw, -1, form}}) {
            ridden(b);
            if (kind == Bit::Lip) flown(b);
        }
    };
    sorts(Bit::Rock, 0.65, 1.05, 1.6, 2.4);
    for (int form = 0; form < 6; ++form) for (double yaw : {-0.5, 0.0, 0.5}) ridden({Bit::Log, 0, 0, form == Bit::Stack ? 0.85 : form == Bit::Sawn ? 0.65 : 0.5, form == Bit::Sawn ? 1.3 : 3.5, form == Bit::Stack || form == Bit::Pair ? 0.4 * yaw : yaw, 1, form});
    sorts(Bit::Lip, 1.05, 1.25, 1.4, 2.6);
    sorts(Bit::Hip, 0.8, 1.3, 2.4, 3, -0.4);
    sorts(Bit::Knuckle, 0.5, 1.2, 12, 12);
    sorts(Bit::Hump, 0.6, 0.95, 2, 3);
    sorts(Bit::Rolls, 0.24, 0.34, 4.5, 6);
    sorts(Bit::Ledge, 0.6, 1.0, 3, 5);
    sorts(Bit::Spine, 0.7, 1.1, 1.6, 2.2, 0.15);
    sorts(Bit::Bowl, 0.42, 0.6, 5, 7);
    sorts(Bit::Pillows, 0.6, 0.9, 1.8, 2.4);
    sorts(Bit::Stump, 0.45, 0.6, 0.5, 0.5);

    for (CourseId id : {CourseId::BunnyHill, CourseId::MineRoad, CourseId::Ricochet, CourseId::FrozenRiver, CourseId::Gully, CourseId::Sidewinder, CourseId::HighWire, CourseId::TopToBottom, CourseId::LongWay}) quiet(id);

    // Whoever comes straight at a log that lies down the hill gets up onto it.
    int logs = 0, tries = 0, hit = 0, low = 0;
    for (const Level& level : levels) {
        const Course c(level.id);
        if (c.mountain) continue;
        for (const Bit& b : c.bits()) if (b.kind == Bit::Beam) {
            ++logs;
            for (double v : {5.0, 7.0, 10.0, 13.0}) for (double o : {-0.1, 0.0, 0.1}) {
                double x, y;
                b.spot(-8, o, x, y);
                BoardSim s;
                const Ground g = c.sample(x, y);
                s.reset(g.point, onPlane({std::cos(b.yaw), std::sin(b.yaw), 0}, g.normal), v);
                double lean = 0, a = -8, off = 0;
                for (double t = 0; t < 4 && a < 2 && s.s.fall == Fall::None; t += 1 / 120.0) {
                    lean += (s.s.balancedLean * s.s.travel / 0.9 - lean) / 18;
                    s.step(Input{lean}, c.beneath(s.s.pos), c, 1 / 120.0);
                    b.place(s.s.pos.x, s.s.pos.y, a, off);
                }
                if (s.s.fall != Fall::None) std::printf("      %s: %s at %.0f m, off %.1f, at %.0f m/s\n", level.name, Bit::forms(b.kind)[size_t(b.form)], b.x, o, v);
                ++tries;
                hit += s.s.fall != Fall::None;
                low += s.s.fall == Fall::None && (a < 2 || (std::fabs(off) < b.half && s.s.pos.z < c.height(s.s.pos.x, s.s.pos.y) - 0.05));
            }
        }
    }
    check(logs > 3 && hit == 0 && low == 0, "%d logs down the hill: of %d riders straight at them %d fell and %d didn't get up", logs, tries, hit, low);

    // And whoever comes straight at a tunnel gets through it without steering: a hill that leans to one side would pull them into its wall.
    for (CourseId id : {CourseId::Sidewinder, CourseId::TopToBottom, CourseId::LongWay}) {
        const Course c(id);
        for (const Bit& b : c.bits()) if (b.kind == Bit::Tunnel) {
            int rides = 0, through = 0;
            double least = 9, most = 0;
            for (double v : {9.0, 11.0, 13.0, 15.0}) for (double o : {-0.5, 0.0, 0.5}) {
                double x, y;
                b.spot(Bit::mouth - 5, o, x, y);
                BoardSim s;
                const Ground g = c.sample(x, y);
                s.reset(g.point, onPlane({std::cos(b.yaw), std::sin(b.yaw), 0}, g.normal), v);
                double lean = 0, a = Bit::mouth, off = 0, air = 0;
                for (double t = 0; t < 8 && a < 26 && s.s.fall == Fall::None; t += 1 / 120.0) {
                    lean += (s.s.balancedLean * s.s.travel / 0.9 - lean) / 18;
                    s.step(Input{lean}, c.beneath(s.s.pos), c, 1 / 120.0);
                    b.place(s.s.pos.x, s.s.pos.y, a, off);
                    if (s.s.airborne) air = std::max(air, s.s.airTime);
                }
                ++rides;
                through += a >= 26 && s.s.fall == Fall::None;
                least = std::min(least, air);
                most = std::max(most, air);
            }
            check(through == rides, "%s: %d of %d who don't steer get through the tunnel at %.0f m", levelOf(id).name, through, rides, b.x);
            check(least > 0.5 && most < 1.5, "%s: and its kicker gives them %.2f to %.2f s of air", levelOf(id).name, least, most);
        }
    }

    // Whoever comes over a tunnel stands on its roof, and whoever is in it on its floor.
    for (CourseId id : {CourseId::Sidewinder, CourseId::TopToBottom, CourseId::LongWay}) {
        const Course c(id);
        for (const Bit& b : c.bits()) if (b.kind == Bit::Tunnel) {
            double x, y;
            b.spot(Bit::mouth / 2, 0, x, y);
            const double floor = c.height(x, y), roof = c.under({x, y, floor + 6}).point.z, below = c.under({x, y, floor + 0.3}).point.z;
            check(roof > floor + 2 && std::fabs(below - floor) < 0.05, "%s: the tunnel at %.0f m has a roof %.1f m up", levelOf(id).name, b.x, roof - floor);
        }
    }

    // The groomed runs of the open mountain. Where one of its worn lines comes in or goes out, or a place is close, is something too.
    std::ifstream file("BoardSim/data/mountain.bin", std::ios::binary);
    const std::vector<char> data((std::istreambuf_iterator<char>(file)), {});
    Mountain& m = theMountain();
    if (!m.load(reinterpret_cast<const uint8_t*>(data.data()), data.size())) { check(false, "BoardSim/data/mountain.bin can be read"); return 1; }
    for (const Trail& t : m.trails) if (t.groomed) {
        double last = 0, longest = 0, from = 0;
        int n = 0;
        for (size_t i = 0; i < t.points.size(); ++i) {
            const auto& p = t.points[i];
            bool here = i + 1 == t.points.size();
            for (const Bit& b : m.bits.all()) {
                double a, off;
                b.place(p.x, p.y, a, off);
                if (std::fabs(a) < 0.6 && std::fabs(off) < 21) { here = true; ++n; }
            }
            for (const Trail& o : m.trails) if (!o.groomed) for (const auto& e : {o.points.front(), o.points.back()}) here = here || std::hypot(e.x - p.x, e.y - p.y) < 25;
            for (const Trail& o : m.cuts) here = here || std::hypot(o.points.back().x - p.x, o.points.back().y - p.y) < 25;
            for (const Solid& e : m.solids) here = here || std::hypot(e.x - p.x, e.y - p.y) < 16;  // on the run
            for (const Place& e : m.places) here = here || std::hypot(e.x - p.x, e.y - p.y) < 45;
            for (const Mountain::Junction& j : m.junctions) here = here || std::hypot(j.x - p.x, j.y - p.y) < j.wide;  // runs come together, people stop, and a landmark stands there
            if (!here) continue;
            if (double(i) - last > longest) { longest = double(i) - last; from = last; }
            last = double(i);
        }
        check(longest / 11 < 11, "%s: at 11 m/s, never more than %.1f s with nothing (from %.0f m)", t.name.c_str(), longest / 11, from);
    }

    std::printf(failed ? "\n%d failed\n" : "\nAll good\n", failed);
    return failed != 0;
}
