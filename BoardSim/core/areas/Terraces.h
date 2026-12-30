// People farmed here once. One of the four areas in Areas.h: y from 1500 to 3000.
//
// Broad benches step down the hill, with narrower ones that hands and ploughs made across some of them. Fields
// lie on the benches between hedges: some still open, some orchards run wild, and the forest has the rest.
#pragma once

namespace board::areas {

struct Terraces : Plain {
    enum { First = Thing::Own + 3 * ownThings, Cottage = First, Barn, Steeple, Wall, Apple, Mill, Gate, Well, Clapper, Rick };
    const char *name = "The Terraces", *wayIn = "The Far Acre";

    // ---------- ground ----------
    static constexpr double bench = 124, plot = 165;  // m, down and across the hill
    // How many benches down a spot is. Each ends in a bank, at 0.64 to 1.
    static double stepsDown(double x, double y) { return (x + 85 * grow::noise(x / 640, y / 420, 131) + 26 * grow::noise(x / 210, y / 160, 132)) / bench; }
    static double across(double x, double y) { return (y + 38 * grow::noise(x / 310, y / 330, 137)) / plot; }

    // How much further down the farms lie than the rest of the lower mountain, m. It falls away right at the edge of the shelf, so that every way
    // in is a drop, and then stays steeper all the way to the foot. The last runs of the gorge look down on it from the top of a long slope between them.
    static double deeper(double x, double y) {
        const double from = 3004, brow = 14, drop = 62, steep = 0.18, on = 0.075, past = x - from, side = grow::ease((y - 1180) / 740);
        if (past <= 0 || side <= 0) return 0;
        const auto ramp = [](double d, double over) { return d <= 0 ? 0.0 : d < over ? d * d / (2 * over) : d - over / 2; };  // begins gently, then grows by 1 for each metre
        // Two banks right above a bend begin a little sooner, so that there is time to slow down, and one line has a rise taken off that riders stopped at.
        double eased = 0;
        for (const auto& e : {std::array{4070.0, 2714.0, 1.4, 17.0}, {4316.0, 2659.0, 1.4, 17.0}, {3913.0, 2626.0, 0.9, 9.0}}) eased += e[2] * std::exp(-((x - e[0]) * (x - e[0]) + (y - e[1]) * (y - e[1])) / (e[3] * e[3]));
        return eased + side * (steep * (ramp(past, brow) - ramp(past - drop, 40)) + on * (ramp(past - drop, 40) - ramp(x - 5850, 40)));
    }
    // Where everybody brakes for those two bends the snow is cut up, which slows a board.
    static double braked(double x, double y) {
        if (x < 4000 || x > 4380 || y < 2590 || y > 2780) return 0;
        double most = 0;
        for (const auto& e : {std::array{4058.0, 2706.0}, {4088.0, 2727.0}, {4300.0, 2675.0}, {4327.0, 2650.0}}) most = std::max(most, std::exp(-((x - e[0]) * (x - e[0]) + (y - e[1]) * (y - e[1])) / 700));
        return std::min(1.0, 1.5 * most) * 1.0;
    }
    double shape(double x, double y) const {
        const double t = stepsDown(x, y), in = t - std::floor(t);
        double z = 11 * grow::noise(x / 760, y / 270, 134) + 4 * grow::noise(x / 310, y / 145, 135) + 0.8 * grow::noise(x / 95, y / 75, 123) + 0.10 * grow::noise(x / 21, y / 21, 25);
        z += (4.2 + 1.4 * grow::noise(x / 430, y / 260, 133)) * (in - grow::ease((in - 0.64) / 0.36) - 0.32);
        const double ploughed = grow::ease(1.7 * grow::noise(x / 330, y / 210, 136) + 0.1), n = t * bench / 34, part = n - std::floor(n);
        z += 0.72 * ploughed * (part - grow::ease((part - 0.54) / 0.46) - 0.27);
        // The last field of all was dug into the foot of the valley's wall, which Mountain.h raises here.
        z -= 100 * grow::ease((y - 2620 - 60 * grow::noise(x / 300, 6, 26)) / 380) * (1 - grow::ease((y - 2690) / 180));
        return z;
    }

    // ---------- what grows ----------
    enum Use { Open, Orchard, Young, Wood };
    struct Field { Use use; double edge; };  // and how far it is to the nearest hedge, m
    static Field field(double x, double y) {
        const double u = stepsDown(x, y) + 0.15, v = across(x, y), a = u - std::floor(u), b = v - std::floor(v);
        const double luck = grow::chance(int(std::floor(u / 2)), int(std::floor(v)), 138);  // a field takes in two benches
        const bool lost = x > 4700 && std::fabs(y - 2350) < 130;  // the first to be given up, round Taken Back
        const Use use = lost ? Wood : luck < 0.20 ? Open : luck < 0.40 ? Orchard : luck < 0.62 ? Young : Wood;
        return {use, std::min(std::min(a, 1 - a) * bench, std::min(b, 1 - b) * plot)};
    }
    static bool inRow(double y) { return (int(std::floor(y / 4.6)) & 1) == 0; }  // as wide as the squares that plantTrees() goes by

    double forest(double x, double y) const {
        const Field f = field(x, y);
        const double wild = grow::noise(x / 62, y / 50, 139);  // where seedlings have got in
        if (f.edge < 3.2) return 0.95 * grow::ease(1.2 + 1.8 * grow::noise(x / 38, y / 38, 140));
        switch (f.use) {
        case Open: return std::max(0.02, 0.9 * wild - 0.32);
        case Orchard: return inRow(y) ? 0.80 : std::max(0.0, 0.8 * wild - 0.25);
        case Young: return 0.50 + 0.55 * wild;
        default: return 0.90 + 0.35 * wild;
        }
    }
    // Apple trees gone wild in the orchards, birches first on old plough land, and old hedges of a bit of everything.
    void tree(double x, double y, uint32_t luck, uint8_t& kind, float& size) const {
        const Field f = field(x, y);
        const uint32_t pick = (luck >> 7) % 100;
        if (f.edge < 3.2) { if (pick < 30) kind = 6; else if (pick < 55) kind = 3; }
        else if (f.use == Orchard && inRow(y)) { if (pick < 86) { kind = 4; size *= 0.62f; } }
        else if (f.use == Young) { if (pick < 42) kind = 6; else if (pick < 72) kind = 3; }
        else if (f.use == Open && pick < 60) kind = 3;
    }

