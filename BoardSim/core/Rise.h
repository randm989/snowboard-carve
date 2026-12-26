// The shape of a jump that lands downhill, for runs that are ridden for their flow (Josh, 2026-12-26). It is one long bump: a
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

    double soft() const { return 0.5 * run; }  // how much of the run up is curved
    double up() const { return high / (run - soft() / 2); }  // slope at the lip
    double rounded() const { return (up() + steep) / crest; }  // length of the crest
    double lands() const { return high + rounded() * (up() - steep) / 2; }  // height where the landing begins
    double back() const { return rounded() + std::max(0.0, lands() - steep * foot / 2) / steep + foot; }  // from the lip to its end
    // Height `past` metres beyond the lip.
    double at(double past) const {
        if (past <= -run || past >= back()) return 0;
        if (past <= 0) { const double t = past + run, s = soft(); return t < s ? up() * t * t / (2 * s) : up() * (t - s / 2); }
        double z;
        if (const double left = back() - past, r = rounded(); past < r) z = high + up() * past - crest * past * past / 2;
        else z = left < foot ? steep * left * left / (2 * foot) : steep * (left - foot / 2);
        if (past < gap) { const double s = std::sin(3.14159265358979 * past / gap); z -= scoop * s * s; }
        return z;
    }
};

}  // namespace board
