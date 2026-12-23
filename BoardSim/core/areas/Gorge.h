// Streams have cut deep into this side. One of the four areas in Areas.h: y from 0 to 1500.
//
// The ground is made the way water makes it: a main stream, side streams that run into it at a slant, and
// gullies that run into those. Each has a floor that meets its parent's floor where they join, and walls that rise from
// it. The ground is the lowest of all those walls, so a sharp rib is left wherever two valleys meet.
#pragma once

namespace board::areas {

struct Gorge : Plain {
    enum { First = Thing::Own + 2 * ownThings, Trestle = First, Jam, IceWall, Wheel, Frame, Basket, Snag, Arch };  // its own kinds of thing, up to ownThings of them
    const char *name = "The Gorge", *wayIn = "Meltwater";

    // Where a stream rises and where it joins its parent, how far to the side it keeps from it (positive is to
    // the right), and over what length it closes in. So it always joins at a slant, pointing down the hill.
    struct Stream { double head, join; int parent; double side, closing; };
    static constexpr int streams = 19;
    static const Stream& stream(int i) {
        static constexpr Stream all[streams] = {
            {3080, 9999, 0, 0, 1},
            {3110, 4740, 0, -540, 930}, {3090, 4230, 0, 430, 750},                                       // the two great forks
            {3420, 3880, 1, -150, 395}, {3560, 4120, 1, 165, 270}, {3930, 4500, 1, -240, 630},           // into the left one
            {3330, 3800, 0, -150, 240}, {3230, 3740, 2, 150, 395}, {3420, 3960, 2, -130, 210},           // into the right one, and high up
            {3900, 5010, 0, 440, 710}, {4110, 4640, 9, 190, 500}, {4240, 4800, 9, -170, 270},            // lower down on the right
            {4720, 5330, 0, -430, 750}, {4800, 5160, 12, -110, 290}, {4860, 5600, 0, 430, 750}, {4960, 5370, 14, 150, 395}, {5280, 5740, 0, -330, 580},
            {5010, 5880, 0, 560, 1000}, {5130, 5910, 0, -520, 950},                                      // and two that reach it at the very bottom
        };
        return all[i];
    }
    static double centre(int i, double x) {
        if (i == 0) return 790 + 95 * std::sin((x - 3000) / 390) + 16 * std::sin(x / 118);
        const Stream& s = stream(i);
        const double up = std::max(0.0, s.join - x), slant = std::sqrt(up * up + 1600) - 40;  // it swings round to run with its parent at the very end
        return centre(s.parent, x) + s.side * (1 - std::exp(-slant / s.closing)) + 9 * std::sin(x / 41 + 2.1 * i) * grow::ease(up / 120);
    }
    // How far its floor lies below the country around it.
    static double depth(int i, double x) {
        if (i == 0) return 4 + 0.0145 * std::max(-200.0, std::min(2650.0, x - 3080));
        const Stream& s = stream(i);
        const double up = (s.join - x) / (s.join - s.head);
        return depth(s.parent, s.join) * (1 - up * std::sqrt(up));  // steepest where it rises
    }
    struct Bed { double z = 1e9, next = 1e9, off = 0; int stream = 0; };  // the ground against an even slope, the next valley's wall there, and the stream it falls to, that far to its right
    static Bed bed(double x, double y) {
        Bed b;
        const auto lower = [](double p, double q, double k) { const double h = std::max(0.0, k - std::fabs(p - q)) / k; return std::min(p, q) - h * h * k / 4; };
        for (int i = 0; i < streams; ++i) {
            const Stream& s = stream(i);
            if (x > s.join || x < s.head - 240) continue;
            const double c = centre(i, x);
            if (std::fabs(y - c) > 420) continue;
            const double lean = (centre(i, x + 2) - centre(i, x - 2)) / 4, off = (y - c) / std::sqrt(1 + lean * lean), deep = depth(i, x);
            const double round = 10 + 0.30 * std::max(0.0, deep), wall = std::sqrt(off * off + round * round) - round, high = 3 + 0.62 * std::max(0.0, deep);
            double z = -deep + 0.14 * wall + high * (1 - std::exp(-0.46 * wall / high));
            if (z > b.z + 12) continue;
            const double down = x + 0.45 * std::fabs(off);  // the walls are cut too, along the way water runs down them
            z += wall * (0.06 * grow::noise(down / 74, off / 160, 131) + 0.02 * grow::noise(down / 31, off / 60, 134));
            if (z < b.z) { b.next = b.z; b.off = off; b.stream = i; } else b.next = std::min(b.next, z);
            b.z = lower(b.z, z, 0.01 + 2.5 * grow::ease((s.join - x) / 90));  // no step where the side stream ends
        }
        b.z = lower(b.z, (6 + 8 * grow::noise(x / 520, y / 230, 132)) * grow::ease((x - 3080) / 700), 9);
        return b;
    }
    double shape(double x, double y) const {
        return bed(x, y).z + 1.0 * grow::noise(x / 95, y / 70, 133) + 0.10 * grow::noise(x / 21, y / 21, 25);
    }