    template <class Finder> void lines(Finder& f) const {
        const int run = f.trail("Last Light");
        f.find({"Old Church Road", false, 48, 3060, 5000, -1, -1, 2370, 2400, 0, 0.14, 54, 0.040, {{3400, 2395}, {3700, 2410}, {4350, 2360}}});
        f.find({"Headland", false, 24, 3080, 5350, -1, run, 1720, 0, 0, 0.14, 60, 0.038, {{3700, 1640}, {4500, 1650}}});
        f.find({"The Far Acre", false, 9, 3060, 5940, -1, -1, 2640, 2640, 0, 0.13, 62, 0.036, {{3500, 2720}, {4300, 2700}, {5100, 2730}}});
        f.find({"Hedge and Ditch", false, 16, 3100, 4350, -1, run, 1850, 0, 0, 0.14, 38, 0.053, {{3700, 1810}}});
        f.find({"Among the Rows", false, 30, 3160, 4850, f.trail("Old Church Road"), -1, 0, 2570, 0, 0.14, 44, 0.045, {{3560, 2560}, {4000, 2560}, {4500, 2530}}});
        f.find({"Down the Fields", false, 34, 3950, 5250, run, -1, 0, 1840, 0, 0.16, 44, 0.050, {{4500, 1790}}});
        f.find({"Taken Back", false, 18, 4400, 5930, run, -1, 0, 2370, 0, 0.14, 46, 0.038, {{4950, 2280}}});
        f.find({"Evensong", false, 12, 4700, 5940, f.trail("Old Church Road"), run, 0, 0, 0, 0.14, 46, 0.054, {{5300, 2480}}});
        f.find({"Drystone", false, 40, 4650, 5940, f.trail("Headland"), -1, 0, 1680, 0, 0.15, 74, 0.030, {{5200, 1640}}});
        f.find({"Gleaner", false, 14, 4500, 5900, f.trail("The Far Acre"), -1, 0, 2540, 0, 0.13, 41, 0.052, {{5100, 2600}, {5560, 2550}}});
    }

    // ---------- places ----------
    // Dry stone walls across the hill from s, `half` metres each way. Snow has drifted up their backs level with
    // the top, so from above each is a lip, and from below a wall. They stop short of any line or run.
    template <class Maker> static void wall(Maker& m, const typename Maker::Spot& s, double half, double scale) {
        const double tall = 1.2 * scale, bow = 0.05;
        const auto lies = [bow](double v) { return 2.2 * std::sin(v * bow + 1); };  // where it runs, none are quite straight
        const auto room = [&](double x, double y) { return m.m_.groomed(x, y) > 0.01 ? 0 : grow::ease((std::min(10.0, m.m_.nearest(x, y, 10).away) - 5) / 4.5); };
        struct Piece { typename Maker::Spot at; double foot; };
        std::vector<Piece> pieces;
        for (double v = -half + 2 * scale; v < half; v += 4 * scale) {
            typename Maker::Spot p = m.shift(s, lies(v), v);
            const double a = std::atan2(s.fy, s.fx) + std::atan(-2.2 * bow * std::cos(v * bow + 1));
            p.fx = std::cos(a); p.fy = std::sin(a);
            bool free = true;
            for (double e : {-2.0, 0.0, 2.0}) { const auto q = m.shift(p, 0, e * scale); free = free && room(q.x, q.y) > 0.99; }
            if (free) pieces.push_back({p, m.m_.bare(p.x, p.y)});
        }
        m.cut(s, half + 13, [&](double u, double v, double z) {
            const double d = u - lies(v), ends = grow::ease((half + 1 - std::fabs(v)) / 4);
            if (d < -12 || d > 0.6 || ends <= 0) return z;
            const auto p = m.shift(s, u, v);
            return z + tall * ends * room(p.x, p.y) * grow::ease((d + 12) / 11.5) * grow::ease((0.6 - d) / 0.5);
        });
        for (const Piece& p : pieces) {
            m.m_.things.push_back({Thing::Kind(Wall), p.at.x, p.at.y, p.foot, std::atan2(p.at.fy, p.at.fx), scale, 0});
            m.block(p.at, 0.34, 2 * scale, p.foot + tall, 0, surfaces::powder);
            for (double e : {-10.0, -5.0, 0.0, 5.0, 10.0}) m.open(m.shift(p.at, e, 0), 3.4);
        }
    }

    template <class Maker> void places(Maker& m) const {
        openGate(m); sunkenLane(m); well(m); row(m); steeple(m); barn(m);
        threeWalls(m); ricks(m); windfalls(m); wheel(m); clapper(m);
        // Walls nobody named, wherever a field ended.
        const struct { const char* line; double share, right, half; } more[] = {{"Headland", 0.13, 0, 26}, {"Headland", 0.62, 16, 22}, {"The Far Acre", 0.20, 0, 24}, {"The Far Acre", 0.86, -10, 24}, {"Down the Fields", 0.72, 0, 26}, {"Among the Rows", 0.80, 0, 24}, {"Drystone", 0.35, 0, 30}, {"Drystone", 0.60, 0, 30}, {"Evensong", 0.5, 0, 22}};
        for (const auto& w : more) { const auto s = m.beside(w.line, w.share, w.right); if (s.good) wall(m, m.downhill(s), w.half, 0.95); }
    }

    // The road goes through a field wall, and nobody has shut the gate.
    template <class Maker> static void openGate(Maker& m) {
        const auto s = m.beside("Old Church Road", 0.10, 0);
        if (!s.good) return;
        wall(m, s, 34, 1);
        for (double side : {-1.0, 1.0}) {
            double out = 3.5;  // just clear of where people ride
            while (out < 9 && m.m_.nearest(m.shift(s, 0, side * out).x, m.shift(s, 0, side * out).y, 9).away < 4.4) out += 0.25;
            const auto g = m.shift(s, 0.3, side * out);
            m.put(Thing::Kind(Gate), g, side * 0.22);
            m.block(g, 0.25, 0.25, m.m_.bare(g.x, g.y) + 1.6);
            auto leaf = m.shift(g, 1.75, side * 0.4);
            const double a = std::atan2(s.fy, s.fx) + side * 0.22;
            leaf.fx = std::cos(a); leaf.fy = std::sin(a);
            m.block(leaf, 1.7, 0.1, m.m_.bare(leaf.x, leaf.y) + 1.1);
        }
        m.open(s, 9);
        m.found("The Open Gate", s, 9, Place::Oddity, 0.6, 0.8, 4);
    }

