// A forest that burnt long ago. One of the four areas in Areas.h: y from -3000 to -1500.
//
// Black trunks stand far apart on open snow. The fire ran up the hollows and jumped over some of the
// wet ground, so there are islands of old green firs, and at the lower end the young ones come back.
#pragma once

namespace board::areas {

struct Burn : Plain {
    enum { First = Thing::Own + 0 * ownThings, Chimney = First, Pumper, Silk, Beam, Heap, Row, Finder, Timber };  // its own kinds of thing, up to ownThings of them
    const char *name = "The Burn", *wayIn = "Cinder Way";

    // ---------- the ground ----------
    static double hump(double t) { return std::max(0.0, 1 - t * t) * std::max(0.0, 1 - t * t); }
    // The gully that the fire was drawn up. It swings from side to side.
    static double flue(double x) { return -2080 + 46 * std::sin((x - 3300) / 125); }
    static double flueDeep(double x) { return grow::ease((x - 3260) / 260) * (1 - grow::ease((x - 4650) / 560)); }
    // The edges of the two steep steps on the far left.
    static double edge(int i, double y) { return (i ? 4660 : 3790) + 70 * grow::noise(y / 170, 3.5 + i, 135); }
    static double chute(int i, int n) { return -26.7 - 34 * i - 106.8 * n; }  // the middle of a way down one of them, between two spurs
    static double wild(double y) { return grow::ease((-2290 - y) / 170); }

    double shape(double x, double y) const {
        const double w = y + 50 * grow::noise(x / 430, y / 430, 131);
        double z = 14 * grow::noise(x / 1050, w / 175, 132) + 5 * grow::noise(x / 430, w / 110, 133);  // long ribs and hollows
        z += 1.5 * grow::noise(x / 80, y / 190, 134) + 0.08 * grow::noise(x / 21, y / 21, 25);         // and rolls across them
        z += 8 * hump((x - 4170) / 480) * hump((y + 2290) / 170);  // gentler ground, where water stood and saved the trees
        if (const double deep = flueDeep(x); deep > 0) {  // its walls stand higher outside each bend
            const double off = y - flue(x), side = std::sin((x - 3300) / 125) * (off > 0 ? 1 : -1), away = std::fabs(off);
            z -= deep * 11 * (1 - grow::ease((away - 5) / 38));
            z += deep * 3.5 * std::max(0.0, side) * hump((away - 48) / 36);
        }
        if (const double far_ = wild(y); far_ > 0)
            for (int i = 0; i < 2; ++i) {  // a bench that eases off, then a headwall cut by short spurs
                const double a = x - edge(i, y);
                z += far_ * 12 * (grow::ease((a + 600) / 560) - grow::ease(a / 125));
                z += far_ * 2.6 * std::sin(y / 17 + 2 * i) * grow::ease(a / 40) * (1 - grow::ease((a - 80) / 130));
            }
        return z * (1 - 0.8 * grow::ease((x - 5780) / 160));
    }

    // ---------- the forest ----------
    // Where the firs outlived the fire, 0 to 1.
    static double island(double x, double y) {
        const double ragged = 0.35 * grow::noise(x / 60, y / 40, 136);
        const auto isle = [&](double cx, double cy, double rx, double ry) { return grow::ease((1.12 + ragged - std::hypot((x - cx) / rx, (y - cy) / ry)) / 0.3); };
        const double strewn = grow::ease((grow::noise(x / 180, y / 75, 137) + 0.4 * ragged - 0.42) / 0.14) * grow::ease((x - 3180) / 150);
        return std::max(strewn, std::max(isle(3860, -2310, 370, 80), isle(4440, -1630, 400, 85)));
    }
    static double regrown(double x, double y) { return grow::ease((x - 5060 - 200 * grow::noise(y / 210, 6.5, 138)) / 330); }
    static double breakAt(double x) { return -1650 - 0.18 * (x - 3500); }  // the strip that was cut to stop it
    // One great fir that the fire went round. It is a tree of the forest's own, so that it grows like the rest.
    static constexpr int oneI = 941, oneJ = -415;
    static bool one(double x, double y) { return int(std::floor(x / 4.6)) == oneI && int(std::floor(y / 4.6)) == oneJ; }
    static double oneX() { return (oneI + 0.12 + 0.76 * grow::chance(oneI, oneJ, 31)) * 4.6; }
    static double oneY() { return (oneJ + 0.12 + 0.76 * grow::chance(oneI, oneJ, 32)) * 4.6; }