    // Firs stand thick on the walls that never see the sun, thin on the ones that do. Floods keep the floors
    // open, and the wind the sharpest ribs.
    static double shaded(const Bed& b) { return b.off < 0 ? grow::ease((-b.off - 7) / 16) * grow::ease((150 + b.off) / 50) : 0; }
    static double sunny(const Bed& b) { return grow::ease((b.off - 7) / 16) * grow::ease((120 - b.off) / 50); }
    static double crest(const Bed& b) { return grow::ease((4 - b.next + b.z) / 4) * grow::ease((40 - std::fabs(b.off)) / -12); }
    double forest(double x, double y) const {
        const Bed b = bed(x, y);
        const double floor = b.stream == 0 || depth(b.stream, x) > 7 ? grow::ease((9 + 0.12 * depth(b.stream, x) - std::fabs(b.off)) / 6) : 0;
        double f = 0.50 + 0.85 * grow::noise(x / 180, y / 130, 141);
        f += shaded(b) * (0.96 + 0.3 * grow::noise(x / 70, y / 50, 142) - f) + sunny(b) * (0.24 + 0.7 * grow::noise(x / 90, y / 60, 143) - f);
        return f * (1 - 0.85 * floor) * (1 - 0.45 * crest(b));
    }
    void tree(double x, double y, uint32_t luck, uint8_t& kind, float& size) const {
        const Bed b = bed(x, y);
        const double pick = grow::chance(int(luck >> 4), 9, 144);
        if (crest(b) > 0.3 && pick < 0.4) { kind = 4; size *= 0.9f; }
        else if (std::fabs(b.off) < 12 && pick < 0.5) kind = 3;  // young ones, since the last flood
        else if (shaded(b) > 0.5 && kind < 3) size *= float(1.1 + 0.35 * pick);
    }

    // The way along a stream's floor, and the way along the rib between two streams.
    template <class Way> static void floorOf(Way& way, int i, double x0, double x1) { for (double x = x0; x <= x1; x += 80) way.push_back({x, centre(i, x)}); }
    template <class Way> static void ribOf(Way& way, int left, int right, double x0, double x1) {
        for (double x = x0; x <= x1; x += 80) {
            const double from = centre(left, x), to = centre(right, x);
            double best = -1e9, at = from;
            for (double y = from; y <= to; y += 2) if (const double z = bed(x, y).z - 0.0004 * (y - (from + to) / 2) * (y - (from + to) / 2); z > best) { best = z; at = y; }
            way.push_back({x, at});
        }
    }
    template <class Finder> void lines(Finder& finder) const {
        using Way = decltype(Finder::Wish::through);
        const int home = finder.trail("Homeward");
        Way main, left, right, divide, dark, half, thaw, hair, rim, late, otter;
        floorOf(main, 0, 3180, 5780);
        finder.find({"Meltwater", false, 60, 3060, 5860, -1, -1, centre(0, 3060), centre(0, 5860), 0, 0.15, 62, 0.037, main});
        const int melt = finder.trail("Meltwater");
        floorOf(left, 1, 3180, 4700);
        finder.find({"Undertow", false, 34, 3050, 4800, -1, melt, centre(1, 3110), 0, 0, 0.15, 50, 0.048, left});
        floorOf(right, 2, 3160, 4190);
        finder.find({"Cold Shoulder", false, 26, 3060, 4300, -1, melt, centre(2, 3100), 0, 0, 0.15, 44, 0.050, right});
        ribOf(divide, 1, 6, 3300, 3560);
        ribOf(divide, 4, 0, 3640, 4040);
        ribOf(divide, 1, 0, 4120, 4240);
        finder.find({"The Divide", false, 18, 3060, 4900, -1, melt, centre(1, 3200) + 170, 0, 0, 0.15, 52, 0.040, divide});
        dark = {{3400, 1425}, {3650, 1370}};
        floorOf(dark, 9, 3900, 4960);
        finder.find({"Fir Dark", false, 22, 3060, 5080, -1, melt, 1430, 0, 0, 0.15, 42, 0.060, dark});
        half = {{3500, centre(5, 3930) - 210}, {3840, centre(5, 3930) - 20}};
        floorOf(half, 5, 3940, 4460);
        finder.find({"Half Light", false, 10, 3200, 4560, home, finder.trail("Undertow"), 0, 0, 0, 0.15, 38, 0.058, half});
        thaw = {{4340, centre(12, 4720) - 230}, {4640, centre(12, 4720) - 20}};
        floorOf(thaw, 12, 4740, 5290);
        finder.find({"Slow Thaw", false, 14, 3980, 5400, home, melt, 0, 0, 0, 0.14, 50, 0.050, thaw});
        ribOf(hair, 0, 8, 3400, 3880);
        ribOf(hair, 0, 2, 3960, 4180);
        finder.find({"Split Hair", false, 9, 3080, 4310, -1, melt, centre(0, 3080) + 190, 0, 0, 0.15, 40, 0.055, hair});
        rim = {{3500, 165}, {4000, 185}, {4480, 250}, {4800, 300}, {5070, centre(18, 5130) - 20}};
        floorOf(rim, 18, 5160, 5650);
        finder.find({"Rim Walk", false, 40, 3130, 5860, home, melt, 0, 0, 0, 0.15, 60, 0.031, rim});
        late = {{4100, 1405}, {4400, 1370}, {4880, centre(15, 4960) + 15}};
        floorOf(late, 15, 4980, 5330);
        floorOf(late, 14, 5410, 5560);
        finder.find({"Late Snow", false, 20, 3640, 5660, finder.trail("Fir Dark"), melt, 0, 0, 0, 0.15, 64, 0.038, late});
        otter = {{4080, centre(10, 4110) + 10}};
        floorOf(otter, 10, 4140, 4620);
        finder.find({"Otter Slide", false, 12, 3790, 4760, finder.trail("Late Snow"), finder.trail("Fir Dark"), 0, 0, 0, 0.15, 37, 0.062, otter});
    }

