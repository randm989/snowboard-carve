// The shape of a run that riders have carved between trees: a packed tread one rider wide with untouched powder standing
// beside it, so that the line shows as a trench (Josh, 2026-12-26), a bank on the outside of every bend and none anywhere
// else, small jumps on the straights of a longer one, and at the end a dip and a kicker. Also how such a run winds. Used by
// the open mountain and by every level with `carved` in its Layout. Standard C++17, no engine dependency. All lengths in metres.
#pragma once
#include "Rise.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace board {

struct TreeRunShape {
    double tread = 0.50;      // half the width of the flat floor
    double dig = 0.10;        // how deep the floor lies in the snow
    double bend = 1.00;       // how far out from the floor the wall steepens
    double side = 0.12;       // slope of the snow beside a straight, and inside a bend
    double share = 1.50;      // slope of a bank at its top, against the pull of its bend
    double steepest = 1.00;   // slope of a bank
    double lift = 0.55;       // how far the tightest banks rise above the snow around
    double straight = 0.022, bent = 0.080;  // 1/m: no bank below the first, all of it from the second on
    double dip = 0.38;        // how far the last dip lies below the floor
    double lip = 0.62;        // how far the kicker stands above the snow around
    double ramp = 10, into = 13;  // length of the kicker, and of the way down into the dip before it
    // The kicker from the bottom of the dip, and the landing behind it from the snow around. Both have the same slope at the lip.
    Rise kicker{ramp, lip + dig + dip, 1.5, 0.11, 1.8}, beyond{ramp * lip / (lip + dig + dip), lip, 1.5, 0.11, 1.8};
    Rise hop{3.4, 0.60, 2.0, 0.18, 1.4};  // a small jump on the floor: long enough that its far side is the landing
    double hopInto = 3;       // the hollow before that
    double reach = 4.6;       // nothing changes further out than this

    // How much of a bend it is, 0 to 1.
    double bends(double sharp) const { return ease((std::fabs(sharp) - straight) / (bent - straight)); }
    // Slope of the bank for a bend of `sharp` 1/m taken at a speed.
    double bank(double sharp, double speed) const { return bends(sharp) * std::min(steepest, share * speed * speed * std::fabs(sharp) / 9.81); }
    double risen(double slope) const { return lift * ease(slope / steepest); }

    // Height against the snow around, `out` metres from the middle toward the outside of the bend. `floor` is that of the tread.
    // What stands above the snow is `wide` metres wider to each side, for a landing.
    double across(double out, double slope, double floor, double wide = 0) const {
        const bool outer = out > 0;
        const double r = std::max(0.0, std::fabs(out) - tread);
        const double plain = std::max(side, -0.9 * floor);  // a deep dip has sides, or the snow would fall into it
        const double steep = outer ? plain + slope * slope / (slope + plain) : plain,  // no crease where the bank begins
                     top = std::max(floor, outer ? risen(slope) : 0.0);
        const double wall = floor + (r < bend ? steep * r * r / (2 * bend) : steep * (r - bend / 2));
        const double soft = std::max(1e-4, std::min(0.16, top - floor)), t = std::max(0.0, std::min(1.0, 0.5 + 0.5 * (top - wall) / soft));
        const double high = top + (wall - top) * t - soft * t * (1 - t);  // the wall runs smoothly into its top, and both sides begin at the floor
        const double crest = tread + (top - floor) / steep + bend / 2;  // where the wall meets its top
        return high * (1 - ease((std::fabs(out) - crest - 0.3 - wide) / 1.5));
    }
    // How much of the ground the run decides at `out`, 0 to 1. Further out the hill's own shape comes back.
    double hold(double out) const { return 1 - ease((std::fabs(out) - 2.4) / (reach - 2.4)); }
    // How firmly it is packed there.
    double packed(double out, double slope, double wide = 0) const { return 1 - ease((std::fabs(out) - tread - wide - (out > 0 ? 0.6 + 1.0 * ease(slope / 0.6) : 0.6)) / 0.7); }
    // How much of the soft snow that lies beside the run is trodden down there, 0 to 1. What is under it goes on level, so a
    // rider who strays off the line sinks in and doesn't climb a wall. The last kicker stands clear of it.
    double trodden(double out, double slope, double left, double wide = 0) const { return packed(out, slope, wide) * (1 - kick(left)); }