    // Carts wore the road down for some hundreds of years. The line runs along the bottom, under old trees on the banks.
    template <class Maker> static void sunkenLane(Maker& m) {
        const auto p = m.path("Old Church Road", 0.17, 0.38, 0);
        if (p.size() < 80) return;
        const int n = int(p.size());
        m.channel(p, 18, [&](double off, double i, double floor, double z) {
            const double up = 2.9 * grow::ease((off - 4.8) / 7.2) - 1.3 * grow::ease((off - 12) / 6);
            return z + (floor - 1.6 + up - z) * grow::ease(i / 80) * grow::ease((n - 1 - i) / 60) * grow::ease((18 - off) / 5);
        }, [](double, double) { return 0.0; });
        for (int i = 0; i < n; i += 5) m.open({p[size_t(i)].x, p[size_t(i)].y, 1, 0, true}, 8);  // so that trees lean in from the tops of the banks
        const auto& c = p[size_t(n / 4)];
        m.found("The Sunken Lane", {c.x, c.y, 1, 0, true}, 11, Place::Gully, 0.9, 0.5, 12);
    }

    // Where the village drew its water. The pole still swings up by itself, with the bucket on it.
    template <class Maker> static void well(Maker& m) {
        const auto s = m.beside("Old Church Road", 0.43, -13);
        if (!s.good) return;
        m.put(Thing::Kind(Well), s, 0.3);
        m.block(s, 0.95, 0.95, m.m_.bare(s.x, s.y) + 0.85);
        const double a = std::atan2(s.fy, s.fx) + 0.3;
        const typename Maker::Spot post{s.x - 3.2 * std::sin(a), s.y + 3.2 * std::cos(a), s.fx, s.fy, true};
        m.block(post, 0.22, 0.22, m.m_.bare(post.x, post.y) + 3.4);
        m.open(s, 11);
        m.found("The Well", s, 13, Place::Clearing, 0.6, 1.8, 4);
    }

    // Three cottages one below the other, snowed up to the eaves. You can ride down all three roofs.
    template <class Maker> static void row(Maker& m) {
        const auto s = m.downhill(m.beside("Old Church Road", 0.51, 22));
        if (!s.good) return;
        const double apart = 12, half = 4, pitch = 0.12;
        double top[3];
        for (int i = 0; i < 3; ++i) { const auto q = m.shift(s, (i - 1) * apart, 0); top[i] = m.m_.bare(q.x, q.y) + 1.95; if (i) top[i] = std::min(top[i], top[i - 1] - 1.75); }
        m.cut(s, 40, [&](double u, double v, double z) {
            const double wide = grow::ease((5.4 - std::fabs(v)) / 2.3);
            if (u > apart + half - 0.3 || wide <= 0) return z;
            for (int i = 0; i < 3; ++i) {
                const double back = (i - 1) * apart - half;
                if (u < back + 0.3) {  // drifted in behind each, from just under the edge of the roof above
                    const double here = top[i] + half * pitch, gap = apart - 2 * half, up = i ? (top[i - 1] - half * pitch - 0.3 - here) / gap : 0.06;
                    return z + (here + std::min(back - u, i ? gap : 99.0) * up - z) * wide * (i ? 1 : grow::ease((u + 36) / 19));
                }
                if (u < back + 2 * half - 1.3) return z;  // under this roof, but not quite to its edge
            }
            return z;
        });
        for (int i = 0; i < 3; ++i) {
            const auto q = m.shift(s, (i - 1) * apart, 0);
            const auto stack = m.shift(q, -2.5, 2.4);  // first, or the roof would hide it
            m.block(stack, 0.4, 0.4, top[i] + 1.5);
            m.block(q, half, 3.3, top[i], -pitch, surfaces::powder);
            m.m_.things.push_back({Thing::Kind(Cottage), q.x, q.y, top[i] - 2.1, std::atan2(q.fy, q.fx), 1, 0});
        }
        for (int i = -7; i <= 7; ++i) { m.open(m.shift(s, i * 5, 0), 8.5); m.open(m.shift(s, i * 5, -9), 7); }
        m.found("The Row", s, 21, Place::Hut, 1, 1.5, 12);
    }

    // The church lies under its own drift, a long ridge of snow, and only the steeple is still out. The clock has stopped.
    template <class Maker> static void steeple(Maker& m) {
        const auto s = m.downhill(m.beside("Old Church Road", 0.63, -25));
        if (!s.good) return;
        m.cut(s, 32, [&](double u, double v, double z) {
            const double roof = 3.0 - 0.52 * (std::sqrt(v * v + 1.2) - std::sqrt(1.2));  // a pitched roof, its ridge softened
            return z + std::max(0.0, roof) * grow::ease(roof / 0.8) * grow::ease((u + 26) / 18) * grow::ease((17 - u) / 7);
        });
        const auto t = m.shift(s, 3, -6.4);
        m.put(Thing::Kind(Steeple), t, 0, 1, 0.6);
        m.block(t, 1.75, 1.75, m.m_.bare(t.x, t.y) + 8);
        for (int i = -5; i <= 5; ++i) { m.open(m.shift(s, i * 5, 0), 9.5); m.open(m.shift(s, i * 4, 10), 7); }
        m.found("The Last Steeple", s, 19, Place::View, 1, 5, 9);
    }

    // The great doors of the barn face each other, to let the wind blow the chaff away. Now they let you through.
    template <class Maker> static void barn(Maker& m) {
        const auto s = m.downhill(m.beside("Old Church Road", 0.77, 20));
        if (!s.good) return;
        const auto a = m.shift(s, -9, 0), b = m.shift(s, 9, 0);
        const double z0 = (m.m_.bare(a.x, a.y) + m.m_.bare(b.x, b.y)) / 2, slope = -0.075;  // its floor is flatter than the hill, so it ends in a drop
        m.cut(s, 26, [&](double u, double v, double z) {
            return z + (z0 + slope * u - z) * grow::ease((7 - std::fabs(v)) / 2.4) * grow::ease((u + 20) / 10) * grow::ease((13.5 - u) / 4);
        });
        m.m_.things.push_back({Thing::Kind(Barn), s.x, s.y, z0, std::atan2(s.fy, s.fx), 1, std::atan(slope)});
        m.m_.sheds.push_back({s.x, s.y, z0, std::atan2(s.fy, s.fx), 9, 4.1, 6});
        for (double side : {-4.1, 4.1}) m.block(m.shift(s, 0, side), 9.1, 0.25, z0 + 2.9, slope);
        for (int i = -5; i <= 6; ++i) { m.open(m.shift(s, i * 5, 0), 7); m.open(m.shift(s, i * 3 - 4, -9), 6); }
        m.found("The Threshing Floor", s, 15, Place::Hut, 0.9, 2, 9);
    }

