// Opening week: one long run on snow that was made last night. The guns stand along it and still run, and nobody has pushed out what they
// left, so whales of snow lie all the way down. First they are carved round, then flown off one by one, and at the end one after another.
// Between those stretches the run is let go of on purpose: an old cat track, and a glade where the snow fell by itself.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout topToBottom() {
    Layout l;
    l.length = 1540;
    l.wild = {16, 0.8, 0.5, 7.7, false, 0.25};
    l.pitch = {{0, 24}, {26, 24}, {62, 13}, {115, 10}, {145, 8}, {180, 16}, {330, 16.5}, {368, 9}, {430, 8.5}, {478, 9}, {508, 17}, {535, 17}, {560, 13.5}, {690, 14}, {735, 9}, {795, 10.5},
               {840, 12}, {865, 11.5}, {940, 11}, {970, 7}, {1020, 9}, {1085, 9}, {1125, 17}, {1255, 17}, {1290, 13.5}, {1385, 14}, {1400, 16}, {1435, 15}, {1490, 8}, {1540, 5}};
    l.line = {{0, 0}, {65, 8}, {130, -7}, {178, 5}, {220, -6}, {262, 6}, {304, -6}, {346, 4}, {392, 0}, {425, 7}, {462, -7}, {500, 0}, {690, 0}, {735, -8}, {785, 8},
              {820, 0}, {860, -7}, {900, 7}, {940, -4}, {980, 0}, {1030, 8}, {1085, -6}, {1128, 5}, {1172, -7}, {1216, 7}, {1260, -3}, {1290, 0}, {1410, 0}, {1470, 8}, {1540, 0}};
    l.half = {{0, 15}, {70, 19}, {135, 14}, {180, 17}, {330, 17}, {375, 11}, {430, 7.5}, {470, 8}, {515, 14}, {560, 14.5}, {670, 14.5}, {735, 12}, {780, 13}, {825, 15}, {880, 14}, {945, 15}, {985, 11}, {1040, 14}, {1090, 12}, {1140, 18}, {1255, 18}, {1290, 16.5}, {1420, 17}, {1470, 15}, {1540, 13}};
    l.bankLeft = l.bankRight = {{0, 0.15}, {40, 0.3}, {120, 0.3}, {170, 0.2}, {340, 0.2}, {400, 0.4}, {475, 0.4}, {520, 0.12}, {690, 0.12}, {740, 0.45}, {780, 0.45}, {815, 0.1}, {950, 0.1}, {990, 0.35}, {1100, 0.35}, {1140, 0.15}, {1410, 0.12}, {1460, 0.35}, {1540, 0.1}};
    l.flat = {{340, 0}, {425, 2}, {475, 2}, {520, 0}};
    l.woods = {{0, 0.5}, {150, 0.6}, {350, 0.75}, {480, 0.8}, {530, 0.6}, {780, 0.6}, {820, 0.9}, {950, 0.9}, {990, 0.55}, {1400, 0.55}, {1540, 0.3}};
    // It fell by itself in the glade. Under a gun that blew all night right across the run it is ice.
    l.patches = {{810, 955, -45, 45, surfaces::powder}, {1048, 1078, -45, 45, surfaces::ice(), 0.55}};
    // A whale: long, round, and never quite even, for the wind shifts while it grows. The gun that made it stands beside the run and still blows at it.
    // A gun is half as large again as a real one, stands close by, and blows across and a little down the hill, so that whoever comes sees it from the side.
    const auto stand = [&](double x, int side) { l.sights.push_back({Sight::Gun, x, side * (l.half(x) + 4.0), side * -1.3, 1.5}); };
    const auto whale = [&](double x, double off, double high, double long_, double wide, int gun) {
        const double y = l.line(x) + off;
        l.mounds.push_back({x, y, long_, wide, high});
        l.mounds.push_back({x + 0.45 * long_, y - 0.3 * wide * gun, 0.6 * long_, 0.65 * wide, 0.22 * high});
        // White on white hides them from above, so bamboo stands along the back of each, as patrol puts it there.
        for (double t : {-0.45, 0.0, 0.45, 0.9}) l.poles.push_back({x + t * long_, y - 0.3 * wide * gun * std::max(0.0, t)});
        if (gun) stand(x - 5, gun);
    };
    // One to fly off, in the middle of the run. Its back goes on down for a long way, so whoever comes over it lands softly.
    const auto launch = [&](double x, double high, int gun) {
        l.jumps.push_back({x, l.line(x), 1.2, {12, high, 0.16, 0.22, 6}, 11.5});
        for (double back : {0.0, 9.0}) for (double s : {-1.0, 1.0}) l.poles.push_back({x - back, l.line(x) + s * 6.4});
        stand(x - 5, gun);
    };
    // The first one lies alone in the open. Then four to go round, or over.
    whale(98, 9, 1.35, 13, 7, 1);
    whale(199, -11, 1.9, 13, 7, -1);
    whale(241, 11, 2.0, 13, 7, 1);
    whale(283, -11, 2.1, 14, 7, 0);
    whale(325, 11, 2.0, 13, 7, 1);
    // Two in the middle of the steepest pitch, straight down it. There is room to go by.
    launch(550, 2.2, 1);
    launch(660, 2.2, -1);
    // All of it together: three to swing round, then three in a row.
    whale(1150, -11, 2.0, 13, 7, -1);
    whale(1194, 11.5, 2.1, 13, 7, 1);
    whale(1238, -11, 2.2, 14, 7, 0);
    launch(1296, 2.2, 1);
    launch(1345, 2.2, -1);
    launch(1394, 2.3, 1);
    stand(1058, 1);
    // Loose trees either side of the way through the glade.
    for (auto [x, y] : {std::pair{834.0, 5.0}, {850, -13}, {863, 5}, {876, -14}, {888, 13}, {901, -5}, {916, 11}, {932, -14}}) l.tree(x, y);
    for (double x : {65.0, 135.0, 180.0, 392.0, 430.0, 510.0, 735.0, 815.0, 985.0, 1044.0, 1125.0, 1285.0, 1470.0, 1530.0}) l.gate(x);
    l.sections = {{0, "Opening week", "They made snow all night, and nobody's pushed it out yet."},
                  {165, "Whales", "Big piles, left and right. Carve around them, or ride up one.", "Big piles, left and right. Go around them, or ride up one."},
                  {375, "The old cat track", "Quiet feet now. Small edges, early.", "Small turns, early."},
                  {510, "Whale jumping", "Two big ones, right down the middle. Stay low and let it carry you over."},
                  {785, "Through the trees", "Real snow in here. Spot the gaps and turn before you reach them."},
                  {1015, "Under the gun", "Blown to ice across here. Set your edge before it, then hold still.", "Blown to ice across here. Finish your turn first, then ride it out."},
                  {1120, "All of them at once", "Around three, then straight over three. The last one's the biggest."},
                  {1450, "Down to the lodge", "That was the last of them. Easy turns home."}};
    // From the summit the left side is open to the valley. The drop is low, so that nobody who rides over it with the beginner's help is thrown.
    l.brinks = {{30, 70, 130, 330, -1, 6, 3}};
    l.sights.push_back({Sight::Balloon, 235, -95, 0.4, 1, 42});
    // The gondola that came up here once.
    for (const Sight& s : {Sight{Sight::Gondola, 1482, 27, 0.5, 1.8, -0.3, 0.22}, {Sight::Gondola, 1490, 32, 2.3, 1.8, -0.1, -0.12}, {Sight::Gondola, 1501, 28, 1.2, 1.8, -0.5, 0.3}}) l.sights.push_back(s);
    // Two more ways down, that swing over the run and back like the other strand of a rope. While the run goes one way they go the other.
    const std::vector<Curve::Key> hose{{318, 0}, {382, 22}, {440, 0}, {500, -25}, {548, -25}, {608, 0}, {668, 25}, {740, 0}}, lodge = Layout::strand(775, 116, {-26, 26, -26});
    l.wander(Layout::parted({{0, 0}, {55, 0}, {170, 34}, {335, 44}, {430, 10}, {520, -20}, {695, -30}, {780, -12}, {930, 8}, {1000, 12}, {1100, -10}, {1140, -20}, {1280, -34}, {1430, -34}, {1540, 26}}, {lodge}));
    // The pipe that feeds the guns runs under the first.
    l.weave("hose-road", "Hose Road", "Over the run and back, along the pipe that feeds the guns. Look uphill where you cross.", hose, 7.5);
    l.mouth();
    for (double x : {385.0, 520.0, 690.0}) l.sights.push_back({Sight::Lamp, x, l.ways.back().line(x) - l.line(x) + 8.6});
    l.sights.push_back({Sight::House, 400, l.ways.back().line(400) - l.line(400) + 17, -0.5, 0.9});
    l.weave("lodge", "Lodge Road", "In and out of the trees, over the run twice. Look uphill before you cross.", lodge, 6);
    l.tunnel(832, 11);
    l.breakUp(376, 505, 34, 1, {});
    l.breakUp(690, 1100, 46, 8, {});
    l.breakUp(1440, l.length - 40, 50, 3, {});
    l.strew(130, 540, 26, 4);
    l.strew(660, 1130, 26, 4);
    l.strew(1420, l.length - 40, 30, 3);
    l.strew(l.ways[0], 34, 5);
    l.strew(l.ways[1], 34, 7);
    l.bits.erase(std::remove_if(l.bits.begin(), l.bits.end(), [](const Bit& b) { return b.kind == Bit::Beam && std::fabs(b.x - 991) < 2; }), l.bits.end());  // it lay where the hill leans
    return l;
}

}  // namespace board::levels_
