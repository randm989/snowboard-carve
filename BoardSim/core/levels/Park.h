// Flat boards on metal, and quiet landings. Boxes wind down the left, jumps run down the right.
// The first box is wide, low and has only snow round it. After that a bed of bare rock lies right
// across the run at every box, longer each time, and the boxes and jumps are the ways over it.
// Between them the hill leans, so a rider must use an edge to get back to the next box and then
// let go of it in time.
// Below that the two ways become one and cross over: up a quarter pipe on the left, over to one on the right, and at the bottom
// a last box, or a last jump, whichever the rider did not take before.
// It goes down through the locals' backyards, one after another, through a gap in every fence.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout park() {
    Layout l;
    l.length = 690;
    l.startY = -6;
    // Quick at first, then easy up to each lip, and steeper where the bigger jumps land.
    l.pitch = {{0, 27}, {10, 27}, {26, 4}, {46, 4.5}, {56, 14}, {64, 14}, {80, 6.5}, {102, 7}, {115, 8.5}, {121, 18}, {136, 18}, {152, 7.5}, {165, 7.5}, {184, 8}, {192, 21}, {206, 21}, {222, 5.5}, {250, 6.5}, {262, 10}, {270, 11}, {280, 32}, {314, 32}, {336, 5}, {366, 6}, {385, 9.5}, {545, 9.5}, {572, 9}, {592, 9}, {599, 20}, {614, 20}, {630, 7}, {690, 5}};
    l.tilt = {{120, 0}, {134, 0.06}, {148, 0}, {197, 0}, {209, -0.068}, {223, 0}};
    // The line runs over the boxes, and straight up to each for 20 m or more.
    l.line = {{0, -6}, {56, -6}, {92, -12}, {119, -12}, {148, -6}, {188, -6}, {226, -11}, {265, -11}, {305, -9}, {345, -7}, {425, -5}, {500, 5}, {560, -5}, {612, -5}, {690, 0}};
    l.half = {{0, 8}, {275, 8}, {305, 14}, {350, 14}, {390, 13}, {540, 13}, {570, 9}, {690, 9}};
    struct Way { double box, y, len, width, lip, jumpLen, jumpHigh, deck, landing, jumpWide, rock; };  // a box, the jump beside it, and how far the rock goes on
    for (const Way& w : {Way{45, -6, 9, 3.2, 50, 7, 1.15, 4.5, 12, 5, 0}, {109, -12, 9, 4, 115, 10, 1.9, 6.5, 19, 6, 2.2}, {175, -6, 10, 3.6, 184, 12, 2.4, 9, 24, 6, 8}, {248, -11, 14, 3, 270, 14, 2.05, 11, 44, 7, 11}}) {
        const double jumps = 6, side = w.width / 2, lane = w.jumpWide / 2;
        l.box(w.box, w.y, w.len, w.width, 0.18);
        l.tabletop(w.lip - w.jumpLen, w.lip, w.deck, w.landing, jumps, w.jumpWide, w.jumpHigh);
        l.tables.back().side = 2;
        // Two poles at every lip and at the near end of every box.
        for (double s : {-1.0, 1.0}) {
            l.poles.push_back({w.box, w.y + s * (side + 0.8)});
            l.poles.push_back({w.lip, jumps + s * (lane + 0.5)});
        }
        if (w.rock <= 0) continue;
        const double from = w.box + 1, to = from + w.rock, edge = 22;
        l.rockBed(from, to, -edge, w.y - side - 0.6);
        // The middle way, for the first two beds: a rail, two bars wide and then a single one.
        const bool railed = w.box < 200;
        if (railed) {
            const double y = w.box < 150 ? -2.5 : 0, clear = 1.1, at = from - 4;
            l.rail(at, y, w.rock + 7.5, 0.3, w.box < 150 ? 0.6 : 0.2);
            for (double s : {-1.0, 1.0}) l.poles.push_back({at, y + s * 1.2});
            l.rockBed(from, to, w.y + side + 0.6, y - clear);
            l.rockBed(from, to, y + clear, jumps - lane - 0.2);
        } else l.rockBed(from, to, w.y + side + 0.6, jumps - lane - 0.2);
        l.rockBed(from, to, jumps + lane + 0.2, edge);
        // Trees stand close together past both ends of it.
        for (double y = edge + 1.5; y < 42; y += 3)
            for (double s : {-1.0, 1.0})
                for (double x : {0.0, 5.0}) l.tree(from + x + 1.5 * std::sin(y * 3 + x), s * y);
    }
    // The second yard: a wall on each side to ride up and turn on, then one more box beside one more jump.
    for (auto [x, side] : {std::pair{398.0, -1}, {480.0, 1}}) l.quarters.push_back({x, x + 62, side * 13.0, -side, 2.6, 46 / 57.29577951308232, 2.5, 9, 0, 18, 20});
    // Across from each wall there is something else to take instead: a small jump off a woodpile of snow, then a long low rail like a garden wall.
    l.flowJump(436, 6.5, 5, {10, 1.35, 0.6, 0.18, 6});
    l.rail(496, -7, 12, 0.3, 0.4);
    for (double s : {-1.0, 1.0}) l.poles.push_back({496, -7 + 1.3 * s});
    l.box(585, -5, 10, 3, 0.18);
    l.tabletop(582, 592, 6.5, 19, 6, 6, 1.7);
    l.tables.back().side = 2;
    for (double s : {-1.0, 1.0}) for (auto [x, y] : {std::pair{585.0, -5 + 2.3 * s}, {592.0, 6 + 3.5 * s}}) l.poles.push_back({x, y});
    // Trees part the two ways below the last rocks. The hill carries a flat board there, and rock
    // alone does not stop a fast one.
    for (int i = 0; i < 11; ++i) l.tree(271 + 2.5 * (i % 3), -7 + 0.65 * i);
    // Trees along both sides show how the hill leans.
    for (auto [x, y] : {std::pair{121.0, -32.0}, {134, 28}, {139, 23}, {149, -27}, {153, -34}, {166, 27}, {197, -34}, {213, 26}, {217, -29}, {223, -36}, {239, 30}, {283, 27}, {290, -27}, {312, 24}})
        l.tree(x, y);
    // One yard after another, each with a plank fence at its lower end, open where the run goes through, and the house it belongs to.
    constexpr double pi = 3.14159265358979;
    for (double x : {92.0, 160.0, 240.0, 360.0, 556.0}) for (int side : {-1, 1}) for (int k = 0; k < (x > 300 ? 3 : 4); ++k)
        l.sights.push_back({Sight::Boards, x + 0.8 * std::sin(3.0 * k + x), side * (x > 300 ? l.half(x) + 9 + 5.1 * k : (side < 0 ? 23 : 17) + 5.1 * k) - (x > 300 ? 0 : l.line(x)), pi / 2 + 0.05 * std::sin(5.0 * k + x)});
    for (auto [x, y] : {std::pair{72.0, -27.0}, {140, 29}, {222, -29}, {338, 27}, {428, -31}, {470, 33}, {522, -29}, {574, 27}, {628, -25}}) l.sights.push_back({Sight::Cottage, x, y - l.line(x), y < 0 ? pi : 0});
    for (auto [x, y] : {std::pair{84.0, 19.0}, {351.0, -25.0}, {452.0, 25.0}, {548.0, 22.0}, {604.0, -20.0}}) l.sights.push_back({Sight::Snowman, x, y - l.line(x), y > 0 ? -0.9 : -2.2, 1.2});
    for (auto [x, y] : {std::pair{34.0, 15.0}, {342, -28}, {470, 26}}) l.sights.push_back({Sight::Sled, x, y - l.line(x), 1.2, 1.6, 0.2});
    for (double x = 26; x < l.length; x += 66) for (int side : {-1, 1}) l.sights.push_back({Sight::Lamp, x + (side > 0 ? 33 : 0), side * (x > 380 && x < 560 ? 27.0 : side < 0 ? 23.0 : 18.0) - l.line(x)});
    l.sections = {{0, "Boxes left, jumps right", "Stay flat on metal. Any edge will slide out.", "Go straight on metal. You can't turn on it."},
                  {58, "Over the rocks", "Finish your turn early. There's a rail up the middle: hit it dead straight, flat base."},
                  {118, "The hill leans", "Hold a light edge, then let it go before the box.", "Steer against the hill, then straighten out before the box."},
                  {188, "The other way", "Same again, on the other edge. The next box is long and skinny.", "Same again, the other way. The next box is long and skinny."},
                  {340, "The second yard", "Wall on the left or jump on the right. Then rail on the left or wall on the right."},
                  {548, "One more of each", "Box on the left, jump on the right. Take the one you skipped."}};
    l.strew(320, 576, 24, 1);
    return l;
}

}  // namespace board::levels_