    double forest(double x, double y) const {
        if (one(x, y)) return 1;
        if (std::hypot(x - oneX(), y - oneY()) < 30) return 0;
        if (x > 3420 && x < 4340 && std::fabs(y - breakAt(x)) < 13) return 0;
        double f = 0.13 + 0.17 * grow::noise(x / 140, y / 90, 41);  // one trunk every fifteen metres or so
        f += regrown(x, y) * (0.55 + 0.7 * grow::noise(x / 95, y / 70, 139) - f);
        return f + island(x, y) * (0.92 - f);
    }
    double beside(double x, double y) const { return 0.36 + 0.39 * std::max(island(x, y), std::max(0.0, std::min(1.0, regrown(x, y)))); }
    void tree(double x, double y, uint32_t luck, uint8_t& kind, float& size) const {
        const float any = float((luck >> 7) & 255) / 255.0f;
        const double chance = double((luck >> 15) & 255) / 256.0;
        if (one(x, y)) { kind = 0; size = 2.3f; return; }
        if (island(x, y) > 0.25 + 0.5 * chance) { if (kind > 2) kind = uint8_t(luck % 3); size = 0.95f + 0.5f * any; return; }
        if (regrown(x, y) > chance + 0.12) { kind = 3; size = 0.45f + 0.75f * any; return; }  // a few dead trunks still stand over them
        kind = 5;
        size = 0.65f + 0.75f * any * any + 0.2f * any;
    }

    // ---------- the lines ----------
    template <class Finder> void lines(Finder& f) const {
        const double cx = oneX(), cy = oneY();
        f.find({"Cinder Way", false, 50, 3060, 5900, -1, -1, -2080, -2010, 0, 0.15, 74, 0.034, {{3400, flue(3400)}, {3600, flue(3600)}, {3800, flue(3800)}, {4000, flue(4000)}, {4200, flue(4200)}, {4400, flue(4400)}, {4600, flue(4600)}, {4800, flue(4800)}}});
        f.find({"Long Ember", false, 40, 3070, 5350, -1, -1, -1890, -1840, 0, 0.15, 108, 0.019, {{3700, -1900}, {cx, cy + 17}}});
        f.find({"The Firebreak", false, 34, 3060, 5250, -1, -1, -1610, -1960, 0, 0.15, 100, 0.021, {{3500, breakAt(3500)}, {3700, breakAt(3700)}, {3900, breakAt(3900)}, {4100, breakAt(4100)}, {4300, breakAt(4300)}, {4700, -1830}}});
        f.find({"Skipped Over", false, 24, 3060, 4700, -1, -1, -2230, -2400, 0, 0.14, 44, 0.048, {{3550, -2300}, {4150, -2310}}});
        f.find({"Unburnt", false, 16, 3800, 5150, f.trail("The Firebreak"), -1, 0, -1720, 0, 0.14, 38, 0.056, {{4130, -1640}, {4750, -1640}}});
        f.find({"Backburn", false, 18, 3060, 5600, -1, -1, -2450, -2420, 0, 0.16, 84, 0.026, {{3840, chute(0, 23)}, {4710, chute(1, 23)}}});
        f.find({"Snag Line", false, 9, 3060, 5300, -1, -1, -2590, -2540, 0, 0.16, 76, 0.030, {{3840, chute(0, 24)}, {4710, chute(1, 24)}}});
        f.find({"Black Pickets", false, 22, 4150, 5900, f.trail("Skipped Over"), -1, 0, -2230, 0, 0.15, 52, 0.048, {{4560, -2235}, {4950, -2280}}});
        f.find({"Downwind", false, 14, 4250, 5930, f.trail("Backburn"), -1, 0, -1720, 0, 0.14, 62, 0.040, {{4900, -2170}, {5400, -1920}}});
        f.find({"Second Growth", false, 12, 4780, 5940, f.trail("Long Ember"), -1, 0, -1860, 0, 0.14, 42, 0.058});
        f.find({"Doghair", false, 7, 4950, 5930, f.trail("Backburn"), -1, 0, -2350, 0, 0.14, 36, 0.066, {{5400, -2500}}});
    }