    // The floor `left` metres before the lip of the kicker at the end, against the snow around. Behind the lip it falls away.
    double floorAt(double left) const {
        if (left < 0) return beyond.at(-left);
        if (left > ramp) return -dig - dip * ease((ramp + into - left) / into);
        return -dig - dip + kicker.at(-left);
    }
    double behind() const { return beyond.back(); }
    // How much wider the landing is than the kicker, and how much of the rest of the run is still there.
    double widens(double left) const { return left < 0 ? 0.9 * ease(-left / 2) : 0; }
    double fades(double left) const { return left < 0 ? 1 - ease(-left / behind()) : 1; }
    // How much of the way there the kicker is all that counts, 0 to 1.
    double kick(double left) const { return ease((ramp + into - left) / 6); }
    // What a small jump adds to the floor, `left` metres before its lip, on a run that drops `grade` a metre. Steeper ones
    // are ridden faster and get lower ones, so everybody lands before the next bend.
    double hopAt(double left, double grade) const {
        const double hollow = 0.10, from = hop.run + hopInto;
        if (left < -hop.back() || left > from) return 0;
        const double z = left > hop.run ? -hollow * ease((from - left) / hopInto) : hop.at(-left) - hollow * ease(left / hop.run);
        return z * std::max(0.5, std::min(1.0, 0.08 / std::max(0.01, grade)));
    }
    double hopWidens(double left) const { return left < 2 && left > -hop.back() ? 0.7 * ease((2 - left) / 3) * ease((left + hop.back()) / 2) : 0; }
    static double ease(double t) {
        t = std::max(0.0, std::min(1.0, t));
        return t * t * (3 - 2 * t);
    }
};

// How far a run between trees swings off a way down the hill, metre by metre. Bend follows bend with a short straight
// between them, where nothing pushes to either side, and every so often a longer straight with room for a small jump.
struct Winding {
    std::vector<double> off;    // m to the right, at every metre
    std::vector<int> apexes;    // the middle of each bend: positive where it turns right, negative where it turns left
    std::vector<int> hops;      // the lips of the small jumps

    // It winds from `from` to `to` of `n` metres. `every(i)` is how far one bend is from the next around there, `sharp(i)`
    // the tightest they get, 1/m. A jump comes `hopEvery` metres after the last, or none if that is 0.
    template <class Every, class Sharp> static Winding of(int n, int from, int to, const Every& every, const Sharp& sharp, double hopEvery, unsigned seed) {
        Winding w;
        w.off.assign(size_t(std::max(0, n)), 0);
        const auto luck = [&] { seed = seed * 1664525u + 1013904223u; return double(seed >> 8) / 16777216.0; };
        double at = 0, slope = 0, way = luck() < 0.5 ? -1 : 1, since = 0;
        const double pi = 3.14159265358979, whole = 4 / (3 * pi);  // the mean of sin^3 over a bend
        from = std::max(0, from);
        to = std::min(n, to);
        for (int i = from; i < to;) {
            const double mean = std::max(4.0, every(i)), len = mean * (0.86 + 0.28 * luck());
            const int m = std::max(4, int(std::lround(len)));
            const bool last = i + m + 0.9 * mean > to;
            // It turns to the slope that carries it across, and back toward the middle if it has strayed.
            double next = last ? 0 : way * 0.5 * whole * sharp(i) * mean - 0.35 * at / mean;
            const double most = 1.15 * sharp(i) * whole * m;
            next = std::max(slope - most, std::min(slope + most, next));
            const double k = (next - slope) / (whole * m);
            if (std::fabs(k) > 0.03) w.apexes.push_back(k > 0 ? i + m / 2 : -(i + m / 2));
            for (int j = 0; j < m && i < n; ++j, ++i) {
                const double s = std::sin(pi * (j + 0.5) / m);
                at += slope + k * s * s * s / 2;
                slope += k * s * s * s;
                w.off[size_t(i)] = at;
            }
            since += m;
            if (last) { for (; i < n; ++i) w.off[size_t(i)] = at; break; }
            if (hopEvery > 0 && since > hopEvery && i + 3.2 * mean + 15 < to) {
                w.hops.push_back(i + 7);
                for (int j = 0; j < 14 && i < n; ++j, ++i) w.off[size_t(i)] = at += slope;
                since = 0;
            }
            way = -way;
        }
        // Whatever is left over at the end goes away slowly along the whole of it.
        const double rest = at;
        for (int i = from; i < n; ++i) w.off[size_t(i)] -= rest * TreeRunShape::ease(double(i - from) / std::max(1, to - from));
        return w;
    }
};

}  // namespace board
