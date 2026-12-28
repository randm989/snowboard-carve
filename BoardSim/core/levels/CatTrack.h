// Quiet feet: a narrow, almost flat road that leans to one side, then the other. A flat board
// slides off its low side; a light uphill edge, held, stays on.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout catTrack() {
    Layout l;
    l.length = 440;
    l.wild = {8, 0.3, 0.25, 5.2};
    l.pitch = {{0, 7}, {40, 5.8}, {440, 5.5}};
    l.line = {{0, 0}, {60, 0}, {115, -3}, {175, -3}, {245, 3}, {310, 3}, {385, -3}, {440, 0}};
    l.half = {{0, 7}, {50, 7}, {110, 5.5}, {235, 5}, {440, 4.7}};
    l.flat = 3.0;
    // Leans right, left, then right again and further, with level road between. Snow is heaped on
    // the high side and drops away on the low side.
    struct Lean { double from, full, until, to, slope; };
    std::vector<Curve::Key> tilt = {{0, 0}}, left = {{0, 0.05}}, right = {{0, 0.05}};
    for (const Lean& n : {Lean{50, 90, 130, 170, 0.035}, Lean{185, 230, 270, 315, -0.06}, Lean{325, 375, 420, 465, 0.075}}) {
        for (const Curve::Key& k : {Curve::Key{n.from, 0}, Curve::Key{n.full, 1}, Curve::Key{n.until, 1}, Curve::Key{n.to, 0}}) {
            tilt.push_back({k.x, k.value * n.slope});
            (n.slope > 0 ? left : right).push_back({k.x, 0.05 + 0.35 * k.value});
            (n.slope > 0 ? right : left).push_back({k.x, 0.05 - (0.05 + 4 * std::fabs(n.slope)) * k.value});
        }
        // Poles along the low edge.
        for (double x = n.from + 15; x < std::min(n.to, l.length); x += 12) l.poles.push_back({x, l.line(x) + (n.slope > 0 ? 1 : -1) * l.half(x)});
    }
    l.tilt = tilt;
    l.bankLeft = left;
    l.bankRight = right;
    l.woods = 0.9;
    l.sections = {{0, "Quiet feet", "Stand tall and look way down the track."},
                  {45, "It leans right", "Hold a light left edge. Don't let the board go flat.", "The hill pulls you right. Keep steering a little left."},
                  {180, "Now left", "Switch to a light right edge and hold it.", "Now steer a little right and hold it."},
                  {320, "The long lean", "Left edge again, a touch firmer, all the way down.", "Left again, a touch more, all the way down."}};
    l.sights = {{Sight::Mine, 196, 21, 1.9}};  // the road went to it once
    l.wander({{0, 0}, {40, 0}, {130, 34}, {190, 46}, {315, -50}, {440, 35}});
    l.crossing("upper", "The Upper Road", "Crosses back over halfway. Look uphill first.", 60, 405, {{150, -20}, {245, 0}, {325, 24}}, 6);
    l.arch(Sight::Bent, 131, 0, 1);
    l.pitchOver(225, 1.0);
    l.breakUp(45, l.length - 30, 50, 14, {});
    return l;
}

}  // namespace board::levels_
