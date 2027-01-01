// The way down in the campaign on which nothing stays the way it was. It begins as an ordinary blue, narrow and winding with something in
// the way at every bend. Then trees fold across it, waves come up where it was smooth, and a wide open hill falls in and
// the run goes on underneath. Missions.h says when each of those may happen, by where they lie here.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout easyStreet() {
    const Road road({{0, 0}, {50, 40, 50}, {140, -42, 54}, {250, 34, 50}, {318, 0, 50}, {452, -46, 54}, {540, 40, 54}, {650, -20, 56}, {740, 26, 60}, {830, -28, 60}, {930, 24, 60}, {1020, -26, 60}, {1100, 0, 56},
                     {1170, 40, 54}, {1260, -40, 54}, {1360, 30, 50}, {1425, -22, 50}, {1485, 0, 50}, {1650, -38, 54}, {1740, 34, 54}, {1810, 0, 50}, {1935, 30, 54}, {2012, -32, 56}, {2085, 20, 50}, {2135, 0, 40},
                     {2260, 42, 54}, {2360, -42, 56}, {2460, 0, 60}}, 2580);
    Layout l;
    l.length = std::floor(road.drop());
    l.wild = {7, 0.2, 0.3, 2.9, false};
    l.side = 40;
    const auto x = [&](double along) { return road.x(along); };
    const double lip = x(392);
    l.pitch = {{0, 10}, {8, 12.3}, {38, 11.5}, {x(60), 9.5}, {x(240), 9}, {lip - 40, 11}, {lip - 9, 13}, {lip + 2, 20}, {lip + 22, 18}, {lip + 62, 10.5}, {x(540), 10}, {x(650), 14}, {x(750), 10.5}, {x(1100), 11}, {x(1190), 9.5}, {x(1430), 9.5}, {x(1495), 12.8}, {x(1625), 12.8}, {x(1700), 8}, {x(1738), 8.5}, {x(1765), 11.8}, {x(1812), 11.5}, {x(1842), 8.5}, {x(1890), 8.5}, {x(1950), 10}, {x(2110), 10.5},
               {x(2160), 14.5}, {x(2260), 16}, {x(2360), 14.5}, {x(2430), 10}, {x(2480), 9}, {l.length, 6.5}};
    std::vector<Curve::Key> half, left, right;
    const Curve wide{{x(0), 13}, {x(60), 7.6}, {x(690), 7.6}, {x(750), 8}, {x(1090), 8}, {x(1150), 8}, {x(1370), 8}, {x(1430), 7.5}, {x(1495), 8.5}, {x(1650), 8.5}, {x(1690), 7.5}, {x(1770), 8}, {x(1815), 14.5}, {x(1842), 14.5}, {x(1872), 10.5}, {x(1925), 9.6}, {x(2110), 9.2},
                     {x(2160), 11.5}, {x(2400), 11.5}, {x(2480), 8}, {x(2550), 14}};
    for (double s = 0; s <= road.length(); s += 6) {
        if (!half.empty() && x(s) < half.back().x + 0.5) continue;
        const double turns = (road.heads(s + 10) - road.heads(s - 10)) / 20, bend = std::min(1.0, std::fabs(turns) / 0.035);
        const bool under = s > 1840 && s < 2160;
        half.push_back({x(s), wide(x(s)) + (under ? 0 : 1.8 * bend)});
        left.push_back({x(s), 0.12 + (turns > 0 ? 0.5 * bend : 0) + (under ? 0.15 : 0)});  // a wall outside each bend
        right.push_back({x(s), 0.12 + (turns < 0 ? 0.5 * bend : 0) + (under ? 0.15 : 0)});
    }
    l.half = half; l.bankLeft = left; l.bankRight = right;
    l.flat = 3;
    l.shoulder = 3;
    l.woods = {{0, 0.5}, {x(100), 0.9}, {x(2480), 0.9}, {l.length, 0.35}};
    l.besides = 1;
    l.beside = surfaces::medium;
    l.sections = {{0, "Easy Street", "One long blue, all the way down."}, {112, "First bend", "Around to the left, or straight on through the trees."}, {2010, "Last bend", "Around to the right, or straight down over a drop."}};

    const auto tree = [&](double s, double side, double shake, double folds, double back = 0.8) { l.snaps.push_back({x(s), side * (wide(x(s)) + back), -side, shake, folds}); };
    tree(1182, 1, 1.0, 0.32, 3.0);
    tree(1324, -1, 0.9, 0.30);
    tree(1356, 1, 0.9, 0.28);
    // From straight behind, waves are one thin line on white snow. So these come rolling up from further down, taller on the way, with a wash on their near side.
    l.waves(x(1505), 3, 40, 2.0, 120);
    l.heaves.back().comes = 100;
    l.seaFrom = x(1470); l.seaTo = x(1665);
    l.hollow(x(1842), x(2130));
    // The first gap of the campaign, small, at the end of a straight and down a short steep pitch, so an ordinary speed is enough.
    l.flowJump(lip, 0, 13, {10.5, 1.2, 0.45, 0.42, 3});
    l.notches = {{lip + 0.5, 2.0, 14, 6}};
    // What the roof of it stands on.
    const auto pillar = [&](double s, double off, double r) { l.features.push_back({Feature::Boulder, x(s) - r, x(s) + r, off - r, off + r, 5, surfaces::rock}); l.features.back().drawn = false; };
    pillar(1950, -5.6, 0.9);
    pillar(2005, 6.1, 0.8);
    pillar(2070, -5.2, 0.9);
    pillar(2106, 5.6, 0.8);

    l.wander(road.line, 0.8, 1, 1);
    // Twice the run swings out to one side and back, and a narrow way goes straight on instead: shorter, steeper, and trees close on both sides.
    // The first is a taste of it. The second is down the steepest part, over a drop.
    l.crossing("straight-on", "Straight On", "Narrow, and quicker than the bend.", 162, 292, {{186, 22}, {210, 28}, {238, 20}, {266, 27}}, 4);
    l.mouth();
    l.crossing("the-short-end", "The Short End", "Steep and narrow, with a small drop. The run goes around.", 2052, 2236, {{2095, -6.5}, {2140, -9}, {2190, -5}}, 5.5);
    l.mouth();
    l.ledges.push_back({2136, -16, -2, 0.8, 9});
    // Where the others have come to grief and it goes straight for a moment: three swells in a row, to pump, or to go off the first and land on the back of the second.
    l.rollers = {{984, 3, 19, 0.45}};
    const BitMix of{1, 1.2, 2.2, 0, 1, 0.7, 0.6, 0.4, 0.8, 0.9, 0.7, 0.4, 0.5, 0.4};
    l.breakUp(25, lip - 45, 25, 14, of);
    l.breakUp(lip + 60, x(690), 25, 10, of);
    l.breakUp(x(730), 960, 48, 3, {0.6, 0.8, 0.8, 0, 0.6, 0.8, 0.8, 0, 0.7, 0.4, 0.4, 0.4, 0.4, 0.4});  // room for the others to come to grief on their own
    l.breakUp(x(1120), x(1455), 34, 8, of);
    l.breakUp(x(1645), x(1790), 30, 5, of);
    l.breakUp(x(2260), l.length - 40, 28, 11, of);
    // Everybody cuts these corners, so the snow inside them is heaped up and slow. Around is longer, and nearly as quick.
    l.insides(60, lip - 30, 2, 0.008, surfaces::churned); l.insides(lip + 70, x(1480), 4, 0.008, surfaces::churned);
    l.insides(x(1660), x(1800), 1, 0.008, surfaces::churned); l.insides(x(2200), x(2480), 3, 0.008, surfaces::churned);
    // Nothing to hit where the ways part: people look further down there.
    l.bits.erase(std::remove_if(l.bits.begin(), l.bits.end(), [](const Bit& b) { return b.x > 2070 && b.x < 2100; }), l.bits.end());
    return l;
}

}  // namespace board::levels_
