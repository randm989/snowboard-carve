// The way down in the campaign on which nothing stays the way it was. It begins as an ordinary blue, narrow and winding with something in
// the way at every bend. Then trees fold across it, waves come up where it was smooth, and a wide open hill falls in and
// the run goes on underneath. Missions.h says when each of those may happen, by where they lie here.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout easyStreet() {
    const Road road({{0, 0}, {50, 40, 50}, {140, -42, 54}, {250, 34, 50}, {330, -46, 54}, {450, 40, 54}, {560, -20, 56}, {650, 26, 60}, {740, -28, 60}, {840, 24, 60}, {930, -26, 60}, {1010, 0, 56},
                     {1080, 40, 54}, {1170, -40, 54}, {1270, 30, 50}, {1335, -22, 50}, {1395, 0, 50}, {1560, -38, 54}, {1650, 34, 54}, {1720, 0, 50}, {1845, 30, 54}, {1922, -32, 56}, {1995, 20, 50}, {2045, 0, 40},
                     {2170, 42, 54}, {2270, -42, 56}, {2370, 0, 60}}, 2490);
    Layout l;
    l.length = std::floor(road.drop());
    l.wild = {7, 0.2, 0.3, 2.9, false};
    l.side = 40;
    const auto x = [&](double along) { return road.x(along); };
    l.pitch = {{0, 8}, {x(60), 9.5}, {x(240), 9}, {x(330), 14}, {x(450), 10}, {x(560), 14}, {x(660), 10.5}, {x(1010), 11}, {x(1100), 9.5}, {x(1340), 9.5}, {x(1405), 11.5}, {x(1535), 11.5}, {x(1620), 9}, {x(1710), 9.5}, {x(1750), 10}, {x(1800), 8.5}, {x(1860), 10}, {x(2020), 10.5},
               {x(2070), 14.5}, {x(2170), 17}, {x(2270), 16}, {x(2340), 10}, {x(2390), 9}, {l.length, 6.5}};
    std::vector<Curve::Key> half, left, right;
    const Curve wide{{x(0), 13}, {x(60), 7.6}, {x(600), 7.6}, {x(660), 9.5}, {x(1000), 9.5}, {x(1070), 7.6}, {x(1340), 7.6}, {x(1405), 11}, {x(1545), 11}, {x(1590), 8}, {x(1680), 8}, {x(1725), 14.5}, {x(1752), 14.5}, {x(1782), 10.5}, {x(1835), 8.2}, {x(2020), 8.2},
                     {x(2070), 8.5}, {x(2390), 8}, {x(2460), 14}};
    for (double s = 0; s <= road.length(); s += 6) {
        if (!half.empty() && x(s) < half.back().x + 0.5) continue;
        const double turns = (road.heads(s + 10) - road.heads(s - 10)) / 20, bend = std::min(1.0, std::fabs(turns) / 0.035);
        const bool under = s > 1750 && s < 2070;
        half.push_back({x(s), wide(x(s)) + (under ? 0 : 1.8 * bend)});
        left.push_back({x(s), 0.12 + (turns > 0 ? 0.5 * bend : 0) + (under ? 0.15 : 0)});  // a wall outside each bend
        right.push_back({x(s), 0.12 + (turns < 0 ? 0.5 * bend : 0) + (under ? 0.15 : 0)});
    }
    l.half = half; l.bankLeft = left; l.bankRight = right;
    l.flat = 3;
    l.shoulder = 3;
    l.woods = {{0, 0.5}, {x(100), 0.9}, {x(2390), 0.9}, {l.length, 0.35}};
    l.besides = 1;
    l.beside = surfaces::medium;
    l.sections = {{0, "Easy Street", "One long blue, all the way down."}};

    const auto tree = [&](double s, double side, double shake, double folds) { l.snaps.push_back({x(s), side * (wide(x(s)) + 0.8), -side, shake, folds}); };
    tree(1092, 1, 1.0, 0.32);
    tree(1234, -1, 0.9, 0.30);
    tree(1266, 1, 0.9, 0.28);
    l.waves(x(1415), 5, 24, 1.15, 85);
    l.hollow(x(1752), x(2040));
    // What the roof of it stands on.
    const auto pillar = [&](double s, double off, double r) { l.features.push_back({Feature::Boulder, x(s) - r, x(s) + r, off - r, off + r, 5, surfaces::rock}); l.features.back().drawn = false; };
    pillar(1860, -3.4, 0.9);
    pillar(1898, 3.2, 0.8);
    pillar(1942, 4.0, 0.8);
    pillar(1972, -3.6, 0.9);
    pillar(2010, 0.4, 0.8);

    l.wander(road.line, 0.8, 1, 1);
    const BitMix of{1, 1.2, 2.2, 0, 1, 0.7, 0.6, 0.4, 0.8, 0.9, 0.7, 0.4, 0.5, 0.4};
    l.breakUp(25, x(640), 25, 14, of);
    l.breakUp(x(640), x(1000), 48, 3, {0.6, 0.8, 0.8, 0, 0.6, 0.8, 0.8, 0, 0.7, 0.4, 0.4, 0.4, 0.4, 0.4});  // room for the others to come to grief on their own
    l.breakUp(x(1030), x(1365), 34, 8, of);
    l.breakUp(x(1555), x(1710), 30, 5, of);
    l.breakUp(x(2170), l.length - 40, 28, 12, of);
    return l;
}

}  // namespace board::levels_
