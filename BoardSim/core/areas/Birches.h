// Birch woods. One of the four areas in Areas.h: y from -1500 to 0.
//
// Bare pale trunks on ground that never lies still: knolls, dips and short benches, a gully that swings
// from side to side, and firs wherever cold air settles. The tightest lines of the mountain are here.
#pragma once

namespace board::areas {

struct Birches : Plain {
    enum { First = Thing::Own + 1 * ownThings, Bowed = First, Woodpile, Swing, Sled, Lodgings, Sauna, Lantern };  // its own kinds of thing, up to ownThings of them
    const char *name = "The Birches", *wayIn = "Paperbark";

    // ---------- the ground ----------
    static double gully(double x) { return -1010 + 30 * std::sin((x - 3700) / 58) + 20 * std::sin((x - 3700) / 151); }
    static constexpr double cupX = 5140, cupY = -905;  // a round hollow that a block of ice left when it melted
    static double inGully(double x, double y) { return x < 3560 || x > 4860 ? 0 : (1 - grow::ease((std::fabs(y - gully(x)) - 3) / 17)) * grow::ease((x - 3580) / 200) * grow::ease((4840 - x) / 240); }
    // The knolls and dips, without what is steep.
    double rolling(double x, double y) const {
        const double wx = x + 30 * grow::noise(x / 210, y / 210, 131), wy = y + 30 * grow::noise(x / 190, y / 190, 132);
        const double knoll = grow::noise(wx / 74, wy / 60, 133), swell = grow::noise(wx / 160, wy / 95, 134);
        return 10 * grow::noise(wx / 640, wy / 230, 135) + (2.7 * swell + 2.4 * grow::ease(1.5 * knoll) - 1.8 * grow::ease(-1.5 * knoll)) * (1 - 0.8 * inGully(x, y));
    }
    double shape(double x, double y) const {
        double z = rolling(x, y) + 0.45 * grow::noise(x / 34, y / 34, 136) + 0.08 * grow::noise(x / 21, y / 21, 25);
        // Benches: here and there the slope eases for some forty metres, then makes up for it.
        const double along = (x + 40 * grow::noise(x / 170, y / 80, 137)) / 82, t = along - std::floor(along), where = grow::ease(1.7 * grow::noise(x / 230, y / 150, 138));
        z += 1.5 * where * (grow::ease(t / 0.68) - grow::ease((t - 0.68) / 0.32));
        // The gully, deep enough to ride up one wall and then the other.
        z -= 5.2 * inGully(x, y);
        if (std::fabs(x - cupX) < 40 && std::fabs(y - cupY) < 40) z -= 4.2 * (1 - grow::ease((std::hypot(x - cupX, y - cupY) - 5) / 23));
        return z;
    }
    // Above 0 where the ground lies lower than what is round it, m.
    double dip(double x, double y) const { return (rolling(x + 32, y) + rolling(x - 32, y) + rolling(x, y + 32) + rolling(x, y - 32)) / 4 - rolling(x, y); }

    // ---------- the forest ----------
    double forest(double x, double y) const {
        const double glade = grow::noise(x / 150, y / 95, 139), hole = grow::ease((dip(x, y) - 0.9) / 0.9);
        double f = 0.68 + 0.80 * glade + 0.22 * grow::noise(x / 46, y / 46, 140);
        f += hole * (0.85 - f) * 0.8;  // the hollows are thick
        return std::max(0.03, std::min(0.95, f));
    }
    void tree(double x, double y, uint32_t luck, uint8_t& kind, float& size) const {
        const double low = dip(x, y), cup = std::hypot(x - cupX, y - cupY), chance = double((luck >> 4) & 1023) / 1024;
        if (cup < 48 || chance < grow::ease((low - 0.7) / 0.9) * 0.92) {  // firs, taller where they stand together
            if (kind > 3) kind = 1;
            size *= cup < 48 ? 1.2f : 1.05f;
            return;
        }
        if (kind == 3 && chance > 0.86) return;  // a little fir under the birches now and then
        const float grown = kind == 3 ? 0.62f : kind == 4 ? 1.5f : 1.0f;  // saplings, and a few old ones
        kind = 6;
        size *= grown * float(1.0 + 0.22 * grow::noise(x / 120, y / 120, 141));
    }

