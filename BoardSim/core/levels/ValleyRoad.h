// The long way off the mountain, steeper than anything before it: down past walls that rear up beside it and trees that fold in from the sides,
// over holes that burst open right across the way and have to be flown, and out to where the road begins. There the valley stands
// up with everything in it, and comes over the top until the way down is its ceiling, and rolls right side up again. Only ridden in the campaign.
#pragma once
#include "../Layout.h"
namespace board::levels_ {

inline Layout valleyRoad() {
    const double top = 28;  // degrees, of the first steep pitch
    const Road road({{0, 0}, {130, 24, 60}, {250, -26, 60}, {330, -10, 40}, {420, 28, 56}, {505, 10, 50}, {590, -24, 54}, {660, 0, 50}, {730, 17, 26}, {766, 0, 26}, {811, -17, 24}, {842, 0, 24}, {905, 26, 56}, {980, 8, 50}, {1070, -28, 60}, {1160, -8, 50}, {1250, 10, 60},
                     {1400, -12, 60}, {1500, 12, 60}, {1590, -12, 60}, {1690, 0, 60}, {1770, 17, 60}, {1855, -17, 60}, {1940, 0, 56}, {2010, 14, 60}, {2110, -14, 60}, {2210, 14, 60}, {2310, -12, 60}, {2410, 0, 60}}, 2560);
    Layout l;
    l.length = std::floor(road.drop());
    l.remote = true;
    l.wild = {9, 0.2, 0, 6.4, false};
    const auto x = [&](double along) { return road.x(along); };
    // Steep pitches with a breather after each, as a ridge falls away in steps. The bends are in the breathers.
    std::vector<Curve::Key> pitch{{0, 8}, {16, 10}, {27, 25}, {50, 24}, {x(90), 17}, {x(150), 17}};
    const auto steep = [&](double from, double to, double most, double before = 14) { pitch.push_back({x(from), before}); pitch.push_back({x(from + 26), most}); pitch.push_back({x(to - 26), most}); pitch.push_back({x(to), before}); };
    steep(180, 285, top, 16);
    steep(330, 440, top + 1);
    steep(470, 580, top + 1);
    for (auto [s, v] : {std::pair{650.0, 17.0}, {680, 21}, {900, 22}, {930, 14}}) pitch.push_back({x(s), v});
    steep(940, 1050, top + 2);
    steep(1090, 1200, top + 2.5);
    for (auto [s, v] : {std::pair{1260.0, 13.0}, {1460, 14}, {1520, 22}, {1660, 23}, {1730, 14}, {2280, 13}, {2330, 21}, {2430, 21}, {2490, 12}, {2560, 9}}) pitch.push_back({x(s), v});
    l.pitch = pitch;
    const double w = 6;
    const Curve wide{{0, 26}, {x(90), 20}, {x(150), w + 2}, {x(190), w}, {x(1200), w}, {x(1260), 7}, {x(1460), 6.5}, {x(1530), 5}, {x(1690), 5}, {x(1750), 6.5}, {x(2260), 6.5}, {x(2330), 5}, {x(2450), 5}, {x(2530), 12}, {l.length, 14}};
    std::vector<Curve::Key> half, left, right;
    for (double s = 0; s <= road.length(); s += 6) {
        if (!half.empty() && x(s) < half.back().x + 0.5) continue;
        const double turns = (road.heads(s + 10) - road.heads(s - 10)) / 20, bend = std::min(1.0, std::fabs(turns) / 0.012), in = std::min(1.0, std::max(0.0, (s - 100) / 80));
        half.push_back({x(s), wide(x(s)) + 0.8 * bend});
        const double base = 0.6 * in;
        left.push_back({x(s), base + (turns > 0 ? 0.3 * bend * in : 0)});  // a wall outside each bend
        right.push_back({x(s), base + (turns < 0 ? 0.3 * bend * in : 0)});
    }
    l.half = half; l.bankLeft = left; l.bankRight = right;
    l.flat = {{0, 18}, {x(110), 12}, {x(170), 2.5}, {x(2450), 2.5}, {x(2540), 9}};
    l.shoulder = 5;
    l.woods = {{0, 0.1}, {x(120), 0.2}, {x(160), 0.9}, {x(1190), 0.95}, {x(1250), 0.45}, {x(1470), 0.4}, {x(1540), 0.75}, {x(2450), 0.75}, {x(2540), 0.2}};
    l.snow = mix(surfaces::groomed, surfaces::medium, 0.3);
    l.besides = 1;
    l.beside = surfaces::medium;
    l.heaveHalf = 10;
    // One new thing at a time: the first pitch is only steep, beside the second a wall also comes up, and no tree folds while one does or shortly before the first hole.
    l.walls(x(340), x(436), 1, 45, 24);
    l.walls(x(472), x(580), -1, 42, 22);
    // Where a wall stands the floor beside it breaks away, so the wall is the way (Josh, 2027-01-02). Beside the first a strip of it is left, beside the second none.
    l.brinks.push_back({x(368), x(386), x(410), x(426), -1, -3.5, 30, 3, true});
    l.brinks.push_back({x(524), x(540), x(556), x(568), 1, -6, 30, 3, true});
    // Trees at the edge of the woods fold in and leave a little more than half of the run.
    const auto tree = [&](double s, double hand, double shake, double folds) { l.snaps.push_back({x(s), hand * (wide(x(s)) + 6.5), -hand, shake, folds}); };
    tree(318, 1, 0.9, 0.3);
    tree(930, 1, 0.75, 0.26);
    tree(1016, -1, 0.7, 0.25);
    tree(1172, 1, 0.65, 0.24);
    // Holes from one side of the run to the other. What is thrown out of each has set as a wave before it, and that is the way over.
    const auto hole = [&](double s, double wide_, double deep, double ramp) {
        Charge c{x(s), 0, wide_, deep};
        c.hangs = true;
        c.ramp = ramp;
        c.across = 7.6 / (0.55 * wide_);  // the wave at full height from one edge of the run to the other, so that nobody comes to a hole without one
        c.pit = 13;
        l.charges.push_back(c);
    };
    // The first is smaller and has 80 m to itself on either side, as this is where the player learns what a miss costs.
    hole(712, 4.0, 2.2, 1.3);
    hole(793, 4.4, 2.5, 1.4);
    hole(864, 4.8, 2.8, 1.25);
    const double a = x(1470), b = x(2010);
    // The rest of the valley stands up on end, with the road and the cars on it.
    Fold wall{a - 320, a};
    wall.rise = Curve::through({{a, 0}, {a + 40, 9}, {a + 80, 27}, {a + 160, 72}, {a + 200, 91}, {a + 250, 100}});
    // It folds back over the rider and levels out above the way they came, low enough to know somebody up there.
    Fold ceiling{a + 210, b - 30};
    ceiling.rise = Curve::through({{b, 0}, {b + 12, 10}, {b + 80, 180}, {b + 96, 200}, {b + 140, 200}, {b + 176, 174}, {b + 290, 146}, {b + 320, 142}});
    ceiling.view = {{a + 290, 0}, {a + 430, 16}, {b - 30, 16}, {b + 30, 4}, {b + 84, 4}, {b + 140, 14}, {b + 180, 14}, {b + 260, 0}};
    // Then it rolls right side up. That puts the way they came under their own snow, where it can go.
    Fold over{b - 25, b + 125};
    over.bank = Curve::through({{b + 150, 0}, {b + 180, 9}, {b + 290, 171}, {b + 320, 180}});
    over.rights = true;
    l.folds = {wall, ceiling, over};
    l.straight = {{b - 30, a + 255}, {b + 365, b + 320}};
    l.sights = {{Sight::Lot, a + 118, 38, 0, 1, 0, -0.40}, {Sight::Lot, b + 400, -38, 3.14159265358979, 1, 0, 0.24}};
    l.sections = {{0, "The Valley Road", "The long way off the mountain. It gets steep in a hurry."},
                  {x(180), "Steep", "Set your edge early. It eases off at the bottom."},
                  {x(330), "Walls", "One side is coming up, and the floor is going. Get up on the wall and hold it."},
                  {x(660), "Holes", "Straight at the wave, and off the top of it. There's no way around."},
                  {x(900), "Steeper", "Set your edge early and look for the open side. There's an edge to drop off, or go around it."},
                  {a - 320, "The road", "Almost there."},
                  {1190, "The slot", "Around with the bend, or straight down between the trees."},
                  {a, "On end", "It rides like any other slope. Don't fall."},
                  {b, "Over the top", "Keep going. You'll stick."},
                  {b + 140, "Right side up", "It rolls over. Go straight and let it carry you."}};
    l.wander(road.line, 0.8, 1, 1);
    // On the long breather the run splits: around with the bend, or straight down a slot between the trees, as fast as the pitch above it left them.
    // At the head of each of the last two pitches the wind has left an edge across half of the run, on one side and then on the other: off it, or round it.
    l.ledges.push_back({914, l.line(914) - 10, l.line(914) - 0.5, 0.9, 8});
    l.ledges.push_back({1067, l.line(1067) + 0.5, l.line(1067) + 10, 1.1, 8});
    l.crossing("the-slot", "The Slot", "Straight and narrow. Come in slow or come in brave.", 1216, 1384, {{1246, 13}, {1274, 16.5}, {1308, 11}, {1345, 21}}, 4);
    l.mouth();
    return l;
}

}  // namespace board::levels_