    template <class Maker> static void threeWalls(Maker& m) {
        const auto s = m.downhill(m.beside("Headland", 0.36, -27));
        if (!s.good) return;
        for (int i = -1; i <= 1; ++i) wall(m, m.shift(s, i * 25, i * 3), 17, 1.15);
        for (int i = -4; i <= 5; ++i) m.open(m.shift(s, i * 10, 0), 12);
        m.found("Three Walls Down", s, 20, Place::Gully, 0.8, 0.5, 15);
    }

    // The last hay was never fetched. Most of the ricks are only bumps now, in a row down the meadow.
    template <class Maker> static void ricks(Maker& m) {
        const auto s = m.downhill(m.beside("Down the Fields", 0.47, -34));
        if (!s.good) return;
        for (int i = 0; i < 4; ++i) m.cut(m.shift(s, -24 + 16 * i, i % 2 ? 0.8 : -0.8), 8, [](double u, double v, double z) { return z + 1.15 * grow::ease((7.4 - std::hypot(u, v)) / 7); });
        for (int i = 0; i < 4; ++i) {
            const auto r = m.shift(s, -22 + 16 * i + 3 * grow::chance(i, 1, 144), (i % 2 ? 9.5 : -9.5) + 2 * grow::chance(i, 2, 144));
            m.put(Thing::Kind(Rick), r, i * 1.4, 1 + 0.25 * grow::chance(i, 3, 144), 0.15);
            m.block(r, 1.35, 1.35, m.m_.bare(r.x, r.y) + 2.2);
        }
        for (int i = -4; i <= 4; ++i) m.open(m.shift(s, i * 9, 0), 15);
        m.found("The Hayricks", s, 19, Place::Clearing, 0.7, 1, 13);
    }

    // The oldest corner of the orchards. A few apples still hang.
    template <class Maker> static void windfalls(Maker& m) {
        const auto s = m.downhill(m.beside("Among the Rows", 0.52, 22));
        if (!s.good) return;
        for (int i = -3; i <= 3; ++i) m.open(m.shift(s, i * 7, 0), 17);
        for (int i = 0; i < 6; ++i) for (int j = 0; j < 4; ++j) {
            if (grow::chance(i, j, 145) < 0.12) continue;  // some have gone
            const auto t = m.shift(s, -20 + 8 * i + 1.2 * grow::chance(i, j, 146), -10.5 + 7 * j + 0.9 * grow::chance(i, j, 147));
            if (m.m_.nearest(t.x, t.y, 4).trail >= 0) continue;
            m.put(Thing::Kind(Apple), t, 6.28 * grow::chance(i, j, 148), 0.95 + 0.3 * grow::chance(i, j, 149), 0.1);
            m.block(t, 0.24, 0.24, m.m_.bare(t.x, t.y) + 1.5);
        }
        m.found("The Windfalls", s, 18, Place::Trees, 0.8, 1.6, 14);
    }

    // The mill race is a pipe of ice and snow now. It drops past the wheel into the pool below.
    template <class Maker> static void wheel(Maker& m) {
        auto p = m.path("The Far Acre", 0.44, 0.50, -18);
        if (p.size() < 80) return;
        for (int k = 0; k < 160; ++k) for (size_t i = 2; i + 2 < p.size(); ++i) { p[i].x = (p[i - 2].x + 2 * p[i].x + p[i + 2].x) / 4; p[i].y = (p[i - 2].y + 2 * p[i].y + p[i + 2].y) / 4; }  // masons cut it straighter than riders turn
        const int n = int(p.size()), fall = n * 2 / 3;
        m.channel(p, 8.5, [&](double off, double i, double floor, double z) {
            const double pool = grow::ease((i - fall) / 5), deep = 1.5 + 0.8 * pool * grow::ease((n - 12 - i) / 28);
            const double side = grow::ease((off - 1.3 - 1.4 * pool) / 4.4), in = grow::ease(i / 20) * grow::ease((n - 1 - i) / 20);
            return z + (floor - deep + (deep + 0.35) * side - 0.35 * grow::ease((off - 6) / 2.5) - z) * in * grow::ease((8.5 - off) / 2);
        }, [&](double off, double i) { return 0.5 * grow::ease((1.7 - off) / 0.8) * grow::ease((i - 12) / 14) * grow::ease((n - 12 - i) / 14); });
        for (int i = 0; i < n; i += 4) m.open({p[size_t(i)].x, p[size_t(i)].y, 1, 0, true}, 7.5);
        const auto &a = p[size_t(fall - 6)], &b = p[size_t(fall + 6)];
        const double l = std::hypot(b.x - a.x, b.y - a.y);
        const typename Maker::Spot s{p[size_t(fall)].x, p[size_t(fall)].y, (b.x - a.x) / l, (b.y - a.y) / l, true};
        const auto mill = m.shift(s, 1.5, -5.4);  // away from the line
        m.put(Thing::Kind(Mill), mill, 0, 1, 0.5);
        m.block(m.shift(mill, 0, 0.75), 2.4, 0.6, m.m_.bare(mill.x, mill.y) + 3.4);
        m.block(m.shift(mill, 0, -3.3), 3.4, 3.3, m.m_.bare(mill.x, mill.y) + 3);
        m.open(m.shift(mill, 0, -3), 8);
        m.found("The Stopped Wheel", s, 17, Place::Ice, 0.9, 1.5, 9);
    }