    // ---------- the lines ----------
    template <class Finder> void lines(Finder& finder) const {
        const int home = finder.trail("Homeward");
        finder.find({"Paperbark", false, 56, 3060, 4650, home, home, 0, 0, 0, 0.14, 50, 0.048, {{3480, -230}, {4080, -310}}});
        decltype(Finder::Wish::through) down;  // the gully's floor
        for (double x = 3780; x < 4700; x += 60) down.push_back({x, gully(x)});
        finder.find({"The Cradle", false, 44, 3080, 5900, -1, -1, -960, -960, 0, 0.14, 62, 0.040, down});
        finder.find({"Every Last Birch", false, 30, 3050, 5940, -1, -1, -720, -640, 0, 0.14, 38, 0.060, {{5140, -872}}});
        finder.find({"Quickstep", false, 34, 3560, 4460, home, home, 0, 0, 0, 0.14, 34, 0.072, {{4000, -215}}});
        finder.find({"Cross-Stitch", false, 28, 4720, 5640, home, home, 0, 0, 0, 0.14, 36, 0.066, {{5180, -240}}});
        finder.find({"Hopscotch", false, 24, 3040, 5100, -1, -1, -440, -470, -540, 0.14, 42, 0.056});
        finder.find({"Silverside", false, 22, 3040, 5850, -1, -1, -1250, -1200, 0, 0.14, 80, 0.031, {{4150, -1240}}});
        finder.find({"Under the Firs", false, 12, 3240, 5060, finder.trail("Silverside"), finder.trail("Silverside"), 0, 0, -1130, 0.14, 46, 0.052});
        finder.find({"Thimble", false, 18, 4860, 5640, finder.trail("The Cradle"), finder.trail("The Cradle"), 0, 0, -1300, 0.14, 33, 0.076});
        finder.find({"Hare's Errand", false, 8, 4500, 5930, finder.trail("Hopscotch"), home, 0, 0, 0, 0.14, 44, 0.054, {{5300, -340}}});
        finder.find({"The Long Thaw", false, 14, 3260, 4900, home, finder.trail("Every Last Birch"), 0, 0, -560, 0.14, 56, 0.042});
    }

    // ---------- the places ----------
    // A spot on the line exactly where it runs, weave and all.
    template <class Maker> static typename Maker::Spot on(const Maker& m, const char* line, double share, int more = 0) {
        for (const auto& t : m.m_.trails) {
            if (t.name != line) continue;
            const size_t i = size_t(std::max(4, std::min(int(t.points.size()) - 5, int(share * double(t.points.size())) + more)));
            const auto &a = t.points[i - 3], &b = t.points[i + 3];
            const double l = std::hypot(b.x - a.x, b.y - a.y);
            return {t.points[i].x, t.points[i].y, (b.x - a.x) / l, (b.y - a.y) / l, true};
        }
        return {};
    }
    template <class Maker> void places(Maker& m) const {
        lanterns(m);
        bends(m);
        bowing(m);
        sleepers(m);
        woodpile(m);
        swing(m);
        breath(m);
        sled(m);
        lodgings(m);
        cup(m);
        sauna(m);
        gullyWalls(m);
    }

    // Snowballs stacked round a candle, as children make them. They show the way in from the wide run.
    template <class Maker> static void lanterns(Maker& m) {
        if (!on(m, "Paperbark", 0.1).good) return;
        for (int i = 0; i < 7; ++i) {
            const auto s = m.shift(on(m, "Paperbark", 0, 70 + 17 * i), 0, i % 2 ? 3.6 : -3.6);
            m.put(Thing::Kind(Lantern), s, i * 0.7, 0.95 + 0.1 * (i % 3));
            m.block(s, 0.4, 0.4, m.m_.bare(s.x, s.y) + 0.6);
            m.open(s, 2.5);
        }
        m.found("Lantern Walk", on(m, "Paperbark", 0, 121), 12, Place::Oddity, 0.7, 0.4, 5);
    }

    // The outside of every turn is banked, as if all who came before had leaned on the same spots.
    template <class Maker> static void bends(Maker& m) {
        const auto s = on(m, "Quickstep", 0.5);
        if (!s.good) return;
        const auto& t = *std::find_if(m.m_.trails.begin(), m.m_.trails.end(), [](const auto& o) { return o.name == "Quickstep"; });
        const int middle = int(t.points.size() / 2), reach = 95;
        m.cut(s, reach, [&](double u, double v, double z) {
            if (std::fabs(v) > 40) return z;
            const double x = s.x + s.fx * u - s.fy * v, y = s.y + s.fy * u + s.fx * v;
            double best = 9;
            int at = -1;
            for (int i = std::max(8, middle + int(u * 1.05) - 24); i < std::min(int(t.points.size()) - 8, middle + int(u * 1.3) + 24); ++i) {
                const double d = std::hypot(t.points[size_t(i)].x - x, t.points[size_t(i)].y - y);
                if (d < best) { best = d; at = i; }
            }
            if (at < 0) return z;
            const auto &a = t.points[size_t(at - 2)], &b = t.points[size_t(at + 2)], &c = t.points[size_t(at)];
            const double right = ((y - c.y) * (b.x - a.x) - (x - c.x) * (b.y - a.y)) / std::hypot(b.x - a.x, b.y - a.y);
            const double k = m.m_.bend(t, at, 6), out = k > 0 ? -right : right;
            return z + 0.7 * std::min(1.0, std::fabs(k) / 0.06) * grow::ease((out - 0.9) / 3.4) * grow::ease((8.6 - out) / 4) * grow::ease((reach - std::hypot(u, v)) / 25);
        });
        m.found("The Banked Turns", s, 10, Place::Gully, 0.8, 0.5, 8);
    }

