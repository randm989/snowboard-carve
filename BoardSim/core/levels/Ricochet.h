// To change this run, change Levels/ricochet.json. That is what is ridden. What is here is only left for when that file is missing or can't be read.
// An old bobsled track that nobody has looked after. Every bend has a high wall outside, with what is left of its planks along the top,
// and it throws you across to the next. The straights between are where the sleds ran: glazed, so stay flat on them and turn on the walls.
// Tracks built from snow each winter, as in St. Moritz, name their bends, and so does this one. It winds after Switchback at Stowe, a
// blue: 13 degrees along the run and 9 to 16 from place to place. Real tracks are much gentler, 5 or 6 on average, for a sled needs less.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout ricochet() {
    const Road road({{0, 0}, {45, 47.5, 64}, {130, -43.2, 64}, {235, 32.4, 62}, {300, -49.7, 64}, {430, 47.5, 64}, {520, 0, 70}, {690, -54, 70}, {805, 58, 84}, {945, -58, 104}, {1015, 43.2, 64}, {1105, -58, 70}, {1265, 0, 76},
                     {1385, 51.8, 70}, {1485, -43.2, 64}, {1565, 54, 68}, {1685, -48.6, 70}, {1805, 36.7, 70}, {1885, 0, 74}}, 1975);
    Layout l;
    l.length = std::floor(road.drop());
    l.wild = {7, 0.2, 0.3, 4.7, false};
    l.side = 40;
    const auto x = [&](double along) { return road.x(along); };
    // Steep between the bends, and eased off into each.
    const double bends[] = {45, 130, 235, 300, 430, 690, 805, 945, 1015, 1105, 1385, 1485, 1565, 1685, 1805};
    std::vector<Curve::Key> pitch;
    for (double s = 0; s <= road.length(); s += 6) {
        if (!pitch.empty() && x(s) < pitch.back().x + 0.5) continue;
        double calm = 0;
        for (const double at : bends) { const double t = std::max(0.0, 1 - std::fabs(s - at + 15) / 45); calm = std::max(calm, t * t * (3 - 2 * t)); }
        const double ends = std::min(1.0, std::min(s / 70, (road.length() - s) / 90));
        const double drop = std::max(0.0, std::min(1.0, (62 - s) / 36));  // the sleds were pushed off down a ramp
        pitch.push_back({x(s), 8 + ends * (5 - 4 * calm) + 16 * drop * drop * (3 - 2 * drop)});
    }
    l.pitch = pitch;
    // A wall outside each bend: on the right where the run turns from right to left.
    std::vector<Curve::Key> half, left, right;
    // Low where one of the ways goes over it, out or back in.
    const auto door = [](double at) { double most = 0; for (const double d : {281.0, 400.0, 602.0, 712.0}) { const double t = std::max(0.0, std::min(1.0, 2 - std::fabs(at - d) / 16)); most = std::max(most, t * t * (3 - 2 * t)); } return most; };
    for (double s = 0; s <= road.length(); s += 6) {
        if (!half.empty() && x(s) < half.back().x + 0.5) continue;
        const double turns = (road.heads(s + 10) - road.heads(s - 10)) / 20, bend = std::min(1.0, std::fabs(turns) / 0.035);
        const auto near = [&](double at) { const double t = std::max(0.0, 1 - std::fabs(s - at) / 60); return t * t * (3 - 2 * t); };
        half.push_back({x(s), 7.2 + 2.4 * bend + 6 * std::max(0.0, 1 - s / 60) + 6 * std::max(0.0, 1 - (road.length() - s) / 90) + 9 * near(600) + 5 * near(1330)});
        left.push_back({x(s), 0.12 + (turns > 0 ? 0.72 * bend : 0)});
        right.push_back({x(s), 0.12 + (turns < 0 ? 0.72 * bend : 0) * (1 - 0.75 * door(x(s)))});
    }
    l.half = half; l.bankLeft = left; l.bankRight = right;
    l.flat = 3;
    l.shoulder = 4;
    l.woods = {{0, 0.5}, {x(100), 0.9}, {615, 0.9}, {630, 0.35}, {680, 0.35}, {695, 0.9}, {x(1880), 0.9}, {l.length, 0.35}};
    l.besides = 1;
    l.beside = surfaces::medium;
    l.sections = {{0, "The start", "An old bobsled track. Let each wall throw you to the next one."},
                  {x(150), "The first straight", "It's glazed where the sleds ran. Flat board, then turn on the wall."},
                  {x(270), "The Snake", "Ride up the outside, turn high, and come off it early."},
                  {x(530), "Over or under", "Through the hill, or around it."},
                  {x(880), "The Horseshoe", "One long wall, all the way around. Stay on it."},
                  {x(1185), "Under the bridge", "The railway goes over. Set up early for what's behind it."},
                  {x(1285), "The Leap", "Straight off the lip. The far side drops away."},
                  {x(1420), "Last bends", "Quick feet. Don't let it straighten you out."},
                  {x(1880), "The run-out", "Let it run."}};
    // Where the sleds ran straight.
    for (const double at : {182.0, 368.0, 752.0, 1628.0}) l.patches.push_back({x(at - 13), x(at + 7), -60, 60, surfaces::ice(), 0.38, 5});
    l.flowJump(x(1330), -3, 7, {12, 1.7, 1.4, 0.5, 2});
    l.fallAway(x(1330), {5, 18, 28, 36, 12, 16});
    l.wander(road.line, 0.8, 1, 1);
    l.tunnel(x(575), 11);
    // Where a sled that didn't make the bend went on: over the wall and down through the trees, across the track where it comes back, and out on its other
    // side. The track swings one way and these the other.
    l.crossing("crew-path", "The Crew's Path", "How the track crew got down. Over the wall, across the track, and in again on the left.", 263, 522, {{288, 11.6}, {319, 4}, {353, -9}, {385, -20}, {416, -25}, {454, -30}, {488, -23.6}}, 7.5);
    l.mouth();
    l.crossing("breakout", "The Breakout", "Where a sled missed the bend and kept going. It crosses the track, then meets it again.", 560, 807, {{600, -10}, {636, -16}, {676, -30}, {712, -38}, {746, -29}, {778, -20}}, 9);
    l.mouth();
    // Nothing stands in the Horseshoe.
    const BitMix of{0.5, 0.3, 2.6, 0, 1.3, 0.9, 1, 0, 0.8, 0.9, 1, 0.5, 0.2, 0.2};
    l.breakUp(75, x(872), 42, 7, of);
    l.breakUp(x(1030), l.length - 30, 42, 9, of);
    // The Leap, and the four small lips that landed hardest, get snow that falls away for as long as a fast rider flies. Changed only
    // now, so that everything placed above stays where it was.
    l.jumps.back().shape = {16, 2.2, 0.6, 0.20, 10};
    l.jumps.back().side = 9;
    for (const auto& [at, turned] : {std::pair{367.0, 1.0}, {1082.0, 1.0}, {1507.0, 0.6}, {1925.0, 1.0}}) {
        const auto lip = std::find_if(l.bits.begin(), l.bits.end(), [where = x(at)](const Bit& b) { return b.kind == Bit::Lip && std::fabs(b.x - where) < 3; });
        if (lip == l.bits.end()) continue;
        l.jumps.push_back({lip->x, lip->y, lip->half, {10, 1.3, 0.7, 0.18, 6}, 8, turned * lip->yaw});
        l.bits.erase(lip);
    }
    l.strew(75, x(872), 30, 2, of, 3.2);
    l.strew(x(1030), l.length - 40, 30, 3, of, 3.2);
    l.strew(l.ways[0], 34, 8, of);
    // Snow has blown in on the inside of some bends and nobody has ridden it down: the short way is slow there, and in the others it isn't.
    for (const auto& [at, from, deep] : {std::tuple{130.0, 0.0, true}, {300.0, 1.5, false}, {690.0, 0.0, false}, {805.0, -1.0, true}, {1015.0, 1.0, true}, {1105.0, 0.0, false}, {1485.0, 0.0, true}, {1565.0, 1.5, false}, {1805.0, 0.0, true}}) {
        const double side = road.heads(at + 20) > road.heads(at - 20) ? 1 : -1, a = side * from, b = side * 16;
        for (double q = at - 30; q < at + 30; q += 6) { const double mid = l.line(x(q + 3)); l.patches.push_back({x(q), x(q + 6), mid + std::min(a, b), mid + std::max(a, b), deep ? surfaces::medium : surfaces::chopped, 1, 1.5}); }  // in short pieces, so that it swings with the track
    }
    // Planks along the top of each wall, and a gap here and there where they have gone.
    int piece = 0;
    for (const double at : bends) for (double s = at - 24; s < at + 26; s += 5) {
        const double turns = (road.heads(s + 10) - road.heads(s - 10)) / 20;
        if (std::fabs(turns) < 0.012 || ++piece % 6 == 0) continue;
        const int side = turns > 0 ? -1 : 1;
        if (std::any_of(l.ways.begin(), l.ways.end(), [&](const Way& w) { return x(s) > w.x0 && x(s) < w.x1 && std::fabs(w.line(x(s)) - l.line(x(s)) - side * (l.half(x(s)) + 2.6)) < w.half(x(s)) + 3; })) continue;  // broken through
        l.sights.push_back({Sight::Boards, x(s), side * (l.half(x(s)) + 2.6), road.heads(s) + (side < 0 ? 3.14159265358979 : 0), 1, 0, side * -0.2});
    }
    // Dark where it's glazed, so that it shows from the bend above.
    for (const double at : {182.0, 368.0, 752.0, 1628.0}) for (const auto& [on, off] : {std::pair{-9.0, -1.6}, {-3.0, 1.2}, {3.0, -0.8}})
        l.sights.push_back({Sight::BlackIce, x(at + on), off, road.heads(at + on), 1.5 + 0.1 * on / 3, 0.04, -std::atan((l.pitch(x(at + on)) / 57.3) * std::cos(road.heads(at + on)))});
    l.sights.push_back({Sight::Trestle, x(1240), 0, road.heads(1240)});
    l.sights.push_back({Sight::Sled, x(1190), l.half(x(1190)) + 3.0, road.heads(1190) + 1.4, 1.9, 0.25, 0.12});
    return l;
}

}  // namespace board::levels_
