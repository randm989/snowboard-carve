// The shape of a jump that lands downhill, for runs that are ridden for their flow. It is one long bump: a
// run up that ends straight, a crest rounded about as a slow rider would fly, and a far side that goes on down at one slope until it
// eases out into the hill. Whoever is faster than that leaves the snow at the crest and comes down along the far side. With a
// `gap` the snow between is scooped out, so that there are two bumps and the back of the second is the landing.
// Standard C++17, no engine dependency. All lengths in metres; heights and slopes are against the hill it stands on.
#pragma once
#include <algorithm>
#include <cmath>

namespace board {

struct Rise {
    double run = 7;       // length of the run up
    double high = 0.75;   // height of the lip
    double crest = 0.4;   // how sharply the crest is rounded, 1/m. A rider at v leaves it if v * v * crest is more than gravity
    double steep = 0.30;  // slope of the landing
    double foot = 2.0;    // how long it takes to ease out
    double gap = 0;       // from the lip to the top of the second bump, or 0 for one long one
    double scoop = 0;     // how deep the snow between them is taken out
    double deck = 0;      // m that the top goes on level, so that the landing stands as tall as the lip and can be seen as one. For small kickers

    double second = 0;    // height of the second top, `gap` m past the lip, or 0 for the shapes above. Higher than the lip makes a step over, level with it
                          // a table top and lower a step down: the three jumps that Canada Snowboard's guide to cross courses builds most
    double notch = 0;     // how deep the snow drops right behind the lip, before it goes to the second top

    double soft() const { return 0.5 * run; }  // how much of the run up is curved
    double up() const { return high / (run - soft() / 2); }  // slope at the lip
    double rounded() const { return (up() + steep) / crest; }  // length of the crest
    double lands() const { return high + rounded() * (up() - steep) / 2; }  // height where the landing begins
    double back() const { if (second > 0) { const double r = steep / crest; return gap + r + std::max(0.0, second - r * steep / 2 - steep * foot / 2) / steep + foot; } return deck + rounded() + std::max(0.0, lands() - steep * foot / 2) / steep + foot; }  // from the lip to its end
    // Height `past` metres beyond the lip.
    double at(double past) const {
        if (past <= -run || past >= back()) return 0;
        if (past <= 0) { const double t = past + run, s = soft(); return t < s ? up() * t * t / (2 * s) : up() * (t - s / 2); }
        double z;
        if (second > 0) {
            if (past < gap) {
                const double t = past / gap, drop = std::min(1.0, past / 0.8);
                return high - notch * drop + (second - high + notch) * t * (2 - t);
            }
            const double on = past - gap, r = steep / crest, left = back() - past;
            if (on < r && left > foot) return second - crest * on * on / 2;
            return left < foot ? steep * left * left / (2 * foot) : steep * (left - foot / 2);
        }
        const double r = rounded(), level = deck > 0 ? std::min(up() / crest, r) : r, left = back() - past;
        const double on = past < level ? past : past < level + deck ? level : past - deck;  // the deck is where the crest is level
        if (on < r) z = high + up() * on - crest * on * on / 2;
        else z = left < foot ? steep * left * left / (2 * foot) : steep * (left - foot / 2);
        if (past < gap) { const double s = std::sin(3.14159265358979 * past / gap); z -= scoop * s * s; }
        return z;
    }
};

}  // namespace board