    // Wet snow bent these young birches to the ground one winter, and they grew that way.
    template <class Maker> static void bowing(Maker& m) {
        if (!on(m, "Every Last Birch", 0.3).good) return;
        for (int i = 0; i < 6; ++i) {
            const auto s = on(m, "Every Last Birch", 0.27, i * 8);
            m.put(Thing::Kind(Bowed), s, i % 2 ? 3.14159265 : 0, 1.26 + 0.1 * (i * 5 % 3));
            for (double side : {-4.1, 4.1}) m.block(m.shift(s, 0, side), 0.16, 0.16, m.m_.bare(s.x, s.y) + 1.6);
            m.open(s, 6);
        }
        m.found("The Bowing Birches", on(m, "Every Last Birch", 0.27, 20), 9, Place::Trees, 0.9, 1.8, 6);
    }

    // Six long drifts side by side in a glade, like people asleep under one quilt.
    template <class Maker> static void sleepers(Maker& m) {
        const auto s = m.downhill(m.beside("Hopscotch", 0.36, 14));
        if (!s.good) return;
        m.cut(s, 48, [](double u, double v, double z) {
            double up = 0;
            for (int i = 0; i < 6; ++i) {
                const double w = u + 31 - 12.4 * i - 0.10 * (i % 3 - 1) * v, wide = 5.5 + 2.5 * grow::chance(i, 3, 142), side = v - 3 * (grow::chance(i, 4, 142) - 0.5);
                up += (0.62 + 0.2 * grow::chance(i, 5, 142)) * std::exp(-w * w / 13) * grow::ease((wide + 3 - std::fabs(side)) / 5);
            }
            return z + up;
        });
        for (int i = -5; i <= 6; ++i) m.open(m.shift(s, i * 7.5, 0), 9.5);
        m.found("Six Sleepers", s, 16, Place::Clearing, 0.7, 0.4, 14);
    }

    // Split birch, stacked and forgotten. Snow has drifted level with its top on the uphill side.
    template <class Maker> static void woodpile(Maker& m) {
        const auto s = m.downhill(m.beside("Cross-Stitch", 0.42, 13));
        if (!s.good) return;
        const double ground = m.m_.bare(s.x, s.y) - 0.1, top = ground + 1.3;
        m.cut(s, 22, [&](double u, double v, double z) {
            const double wide = grow::ease((4.9 - std::fabs(v)) / 2.2);
            if (u < 0.35) return z + (top - 0.01 + 0.05 * std::min(0.0, u + 0.8) - z) * wide * grow::ease((u + 17) / 13);
            return z - 0.25 * wide * grow::ease((12 - u) / 9);
        });
        m.m_.things.push_back({Thing::Kind(Woodpile), s.x, s.y, ground, std::atan2(s.fy, s.fx), 1, 0});
        m.block(s, 0.65, 3.0, top, 0, surfaces::powder);
        for (int i = -4; i <= 6; ++i) m.open(m.shift(s, i * 5, 0), 6.5);
        m.found("The Woodpile", s, 13, Place::Oddity, 0.7, 0.8, 4);
    }

    template <class Maker> static void swing(Maker& m) {
        const auto s = m.downhill(m.beside("Hopscotch", 0.62, -13));
        if (!s.good) return;
        m.put(Thing::Kind(Swing), s);
        m.block(m.shift(s, 0, -1.9), 0.3, 0.3, m.m_.bare(s.x, s.y) + 6);
        m.open(s, 9);
        for (int i = 1; i <= 6; ++i) m.open(m.shift(s, i * 9, 0), 7 + i);  // something to look at from it
        m.found("The Swing", s, 10, Place::View, 0.6, 1.5, 3);
    }

