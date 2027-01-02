// Kenny's Run: one slow shot off a big cliff, then powder, then trees.
// It starts right above a ridge that runs across the whole hill, broken into cliffs with snow chutes between them. Kenny's Cliff is the tallest: broken
// rock at about 75 degrees with a roll of wind-blown snow on top. Riders come to its edge at a crawl, about 10 mph: enough to clear the rocks, and not to
// sail off into the distance. What makes the air is the height. A chute goes down on either side of it, so nobody has to jump.
// Under it the wind has heaped cold, light powder up to the waist. That runs out into about 20 s of open powder, and that into about 20 s of tree run: a
// packed track one rider wide with big banked turns and trees at arm's length, which ends with a kicker back into the open.
// The way the edges run across the hill, as y and x place it, matters to who lands off them: run test_kenny after moving one.
// The heights, the chutes and the slope below are like those of real cliffs of its kind, measured in public terrain data.
#pragma once
#include "../Layout.h"
#include <array>

namespace board::levels_ {

inline constexpr double kennysCliff = 60;  // m down the run, its edge

inline Layout kennysRun() {
    constexpr double edge = kennysCliff, tall = 9.5, rise = 34;  // the snow of the ridge comes up to the edge over that many metres
    constexpr double in = 440;  // where the track through the trees begins
    Layout l;
    l.side = 75;
    l.treeless = true;  // but for the firs planted below and the wood around the tree run
    l.laden = true;
    // Few big turns, held for two to four seconds each, as in Tree Run: right, left, a long right, a straight with a small kicker, right again, and out.
    l.tread = 1.0;
    const Layout::Laid trees = l.treeTurns(in, 0, {{0, 14}, {38, 28}, {-44, 34}, {-44, 3}, {42, 36}, {-18, 34}, {-18, 42, {Piece::Kick, 26, 0.7}}, {46, 36}, {4, 26}, {4, 24}}, 2.8, 5, l.pieces);
    const double out = trees.end, lip = out - 2;
    l.length = out + 110;
    // Down to the edge the hill falls by as much as the ridge comes up, and a little more, so that what is ridden hardly goes down at all.
    std::vector<Curve::Key> falls{{-20, 9}, {0, 9}, {6, 6.6}, {edge - rise - 1.5, 6.2}};
    for (double x = edge - rise; x < edge; x += 3.4) { const double t = (x - edge + rise) / rise; falls.push_back({x, std::atan(0.146 + tall * 6 * t * (1 - t) / rise) * 57.29578}); }
    for (const Curve::Key& k : std::vector<Curve::Key>{{edge - 0.5, 7}, {edge + 1, 36}, {edge + 8, 45}, {edge + 22, 48}, {edge + 34, 46}, {edge + 54, 40}, {edge + 84, 33}, {edge + 114, 26}, {edge + 148, 19},
                                                       {250, 15.5}, {285, 18}, {315, 16}, {345, 17}, {375, 13}, {405, 9}, {in - 10, 7}, {in + 20, 7.5}, {in + 90, 7.5}, {in + 110, 6.5}, {in + 150, 6.5}, {in + 165, 8}, {out - 18, 8}, {out - 1, 11}, {out + 12, 11}, {out + 34, 7}, {900, 6}}) falls.push_back(k);
    l.pitch = Curve(falls);
    l.snow = surfaces::medium;
    const Curve open = Curve::through({{-40, 0}, {1, 0}, {16, 9}, {30, 18}, {edge + 30, 19}, {130, 17}, {200, 8}, {285, -5}, {360, 4}, {415, 0}, {in, 0}, {900, 0}});
    std::vector<Curve::Key> all, sides{{0, 9}, {edge - 12, 8}, {edge + 4, 8}, {edge + 40, 16}, {130, 24}, {360, 24}, {400, 14}, {in - 18, 7}};
    for (double x = -30; x <= 900; x += 1) all.push_back({x, x < in - 10 ? open(x) : trees.line(x)});
    for (double x = in - 6; x < 900; x += 1) sides.push_back({x, std::min(trees.wide(x), 24.0)});
    l.line = Curve::through(all);
    l.half = Curve(sides);
    l.carved = {{in - 12, 0}, {in + 2, 1}};
    l.kicker = lip;
    l.woods = {{0, 0}, {310, 0}, {395, 0.25}, {in - 6, 0.7}, {in + 8, 0.9}, {lip - 4, 0.9}, {lip + 20, 0.25}, {900, 0.25}};
    // Knee deep on top of the cliff, so that a board brings a heap of it along into the air. Any deeper, and a jump let go a metre early drops back into it.
    constexpr Surface heaped{0.06, 0.14, 0.7, 1.4, 0.4, 1, 0};
    l.patches = {{edge + 3, in - 55, -80, 80, surfaces::deep, 0.55, 20}, {edge + 3, 120, -80, 80, surfaces::bottomless, 1, 10, true}, {edge - 18, edge + 1, -14, 11, heaped, 1, 4, true}, {lip + 2, 1100, -90, 90, surfaces::groomed, 0.8, 20}};
    l.wild = {8, 0.5, 0.4, 2.2};

    // The ridge: its edge runs across the whole hill, cliff after cliff, lower down the hill the further left.
    l.ledges.push_back({edge, -16, 14, tall, rise, 4, true, 5, 4});
    l.ledges.back().kick = 0.32;  // a tiny one that somebody dug. It costs a rider at this pace a good metre per second
    l.ledges.push_back({edge + 7, -55, -27.5, 8, rise, 4, true, 6, 6});
    l.ledges.push_back({edge + 20, -84, -63, 5.5, rise, 4, true});
    l.ledges.push_back({edge + 8, 34, 57, 6.5, rise, 4, true, 5, 5});
    l.ledges.push_back({edge - 4, 61, 84, 5.5, 30, 4, true});
    // The chutes are cut into the ridge above its edge and filled in below it, so that the snow bends over slowly enough to stay under a turning rider.
    for (auto [x, y0, y1, heap, spill] : {std::array{edge + 2, -32.0, -12.0, 2.5, 28.0}, {edge, 10, 38.5, 3, 32}, {edge + 12, -67, -51, 2.5, 28}, {edge + 2, 53, 65, 2.5, 28}}) {
        l.ledges.push_back({x, y0, y1, -4, 24, 5}); l.ledges.back().spill = spill;
        l.ledges.push_back({x - 10, y0, y1, heap, 14, 5}); l.ledges.back().spill = 20;  // and a little snow heaped in its mouth, or it would lie flat at the edge and kick
    }
    // What has broken off them, clear of where anybody lands or slides by.
    for (auto [x, y, size] : {std::array{21.0, 52.0, 1.1}, {29, 55, 1.9}, {43, 60, 2.6}, {28, -52, 1.3}, {37, -56, 2.2}, {52, -50, 1.4}, {64, -40, 1.6}, {73, -43, 2.4}, {108, -44, 2.2}, {70, 57, 1.8}, {104, 60, 1.4}}) l.boulder(edge + x, y, size);
    for (auto [x, y, size] : {std::array{188.0, 36.0, 1.5}, {193, 39, 0.9}, {262, -37, 1.7}, {268, -34, 1.0}}) l.boulder(x, y, size);
    // Firs. The last ones stand in small stands, on what the slides leave alone: on the ridge, back from its edge, and beside the slope below.
    const auto stand = [&](double x, double y, int n, double wide, int salt) {
        for (int i = 0; i < n; ++i) { const double a = 2.4 * i + salt, r = wide * std::sqrt((i + 0.4) / n); l.tree(x + 1.2 * r * std::sin(a), y + r * std::cos(a)); if (i % 3 != 2) l.features.back().grown = true; }
    };
    for (auto [x, y, n, wide, salt] : {std::array{-7.0, -42.0, 9.0, 5.5, 8.0}, {0, -34, 4, 2.2, 9}, {4, -69.5, 7, 5, 10}, {-7, 45, 8, 5.5, 11}, {-20, 68.5, 7, 6, 12}, {-20, -62, 7, 6, 13}, {-24, -36, 4, 3, 15}, {22, -58, 3, 2, 16}, {52, -62, 6, 5, 17}, {82, -52, 7, 5, 18},
                                       {45, 66, 6, 5, 19}, {85, 66, 7, 5, 20}, {130, -52, 7, 6, 21}, {146, 62, 7, 5, 22}, {190, -50, 7, 6, 23}, {222, 48, 6, 5, 24}, {262, -50, 8, 6, 25}, {290, 46, 7, 5, 26}}) stand(edge + x, y, int(n), wide, int(salt));
    l.breakUp(200, 350, 42, 7, {1, 0, 0.9, 0, 1, 0.8, 0.6, 0, 0.8, 0.9, 0.8, 0.9, 0.3, 0});

    // Somebody with a camera, below the next cliff on the right and looking up at all of this one: its edge from end to end, its foot and the snow they land in.
    l.photographers.push_back({edge + 46, 42, {{edge, -6, 0.3}, {edge, 6, 0.3}, {edge + 3, 0, 0}, {edge + 16, 0, 0}}, edge - 6, edge + 30, -24, 39, edge + 12, 1});
    // One ride in two or so, somebody else is at the edge too.
    l.photographers.back().lucky = 0.45;
    l.photographers.back().wildX = edge - 0.5;
    l.photographers.back().wildY = -5.5;
    l.photographers.back().denX = edge + 15;
    l.photographers.back().denY = 13;

    l.sections = {{0, "Kenny's Cliff", "Nice and slow. For a flip, let go just before the edge. Easy way's the chute on either side."},
                  {edge + 6, "The powder", "Bottomless in here. Sit back and let it run."},
                  {in - 40, "Into the trees", "Slow down and find the packed track. Let the banks turn you."},
                  {lip + 4, "Out the other side", "Turn around and look at that thing."}};
    return l;
}

}  // namespace board::levels_
