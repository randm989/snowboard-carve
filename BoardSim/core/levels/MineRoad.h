// An old road down from a mine: shallow and narrow, from one side of the hill to the other and back, with a hairpin at each end.
// Its uphill side is cut into the hill, and riders have worn small kickers into that bank.
// Shaped after the Toll Road at Stowe, a green: 6.6 degrees along the road on a hill of 18, some 70 degrees off straight down, in
// legs of 60 to 700 m, no two alike.
#pragma once
#include "../Layout.h"

namespace board::levels_ {

inline Layout mineRoad() {
    const Road road({{0, 0}, {45, 56, 50}, {190, -60, 54}, {330, 64, 54}, {590, -62, 54}, {760, 52, 54}, {855, -66, 54}, {1110, 63, 54}, {1290, -50, 54}, {1385, 64, 54}, {1600, 0, 60}}, 1690);
    Layout l;
    l.length = std::floor(road.drop());
    l.wild = {6, 0, 0, 3.1, false};
    l.side = 40;
    const auto x = [&](double along) { return road.x(along); };
    // It eases off into each hairpin, and there it is wider, with a wall on the outside.
    const double bends[] = {190, 330, 590, 760, 855, 1110, 1290, 1385};
    std::vector<Curve::Key> pitch, half, left, right;
    for (double s = 0; s <= road.length(); s += 6) {
        if (!half.empty() && x(s) < half.back().x + 0.5) continue;
        double calm = 0, bend = 0;
        for (double at : bends) {
            const double t = std::max(0.0, 1 - std::fabs(s - at + 20) / 60), u = std::max(0.0, 1 - std::fabs(s - at) / 45);
            calm = std::max(calm, t * t * (3 - 2 * t));
            bend = std::max(bend, u * u * (3 - 2 * u));
        }
        const double h = road.heads(s), across = std::min(1.0, std::fabs(h) / 0.9) * (1 - bend), up = 0.42 * across, low = 0.13;  // a cut bank above, and what the plow left below
        const double turns = road.heads(s + 12) - road.heads(s - 12);
        pitch.push_back({x(s), 7.8 - 2.6 * calm});
        half.push_back({x(s), 6.2 + 3.6 * bend + 6 * std::max(0.0, 1 - s / 60) + 5 * std::max(0.0, 1 - (road.length() - s) / 80)});
        left.push_back({x(s), low + (h < 0 ? up : 0) + (turns > 0 ? 0.6 * bend : 0)});
        right.push_back({x(s), low + (h > 0 ? up : 0) + (turns < 0 ? 0.6 * bend : 0)});
    }
    l.pitch = pitch;
    l.half = half; l.bankLeft = left; l.bankRight = right;
    l.flat = 3.2;
    l.shoulder = 2.5;
    l.woods = {{0, 0.5}, {x(120), 0.85}, {x(1560), 0.85}, {l.length, 0.35}};
    l.besides = 1;
    l.sections = {{0, "The mine road", "Shallow and narrow. Look all the way across to the next bend."},
                  {x(150), "Hairpin", "Start the turn early and stay on your edge until you see the road again."},
                  {x(365), "The uphill side", "Little kickers all along the bank. Pop off, land back on the road."},
                  {x(800), "Short legs", "They come quicker now. One turn sets up the next."},
                  {x(1130), "Back across", "Light uphill edge. Pick your kickers."},
                  {x(1590), "The lodge", "Let it run."}};
    l.wander(road.line, 0.85, 1, 1);

    // What there is to ride: `up` is how far toward the uphill side it stands, as a share of half the road.
    const auto put = [&](Bit::Kind kind, double s, double up, double high, double wide, int form = 0, double turn = 0) {
        const double h = road.heads(s), hand = h < 0 ? -1 : 1, off = hand * up * 5.9;
        l.bits.push_back({kind, x(s) - off * std::sin(h), road.y(s) + off * std::cos(h), high, wide, h + turn * hand, int(hand), form});
    };
    const auto kicker = [&](double s, int form = 0) { put(Bit::Lip, s, 0.5, 0.75, 1.7, form); };
    put(Bit::Rolls, 66, 0, 0.24, 3.2);
    kicker(120);
    put(Bit::Log, 250, -0.3, 0.4, 1.6);
    kicker(292, Bit::Skewed);
    put(Bit::Hump, 400, 0.4, 0.6, 1.7);
    put(Bit::Hip, 455, 0.8, 0.8, 2.3, 0, -0.35);
    kicker(510, Bit::StepDown);
    put(Bit::Rolls, 556, 0, 0.26, 3.2, 1);
    put(Bit::Rock, 652, -0.35, 0.6, 1.5);
    kicker(708);
    put(Bit::Hump, 808, 0.2, 0.6, 1.7);
    kicker(915, Bit::Skewed);
    put(Bit::Stump, 962, -0.35, 0.5, 0.5, 1);
    kicker(1012, Bit::Gap);
    put(Bit::Hip, 1066, 0.8, 0.8, 2.3, 0, -0.35);
    kicker(1168);
    put(Bit::Log, 1212, -0.2, 0.42, 1.7, Bit::Sawn);
    kicker(1250, Bit::StepDown);
    put(Bit::Rolls, 1338, 0, 0.26, 3.2, 2);
    kicker(1440);
    put(Bit::Rock, 1488, -0.3, 0.6, 1.5, 1);
    kicker(1540, Bit::Skewed);
    put(Bit::Hump, 1622, 0.2, 0.55, 1.8);
    // Straight down through the trees from one leg to the next, for whoever has had enough of the road.
    const auto cut = [&](const char* key, const char* name, const char* hint, double from, double to) {
        const double y = road.y(from);
        while (to < road.length() && std::fabs(road.y(to) - y) > 1.2) ++to;
        const double x0 = x(from), x1 = x(to);
        l.crossing(key, name, hint, x0, x1, {{x0 + 0.3 * (x1 - x0), y + 4}, {x0 + 0.7 * (x1 - x0), y - 3}}, 4.5).snow = surfaces::powder;
    };
    cut("impatient", "The Impatient Way", "Steep, soft and straight. Skips the whole bend.", 452, 640);
    cut("mule", "Mule Cut", "Drops to the next leg. Slow down before you land on the road.", 980, 1130);
    // The road goes past what it was built for, and later through a clearing.
    l.sights = {{Sight::Mine, x(196), 21, -1.2}, {Sight::Elk, x(1120) + 1, 22, -2.2}, {Sight::Elk, x(1120) + 6, 27, 2.9, 0.9}, {Sight::Elk, x(1120) - 5, 28, -1.4, 0.95}};
    return l;
}

}  // namespace board::levels_