    // The wind has built a lip across a glade, and the ground falls away below it.
    template <class Maker> static void breath(Maker& m) {
        const auto s = m.downhill(m.beside("Silverside", 0.30, 17));
        if (!s.good) return;
        m.cut(s, 60, [](double u, double v, double z) {
            const double edge = u - 1.6 * std::sin(v / 7), wide = grow::ease((15 - std::fabs(v)) / 7);  // it curves a little
            const double lip = 0.95 * grow::ease((edge + 24) / 24) * grow::ease((1.8 - edge) / 1.8), below = -0.75 * grow::ease(edge / 1.8) * grow::ease((58 - edge) / 40);
            return z + (lip + below) * wide;
        });
        for (int i = -5; i <= 6; ++i) m.open(m.shift(s, i * 6, 0), 12);
        m.found("Held Breath", s, 15, Place::Gully, 0.8, 0.5, 11);
    }

    // A kick sled, left against a tree by somebody who went on by foot, or meant to be back sooner.
    template <class Maker> static void sled(Maker& m) {
        const auto s = m.beside("Hare's Errand", 0.45, 6);
        if (!s.good) return;
        m.put(Thing::Kind(Sled), s, 0.5);
        m.block(s, 0.8, 0.3, m.m_.bare(s.x, s.y) + 0.7);
        m.open(s, 3.5);
        m.found("The Kick Sled", s, 8, Place::Oddity, 0.4, 0.5, 1.2);
    }

    // Somebody hung a whole street of nest boxes here, and still comes to clean them.
    template <class Maker> static void lodgings(Maker& m) {
        const auto s = m.beside("The Long Thaw", 0.66, 13);
        if (!s.good) return;
        const double at[5][2] = {{0, 0}, {6, 5}, {-5, 6.5}, {4.5, -4.5}, {12, 1}};
        for (int i = 0; i < 5; ++i) {
            const auto q = m.shift(s, at[i][0], at[i][1]);
            m.put(Thing::Kind(Lodgings), q, 2.6 + 1.7 * i, 0.9 + 0.09 * (i * 2 % 5));
            m.block(q, 0.22, 0.22, m.m_.bare(q.x, q.y) + 6);
            m.open(q, 4.5);
        }
        m.found("The Lodgings", s, 13, Place::Trees, 0.6, 2.5, 6);
    }

    // In at the top, round the wall, and out over the low side.
    template <class Maker> static void cup(Maker& m) {
        if (!on(m, "Every Last Birch", 0.7).good) return;
        const typename Maker::Spot s{cupX, cupY, 1, 0, true};
        m.open(s, 21);
        for (int i = -2; i <= 2; ++i) if (i) m.open(m.shift(s, i * 13, 0), 10);
        m.found("The Teacup", s, 18, Place::Clearing, 0.8, 0.5, 20);
    }

    // A barrel with a stove in it and a hole in the ice to jump into. It is warm.
    template <class Maker> static void sauna(Maker& m) {
        const auto s = m.downhill(m.beside("Under the Firs", 0.55, 20));
        if (!s.good) return;
        const double ground = m.m_.bare(s.x, s.y) - 0.5;
        const auto pool = [](double u, double v) { return std::hypot((u - 10) / 5, v / 6.5); };
        m.cut(s, 30, [&](double u, double v, double z) {
            return z + (ground - 0.25 * grow::ease((u - 3.4) / 1.8) - z) * std::max(grow::ease((8 - std::hypot(u, v)) / 4.5), grow::ease((2.0 - pool(u, v)) / 0.8));
        }, [&](double u, double v) { return grow::ease((1.0 - pool(u, v)) / 0.12); });
        m.m_.things.push_back({Thing::Kind(Sauna), s.x, s.y, ground, std::atan2(s.fy, s.fx), 1, 0});
        m.block(s, 1.9, 1.3, ground + 2.5);
        m.block(m.shift(s, 9.3, 1.2), 0.15, 0.4, ground + 0.8);  // the ladder's rails
        for (int i = -1; i <= 3; ++i) m.open(m.shift(s, i * 5, 0), 9);
        const auto light = m.shift(s, 3.6, -2.2);
        m.put(Thing::Kind(Lantern), light);
        m.block(light, 0.4, 0.4, ground + 0.6);
        m.found("The Warm Barrel", s, 14, Place::Hut, 0.9, 1.2, 4);
    }

    template <class Maker> static void gullyWalls(Maker& m) {
        if (!on(m, "The Cradle", 0.5).good) return;
        const double x = 4180;
        for (int i = 0; i < 90; ++i) m.open({3760 + i * 10.0, gully(3760 + i * 10.0), 1, 0, true}, 11);  // clear to the tops of its walls
        m.found("The Cradle's Walls", {x, gully(x), 1, 0, true}, 14, Place::Gully, 0.9, 0.5, 15);
    }