    // Beside a line where it passes x.
    template <class Maker> static typename Maker::Spot by(const Maker& m, const char* line, double x, double right) {
        for (const auto& t : m.m_.trails) if (t.name == line) {
            size_t i = 0;
            while (i + 1 < t.points.size() && t.points[i].x < x) ++i;
            return m.beside(line, double(i) / double(t.points.size()), right);
        }
        return {};
    }
    template <class Maker> void places(Maker& m) const {
        trestle(m); bridge(m); handCable(m); mill(m); behindTheIce(m); logjam(m); kettle(m); crease(m); swing(m); highWater(m); prow(m);
    }
    template <class Maker> static void lane(Maker& m, const typename Maker::Spot& s, int from, int to, double r) { for (int i = from; i <= to; ++i) m.open(m.shift(s, i * 5, 0), r); }

    // A timber railway used to cross the ravine. The middle of it went in some flood, and the line goes through there.
    template <class Maker> void trestle(Maker& m) const {
        const auto s = by(m, "Undertow", 4310, 0);
        if (!s.good) return;
        m.put(Thing::Kind(Trestle), s);
        for (double v : {-18.0, -12.0, -6.5, 7.5, 12.0, 18.0}) for (double u : {-1.4, 1.4}) { const auto q = m.shift(s, u, v); m.block(q, 0.3, 0.3, m.m_.bare(s.x, s.y) + 8); }
        for (int i = -4; i <= 4; ++i) { m.open(m.shift(s, 0, i * 6.0), 6); m.open(m.shift(s, -9, i * 4.0), 5); }
        m.found("The Gap in the Trestle", s, 14, Place::Oddity, 0.9, 6, 14);
    }
    // One arch of stone, for the packhorses, over a brook that has cut its way down to the next gully.
    template <class Maker> void bridge(Maker& m) const {
        const auto s = m.downhill(by(m, "Rim Walk", 4660, 15));
        if (!s.good) return;
        const auto a = m.shift(s, -8.5, 0), b = m.shift(s, 8.5, 0);
        const double z0 = m.m_.bare(a.x, a.y) + 0.03, z1 = m.m_.bare(b.x, b.y) + 0.03, slope = (z1 - z0) / 17;
        decltype(m.path("", 0, 0, 0)) brook;
        for (int i = -16; i <= 46; ++i) { const auto q = m.shift(s, 0.68 * i, 0.73 * i + 1.5 * std::sin(i / 6.0)); brook.push_back({q.x, q.y}); }
        const double n = double(brook.size());
        m.channel(brook, 6, [&](double off, double i, double floor, double z) {
            const double deep = 3.4 * grow::ease(i / 9) * grow::ease((n - 1 - i) / 30);
            return z + (floor - deep - z) * (1 - grow::ease((off - 1.3) / 3.4)) * grow::ease(i / 4) * grow::ease((n - 1 - i) / 8);
        }, [&](double off, double i) { return grow::ease((1.8 - off) / 0.7) * grow::ease(i / 8) * grow::ease((n - 1 - i) / 14); });
        m.m_.things.push_back({Thing::Kind(Arch), s.x, s.y, (z0 + z1) / 2, std::atan2(s.fy, s.fx), 1, std::atan(slope)});
        m.block(s, 8.5, 1.5, (z0 + z1) / 2, slope, surfaces::groomed);
        lane(m, s, -5, 5, 5);
        for (int i = 0; i < int(n); i += 5) m.open({brook[size_t(i)].x, brook[size_t(i)].y, 1, 0, true}, 4.5);
        m.found("The Packhorse Bridge", s, 13, Place::Oddity, 0.8, 0.5, 8);
    }
    // You sat in the basket and pulled yourself over the water. It has stopped halfway.
    template <class Maker> void handCable(Maker& m) const {
        const auto s = by(m, "Meltwater", 3930, 0);
        if (!s.good) return;
        const auto l = m.shift(s, 0, -23), r = m.shift(s, 0, 23);
        const double top = std::max(m.m_.bare(l.x, l.y), m.m_.bare(r.x, r.y)) + 3.3, yaw = std::atan2(s.fy, s.fx);
        m.m_.things.push_back({Thing::Kind(Basket), s.x, s.y, top, yaw, 1, 0});
        for (const auto& q : {l, r}) {
            m.m_.things.push_back({Thing::Kind(Frame), q.x, q.y, top, yaw, 1, 0});
            m.block(q, 1.3, 0.3, top);
            m.open(q, 6);
        }
        for (int i = -4; i <= 4; ++i) m.open(m.shift(s, 0, i * 5.0), 6);
        m.found("The Hand Cable", s, 14, Place::View, 0.8, 7, 8);
    }
    // The mill is gone and its wheel stands frozen in the race. The race still runs, in its way.
    template <class Maker> void mill(Maker& m) const {
        const auto s = by(m, "Undertow", 3700, 14);
        if (!s.good) return;
        const auto w = m.shift(s, 4, 3.6);
        m.cut(w, 9, [&, z0 = m.m_.bare(w.x, w.y)](double u, double v, double z) { return z + (z0 - 0.17 * u - z) * grow::ease((5 - std::fabs(v)) / 3) * grow::ease((8 - std::fabs(u)) / 4); });
        decltype(m.path("", 0, 0, 0)) race;
        for (int i = -34; i <= 34; ++i) { const auto q = m.shift(s, i, 0); race.push_back({q.x, q.y}); }
        m.channel(race, 4.5, [](double off, double i, double floor, double z) {
            return z + (floor - 1.0 - z) * (1 - grow::ease((off - 1.5) / 2.2)) * grow::ease(i / 14) * grow::ease((68 - i) / 14);
        }, [](double off, double i) { return 0.75 * grow::ease((1.6 - off) / 0.8) * grow::ease(i / 14) * grow::ease((68 - i) / 14); });
        m.put(Thing::Kind(Wheel), w);
        m.block(w, 2.7, 0.9, m.m_.bare(w.x, w.y) + 4.6);
        lane(m, s, -8, 8, 4.5);
        m.open(w, 8);
        m.found("The Mill Wheel", s, 12, Place::Oddity, 0.8, 2, 4);
    }
    // Water ran over a brow of rock and froze as a curtain. There is room to ride between the two.
    template <class Maker> void behindTheIce(Maker& m) const {
        const auto s = by(m, "Meltwater", 4170, -17);
        if (!s.good) return;
        const auto a = m.shift(s, -8, 0), b = m.shift(s, 8, 0);
        const double z0 = m.m_.bare(s.x, s.y), slope = (m.m_.bare(b.x, b.y) - m.m_.bare(a.x, a.y)) / 16;
        m.cut(s, 26, [&](double u, double v, double z) { return z + (z0 + slope * u - z) * grow::ease((v < 0 ? 6 + v : 7 - v) / 3.4) * grow::ease((22 - std::fabs(u)) / 11); },
            [](double u, double v) { return 0.5 * grow::ease((2.4 - std::fabs(v)) / 1.5) * grow::ease((11 - std::fabs(u)) / 4); });
        m.m_.things.push_back({Thing::Kind(IceWall), s.x, s.y, z0, std::atan2(s.fy, s.fx), 1, std::atan(slope)});
        m.block(m.shift(s, 0, -4.7), 7.6, 2.1, z0 + 7, slope);
        m.block(m.shift(s, 0, 2.6), 6.6, 0.4, z0 + 5, slope);
        lane(m, s, -5, 5, 5.5);
        m.open(m.shift(s, 0, -4), 9);
        m.open(m.shift(s, 0, 8), 9);
        m.found("Behind the Ice", s, 13, Place::Ice, 1, 3, 9);
    }
    // Everything one spring brought down. Snow has drifted up behind it, and there is a drop off the front.
    template <class Maker> void logjam(Maker& m) const {
        const auto s = by(m, "Meltwater", 5735, 10.5);
        if (!s.good) return;
        const double z0 = m.m_.bare(s.x, s.y), top = z0 + 1.35;
        m.cut(s, 24, [&](double u, double v, double z) { if (u > 1.6) return z + (z0 + 0.35 - 0.24 * u - z) * grow::ease((8 - std::fabs(v)) / 3) * grow::ease((20 - u) / 14);  // level, or the trunks would hang in the air on one side
            return z + (top - 0.02 - 0.03 * u - z) * grow::ease((6.5 - std::fabs(v)) / 3) * grow::ease((u + 20) / 17); });
        m.put(Thing::Kind(Jam), s);
        m.block(m.shift(s, 2.1, 0), 1.0, 4.6, top - 0.06, -0.03, surfaces::groomed);
        lane(m, s, -6, 7, 8);
        m.found("The Logjam", s, 14, Place::Oddity, 0.8, 1, 7);
    }
    // Stones going round and round in the water wore a bowl into the bed. One of them is still in it.
    template <class Maker> void kettle(Maker& m) const {
        const auto s = m.downhill(by(m, "Cold Shoulder", 3560, 21));
        if (!s.good) return;
        m.cut(s, 19, [&](double u, double v, double z) {
            const double r = std::hypot(u, v);
            return z - 2.7 * (1 - grow::ease(r / 9.5)) + 0.5 * grow::ease((r - 6) / 4) * grow::ease((16 - r) / 6);
        }, [](double u, double v) { return 0.9 * grow::ease((3.2 - std::hypot(u, v)) / 0.8); });
        m.put(Thing::RockLow, m.shift(s, 1.2, 4.6), 0.6, 1.0, 0.1);
        m.block(m.shift(s, 1.2, 4.6), 0.8, 0.8, m.m_.bare(m.shift(s, 1.2, 4.6).x, m.shift(s, 1.2, 4.6).y) + 0.8);
        m.open(s, 15);
        m.found("The Kettle", s, 13, Place::Ice, 0.7, 0, 9);
    }
    // A crack the water found and followed: a board wide at the bottom, and over your head.
    template <class Maker> void crease(Maker& m) const {
        const auto s = m.downhill(by(m, "Slow Thaw", 4440, -13));
        if (!s.good) return;
        decltype(m.path("", 0, 0, 0)) way;
        for (int i = -10; i <= 62; ++i) { const auto q = m.shift(s, i, 1.6 * std::sin(i / 9.5)); way.push_back({q.x, q.y}); }
        m.channel(way, 6.5, [](double off, double i, double floor, double z) {
            const double in = grow::ease(i / 18) * grow::ease((72 - i) / 18), wall = std::max(0.0, off - 1.2);
            return z + (floor - 3.0 + 1.0 * wall * wall - z) * in * (1 - grow::ease((off - 2.7) / 0.9));
        }, [](double off, double i) { return 0.4 * grow::ease((1.4 - off) / 0.6) * grow::ease((i - 12) / 10) * grow::ease((60 - i) / 10); });
        for (int i = 0; i < 9; ++i) {
            const size_t k = size_t(12 + i * 6);
            const double side = i % 2 ? 1 : -1, big = 1.0 + 0.9 * grow::chance(i, 3, 145);
            typename Maker::Spot q{way[k].x, way[k].y, s.fx, s.fy, true};
            const auto at = m.shift(q, 0, side * (3.6 + 0.9 * big));
            m.boulder(at, i * 1.7, big);
            m.open(at, 3.5);
        }
        for (size_t k = 0; k < way.size(); k += 5) m.open({way[k].x, way[k].y, 1, 0, true}, 5.5);
        m.found("The Crease", m.shift(s, 24, 0), 12, Place::Gully, 0.8, 0, 10);
    }
    // The floor of the ravine as a pipe, long enough to go from wall to wall eight times.
    template <class Maker> void swing(Maker& m) const {
        decltype(m.path("", 0, 0, 0)) p;
        for (const auto& t : m.m_.trails) if (t.name == "Meltwater") {
            double n0 = 0, n1 = 0;
            for (const auto& q : t.points) { if (q.x < 5045) n0 += 1; if (q.x < 5235) n1 += 1; }
            p = m.path("Meltwater", n0 / double(t.points.size()), n1 / double(t.points.size()), 0);
        }
        if (p.size() < 60) return;
        const double n = double(p.size());
        m.channel(p, 19, [&](double off, double i, double floor, double z) {
            const double wall = std::max(0.0, off - 3), up = wall < 9 ? 5.4 * (wall / 9) * (wall / 9) : 5.4 - 0.3 * grow::ease((wall - 9) / 4);
            return z + (floor - 2.0 + up - z) * grow::ease(i / 26) * grow::ease((n - 1 - i) / 26) * grow::ease((19 - off) / 6);
        }, [](double, double) { return 0.0; });
        for (size_t i = 0; i < p.size(); i += 6) m.open({p[i].x, p[i].y, 1, 0, true}, 13);
        m.found("The Long Swing", {p[p.size() / 3].x, p[p.size() / 3].y, 1, 0, true}, 13, Place::Gully, 0.9, 0.5, 14);
    }
    // A whole tree, roots and all, laid in the fork of another by water that is hard to believe in now.
    template <class Maker> void highWater(Maker& m) const {
        const auto s = by(m, "Late Snow", 5250, -5.5);
        if (!s.good) return;
        m.put(Thing::Kind(Snag), s);
        m.block(s, 0.45, 0.45, m.m_.bare(s.x, s.y) + 7);
        m.open(s, 6);
        m.open(m.shift(s, 0, 6), 6);
        m.open(m.shift(s, -8, 3), 6);
        m.found("High Water", s, 11, Place::Trees, 0.7, 4, 5);
    }
    // Bare rock at the edge of the rib, like the front of a ship over the ravine.
    template <class Maker> void prow(Maker& m) const {
        const auto s = by(m, "The Divide", 4060, -12);
        if (!s.good) return;
        const auto a = m.shift(s, -20, 0);
        const double z0 = m.m_.bare(s.x, s.y), up = m.m_.bare(a.x, a.y);
        m.cut(s, 28, [&](double u, double v, double z) {
            const double t = (u + 20) / 20;
            if (u > 1.0) return z;
            return z + (up + (z0 + 1.7 - up) * t - z) * grow::ease((5.5 - 1.6 * std::max(0.0, t) - std::fabs(v)) / 2.4) * grow::ease((u + 20) / 8) * (1 - grow::ease(u / 0.9));
        });
        for (double side : {-1.0, 1.0}) for (int i = 0; i < 3; ++i) m.boulder(m.shift(s, -0.6 - 3.1 * i, side * (4.4 + 0.7 * i)), side * (0.5 + i), 1.5 - 0.2 * i);
        lane(m, s, -5, 8, 7);
        m.found("The Prow", s, 12, Place::Rocks, 0.8, 1, 7);
    }