    // Three long stones over a beck, as wide as a sheep and as old as the road. Snow lies level on them.
    template <class Maker> static void clapper(Maker& m) {
        const auto s = m.downhill(m.beside("Gleaner", 0.42, 17));
        if (!s.good) return;
        const auto a = m.shift(s, -5.4, 0), b = m.shift(s, 5.4, 0);
        const double za = m.m_.bare(a.x, a.y) + 0.03, zb = m.m_.bare(b.x, b.y) + 0.12, slope = (zb - za) / 10.8;
        const double c = 0.62, d = 0.785;  // the beck comes down across the slope
        m.cut(s, 34, [&](double u, double v, double z) {
            const double along = u * c + v * d, off = std::fabs(v * c - u * d + 0.9 * std::sin(along / 6) * grow::ease((std::fabs(along) - 4) / 8));
            return z - 1.35 * grow::ease((3.6 - off) / 2.7) * grow::ease((32 - along) / 14) * grow::ease((along + 18) / 10);
        }, [&](double u, double v) { return 0.7 * grow::ease((0.9 - std::fabs(v * c - u * d)) / 0.6) * grow::ease((22 - std::fabs(u * c + v * d)) / 8); });
        m.m_.things.push_back({Thing::Kind(Clapper), s.x, s.y, (za + zb) / 2, std::atan2(s.fy, s.fx), 1, std::atan(slope)});
        m.block(s, 5.5, 0.95, (za + zb) / 2, slope, surfaces::powder);
        for (int i = -5; i <= 5; ++i) { m.open(m.shift(s, i * 5, 0), 5); m.open(m.shift(s, i * 5 * c, i * 5 * d), 5); }
        m.found("The Clapper Bridge", s, 12, Place::Oddity, 0.7, 0.3, 6);
    }