    // ---------- the things ----------
    // Bark: pale, with short dark marks round it.
    template <class Scene, class Shape> static void bark(Shape& s, const Vec3& a, const Vec3& b, double r0, double r1, int marks) {
        Scene::bar(s, a, b, r0, r1, 0.62, 7);
        for (int i = 0; i < marks; ++i) {
            const double t = (i + 0.3 + 0.4 * grow::chance(i, marks, 143)) / marks, r = r0 + (r1 - r0) * t;
            const Vec3 at = a + (b - a) * t;
            Scene::bar(s, at, at + (b - a) * (0.05 / length(b - a)), r * 1.04, r * 1.04, 0.05, 7);
        }
    }
    template <class Scene, class Shape> static void things(Shape* all) {
        // Rooted on the left, its crown held down by the snow on the right. The way through is along x.
        Shape& bowed = all[Bowed];
        const auto bow = [](double t) { const double a = 3.14159265 * (1 - t); return Vec3{0.35 * std::sin(2.4 * t), 3.15 * std::cos(a), -0.35 + 3.75 * std::pow(std::sin(a), 0.72)}; };
        for (int i = 0; i < 12; ++i) {
            const double t = i / 12.0, u = (i + 1) / 12.0, r = 0.15 - 0.009 * i;
            if (i < 9) bark<Scene>(bowed, bow(t), bow(u), r, r - 0.009, 1); else Scene::bar(bowed, bow(t), bow(u), r, r - 0.009, 0.12, 5);
            if (i > 2 && i < 9) Scene::bar(bowed, bow(t) + Vec3{0, 0, r * 0.75}, bow(u) + Vec3{0, 0, r * 0.7}, 0.085, 0.085, 0.86, 5);  // snow along the top
        }
        for (int i = 0; i < 15; ++i) {  // twigs, up where they reached for light and down from the crown
            const double t = 0.36 + 0.041 * i, a = i * 2.4, l = 0.65 + 0.5 * grow::chance(i, 1, 144);
            const Vec3 p = bow(t), mid = p + Vec3{0.45 * l * std::cos(a), 0.30 * l, (t < 0.62 ? 0.55 : 0.1) * l};
            Scene::bar(bowed, p, mid, 0.022, 0.014, 0.08, 3);
            Scene::bar(bowed, mid, mid + Vec3{0.3 * l * std::cos(a + 0.6), 0.25 * l, (t < 0.62 ? 0.4 : -0.5) * l}, 0.014, 0.005, 0.08, 3);
        }

        // 6 m wide and 1.3 m high, the cut ends facing downhill.
        Shape& pile = all[Woodpile];
        Scene::box(pile, {-0.5, -2.92, -0.4}, {0.46, 2.92, 1.16}, 0.04, 0.1);
        for (int row = 0; row < 5; ++row)
            for (int i = 0; i < 21 - row % 2; ++i) {
                const Vec3 end{0.50 + 0.09 * grow::chance(i, row, 146), -2.78 + 0.277 * i + 0.138 * (row % 2), 0.04 + row * 0.238};
                const double size = 0.118 + 0.024 * grow::chance(i, row, 145), pale = 0.5 + 0.28 * grow::chance(i, row, 147);
                for (int k = 0; k < 6; ++k) {
                    const auto rim = [&](int n, double r) { const double a = n * 1.0471976 + row; return end + Vec3{0, r * std::cos(a), r * std::sin(a)}; };
                    Scene::face(pile, end - Vec3{0.012, 0, 0}, rim(k, size) - Vec3{0.012, 0, 0}, rim(k + 1, size) - Vec3{0.012, 0, 0}, {1, 0, 0}, 0.03);
                    Scene::face(pile, end, rim(k, 0.78 * size), rim(k + 1, 0.78 * size), {1, 0, 0}, pale);
                }
            }
        for (double y : {-3.02, 3.02}) Scene::bar(pile, {0.2, y, -0.4}, {0.2, y * 1.02, 1.32}, 0.06, 0.05, 0.08, 5);
        Scene::cap(pile, -0.75, 0.72, -3.05, 3.05, 1.30, 1.27, 0.24);

        // An old birch with one low bough, and a plank on two ropes.
        Shape& swing = all[Swing];
        const Vec3 trunk[] = {{0, -1.9, -0.5}, {0.05, -1.85, 1.6}, {-0.05, -1.95, 3.5}, {0.1, -1.75, 5.6}, {0.05, -1.9, 7.6}, {0.2, -1.8, 10.0}};
        const double fat[] = {0.30, 0.25, 0.21, 0.15, 0.09, 0.02};
        for (int i = 0; i < 5; ++i) { if (i < 4) bark<Scene>(swing, trunk[i], trunk[i + 1], fat[i], fat[i + 1], 3); else Scene::bar(swing, trunk[i], trunk[i + 1], fat[i], fat[i + 1], 0.12, 6); }
        const Vec3 bough[] = {{-0.04, -1.94, 3.3}, {0, -0.6, 3.85}, {0.05, 0.9, 4.0}, {0.1, 2.3, 4.35}, {0.15, 3.3, 5.1}};
        for (int i = 0; i < 4; ++i) {
            Scene::bar(swing, bough[i], bough[i + 1], 0.13 - 0.028 * i, 0.102 - 0.028 * i, i < 2 ? 0.5 : 0.12, 6);
            if (i < 3) Scene::bar(swing, bough[i] + Vec3{0, 0.1, 0.10 - 0.02 * i}, bough[i + 1] + Vec3{0, 0, 0.09 - 0.02 * i}, 0.075, 0.06, 0.86, 5);
        }
        for (double y : {-0.1, 0.5}) Scene::bar(swing, {0.02, y, 3.95}, {0.10, y, 0.62}, 0.016, 0.016, 0.06, 4);
        Scene::box(swing, {-0.05, -0.2, 0.56}, {0.25, 0.6, 0.61}, 0.08, 0.3);
        Scene::cap(swing, -0.06, 0.26, -0.2, 0.6, 0.72, 0.72, 0.12);
        for (int i = 0; i < 16; ++i) {
            const double a = i * 2.4, l = 1.9 - 0.075 * i;
            const Vec3 from = i < 4 ? bough[2] + (bough[4] - bough[2]) * (0.25 * i + 0.2) : Vec3{0.05, -1.85, 3.9 + 0.36 * i}, mid = from + Vec3{0.5 * l * std::cos(a), 0.5 * l * std::sin(a), 0.6 * l};
            Scene::bar(swing, from, mid, 0.04, 0.022, 0.09, 3);
            for (double way : {-0.6, 0.6}) Scene::bar(swing, mid, mid + Vec3{0.4 * l * std::cos(a + way), 0.4 * l * std::sin(a + way), 0.4 * l}, 0.02, 0.005, 0.08, 3);
        }

        // A chair on two long steel runners, pushed along with one foot.
        Shape& sled = all[Sled];
        for (double y : {-0.2, 0.2}) {
            Scene::bar(sled, {-1.15, y, 0.03}, {0.75, y, 0.03}, 0.022, 0.022, 0.04, 4);
            Scene::bar(sled, {0.75, y, 0.03}, {0.98, y, 0.20}, 0.022, 0.018, 0.04, 4);
            Scene::bar(sled, {-0.12, y, 0.03}, {-0.32, y, 1.0}, 0.026, 0.024, 0.06, 5);
            Scene::bar(sled, {0.42, y, 0.03}, {0.36, y, 0.42}, 0.022, 0.022, 0.06, 4);
            Scene::bar(sled, {0.98, y, 0.20}, {0.36, y, 0.40}, 0.016, 0.016, 0.06, 4);
        }
        Scene::bar(sled, {-0.32, -0.32, 1.0}, {-0.32, 0.32, 1.0}, 0.026, 0.026, 0.06, 5);
        for (double z : {0.58, 0.72}) Scene::box(sled, {-0.27, -0.2, z}, {-0.23, 0.2, z + 0.07}, 0.1, 0.4);
        Scene::box(sled, {-0.2, -0.22, 0.40}, {0.44, 0.22, 0.44}, 0.08, 0.3);
        Scene::cap(sled, -0.18, 0.46, -0.23, 0.23, 0.60, 0.58, 0.18);

        // Boxes facing every way, each with its own drift on the roof.
        Shape& lodge = all[Lodgings];
        const Vec3 up[] = {{0, 0, -0.5}, {0.07, 0.03, 2.0}, {-0.03, 0.08, 4.2}, {0.08, 0, 6.2}, {0.12, 0.1, 9.0}};
        for (int i = 0; i < 4; ++i) { if (i < 3) bark<Scene>(lodge, up[i], up[i + 1], 0.21 - 0.045 * i, 0.165 - 0.045 * i, 3); else Scene::bar(lodge, up[i], up[i + 1], 0.075, 0.015, 0.12, 5); }
        for (int i = 0; i < 9; ++i) {
            const double a = i * 2.4 + 0.5, l = 1.6 - 0.1 * i;
            const Vec3 from{0.04, 0.04, 4.0 + 0.45 * i}, mid = from + Vec3{0.5 * l * std::cos(a), 0.5 * l * std::sin(a), 0.7 * l};
            Scene::bar(lodge, from, mid, 0.034, 0.02, 0.09, 3);
            Scene::bar(lodge, mid, mid + Vec3{0.35 * l * std::cos(a + 0.5), 0.35 * l * std::sin(a + 0.5), 0.5 * l}, 0.018, 0.005, 0.08, 3);
        }
        for (int i = 0; i < 5; ++i) {
            const double a = i * 1.75, c = std::cos(a), d = std::sin(a), z = 1.55 + 0.58 * i, w = 0.15 + 0.03 * (i % 3), h = 0.36 + 0.05 * (i * 2 % 3);
            const auto at = [&](double out, double side, double high) { return Vec3{0.02 + c * out - d * side, 0.04 + d * out + c * side, z + high}; };
            const double in = 0.13, front = 0.13 + 2 * w, tone = i % 2 ? 0.34 : 0.08;
            Scene::quad(lodge, at(front, -w, 0), at(front, w, 0), at(front, w, h), at(front, -w, h), {c, d, 0}, tone);
            for (double side : {-1.0, 1.0}) Scene::quad(lodge, at(in, side * w, 0), at(front, side * w, 0), at(front, side * w, h), at(in, side * w, h * 1.18), {-d * side, c * side, 0}, tone * 0.8);
            Scene::quad(lodge, at(in, -w, 0), at(front, -w, 0), at(front, w, 0), at(in, w, 0), {0, 0, -1}, 0.03);
            Scene::bar(lodge, at(front, 0, h * 0.66), at(front + 0.012, 0, h * 0.66), 0.048, 0.048, i % 2 ? 0.01 : 0.75, 8);  // the door
            Scene::bar(lodge, at(front, 0, h * 0.42), at(front + 0.10, 0, h * 0.42), 0.012, 0.012, 0.05, 4);
            for (double lift : {0.0, 0.11}) {  // the roof, and the snow on it
                const double o = 0.05 - lift * 0.3, tint = lift > 0 ? 0.88 : 0.05;
                Scene::quad(lodge, at(in, -w - o, h * 1.2 + lift), at(front + 0.07 + o, -w - o, h * 1.0 + lift), at(front + 0.07 + o, w + o, h * 1.0 + lift), at(in, w + o, h * 1.2 + lift), {0, 0, 1}, tint);
                if (lift > 0) {
                    Scene::quad(lodge, at(front + 0.07 + o, -w - o, h + lift), at(front + 0.07 + o, w + o, h + lift), at(front + 0.12, w + 0.05, h), at(front + 0.12, -w - 0.05, h), {c, d, 0}, 0.8);
                    for (double side : {-1.0, 1.0}) Scene::quad(lodge, at(in, side * (w + o), h * 1.2 + lift), at(front + 0.07 + o, side * (w + o), h + lift), at(front + 0.12, side * (w + 0.05), h), at(in, side * (w + 0.05), h * 1.2), {-d * side, c * side, 0}, 0.8);
                }
            }
        }

        // It lies along x, its door downhill, with a window lit beside it. The hole in the ice is 10 m on.
        Shape& sauna = all[Sauna];
        const int staves = 24;
        for (int i = 0; i < staves; ++i) {
            const double a = i * 6.2831853 / staves, b = a + 6.2831853 / staves, r = 1.18, m = (a + b) / 2, high = std::sin(m);
            const auto at = [&](double x, double t, double size) { return Vec3{x, size * std::cos(t), 1.32 + size * std::sin(t)}; };
            Scene::quad(sauna, at(-1.75, a, r), at(1.75, a, r), at(1.75, b, r), at(-1.75, b, r), {0, std::cos(m), high}, 0.10 + 0.13 * grow::chance(i, 2, 148));
            Scene::face(sauna, at(1.45, a, r), at(1.45, b, r), {1.45, 0, 1.32}, {1, 0, 0}, 0.16);
            Scene::face(sauna, at(-1.6, a, r), at(-1.6, b, r), {-1.6, 0, 1.32}, {-1, 0, 0}, 0.13);
            Scene::quad(sauna, at(1.75, a, r), at(1.75, b, r), at(1.45, b, r - 0.06), at(1.45, a, r - 0.06), {1, 0, 0}, 0.05);
            for (double x : {-1.2, 0.0, 1.2}) Scene::quad(sauna, at(x, a, r + 0.02), at(x + 0.07, a, r + 0.02), at(x + 0.07, b, r + 0.02), at(x, b, r + 0.02), {0, std::cos(m), high}, 0.02);
            if (high > 0.42) {  // snow on its back
                const double ta = 0.27 * std::min(1.0, 3 * std::max(0.0, std::sin(a) - 0.4)), tb = 0.27 * std::min(1.0, 3 * std::max(0.0, std::sin(b) - 0.4));
                Scene::quad(sauna, at(-1.8, a, r + 0.03 + ta), at(1.82, a, r + 0.03 + ta), at(1.82, b, r + 0.03 + tb), at(-1.8, b, r + 0.03 + tb), {0, 0, 1}, 0.86);
                for (double x : {-1.8, 1.82}) Scene::quad(sauna, at(x, a, r), at(x, b, r), at(x, b, r + 0.03 + tb), at(x, a, r + 0.03 + ta), {x, 0, 0}, 0.74);
            }
        }
        for (double x : {-1.2, 1.1}) Scene::box(sauna, {x - 0.12, -0.95, -0.4}, {x + 0.12, 0.95, 0.34}, 0.06, 0.3);
        Scene::box(sauna, {1.45, -0.62, 0.38}, {1.52, 0.12, 2.02}, 0.05, 0.05);
        Scene::box(sauna, {1.46, 0.3, 1.2}, {1.5, 0.78, 1.72}, 0.04, 0.04);
        Scene::quad(sauna, {1.51, 0.34, 1.24}, {1.51, 0.74, 1.24}, {1.51, 0.74, 1.68}, {1.51, 0.34, 1.68}, {1, 0, 0}, 1.0);
        Scene::quad(sauna, {1.53, -0.42, 1.35}, {1.53, -0.08, 1.35}, {1.53, -0.08, 1.8}, {1.53, -0.42, 1.8}, {1, 0, 0}, 1.0);
        Scene::bar(sauna, {-1.1, 0.35, 2.3}, {-1.1, 0.35, 3.35}, 0.09, 0.09, 0.05, 7);
        Scene::bar(sauna, {-1.1, 0.35, 3.42}, {-1.1, 0.35, 3.56}, 0.17, 0.02, 0.05, 7);
        Scene::box(sauna, {1.7, -0.75, -0.3}, {2.3, 0.3, 0.12}, 0.08, 0.7);  // a step, swept
        Scene::bar(sauna, {1.95, 1.0, 0}, {1.95, 1.0, 0.36}, 0.15, 0.19, 0.08, 8);  // and a bucket
        for (int i = 0; i < 12; ++i) {  // the hole, its rim swept into a little bank
            const double a = i * 6.2831853 / 12, b = a + 6.2831853 / 12;
            const auto at = [&](double t, double r, double z) { return Vec3{10 + r * std::cos(t), 0.95 * r * std::sin(t), z - 0.25}; };
            Scene::face(sauna, {10, 0, -0.19}, at(a, 0.95, 0.06), at(b, 0.95, 0.06), {0, 0, 1}, 0.02);
            Scene::quad(sauna, at(a, 0.95, 0.05), at(b, 0.95, 0.05), at(b, 1.12, 0.22), at(a, 1.12, 0.22), {-std::cos(a), -std::sin(a), 0.6}, 0.55);
            Scene::quad(sauna, at(a, 1.12, 0.22), at(b, 1.12, 0.22), at(b, 1.6, -0.05), at(a, 1.6, -0.05), {std::cos(a), std::sin(a), 1}, 0.86);
        }
        for (double x : {9.1, 9.5}) Scene::bar(sauna, {x, 0.75, -0.6}, {x, 1.25, 0.75}, 0.03, 0.03, 0.05, 5);
        for (int i = 0; i < 3; ++i) Scene::bar(sauna, {9.1, 0.93 + 0.12 * i, -0.1 + 0.32 * i}, {9.5, 0.93 + 0.12 * i, -0.1 + 0.32 * i}, 0.025, 0.025, 0.05, 4);

        // Rings of snowballs that close toward the top, with the light coming through between them.
        Shape& lantern = all[Lantern];
        for (int row = 0, n = 8; row < 5; ++row, --n)
            for (int i = 0; i < n; ++i) {
                if (row == 0 && i == 0) continue;  // where the candle went in
                const double a = (i + 0.5 * (row % 2)) * 6.2831853 / n, r = 0.40 - 0.075 * row;
                Scene::ball(lantern, {r * std::cos(a), r * std::sin(a), 0.10 + 0.19 * row}, 0.135, 0.12, 0.70, 5);
            }
        Scene::ball(lantern, {0, 0, 1.0}, 0.13, 0.12, 0.8, 5);
        Scene::bar(lantern, {0, 0, 0}, {0, 0, 0.8}, 0.33, 0.10, 1.0, 8);
    }
};

}  // namespace board::areas