    // ---------- the places ----------
    // Beside a line, at a distance down the mountain and not a share of the line.
    template <class Maker> static auto at(const Maker& m, const char* line, double x, double right) {
        for (const auto& t : m.m_.trails) {
            if (t.name != line) continue;
            size_t i = 0;
            while (i + 1 < t.points.size() && t.points[i].x < x) ++i;
            return m.beside(line, (double(i) + 0.5) / double(t.points.size()), right);
        }
        return m.beside(line, 0, right);
    }

    template <class Maker> void places(Maker& m) const {
        if (!at(m, "Doghair", 5000, 0).good) return;
        const auto z = [&](const auto& s) { return m.m_.bare(s.x, s.y); };
        const auto pitch = [&](const auto& s, double half) { return (z(m.shift(s, half, 0)) - z(m.shift(s, -half, 0))) / (2 * half); };

        // The gully itself, worn to a smooth floor. The line runs down it.
        {
            const auto s = at(m, "Cinder Way", 3820, 0);
            for (int i = -9; i <= 9; ++i) { const double x = 3820 + i * 22; auto q = s; q.x = x; q.y = flue(x); m.open(q, 17); }
            m.found("The Flue", s, 20, Place::Gully, 0.9, 1, 18);
        }

        // Low ridges laid slantwise across the cut strip to turn the meltwater, each held by a log. They ride as rollers.
        {
            auto s = at(m, "The Firebreak", 3900, 0);
            s.x = 3900; s.y = breakAt(3900); s.fx = 0.98418; s.fy = -0.17715;
            for (int i = -27; i <= 27; ++i) m.open(m.shift(s, i * 15, 0), 15);
            for (int i = -4; i <= 4; ++i) {
                const auto b = m.shift(s, i * 42, 0);
                m.cut(b, 21, [&](double u, double v, double h) {
                    const double t = u - 0.36 * v;
                    return h + 0.48 * grow::ease((t + 10) / 9) * (1 - grow::ease((t + 1) / 6.5)) * grow::ease((12 - std::fabs(v)) / 3);
                });
                auto log = m.shift(b, 0.9, 0);  // it points across, so that it can tilt with the hill
                const double turn = 1.570796 - std::atan(0.36), c = std::cos(turn), d = std::sin(turn);
                log.fx = b.fx * c - b.fy * d; log.fy = b.fy * c + b.fx * d;
                const double lower = z(m.shift(log, -8, 0)), upper = z(m.shift(log, 8, 0));
                m.m_.things.push_back({Thing::Kind(Timber), log.x, log.y, (lower + upper) / 2 - 0.06, std::atan2(log.fy, log.fx), 1, std::atan((upper - lower) / 16)});
            }
            m.found("Water Bars", s, 17, Place::Gully, 0.7, 0.5, 14);
        }

        // The wind has scooped the snow from round it and piled that up behind: a bank to swing round.
        {
            auto s = at(m, "Long Ember", oneX(), 0);
            s.x = oneX(); s.y = oneY();
            m.cut(s, 24, [](double u, double v, double h) {
                const double r = std::hypot(u, v), up = 0.65 - 0.35 * u / std::max(1.0, r);  // deepest on the side the wind comes from
                return h - 1.9 * up * hump((r - 5.5) / 5.5) + 1.7 * up * hump((r - 14) / 7.5);
            });
            for (int i = 0; i < 12; ++i) m.open(m.shift(s, 13 * std::cos(i * 0.5236), 13 * std::sin(i * 0.5236)), 8);
            m.found("The One It Missed", s, 19, Place::Trees, 0.9, 7, 8);
        }

        // A lip along the first headwall, blown out over it, with the steep to land on.
        {
            const auto s = m.downhill(at(m, "Backburn", 3800, 17));
            m.cut(s, 30, [](double u, double v, double h) {
                return h + 1.7 * grow::ease((u + 16) / 15) * (1 - grow::ease((u - 0.2) / 3.2)) * grow::ease((21 - std::fabs(v)) / 9);
            });
            for (int i = -3; i <= 4; ++i) m.open(m.shift(s, i * 9, 0), 15);
            m.found("The Sill", s, 14, Place::View, 0.7, 1, 14);
        }

        // Where somebody sat every summer and looked for smoke. The tower is gone, all but its feet, its table and its stool.
        {
            const auto s = m.downhill(at(m, "Backburn", 4632, -19));
            m.cut(s, 22, [&, level = z(s) + 1.2](double u, double v, double h) { return h + (level - 0.03 * u - h) * grow::ease((16 - std::hypot(u, v)) / 10); });
            m.put(Thing::Kind(Finder), s, 0, 1, 0.1);
            m.block(s, 0.42, 0.42, z(s) + 1.2);
            for (double u : {-2.6, 2.6}) for (double v : {-2.6, 2.6}) { const auto q = m.shift(s, u, v); m.block(q, 0.3, 0.3, z(s) + 0.7); }
            for (int i = 0; i <= 8; ++i) m.open(m.shift(s, i * 13, 0), 11 + 2.0 * i);
            m.found("The Firefinder", s, 13, Place::View, 0.9, 1, 4);
        }

        // Only the chimney of the house is left. The cellar in front of its hearth has filled with snow, in at one end and out at the other.
        {
            const auto s = m.downhill(at(m, "Black Pickets", 4560, 15));
            m.cut(s, 20, [](double u, double v, double h) { return h - 1.5 * grow::ease((u + 11) / 6) * (1 - grow::ease((u - 3) / 9)) * grow::ease((4.4 - std::fabs(v)) / 2.2); });
            auto c = m.shift(s, 0, 6.2);
            m.put(Thing::Kind(Chimney), c, 0, 1, 0.15);
            m.block(c, 1.0, 0.75, z(c) + 5);
            for (double u : {-4.6, 4.6}) m.block(m.shift(c, u, 0), 1.6, 0.35, z(m.shift(c, u, 0)) + 0.7);
            for (int i = -4; i <= 4; ++i) m.open(m.shift(s, i * 5, 1), 9);
            m.found("The Hearth", s, 13, Place::Hut, 0.9, 2.5, 5);
        }

        // Trunks that blew down in one night and lie as they fell. Snow has drifted over the heap from above.
        {
            const auto s = m.downhill(at(m, "Snag Line", 4230, 15));
            const double top = z(s) + 1.45, fall = pitch(s, 8);
            m.cut(s, 24, [&](double u, double v, double h) {
                const double to = top + 0.02 + 0.02 * u;
                return h + (to - h) * grow::ease((u + 19) / 16) * (1 - grow::ease((u - 1.2) / 1.6)) * grow::ease((5.2 - std::fabs(v)) / 2.6);
            });
            m.m_.things.push_back({Thing::Kind(Heap), s.x + 2.7 * s.fx, s.y + 2.7 * s.fy, top - 1.38 + fall * 1.6, std::atan2(s.fy, s.fx), 1, 0});
            m.block(m.shift(s, 1.6, 0), 1.5, 3.0, top, 0, surfaces::powder);
            for (int i = -4; i <= 6; ++i) m.open(m.shift(s, i * 5, 0), 7.5);
            m.found("Jackstraws", s, 12, Place::Gully, 0.8, 1, 6);
        }

        // The greatest of the dead trunks lies across a hollow, from bank to bank. The line goes under it.
        {
            const auto s = at(m, "Downwind", 5080, 0);
            m.cut(s, 38, [](double u, double v, double h) { return h - 2.5 * grow::ease((34 - std::fabs(u)) / 24) * (1 - grow::ease((std::fabs(v) - 3.5) / 6.5)); });
            const auto l = m.shift(s, 0, -11), r = m.shift(s, 0, 11);
            const double high = std::max(z(s) + 3.4, (z(l) + z(r)) / 2 + 0.5);
            m.m_.things.push_back({Thing::Kind(Beam), s.x, s.y, high, std::atan2(s.fy, s.fx), 1, 0});
            for (const auto& q : {l, r}) m.block(q, 0.7, 2.5, high + 0.5);
            for (int i = -5; i <= 5; ++i) m.open(m.shift(s, i * 7, 0), i ? 8 : 14);
            m.found("The Low Beam", s, 12, Place::Trees, 0.8, 3, 9);
        }

        // Straight rows, planted by hand the year after. They have barely grown, and the lanes between them are just wide enough.
        {
            const auto s = m.downhill(at(m, "Second Growth", 5480, 21));
            for (int k = 0; k < 3; ++k) for (int j = -2; j <= 3; ++j) {
                const auto q = m.shift(s, (k - 1) * 17, (j - 0.5) * 5.4);
                const double slope = pitch(q, 7);
                m.put(Thing::Kind(Row), q, 0, 1, 0.05, std::atan(slope));
                m.block(q, 6.6, 0.3, z(q) + 1.0, slope);
            }
            for (int i = -3; i <= 3; ++i) for (double v : {-9.0, 9.0}) m.open(m.shift(s, i * 11, v), 11);
            m.found("The Nursery", s, 16, Place::Trees, 0.7, 0.8, 14);
        }

        // Pulled as far up as the horses would go.
        {
            const auto s = at(m, "The Firebreak", 4390, 15);
            m.put(Thing::Kind(Pumper), s, 0.5, 1.15, 0.35, 0.08);
            auto body = s;
            const double a = std::atan2(s.fy, s.fx) + 0.5;
            body.fx = std::cos(a); body.fy = std::sin(a);
            m.block(body, 1.9, 0.8, z(s) + 1.3);
            m.open(s, 9);
            m.found("The Hand Pumper", s, 11, Place::Oddity, 0.7, 1, 3);
        }

        // Somebody jumped to the fire and came down in a tree. It has hung there since.
        {
            const auto s = at(m, "Skipped Over", 4420, -14);
            m.put(Thing::Kind(Silk), s, 0.4, 1, 0.1);
            m.block(s, 0.3, 0.3, z(s) + 7);
            m.open(s, 10);
            m.found("Silk", s, 13, Place::Oddity, 0.8, 5, 4);
        }
    }