    template <class Scene, class Shape> static void things(Shape* all) {
        const auto luck = [](int a, int b) { return grow::chance(a, b, 146); };
        // The rails ran across the hill, along y, 8 m up. Its middle bay is gone.
        Shape& t = all[Trestle];
        for (double v : {-18.0, -12.0, -6.5, 7.5, 12.0, 18.0}) {
            for (double u : {-1.0, 1.0}) Scene::bar(t, {1.55 * u, v, -1.2}, {0.95 * u, v, 7.7}, 0.19, 0.15, 0.07, 6);
            for (int i = 0; i < 3; ++i) {
                const double z = 0.5 + 2.4 * i, w = 1.42 - 0.17 * i;
                Scene::bar(t, {-w, v, z}, {w - 0.15, v, z + 2.3}, 0.06, 0.06, 0.10);
                Scene::bar(t, {w, v, z}, {-w + 0.15, v, z + 2.3}, 0.06, 0.06, 0.10);
            }
            Scene::bar(t, {-1.6, v, 7.75}, {1.6, v, 7.75}, 0.17, 0.17, 0.08);
        }
        for (double side : {-1.0, 1.0}) {
            const double end = side < 0 ? 5.0 : 6.2;
            for (double u : {-0.8, 0.8}) Scene::bar(t, {u, 28 * side, 8.0}, {u, (end - 0.5 * u) * side, 8.0 - 0.15 * (u > 0)}, 0.14, 0.13, 0.07);
            for (int i = 0; i < 26; ++i) {
                const double v = side * (end + 0.3 + i * 0.86), tip = i < 2 ? 0.25 : 0.03;
                if (luck(i, side < 0 ? 1 : 2) < 0.12) continue;  // a few sleepers are missing
                Scene::box(t, {-1.35 + 0.2 * luck(i, 3), v - 0.13, 8.12 - tip}, {1.2 + 0.25 * luck(i, 4), v + 0.13, 8.26}, 0.08, i % 4 ? 0.8 : 0.3);
            }
            for (double u : {-0.62, 0.62}) Scene::bar(t, {u, 28 * side, 8.32}, {u, (end + 0.4) * side, 8.32}, 0.035, 0.035, 0.04);
            Scene::bar(t, {0.62, (end + 0.4) * side, 8.32}, {0.8, (end - 1.6) * side, 7.6}, 0.035, 0.035, 0.04);  // a rail bent down where it broke
            Scene::bar(t, {-0.8, (end + 0.1) * side, 8.0}, {-0.9, (end - 0.5) * side, 5.9}, 0.12, 0.07, 0.07);
        }

        // A dam of trunks, the downhill side of it. Its top is level with the drift behind.
        Shape& j = all[Jam];
        for (int i = 0; i < 20; ++i) {
            const double z = -0.95 + 0.31 * (i % 7) + 0.08 * luck(i, 5), y = -4.2 + 8.4 * luck(i, 6), half = 2.4 + 2.4 * luck(i, 7), skew = 0.9 * (luck(i, 8) - 0.5), x = 2.55 - 0.12 * (i % 7) + 0.3 * luck(i, 9), thick = 0.16 + 0.10 * luck(i, 10);
            const Vec3 a{x - skew, y - half, z - 0.25 * skew}, b{x + skew, y + half, z + 0.25 * skew};
            Scene::bar(j, a, b, thick, thick * 0.75, 0.05 + 0.08 * luck(i, 11), 6);
            if (i % 7 > 4) Scene::bar(j, a + Vec3{0.02, 0.2, thick}, b + Vec3{0.02, -0.2, thick * 0.8}, thick * 0.55, thick * 0.4, 0.8, 4);
        }
        for (int i = 0; i < 6; ++i) Scene::bar(j, {1.4, -3.8 + 1.5 * i, 0.3}, {3.3 + 0.9 * luck(i, 12), -4.2 + 1.7 * i, 0.5 + 0.8 * luck(i, 13)}, 0.15, 0.09, 0.07, 6);  // some point down the stream
        for (double y : {-5.3, 5.0}) for (int k = 0; k < 9; ++k) {  // torn roots at both ends
            const double a = k * 0.7;
            Scene::bar(j, {2.0, y, 0.75}, {2.1 + 0.25 * luck(k, 14), y + 0.85 * std::cos(a), 0.75 + 0.85 * std::sin(a)}, 0.11, 0.025, 0.05, 4);
        }

        // A brow of rock along x with a hollow under it, and the frozen water that closes the hollow in.
        Shape& ice = all[IceWall];
        const auto rock = [&](const Vec3& at, const Vec3& half, int seed, double snow) {
            std::vector<typename Scene::Cut> cuts;
            for (int i = 0; i < 6; ++i) { const double a = i * 1.047 + 0.5 * luck(i, seed), up = 0.35 * (luck(i, seed + 1) - 0.5); cuts.push_back({{std::cos(a) * std::cos(up), std::sin(a) * std::cos(up), std::sin(up)}, 0.8 + 0.18 * luck(i, seed + 2)}); }
            cuts.push_back({{0.12, 0.1, 0.99}, 0.86});
            cuts.push_back({{0, 0, -1}, 0.9});
            Scene::stone(ice, at, half, cuts, seed, 14, 9, snow);
        };
        for (int i = 0; i < 3; ++i) {
            const double x = -5.1 + 5.1 * i;
            rock({x, -5.3, 2.4}, {3.6, 3.0, 4.6}, 20 + i, 0.1);
            rock({x + 0.6 - 0.5 * i, -1.6, 6.3 + 0.3 * (i % 2)}, {3.5, 4.6, 1.15}, 30 + i, 0.35);
        }
        for (int i = 0; i < 30; ++i) {
            const double x = -6.5 + 13.0 * i / 29, y = 2.55 + 0.35 * std::sin(i * 1.9), thick = 0.14 + 0.20 * luck(i, 15), tone = 0.40 + 0.38 * luck(i, 16);
            const bool whole = i % 5 != 2;
            Scene::bar(ice, {x, y - 0.25, 6.1}, {x + 0.05, y, 2.6}, thick * 1.1, thick * 0.8, tone, 5);
            if (whole) Scene::bar(ice, {x + 0.05, y, 2.6}, {x, y + 0.05, -0.4}, thick * 0.8, thick * 1.5, tone + 0.05, 5);
            else Scene::bar(ice, {x + 0.05, y, 2.6}, {x + 0.05, y, 1.5}, thick * 0.8, 0.01, tone, 5);
        }
        for (int i = 0; i < 14; ++i) Scene::bar(ice, {-6.3 + 12.6 * luck(i, 17), 1.2 + 1.2 * luck(i, 18), 5.7}, {-6.3 + 12.6 * luck(i, 17), 1.2 + 1.2 * luck(i, 18), 5.0 - 1.0 * luck(i, 19)}, 0.09, 0.006, 0.7, 4);

        // It turned about y. Buckets round the rim, snow and icicles on it since.
        Shape& w = all[Wheel];
        const int spokes = 12;
        const double hub = 2.0, big = 2.6;
        const auto rim = [&](int i, double r, double y) { const double a = (i + 0.3) * 6.2831853 / spokes; return Vec3{r * std::sin(a), y, hub + r * std::cos(a)}; };
        for (int i = 0; i < spokes; ++i) {
            for (double y : {-0.55, 0.55}) {
                Scene::bar(w, rim(i, big, y), rim(i + 1, big, y), 0.09, 0.09, 0.07);
                Scene::bar(w, rim(i, big - 0.5, y), rim(i + 1, big - 0.5, y), 0.06, 0.06, 0.07);
                if (i % 2 == 0) Scene::bar(w, rim(i, 0.15, y), rim(i, big, y), 0.08, 0.07, 0.09);
            }
            const Vec3 a = rim(i, big - 0.5, -0.55), b = rim(i, big - 0.5, 0.55), c = rim(i, big + 0.12, 0.55) + Vec3{0.12, 0, 0}, d = rim(i, big + 0.12, -0.55) + Vec3{0.12, 0, 0};
            Scene::slab(w, a, b, c, d, 0.14, 0.09);
            if (a.z > hub + 0.3) Scene::bar(w, rim(i, big + 0.13, -0.5), rim(i + 1, big + 0.13, -0.5) * 0.35 + rim(i, big + 0.13, 0.5) * 0.65, 0.12, 0.12, 0.82);
            for (int k = 0; k < 3; ++k) { const Vec3 p = d * (0.2 + 0.3 * k) + c * (0.8 - 0.3 * k); Scene::bar(w, p, p - Vec3{0, 0, 0.35 + 0.8 * luck(i, 20 + k)}, 0.05, 0.005, 0.72, 4); }
        }
        Scene::bar(w, {0, -1.5, hub}, {0, 1.5, hub}, 0.17, 0.17, 0.06, 8);
        for (double y : {-1.15, 1.15}) {  // the piers that carry it
            Scene::bar(w, {-0.9, y, -0.8}, {-0.1, y, hub}, 0.16, 0.13, 0.08);
            Scene::bar(w, {0.9, y, -0.8}, {0.1, y, hub}, 0.16, 0.13, 0.08);
            Scene::ball(w, {0, y, hub + 0.2}, 0.3, 0.16, 0.8);
        }
        Scene::box(w, {-6.2, -0.42, 4.75}, {-0.5, 0.42, 4.85}, 0.10, 0.8);  // the flume that fed it, from the hill behind
        for (double y : {-0.45, 0.45}) Scene::bar(w, {-6.2, y, 4.95}, {-0.5, y, 4.95}, 0.09, 0.09, 0.08);
        for (double x : {-5.8, -3.2}) for (double y : {-0.4, 0.4}) Scene::bar(w, {x, y * 1.6, -0.6}, {x, y, 4.8}, 0.10, 0.09, 0.08);

        // Two legs either way with a beam across, their top at the origin, where the cable is.
        Shape& f = all[Frame];
        for (double x : {-1.0, 1.0}) { Scene::bar(f, {1.35 * x, 0, -9}, {0.28 * x, 0, 0.1}, 0.17, 0.13, 0.08, 6); Scene::bar(f, {1.0 * x, 0.02, -2.6}, {-0.55 * x, 0.02, -1.3}, 0.07, 0.07, 0.09); }
        Scene::bar(f, {-0.75, 0, 0.12}, {0.75, 0, 0.12}, 0.14, 0.14, 0.07);
        Scene::cap(f, -0.8, 0.8, -0.17, 0.17, 0.32, 0.32, 0.14);
        Scene::bar(f, {-0.06, 0, -0.05}, {0.06, 0, -0.05}, 0.26, 0.26, 0.04, 9);

        Shape& c = all[Basket];
        const auto hang = [](double y) { return -1.5 * (1 - y * y / 529); };
        for (int i = 0; i < 16; ++i) { const double y = -23 + 46.0 * i / 16, q = y + 46.0 / 16; Scene::bar(c, {0, y, hang(y)}, {0, q, hang(q)}, 0.03, 0.03, 0.06, 3); Scene::bar(c, {0.14, y, hang(y) - 0.35 - 0.2 * std::sin(i * 0.2)}, {0.14, q, hang(q) - 0.35 - 0.2 * std::sin((i + 1) * 0.2)}, 0.018, 0.018, 0.12, 3); }
        const double by0 = 2.2, z1 = hang(by0 + 0.8), low = z1 - 2.7;
        for (double y : {0.0, 1.6}) {
            Scene::bar(c, {-0.04, by0 + y, z1 + 0.05}, {0.04, by0 + y, z1 + 0.05}, 0.16, 0.16, 0.04, 8);
            for (double x : {-0.5, 0.5}) Scene::bar(c, {0, by0 + y, z1}, {x, by0 + y, low + 0.75}, 0.03, 0.03, 0.07);
        }
        Scene::box(c, {-0.55, by0 - 0.15, low}, {0.55, by0 + 1.75, low + 0.1}, 0.07, 0.8);
        for (int k = 0; k < 3; ++k) {
            const double z = low + 0.12 + 0.24 * k;
            for (double x : {-0.55, 0.55}) Scene::box(c, {x - 0.03, by0 - 0.15, z}, {x + 0.03, by0 + 1.75, z + 0.18}, 0.09 + 0.03 * k, 0.7);
            for (double y : {-0.15, 1.75}) Scene::box(c, {-0.55, by0 + y - 0.03, z}, {0.55, by0 + y + 0.03, z + 0.18}, 0.12 - 0.02 * k, 0.7);
        }
        for (int k = 0; k < 6; ++k) Scene::bar(c, {-0.5 + 0.2 * k, by0 - 0.1 + 0.3 * k, low}, {-0.5 + 0.2 * k, by0 - 0.1 + 0.3 * k, low - 0.25 - 0.3 * luck(k, 23)}, 0.03, 0.004, 0.7, 4);

        // The dead one stands. The other lies in its fork, 4 m up, along y, its roots out over the line.
        Shape& n = all[Snag];
        Scene::bar(n, {0, 0, -0.5}, {0.05, 0, 3.6}, 0.46, 0.34, 0.06, 8);
        Scene::bar(n, {0.05, 0, 3.5}, {-0.55, 0.1, 5.4}, 0.30, 0.20, 0.06, 7);
        Scene::bar(n, {-0.55, 0.1, 5.4}, {-0.4, 0.2, 7.6}, 0.20, 0.04, 0.06, 6);
        Scene::bar(n, {0.05, 0, 3.5}, {0.75, -0.1, 5.1}, 0.27, 0.12, 0.07, 7);
        Scene::bar(n, {0.75, -0.1, 5.1}, {0.95, -0.3, 6.2}, 0.12, 0.03, 0.07, 5);
        for (int i = 0; i < 5; ++i) { const double a = 2.4 * i + 1; Scene::bar(n, {0, 0, 1.3 + 0.5 * i}, {1.0 * std::cos(a), 1.0 * std::sin(a), 1.5 + 0.55 * i}, 0.06, 0.012, 0.06, 4); }
        const Vec3 tip{0.0, -4.6, 5.3}, butt{0.15, 5.9, 4.1};
        Scene::bar(n, butt, tip, 0.36, 0.08, 0.09, 8);
        Scene::bar(n, butt + Vec3{0, -0.3, 0.26}, tip + Vec3{0, 0.6, 0.06}, 0.20, 0.05, 0.82, 5);
        for (int i = 0; i < 6; ++i) { const double u = 0.45 + 0.09 * i; const Vec3 p = butt + (tip - butt) * u; Scene::bar(n, p, p + Vec3{i % 2 ? 0.9 : -0.9, -0.5, -0.5 + 0.25 * i}, 0.05, 0.01, 0.06, 4); }
        for (int i = 0; i < 13; ++i) {
            const double a = i * 6.2831853 / 13, r = 0.95 + 0.55 * luck(i, 24);
            const Vec3 mid = butt + Vec3{0.6 * r * std::cos(a), 0.18, 0.6 * r * std::sin(a)};
            Scene::bar(n, butt, mid, 0.16, 0.08, 0.05, 5);
            Scene::bar(n, mid, butt + Vec3{r * std::cos(a + 0.25), 0.45 + 0.3 * luck(i, 25), r * std::sin(a + 0.25)}, 0.08, 0.012, 0.05, 4);
        }

        // The deck is at the origin, 17 m long, and the arch under it spans 8.
        Shape& b = all[Arch];
        const auto under = [](double x) { return std::fabs(x) < 4 ? -0.75 - 4.2 * (1 - std::sqrt(1 - x * x / 16.01)) : -4.95; };
        for (int i = 0; i < 24; ++i) {
            const double x0 = -8.5 + 17.0 * i / 24, x1 = x0 + 17.0 / 24, z0 = under(x0), z2 = under(x1);
            for (double y : {-1.45, 1.45}) {
                const Vec3 out{0, y, 0};
                if (std::fabs(x0) < 4.3 && std::fabs(x1) < 4.3) {  // the ring of the arch, stone by stone
                    Scene::quad(b, {x0, y * 1.03, z0}, {x1, y * 1.03, z2}, {x1, y * 1.03, z2 + 0.42}, {x0, y * 1.03, z0 + 0.42}, out, i % 2 ? 0.22 : 0.34);
                    Scene::quad(b, {x0, y, z0}, {x1, y, z2}, {x1, y, -0.05}, {x0, y, -0.05}, out, 0.12);
                    Scene::quad(b, {x0, -1.45, z0}, {x1, -1.45, z2}, {x1, 1.45, z2}, {x0, 1.45, z0}, {-x0 - x1, 0, -1}, 0.06);
                } else for (int k = 0; k < 6; ++k) Scene::quad(b, {x0, y, -0.05 - 0.75 * k}, {x1, y, -0.05 - 0.75 * k}, {x1, y, -0.75 - 0.75 * k}, {x0, y, -0.75 - 0.75 * k}, out, 0.10 + 0.16 * luck(i, 26 + k));
                if (i % 2 == 0) { Scene::box(b, {x0 + 0.04, y * 1.12 - 0.13, -0.35}, {x1 + 0.55, y * 1.12 + 0.13, 0.22 + 0.06 * luck(i, 33)}, 0.16 + 0.1 * luck(i, 34), 0.8); }
            }
            Scene::quad(b, {x0, -1.5, 0}, {x1, -1.5, 0}, {x1, 1.5, 0}, {x0, 1.5, 0}, {0, 0, 1}, 0.8);
        }
    }
};

}  // namespace board::areas