    // ---------- things ----------
    template <class Scene, class Shape> static void things(Shape* all) {
        const auto luck = [](int a, int b) { return grow::chance(a, b, 150); };

        // The roof is the Solid in row(): 8 by 6.6 m, 2.1 m up in the middle.
        Shape& home = all[Cottage];
        Scene::box(home, {-3.9, -3.05, -1.2}, {3.9, 3.05, 1.55}, 0.24, 0.24);
        for (int i = 0; i < 46; ++i) {  // stones that show in the walls
            const double x = -3.7 + 7.0 * luck(i, 1), z = -0.2 + 1.5 * luck(i, 2), w = 0.2 + 0.3 * luck(i, 3), tone = 0.08 + 0.36 * luck(i, 4), y = i % 2 ? 3.07 : -3.07;
            Scene::quad(home, {x, y, z}, {x + w, y, z}, {x + w, y, z + 0.16}, {x, y, z + 0.16}, {0, y, 0}, tone);
        }
        for (double y : {-3.09, 3.09}) for (double x : {-2.6, 1.9}) {  // windows with nothing behind them
            Scene::quad(home, {x, y, 0.35}, {x + 0.8, y, 0.35}, {x + 0.8, y, 1.2}, {x, y, 1.2}, {0, y, 0}, 0.02);
            Scene::bar(home, {x - 0.1, y, 0.32}, {x + 0.9, y, 0.32}, 0.09, 0.09, 0.8, 4);
            Scene::bar(home, {x + 0.4, y, 0.35}, {x + 0.4, y, 1.2}, 0.025, 0.025, 0.3, 4);
        }
        for (double y : {-3.1, 3.1}) Scene::box(home, {-0.5, y - 0.03, -1}, {0.45, y + 0.03, 1.3}, 0.06, 0.06);
        Scene::box(home, {3.88, -0.5, -1}, {3.96, 0.45, 1.25}, 0.04, 0.04);
        for (double y : {-2.2, 1.3}) Scene::box(home, {3.88, y, 0.2}, {3.95, y + 0.85, 1.0}, 0.02, 0.8);
        for (double y : {-3.0, 3.0}) Scene::quad(home, {-3.9, y, 1.5}, {3.9, y, 1.5}, {3.9, y, 1.55}, {-3.9, y, 2.4}, {0, y, 0}, 0.2);
        Scene::cap(home, -4.15, 4.15, -3.4, 3.4, 2.1 + 0.12 * 4.15, 2.1 - 0.12 * 4.15, 0.42);
        for (double y : {-3.3, 3.3}) Scene::bar(home, {-4.1, y, 2.18}, {4.1, y, 1.2}, 0.07, 0.07, 0.05, 4);
        Scene::bar(home, {4.1, -3.3, 1.22}, {4.1, 3.3, 1.22}, 0.07, 0.07, 0.05, 4);
        Scene::box(home, {-2.9, 2.0, 1.5}, {-2.1, 2.8, 3.45}, 0.17, 0.1);
        Scene::cap(home, -2.98, -2.02, 1.92, 2.88, 3.6, 3.6, 0.16);
        for (int i = 0; i < 9; ++i) Scene::bar(home, {4.12, -3.0 + i * 0.75, 1.18}, {4.12, -3.0 + i * 0.75, 0.95 - 0.4 * luck(i, 5)}, 0.03, 0.004, 0.85, 4);

        // 18 m long, and wide enough to ride through. Half the boards and a third of the roof have gone.
        Shape& barn = all[Barn];
        for (int i = 0; i <= 6; ++i) {
            const double x = -9 + 3 * i;
            for (double y : {-4.1, 4.1}) {
                Scene::bar(barn, {x, y, -1}, {x, y, 3.1}, 0.17, 0.15, 0.06, 4);
                Scene::bar(barn, {x, y * 1.12, 2.75}, {x, 0, 6.6}, 0.11, 0.10, 0.06, 4);
                Scene::bar(barn, {x, y, 1.7}, {x, y * 0.62, 3.1}, 0.08, 0.08, 0.06, 4);
            }
            Scene::bar(barn, {x, -4.1, 3.15}, {x, 4.1, 3.15}, 0.14, 0.14, 0.06, 4);
            if (i % 2 == 0) Scene::bar(barn, {x, 0, 3.1}, {x, 0, 6.5}, 0.10, 0.10, 0.06, 4);
            if (i == 6) break;
            for (int s = 0; s < 2; ++s) {
                const double y = s ? 1 : -1;
                for (int k = 0; k < 7; ++k) if (luck(i * 9 + k, 10 + s) > 0.32) {
                    const double x0 = x + 0.05 + k * 0.42, z1 = 3.0 - 1.1 * std::max(0.0, luck(i * 9 + k, 12 + s) - 0.6);
                    Scene::slab(barn, {x0, 4.2 * y, -0.8}, {x0 + 0.38, 4.2 * y, -0.8}, {x0 + 0.38, 4.2 * y, z1}, {x0, 4.2 * y, z1 - 0.1}, 0.09 + 0.12 * luck(i * 9 + k, 14 + s), 0.09 + 0.12 * luck(i * 9 + k, 14 + s));
                }
                const bool gone = (i == 2 && s == 0) || (i == 3 && s == 0) || (i == 4 && s == 1);
                for (int k = 1; k < 5; ++k) { const double t = k / 5.0; Scene::bar(barn, {x, 4.6 * y * (1 - t), 2.75 + 3.85 * t}, {x + 3, 4.6 * y * (1 - t), 2.75 + 3.85 * t}, 0.045, 0.045, 0.07, 3); }
                if (gone) continue;
                const Vec3 a{x, 4.95 * y, 2.7}, b{x + 3, 4.95 * y, 2.7}, c{x + 3, 0, 6.85}, d{x, 0, 6.85};
                Scene::quad(barn, a, b, c, d, {0, y, 1}, 0.8);
                Scene::quad(barn, a - Vec3{0, 0, 0.2}, b - Vec3{0, 0, 0.2}, c - Vec3{0, 0, 0.2}, d - Vec3{0, 0, 0.2}, {0, -y, -1}, 0.05);
                Scene::quad(barn, a, b, b - Vec3{0, 0, 0.2}, a - Vec3{0, 0, 0.2}, {0, y, 0}, 0.08);
            }
        }
        for (double x : {-9.1, 9.1}) {  // boards in the gables, above the doors
            for (int k = 0; k < 14; ++k) if (luck(k, x > 0 ? 20 : 21) > 0.14) {
                const double y0 = -4.1 + k * 0.586, mid = std::fabs(y0 + 0.28), z1 = 6.5 - 0.94 * mid;
                if (z1 > 3.3) Scene::slab(barn, {x, y0, 3.1}, {x, y0 + 0.52, 3.1}, {x, y0 + 0.52, z1}, {x, y0, z1}, 0.09 + 0.10 * luck(k, 22), 0.07);
            }
            for (double y : {-1.0, 1.0}) {
                Scene::bar(barn, {x, 4.95 * y, 2.66}, {x, 0, 6.8}, 0.13, 0.13, 0.05, 4);
                Scene::slab(barn, {x, 4.1 * y, -0.6}, {x * 1.2, 4.75 * y, -0.6}, {x * 1.2, 4.75 * y, 2.9}, {x, 4.1 * y, 2.95}, 0.10, 0.10);  // the doors, thrown back
            }
        }

        // The tower from its belfry up.
        Shape& spire = all[Steeple];
        Scene::box(spire, {-1.7, -1.7, -2}, {1.7, 1.7, 4.8}, 0.20, 0.8);
        for (double x : {-1.7, 1.7}) for (double y : {-1.7, 1.7}) Scene::box(spire, {x - 0.22, y - 0.22, -2}, {x + 0.22, y + 0.22, 4.7}, 0.14, 0.8);
        for (int i = 0; i < 4; ++i) {
            const double c = i == 0 ? 1 : i == 2 ? -1 : 0, s = i == 1 ? 1 : i == 3 ? -1 : 0;
            const auto on = [&](double across_, double up, double out) { return Vec3{c * out - s * across_, s * out + c * across_, up}; };
            const Vec3 way{c, s, 0};
            for (double at : {-0.62, 0.62}) {  // two tall openings on each side
                Scene::quad(spire, on(at - 0.4, 0.9, 1.72), on(at + 0.4, 0.9, 1.72), on(at + 0.4, 2.5, 1.72), on(at - 0.4, 2.5, 1.72), way, 0.02);
                Scene::face(spire, on(at - 0.4, 2.5, 1.72), on(at + 0.4, 2.5, 1.72), on(at, 3.1, 1.72), way, 0.02);
                for (int k = 0; k < 4; ++k) Scene::bar(spire, on(at - 0.4, 1.15 + 0.38 * k, 1.74), on(at + 0.4, 1.15 + 0.38 * k, 1.74), 0.035, 0.035, 0.3, 3);
                Scene::bar(spire, on(at - 0.45, 0.88, 1.78), on(at + 0.45, 0.88, 1.78), 0.10, 0.10, 0.8, 4);
            }
            for (int k = 0; k < 12; ++k) {  // the clock
                const double a = k * 0.5235988, b = a + 0.5235988;
                Scene::face(spire, on(0, 3.95, 1.75), on(0.62 * std::cos(a), 3.95 + 0.62 * std::sin(a), 1.75), on(0.62 * std::cos(b), 3.95 + 0.62 * std::sin(b), 1.75), way, 0.78);
                Scene::bar(spire, on(0.62 * std::cos(a), 3.95 + 0.62 * std::sin(a), 1.75), on(0.62 * std::cos(b), 3.95 + 0.62 * std::sin(b), 1.75), 0.05, 0.05, 0.05, 3);
            }
            Scene::bar(spire, on(0, 3.95, 1.79), on(-0.28, 4.22, 1.79), 0.045, 0.03, 0.03, 3);  // ten past ten or so, for ever
            Scene::bar(spire, on(0, 3.95, 1.79), on(0.42, 4.2, 1.79), 0.035, 0.02, 0.03, 3);
            // Slates on the spire, in courses, with snow lying on the lower part of every other side.
            for (int k = 0; k < 9; ++k) {
                const double r0 = 2.05 * (1 - k / 9.0), r1 = 2.05 * (1 - (k + 1) / 9.0) + 0.05, z0 = 4.85 + 0.82 * k, z1 = z0 + 0.82;
                Scene::quad(spire, on(-r0, z0, r0), on(r0, z0, r0), on(r1, z1, r1), on(-r1, z1, r1), {c, s, 0.3}, (i == 2 && k < 7) || k == 0 ? 0.78 : 0.07 + 0.09 * luck(k, 30 + i));
            }
        }
        Scene::bar(spire, {0, 0, 12.0}, {0, 0, 13.6}, 0.05, 0.03, 0.05, 4);
        Scene::slab(spire, {-0.15, 0, 13.3}, {0.6, 0.02, 13.2}, {0.75, 0.02, 13.6}, {0.05, 0, 13.55}, 0.04, 0.04);  // the weathercock
        Scene::bar(spire, {-0.6, 0, 13.35}, {0, 0, 13.35}, 0.03, 0.03, 0.04, 4);

        // 4 m of dry stone wall across the hill, 1.2 m high.
        Shape& stones = all[Wall];
        for (int k = 0; k < 5; ++k) {
            double y = -2.0;
            for (int i = 0; y < 1.98; ++i) {
                const double w = std::min(2.0 - y, 0.42 + 0.5 * luck(i, 40 + k)), z0 = -0.36 + 0.30 * k, out = 0.27 + 0.07 * luck(i, 46 + k);
                Scene::box(stones, {-0.25, y + 0.02, z0}, {out, y + w - 0.02, z0 + 0.27}, 0.08 + 0.22 * luck(i, 52 + k), 0.1);
                y += w;
            }
        }
        Scene::box(stones, {-0.24, -2, -0.4}, {0.24, 2, 1.1}, 0.03, 0.03);  // the dark between them
        Scene::cap(stones, -0.42, 0.40, -2.06, 2.06, 1.22, 1.2, 0.16);

        // Low and wide, as they were pruned, and wild at the ends.
        Shape& apple = all[Apple];
        const Vec3 fork{0.12, 0.05, 1.25};
        Scene::bar(apple, {0, 0, -0.4}, {0.1, -0.06, 0.6}, 0.24, 0.18, 0.05, 6);
        Scene::bar(apple, {0.1, -0.06, 0.6}, fork, 0.18, 0.17, 0.05, 6);
        for (int i = 0; i < 6; ++i) {
            const double a = i * 1.047 + 0.5 * luck(i, 60), out = 1.3 + 0.5 * luck(i, 61);
            const Vec3 elbow = fork + Vec3{out * std::cos(a), out * std::sin(a), 0.55 + 0.5 * luck(i, 62)};
            Scene::bar(apple, fork, elbow, 0.11, 0.07, 0.05, 4);
            Scene::bar(apple, fork + Vec3{0, 0, 0.13}, elbow + Vec3{0, 0, 0.08}, 0.07, 0.05, 0.8, 3);
            for (int k = 0; k < 3; ++k) {
                const double b = a + (k - 1) * 0.75, l = 0.8 + 0.5 * luck(i * 3 + k, 63);
                const Vec3 from = fork + (elbow - fork) * (0.6 + 0.2 * k), tip = from + Vec3{l * std::cos(b), l * std::sin(b), 0.35 + 0.8 * luck(i * 3 + k, 64)};
                Scene::bar(apple, from, tip, 0.05, 0.025, 0.05, 3);
                for (int q = 0; q < 3; ++q) {
                    const Vec3 at = from + (tip - from) * (0.45 + 0.27 * q);
                    Scene::bar(apple, at, at + Vec3{0.35 * std::cos(b + q * 1.6 - 1.6), 0.35 * std::sin(b + q * 1.6 - 1.6), 0.45}, 0.02, 0.006, 0.06, 3);
                }
                if ((i * 3 + k) % 4 == 1) Scene::ball(apple, tip - Vec3{0, 0, 0.16}, 0.075, 0.075, 0.10, 5);
            }
        }

        // The wheel turns about y, on the race's side, and the walls behind it have come down to a few courses.
        Shape& mill = all[Mill];
        const Vec3 hub{0, 0.75, 2.0};
        const double big = 2.5;
        const auto rim = [&](int i, double r, double y) { const double a = i * 0.3926991 + 0.13; return hub + Vec3{r * std::cos(a), y, r * std::sin(a)}; };
        for (int i = 0; i < 16; ++i) {
            for (double y : {-0.5, 0.5}) {
                Scene::bar(mill, rim(i, big, y), rim(i + 1, big, y), 0.10, 0.10, 0.05, 3);
                if (i % 2 == 0) Scene::bar(mill, hub + Vec3{0, y, 0}, rim(i, big, y), 0.08, 0.06, 0.05, 3);
            }
            Scene::slab(mill, rim(i, big - 0.5, -0.5), rim(i, big - 0.5, 0.5), rim(i, big + 0.12, 0.5), rim(i, big + 0.12, -0.5), 0.08, 0.08);
            const Vec3 top = rim(i, big, 0);
            if (top.z > 2.6) Scene::box(mill, {top.x - 0.3, 0.25, top.z + 0.06}, {top.x + 0.3, 1.25, top.z + 0.2}, 0.7, 0.8);
            if (top.z < 2.4) Scene::bar(mill, top + Vec3{0, 0.45, 0}, top + Vec3{0, 0.45, -0.7 - 0.5 * luck(i, 70)}, 0.05, 0.005, 0.85, 4);
        }
        Scene::bar(mill, hub + Vec3{0, 0.8, 0}, hub + Vec3{0, -1.4, 0}, 0.16, 0.16, 0.05, 6);
        const auto course = [&](const Vec3& a, const Vec3& b, double h0, double h1, int seed) {  // a wall from a to b, 0.45 m thick, stones laid in rows up to a broken edge
            const Vec3 way = (b - a) * (1 / length(b - a)), side = Vec3{std::fabs(way.y), std::fabs(way.x), 0} * 0.45;
            const double whole = length(b - a);
            for (int k = 0; k < 8; ++k) {
                const double z = -1.2 + 0.70 * k;
                for (double u = k % 2 ? -0.9 : 0; u < whole; u += 1.8) {
                    const double t0 = std::max(0.0, u), t1 = std::min(whole, u + 1.77), t = (t0 + t1) / (2 * whole), edge = h0 + (h1 - h0) * t + 0.45 * std::sin(t * 9 + seed);
                    if (z > edge) continue;
                    const Vec3 p = a + way * t0, q = a + way * t1 + side;
                    Scene::box(mill, {p.x, p.y, z}, {q.x, q.y, z + 0.67}, 0.13 + 0.13 * luck(int(u * 2) + 5, seed * 20 + k), z + 0.70 > edge ? 0.8 : 0.1);
                }
            }
        };
        course({-3.4, -0.45, 0}, {3.4, -0.45, 0}, 3.6, 1.6, 7);
        course({-3.4, -6.6, 0}, {3.4, -6.6, 0}, 3.9, 0.6, 8);
        course({-3.4, -6.15, 0}, {-3.4, -0.45, 0}, 4.0, 3.4, 9);
        course({2.95, -6.15, 0}, {2.95, -0.45, 0}, 0.4, 1.5, 10);
        Scene::quad(mill, {-2.95, -6.2, 0.9}, {2.95, -6.2, 0.9}, {2.95, -0.4, 0.9}, {-2.95, -0.4, 0.9}, {0, 0, 1}, 0.8);  // snow on the floor
        Scene::bar(mill, {-3.0, -5.6, 4.2}, {2.6, -2.2, 0.9}, 0.13, 0.12, 0.05, 4);
        Scene::bar(mill, {-3.1, -2.6, 4.0}, {1.9, -4.6, 0.9}, 0.12, 0.10, 0.05, 4);

        // Its post stands at the middle and the gate lies open along x, dropped at the latch.
        Shape& gate = all[Gate];
        Scene::box(gate, {-0.2, -0.2, -0.6}, {0.2, 0.2, 1.6}, 0.14, 0.14);
        Scene::cap(gate, -0.26, 0.26, -0.26, 0.26, 1.76, 1.74, 0.16);
        for (int i = 0; i < 5; ++i) Scene::bar(gate, {0.25, 0, 0.18 + 0.25 * i}, {3.35, 0, 0.18 + 0.25 * i - 0.42}, 0.05, 0.05, 0.08, 4);
        for (double x : {0.3, 3.3}) Scene::bar(gate, {x, 0, -0.05 - 0.13 * x}, {x, 0, 1.32 - 0.13 * x}, 0.07, 0.07, 0.07, 4);
        Scene::bar(gate, {0.3, 0.04, 1.15}, {3.2, 0.04, -0.2}, 0.045, 0.045, 0.08, 4);
        Scene::bar(gate, {0.25, 0, 1.26}, {3.35, 0, 0.84}, 0.06, 0.06, 0.8, 4);

        // A ring of stones, and a pole over a forked post with a stone tied to its short end.
        Shape& draw = all[Well];
        for (int k = 0; k < 3; ++k) for (int i = 0; i < 11; ++i) {
            const double a = (i + 0.5 * (k % 2)) * 0.5711987, b = a + 0.52, z = -0.2 + 0.33 * k;
            const auto at = [&](double t, double r, double up) { return Vec3{r * std::cos(t), r * std::sin(t), up}; };
            Scene::quad(draw, at(a, 0.98, z), at(b, 0.98, z), at(b, 0.95, z + 0.3), at(a, 0.95, z + 0.3), at((a + b) / 2, 1, 0), 0.10 + 0.2 * luck(i, 80 + k));
            Scene::quad(draw, at(a, 0.6, z), at(b, 0.6, z), at(b, 0.6, z + 0.3), at(a, 0.6, z + 0.3), at((a + b) / 2, -1, 0), 0.04);
            if (k == 2) { Scene::quad(draw, at(a, 1.0, 0.85), at(b, 1.0, 0.85), at(b, 0.58, 0.88), at(a, 0.58, 0.88), {0, 0, 1}, 0.8); Scene::quad(draw, at(a, 1.0, 0.74), at(b, 1.0, 0.74), at(b, 1.0, 0.85), at(a, 1.0, 0.85), at((a + b) / 2, 1, 0), 0.7); }
            if (k == 0) Scene::face(draw, at(a, 0.6, 0.3), at(a + 0.572, 0.6, 0.3), {0, 0, 0.3}, {0, 0, 1}, 0.02);
        }
        Scene::bar(draw, {0, 3.2, -0.8}, {0, 3.2, 3.0}, 0.17, 0.14, 0.06, 6);
        for (double x : {-1.0, 1.0}) Scene::bar(draw, {0, 3.2, 2.7}, {0.3 * x, 3.2, 3.5}, 0.09, 0.06, 0.06, 4);
        Scene::bar(draw, {0, 6.0, 1.35}, {0, 0.0, 5.7}, 0.13, 0.05, 0.06, 5);
        Scene::bar(draw, {0, 5.9, 1.55}, {0, 0.6, 5.36}, 0.06, 0.03, 0.8, 3);
        Scene::ball(draw, {0, 5.7, 1.15}, 0.34, 0.38, 0.12, 7);
        Scene::bar(draw, {0, 0, 5.7}, {0.05, 0, 1.75}, 0.018, 0.018, 0.08, 3);
        Scene::bar(draw, {0.05, 0, 1.35}, {0.05, 0, 1.75}, 0.15, 0.19, 0.10, 8);

        // The tops of the stones are the Solid in clapper(), 11 m long.
        Shape& slabs = all[Clapper];
        for (int i = 0; i < 3; ++i) {
            const double x = -5.5 + 3.67 * i, skew = 0.06 * (i - 1);
            Scene::box(slabs, {x + 0.03, -0.95 + skew, -0.42}, {x + 3.62, 0.95 + skew, -0.1}, 0.12 + 0.05 * i, 0.2);
            Scene::cap(slabs, x - 0.02, x + 3.68, -0.93 + skew, 0.93 + skew, 0.0, 0.0, 0.2);
        }
        for (double x : {-1.83, 1.84}) for (int k = 0; k < 4; ++k) Scene::box(slabs, {x - 0.42 - 0.08 * luck(k, 90), -0.85 - 0.1 * luck(k, 91), -0.74 - 0.32 * k}, {x + 0.42 + 0.08 * luck(k, 92), 0.85 + 0.1 * luck(k, 93), -0.44 - 0.32 * k}, 0.09 + 0.14 * luck(k, 94), 0.7);

        // Hay built up round a pole, under a cap of snow.
        Shape& rick = all[Rick];
        const double layers[][2] = {{1.25, -0.4}, {1.45, 0.5}, {1.6, 1.3}, {1.42, 1.9}, {0.85, 2.6}, {0.12, 3.1}};
        for (int k = 0; k < 5; ++k) for (int i = 0; i < 12; ++i) {
            const auto at = [&](int q, int j) { const double a = (j % 12) * 0.5235988, r = layers[q][0] * (1 + 0.05 * std::sin(j % 12 * 2.3 + q)); return Vec3{r * std::cos(a), r * std::sin(a), layers[q][1]}; };
            Scene::quad(rick, at(k, i), at(k, i + 1), at(k + 1, i + 1), at(k + 1, i), at(k, i) + at(k, i + 1) - Vec3{0, 0, 2 * layers[k][1] - 0.6}, k > 2 ? 0.8 : 0.13 + 0.10 * luck(i, 100 + k));
        }
        for (int i = 0; i < 26; ++i) {  // straws
            const double a = i * 2.4, z = 0.2 + 1.5 * luck(i, 110);
            Scene::bar(rick, {1.5 * std::cos(a), 1.5 * std::sin(a), z + 0.25}, {1.72 * std::cos(a + 0.05), 1.72 * std::sin(a + 0.05), z - 0.15}, 0.018, 0.008, 0.06, 3);
        }
        Scene::bar(rick, {0, 0, 2.6}, {0.08, 0.04, 4.0}, 0.07, 0.05, 0.05, 5);
    }
};

}  // namespace board::areas