    // ---------- what stands there ----------
    template <class Scene, class Shape> static void things(Shape* all) {
        const auto chance = [](int a, int b) { return grow::chance(a, b, 141); };

        // The hearth faces -y, toward the cellar. Field stone, broken off at the top, and what is left of a wall to each side.
        Shape& c = all[Chimney];
        const auto course = [&](double x0, double x1, double y0, double y1, double z0, double z1, int row) {  // one row of stones
            const int n = std::max(2, int((x1 - x0) / 0.42));
            for (int i = 0; i < n; ++i) {
                const double w = (x1 - x0) / n, j = 0.05 * chance(row, i), a = x0 + i * w + 0.015, b = x0 + (i + 1) * w - 0.015;
                Scene::box(c, {a, y0 - j, z0 + 0.01}, {b, y1 + j, z1 - 0.012}, 0.10 + 0.24 * chance(i, row + 20), 0.3);
            }
        };
        for (int k = -2; k < 18; ++k) {
            const double h = k * 0.29, half = k < 6 ? 1.0 : k < 9 ? 1.0 - 0.15 * (k - 5) : 0.52, back = k < 6 ? 0.7 : 0.6;
            if (k >= 0 && k < 4) { course(-half, -0.5, -0.7, back, h, h + 0.29, k); course(0.5, half, -0.7, back, h, h + 0.29, k + 40); Scene::box(c, {-0.5, 0.2, h}, {0.5, back, h + 0.29}, 0.02, 0.02); }
            else course(-half, k == 17 ? 0.1 : half, k < 6 ? -0.7 : -0.45, back, h, h + 0.29, k);
        }
        Scene::box(c, {-1.12, -0.86, 1.16}, {1.12, -0.62, 1.3}, 0.04, 0.1);  // the mantel, with somebody's kettle still on it
        Scene::cap(c, -1.1, 0.4, -0.88, -0.6, 1.37, 1.37, 0.08);
        Scene::ball(c, {0.75, -0.75, 1.42}, 0.13, 0.12, 0.05, 8);
        Scene::bar(c, {0.86, -0.75, 1.42}, {1.0, -0.75, 1.5}, 0.03, 0.02, 0.05, 4);
        Scene::cap(c, -0.55, 0.12, -0.5, 0.62, 5.33, 5.33, 0.2);
        for (int side : {-1, 1}) for (int k = 0; k < 4; ++k) {
            const double x0 = 1.0, x1 = 6.2 - 1.1 * k - chance(k, side + 5);
            const double h = -0.55 + k * 0.29;
            if (side > 0) course(x0, x1, -0.3, 0.3, h, h + 0.29, k + 60); else course(-x1, -x0, -0.3, 0.3, h, h + 0.29, k + 70);
            if (k == 3) Scene::cap(c, side > 0 ? x0 : -x1, side > 0 ? x1 : -x0, -0.34, 0.34, 0.74, 0.74, 0.14);
        }

        // A wagon with a tub, and the long rails that six people pushed up and down.
        Shape& p = all[Pumper];
        for (double x : {-1.25, 1.25}) for (double y : {-0.78, 0.78}) {
            const double r = x < 0 ? 0.72 : 0.56;
            const auto rim = [&](int i) { const double a = i * 6.2831853 / 14; return Vec3{x + r * std::cos(a), y, r + r * std::sin(a)}; };
            for (int i = 0; i < 14; ++i) Scene::bar(p, rim(i), rim(i + 1), 0.055, 0.055, 0.03, 4);
            for (int i = 0; i < 7; ++i) Scene::bar(p, {x, y, r}, rim(2 * i), 0.032, 0.026, 0.06, 3);
            Scene::bar(p, {x, y * 0.86, r}, {x, y * 1.12, r}, 0.11, 0.09, 0.04, 6);
        }
        for (double x : {-1.25, 1.25}) Scene::bar(p, {x, -0.8, x < 0 ? 0.72 : 0.56}, {x, 0.8, x < 0 ? 0.72 : 0.56}, 0.05, 0.05, 0.04, 4);
        Scene::box(p, {-1.75, -0.5, 0.86}, {1.6, 0.5, 0.98}, 0.05, 0.2);
        for (int i = 0; i < 7; ++i) for (double y : {-0.52, 0.52}) Scene::box(p, {-1.5 + 0.36 * i, y - 0.03, 0.98}, {-1.16 + 0.36 * i, y + 0.03, 1.5}, 0.08 + 0.16 * chance(i, 31), 0.2);
        for (double x : {-1.5, 1.0}) Scene::box(p, {x - 0.03, -0.5, 0.98}, {x + 0.03, 0.5, 1.5}, 0.14, 0.2);
        Scene::cap(p, -1.5, 1.02, -0.54, 0.54, 1.6, 1.6, 0.2);
        Scene::bar(p, {-0.25, 0, 1.4}, {-0.25, 0, 2.05}, 0.13, 0.10, 0.04, 7);
        Scene::ball(p, {-0.25, 0, 2.12}, 0.15, 0.16, 0.04, 8);
        Scene::bar(p, {-1.75, 0, 2.28}, {1.25, 0, 1.68}, 0.045, 0.045, 0.03, 4);  // the beam has stopped with one end up
        for (int i = 0; i < 2; ++i) { const double x = i ? 1.25 : -1.75, h = i ? 1.68 : 2.28; Scene::bar(p, {x, -1.15, h}, {x, 1.15, h}, 0.04, 0.04, 0.04, 5); Scene::bar(p, {x, -1.0, h + 0.05}, {x, 1.0, h + 0.05}, 0.035, 0.035, 0.8, 4); }
        Scene::bar(p, {1.5, 0, 0.9}, {3.6, 0.2, 0.42}, 0.05, 0.04, 0.05, 5);  // and its shaft lies in the snow
        Scene::bar(p, {3.55, -0.35, 0.44}, {3.6, 0.75, 0.42}, 0.035, 0.035, 0.05, 4);

        // A dead trunk with a parachute over it, dark gores and light ones, hanging down to one side.
        Shape& k = all[Silk];
        Scene::bar(k, {0, 0, -0.5}, {0.05, 0.05, 4}, 0.27, 0.18, 0.02, 7);
        Scene::bar(k, {0.05, 0.05, 4}, {0, 0, 8.6}, 0.18, 0.04, 0.02, 6);
        for (int i = 0; i < 7; ++i) { const double a = i * 2.4, h = 2 + 0.75 * i; Scene::bar(k, {0, 0, h}, {std::cos(a) * (1.1 - 0.1 * i), std::sin(a) * (1.1 - 0.1 * i), h + 0.15}, 0.05, 0.012, 0.03, 4); }
        constexpr int gores = 14, rows = 6;
        const auto cloth = [&](int i, int j) {
            const double a = (j % gores) * 6.2831853 / gores, t = double(i) / rows, fold = j % 2 ? 1.0 : 0.72;
            const double hang = 1.7 + 1.5 * std::max(0.0, std::cos(a - 0.6)) + 0.5 * chance(j % gores, 33), r = (0.12 + 1.75 * std::sin(1.45 * t)) * (1 - 0.25 * t * t) * fold;
            return Vec3{0.9 * t * t * std::cos(0.6) + r * std::cos(a), 0.9 * t * t * std::sin(0.6) + r * std::sin(a), 7.7 - 0.25 * t - hang * 1.35 * t * t};
        };
        for (int i = 0; i < rows; ++i) for (int j = 0; j < gores; ++j) Scene::slab(k, cloth(i, j), cloth(i, j + 1), cloth(i + 1, j + 1), cloth(i + 1, j), j % 4 < 2 ? 0.05 : 0.7, j % 4 < 2 ? 0.03 : 0.5);
        const Vec3 pack{1.5, 1.05, 1.55};
        for (int j = 0; j < gores; j += 2) Scene::bar(k, cloth(rows, j), pack, 0.014, 0.014, 0.05, 3);
        Scene::box(k, pack - Vec3{0.16, 0.22, 0.62}, pack, 0.05, 0.6);  // the harness, let go of
        for (double y : {-0.16, 0.16}) Scene::bar(k, pack + Vec3{0, y, -0.6}, pack + Vec3{0.08, y * 1.7, -1.15}, 0.03, 0.02, 0.05, 4);

        // 26 m of trunk along y, its middle at the origin, with the plate of roots it tore up.
        Shape& b = all[Beam];
        const Vec3 way[] = {{0, -13, 0.35}, {0.15, -5, 0.05}, {-0.1, 4, 0.0}, {0.2, 13, 0.3}};
        const double thick[] = {0.62, 0.54, 0.45, 0.32};
        for (int i = 0; i < 3; ++i) {
            Scene::bar(b, way[i], way[i + 1], thick[i], thick[i + 1], 0.02, 10);
            const Vec3 up0{0, 0, thick[i] * 0.72}, up1{0, 0, thick[i + 1] * 0.72};
            Scene::bar(b, way[i] + up0, way[i + 1] + up1, thick[i] * 0.62, thick[i + 1] * 0.62, 0.82, 7);  // the snow along the top
        }
        for (int i = 0; i < 9; ++i) { const double y = -8 + 2.3 * i, a = 0.6 + 2.2 * chance(i, 41) + (i % 2 ? 3.1416 : 0); Scene::bar(b, {0, y, 0.05}, {(0.9 + chance(i, 42)) * std::cos(a), y + 0.5, 0.1 + 1.2 * std::fabs(std::sin(a))}, 0.09, 0.02, 0.02, 4); }
        for (int i = 0; i < 13; ++i) {
            const double a = i * 0.4833, l = 1.5 + 0.9 * chance(i, 43);
            const Vec3 mid{0.6 * l * std::cos(a), -13.3, 0.35 + 0.6 * l * std::sin(a)}, tip{l * std::cos(a + 0.2), -13.6 - 0.6 * chance(i, 44), 0.35 + l * std::sin(a + 0.2)};
            Scene::bar(b, {0.3 * std::cos(a), -12.8, 0.35 + 0.3 * std::sin(a)}, mid, 0.26, 0.13, 0.04, 5);
            Scene::bar(b, mid, tip, 0.13, 0.03, 0.04, 4);
        }
        Scene::ball(b, {0, -13.15, 0.35}, 1.0, 1.0, 0.07, 9);

        // Fallen trunks across one another, seen from below the drift. Their middle is 1.4 m high.
        Shape& h = all[Heap];
        for (int i = 0; i < 13; ++i) {
            const double turn = 1.5708 + (i % 3 ? 1.1 : 2.3) * (chance(i, 51) - 0.5), len = 4.2 + 2.6 * chance(i, 52), high = 0.12 + 0.092 * i, lean = 0.22 * (chance(i, 53) - 0.5), r = 0.15 + 0.09 * chance(i, 54);
            const Vec3 half{len * std::cos(turn), len * std::sin(turn), len * lean}, mid{1.0 - 0.10 * i + 0.4 * chance(i, 55), 1.6 * (chance(i, 56) - 0.5), high};
            Scene::bar(h, mid - half, mid + half, r, r * 0.6, 0.02 + 0.03 * chance(i, 57), 7);
            Scene::bar(h, mid - half * 0.96 + Vec3{0, 0, r * 0.72}, mid + half * 0.96 + Vec3{0, 0, r * 0.45}, r * 0.6, r * 0.36, 0.82, 5);
            for (int j = 0; j < 3; ++j) { const Vec3 from = mid + half * (0.3 + 0.25 * j); Scene::bar(h, from, from + Vec3{0.5 * chance(i, j + 60) + 0.1, 0.2, 0.5 * chance(j, i + 60)}, 0.045, 0.012, 0.03, 3); }
        }

        // Seven little firs in 13 m along x, bent under their snow, with a stake by the first.
        Shape& w = all[Row];
        for (int i = 0; i < 7; ++i) {
            const double x = -6 + 2 * i, tall = 0.95 + 0.75 * chance(i, 71), r = 0.36 * tall;
            for (int j = 0; j < 3; ++j) {
                const double z0 = tall * (0.12 + 0.27 * j), wide = r * (1 - 0.27 * j);
                Scene::bar(w, {x + 0.15 * z0, 0, z0}, {x + 0.15 * (z0 + 0.42 * tall), 0, z0 + 0.42 * tall}, wide, 0.02, 0.05 + 0.05 * chance(i, j + 72), 8);
                Scene::bar(w, {x + 0.15 * (z0 + 0.19 * tall), 0, z0 + 0.19 * tall}, {x + 0.15 * (z0 + 0.45 * tall), 0, z0 + 0.45 * tall}, wide * 0.62, 0.02, 0.82, 7);
            }
            Scene::bar(w, {x, 0, -0.4}, {x + 0.03, 0, 0.3 * tall}, 0.045, 0.04, 0.05, 4);
        }
        Scene::box(w, {-6.75, -0.04, -0.4}, {-6.68, 0.04, 1.05}, 0.1, 0.7);

        // The table with its sighting ring, the stool whose feet stood in glass against the lightning, and the four stubs of the tower.
        Shape& f = all[Finder];
        for (double x : {-2.6, 2.6}) for (double y : {-2.6, 2.6}) {
            Scene::box(f, {x - 0.32, y - 0.32, -0.8}, {x + 0.32, y + 0.32, 0.32}, 0.30, 0.6);
            const double up = 0.75 + 1.3 * chance(int(x), int(y));
            Scene::bar(f, {x, y, 0.3}, {x * (1 - 0.05 * up), y * (1 - 0.05 * up), 0.3 + up}, 0.13, 0.12, 0.03, 4);
            Scene::cap(f, x - 0.34, x + 0.34, y - 0.34, y + 0.34, 0.42, 0.42, 0.14);
        }
        Scene::box(f, {-0.32, -0.32, -0.5}, {0.32, 0.32, 0.98}, 0.12, 0.2);
        Scene::bar(f, {0, 0, 0.98}, {0, 0, 1.06}, 0.62, 0.62, 0.05, 16);
        Scene::bar(f, {0, 0, 1.06}, {0, 0, 1.09}, 0.50, 0.50, 0.80, 16);  // the map, under glass
        for (int i = 0; i < 16; ++i) { const double a = i * 0.3927, e = a + 0.3927; Scene::bar(f, {0.58 * std::cos(a), 0.58 * std::sin(a), 1.12}, {0.58 * std::cos(e), 0.58 * std::sin(e), 1.12}, 0.04, 0.04, 0.03, 4); }
        for (double side : {-1.0, 1.0}) Scene::box(f, {0.56 * side - 0.02, -0.09, 1.1}, {0.56 * side + 0.02, 0.09, side < 0 ? 1.36 : 1.62}, 0.03, 0.1);
        Scene::bar(f, {-0.56, 0, 1.13}, {0.56, 0, 1.13}, 0.018, 0.018, 0.03, 3);
        for (double x : {-1.6, -1.25}) for (double y : {0.5, 0.85}) { Scene::bar(f, {x, y, 0.1}, {x * 0.98 - 0.02, y * 0.98 + 0.01, 0.5}, 0.03, 0.03, 0.04, 4); Scene::bar(f, {x, y, -0.05}, {x, y, 0.13}, 0.055, 0.045, 0.62, 7); }
        Scene::box(f, {-1.65, 0.45, 0.5}, {-1.2, 0.9, 0.56}, 0.05, 0.1);
        Scene::cap(f, -1.65, -1.2, 0.45, 0.9, 0.64, 0.64, 0.12);
        for (int i = 0; i < 3; ++i) Scene::box(f, {-4.6 + 0.42 * i, -0.6, -0.4}, {-4.16 + 0.42 * i, 0.6, 0.1 + 0.2 * i}, 0.2, 0.72);  // three steps up to nothing

        // The log that holds a water bar, along x and nearly buried.
        Shape& t = all[Timber];
        Scene::bar(t, {-9.5, 0, 0}, {9.5, 0, 0}, 0.19, 0.15, 0.03, 7);
    }
};

}  // namespace board::areas
