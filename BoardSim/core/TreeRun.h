// The shape of a run that riders have carved between trees: a tread one rider wide, dug into the snow, with a
// bank on the outside of every bend, and at the end a dip and a small kicker. Used by the open mountain and by
// the Tree Run level. Standard C++17, no engine dependency. All lengths in metres.
#pragma once
#include <algorithm>
#include <cmath>

namespace board {

struct TreeRunShape {
    double tread = 0.40;      // half the width of the flat floor
    double dig = 0.42;        // how deep the floor lies in the snow
    double bend = 1.00;       // how far out from the floor the wall steepens
    double side = 0.45;       // slope of the wall inside a bend and along a straight
    double share = 1.50;      // slope of a bank at its top, against the pull of its bend
    double steepest = 1.00;   // slope of a bank
    double lift = 0.55;       // how far the tightest banks rise above the snow around
    double roll = 0.06;       // rise between two bends, and fall into each
    double dip = 0.38;        // how far the last dip lies below the floor
    double lip = 0.36;        // how far the kicker stands above the snow around
    double ramp = 9, into = 13;  // length of the kicker, and of the way down into the dip before it
    double behind = 1.2;      // and of its back
    double reach = 4.6;       // nothing changes further out than this

    // Slope of the bank for a bend of `sharp` 1/m taken at a speed.
    double bank(double sharp, double speed) const { return std::max(side, std::min(steepest, share * speed * speed * std::fabs(sharp) / 9.81)); }
    double risen(double slope) const { return lift * ease((slope - side) / (steepest - side)); }

    // Height against the snow around, `out` metres from the middle toward the outside of the bend. `floor` is that of the tread.
    double across(double out, double slope, double floor) const {
        const bool outer = out > 0;
        const double r = std::fabs(out) - tread;
        if (r <= 0) return floor;
        const double steep = outer ? slope : side, top = std::max(floor, outer ? risen(slope) : 0.0);
        const double wall = floor + (r < bend ? steep * r * r / (2 * bend) : steep * (r - bend / 2));
        const double soft = 0.16, t = std::max(0.0, std::min(1.0, 0.5 + 0.5 * (top - wall) / soft));
        const double high = top + (wall - top) * t - soft * t * (1 - t);  // the wall runs smoothly into its top
        const double crest = tread + (top - floor) / steep + bend / 2;  // where the wall meets its top
        return high * (1 - ease((std::fabs(out) - crest - 0.3) / 1.5));
    }
    // How much of the ground the run decides at `out`, 0 to 1. Further out the hill's own shape comes back.
    double hold(double out) const { return 1 - ease((std::fabs(out) - 2.4) / (reach - 2.4)); }
    // How firmly it is packed there.
    double packed(double out, double slope) const { return 1 - ease((std::fabs(out) - tread - (out > 0 ? 0.6 + 1.0 * ease((slope - side) / 0.3) : 0.6)) / 0.7); }

    // The floor `left` metres before the lip, against the snow around. Behind the lip it falls away.
    double floorAt(double left) const {
        if (left < 0) return lip * (1 - ease(-left / behind));
        if (left > ramp + into) return -dig;
        if (left > ramp) return -dig - dip * ease((ramp + into - left) / into);
        const double t = 1 - left / ramp;
        return -dig - dip + (lip + dig + dip) * t * t;
    }
    static double ease(double t) {
        t = std::max(0.0, std::min(1.0, t));
        return t * t * (3 - 2 * t);
    }
};

}  // namespace board
