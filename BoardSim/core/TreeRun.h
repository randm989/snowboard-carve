// The shape of a run that riders have carved between trees: a packed tread one rider wide with untouched powder standing
// beside it, so that the line shows as a trench (Josh, 2026-12-26), a bank on the outside of every bend and none anywhere
// else, small jumps on the straights of a longer one, and at the end a dip and a kicker. Also how such a run winds. Used by
// the open mountain and by every level with `carved` in its Layout. Standard C++17, no engine dependency. All lengths in metres.
#pragma once
#include "Rise.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace board {

// Something in the floor of a tree run, a stretch of it that goes up and down. `at` is how far along it is, in metres: the lip of
// a jump, a small smooth one or one that kicks, the middle of a dip, the first crest of three humps. A small one has a `size` of less than 1.
struct Piece {
    enum Kind { Hop, Kick, Drop, Gap, Dip, Humps } kind = Hop;
    double at = 0, size = 1;
    bool jump() const { return kind <= Gap; }
    bool shows() const { return jump() && kind != Hop; }  // its landing is marked; a small smooth one needs no telling
};

struct TreeRunShape {
    double tread = 0.50;      // half the width of the flat floor
    double dig = 0.10;        // how deep the floor lies in the snow
    double bend = 1.00;       // how far out from the floor the wall steepens
    double side = 0.12;       // slope of the snow beside a straight, and inside a bend
    double share = 1.50;      // slope of a bank at its top, against the pull of its bend
    double steepest = 1.00;   // slope of a bank
    double lift = 0.85;       // how far the tightest banks rise above the snow around
    double straight = 0.022, bent = 0.080;  // 1/m: no bank below the first, all of it from the second on
    double dip = 0.38;        // how far the last dip lies below the floor
    double lip = 0.95;        // how far the kicker stands above the snow around
    double ramp = 6.5, into = 13;  // length of the kicker, and of the way down into the dip before it
    // The kicker from the bottom of the dip, and the landing behind it from the snow around. Both have the same slope at the lip.
    Rise kicker{ramp, lip + dig + dip, 1.5, 0.35, 1.8}, beyond{ramp * lip / (lip + dig + dip), lip, 0.40, 0.40, 2.0};
    Rise hop{4.0, 0.88, 0.45, 0.46, 2.2};  // a small jump on the floor
    double hopInto = 3;       // the hollow before that
    double eased = 29;         // from the lip of a jump to where the floor is as it was
    double drop = 1.1;        // how far one that leaves another run falls away at once
    double stands = 1.4;      // how far the snow along a landing stands up, before `hold` takes some of it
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
        const double r = std::max(0.0, std::fabs(out) - tread - wide);
        const double plain = std::max(side, -0.9 * floor);  // a deep dip has sides, or the snow would fall into it
        const double steep = outer ? plain + slope * slope / (slope + plain) : plain,  // no crease where the bank begins
                     top = std::max(floor, outer ? risen(slope) : 0.0);
        const double wall = floor + (r < bend ? steep * r * r / (2 * bend) : steep * (r - bend / 2));
        const double soft = std::max(1e-4, std::min(0.16, top - floor)), t = std::max(0.0, std::min(1.0, 0.5 + 0.5 * (top - wall) / soft));
        const double high = top + (wall - top) * t - soft * t * (1 - t);  // the wall runs smoothly into its top, and both sides begin at the floor
        const double crest = tread + wide + (top - floor) / steep + bend / 2;  // where the wall meets its top
        return high * (1 - ease((std::fabs(out) - crest - 0.3) / 1.5));
    }
    // How much of the ground the run decides at `out`, 0 to 1. Further out the hill's own shape comes back.
    double hold(double out) const { return 1 - ease((std::fabs(out) - 2.4) / (reach - 2.4)); }
    // How firmly it is packed there.
    double packed(double out, double slope, double wide = 0) const { return 1 - ease((std::fabs(out) - tread - wide - (out > 0 ? 0.6 + 1.0 * ease(slope / 0.6) : 0.6)) / 0.7); }
    // How much of the soft snow that lies beside the run is trodden down there, 0 to 1. What is under it goes on level, so a
    // rider who strays off the line sinks in and doesn't climb a wall. The last kicker stands clear of it.
    double trodden(double out, double slope, double left, double wide = 0) const { return packed(out, slope, wide) * (1 - kick(left)); }

    // The floor `left` metres before the lip of the kicker at the end, against the snow around. Behind the lip it falls away.
    double floorAt(double left, double grade = 0) const {
        if (left < 0) return landing(beyond, 0.45, -left, 2, std::min(grade, 0.15));
        if (left > ramp) return -dig - dip * ease((ramp + into - left) / into);
        return -dig - dip + kicker.at(-left);
    }
    // A line begins with a drop off the run it leaves, and only slowly comes back up to where it would be (Josh, 2026-12-30: like a drop-in).
    double startAt(double in) const { return in <= 0 ? 0 : -drop * smooth(3, 9, in) * (1 - smooth(9, 42, in)); }
    double behind() const { return eased; }
    // How much wider the landing is than the kicker, and how much of the rest of the run is still there.
    double widens(double left) const { return left < 0 ? 1.9 * ease(-left / 4) : 0; }
    double fades(double left) const { return left < 0 ? 1 - ease((-left - 5) / (behind() - 5)) : 1; }
    // Behind a lip the snow falls away along the landing, `under` metres lower than the jump began, and comes back so gently that it still
    // goes downhill. So every landing is higher and longer than its kicker, and a rider comes down along it (Josh, 2026-12-30).
    double landing(const Rise& r, double under, double past, double longer, double grade) const {
        const double fast = std::max(0.0, std::min(1.3, (grade - 0.09) / 0.08)), ends = r.back() + longer + 5 * fast;  // a steeper run is ridden faster
        return r.at(past) - (past > 0 ? (under + 0.8 * fast) * smooth(0.5, ends, past) * (1 - smooth(ends, eased, past)) : 0);
    }
    // Nobody sees a landing over the lip before it. So the snow stands up along both sides of it, higher than what is around, and
    // shows from the way up as a chute to drop into. How high `past` metres behind the lip, and its shape across, `out` from the middle.
    double shoulder(double past) const { return past <= 0 ? 0 : stands * smooth(0.5, 3, past) * (1 - smooth(6, 11, past)); }
    double shoulderAt(double out) const { const double t = std::fabs(std::fabs(out) - 3.5) / 1.25; return t < 1 ? (1 - t * t) * (1 - t * t) : 0; }
    // A line is painted down both sides of it, on that snow: through these places past the lip, and how far out from the middle.
    static constexpr double flagged[] = {2.5, 5.5, 8.5}, flaggedOut = 3.4;
    // How much of the way there the kicker is all that counts, 0 to 1.
    double kick(double left) const { return ease((ramp + into - left) / 6); }
    // What a small jump adds to the floor, `left` metres before its lip, on a run that drops `grade` a metre. Steeper ones
    // are ridden faster and get lower ones, so everybody lands before the next bend.
    double hopAt(double left, double grade) const {
        const double hollow = 0.10, from = hop.run + hopInto;
        if (left < -eased || left > from) return 0;
        const double z = left > hop.run ? -hollow * ease((from - left) / hopInto) : landing(hop, 0.6, -left, 1.5, 0) - hollow * ease(left / hop.run) * (left > 0);
        return z * std::max(0.5, std::min(1.0, 0.08 / std::max(0.01, grade)));
    }
    // The other pieces. A drop rises a little, so that nobody sees over it, and then falls away lower than it began. A gap has the
    // snow scooped out behind its lip, and the back of a second bump to come down on.
    Rise edge{4.5, 0.70, 0.45, 0.38, 2.0}, cleft{5.5, 1.3, 1, 0.38, 2.0, 2.4, 0.4}, pop{5.5, 1.4, 1, 0.38, 2.0};
    static double smooth(double from, double to, double x) { return ease((x - from) / (to - from)); }
    double before(const Piece& p) const { return p.kind == Piece::Hop ? hop.run + hopInto : p.kind == Piece::Kick ? pop.run : p.kind == Piece::Drop ? edge.run + 2 : p.kind == Piece::Gap ? cleft.run + 3 : p.kind == Piece::Dip ? 6 : 3; }
    double after(const Piece& p) const { return p.jump() ? eased : p.kind == Piece::Dip ? 6 : 14.5; }
    // What a piece adds to the floor, `left` metres before its place, on a run that drops `grade` a metre.
    double pieceAt(const Piece& p, double left, double grade) const {
        if (p.kind == Piece::Hop) return p.size * hopAt(left, grade);
        if (left > before(p) || left < -after(p)) return 0;
        const double past = -left, big = p.size * std::max(0.75, std::min(1.0, 0.13 / std::max(0.01, grade)));
        if (p.kind == Piece::Kick) return big * landing(pop, 0.7, past, 2, grade);
        if (p.kind == Piece::Drop) return big * landing(edge, 1.3, past, 2.5, grade);
        if (p.kind == Piece::Gap) return big * landing(cleft, 0.65, past, 2, grade);
        if (p.kind == Piece::Dip) { const double c = std::cos(3.14159265358979 * past / 12); return -0.46 * p.size * c * c; }
        double z = 0;  // no two humps alike, nor as far apart
        for (const auto& [crest, half, high] : {std::array<double, 3>{0, 3.0, 0.30}, {5.4, 2.8, 0.43}, {11.4, 3.1, 0.34}})
            if (const double t = std::fabs(past - crest) / half; t < 1) { const double c = std::cos(1.5707963267949 * t); z += high * c * c; }
        return big * z;
    }
    double widens(const Piece& p, double left) const {
        return !p.jump() ? 0 : p.kind == Piece::Hop ? hopWidens(left) : left < 2 && left > -after(p) ? 1.2 * ease((2 - left) / 3) * ease((left + after(p)) / 8) : 0;
    }
    double hopWidens(double left) const { return left < 2 && left > -eased ? 1.0 * ease((2 - left) / 3) * ease((left + eased) / 8) : 0; }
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
    std::vector<Piece> pieces;  // what goes up and down along it, in metres from the start
    struct Rock { int at; double side, size; };
    std::vector<Rock> rocks;    // boulders to dodge: which way from the line they stand, 1 for right, and how big, from the middle to a side

    // It winds from `from` to `to` of `n` metres. `every(i)` is how far one bend is from the next around there, `sharp(i)`
    // the tightest they get, 1/m. A jump comes `hopEvery` metres after the last, or none if that is 0. With some `chaos`, from 0 to 1,
    // the jumps are of every kind, dips and humps lie between them, and boulders stand where a rider would cut the corner.
    template <class Every, class Sharp> static Winding of(int n, int from, int to, const Every& every, const Sharp& sharp, double hopEvery, unsigned seed, double chaos = 0) {
        Winding w;
        w.off.assign(size_t(std::max(0, n)), 0);
        const auto luck = [&] { seed = seed * 1664525u + 1013904223u; return double(seed >> 8) / 16777216.0; };
        double at = 0, slope = 0, way = luck() < 0.5 ? -1 : 1, since = 0;
        int bends = 0, lately = -1;
        double quiet = 0;  // m since anything went up or down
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
            if (std::fabs(k) > 0.03) {
                w.apexes.push_back(k > 0 ? i + m / 2 : -(i + m / 2));
                if (chaos > 0 && ++bends % 3 == 0 && i > from + 50) w.rocks.push_back({i + m / 2, k > 0 ? 1.0 : -1.0, 0.65 + 0.4 * luck()});
            }
            for (int j = 0; j < m && i < n; ++j, ++i) {
                const double s = std::sin(pi * (j + 0.5) / m);
                at += slope + k * s * s * s / 2;
                slope += k * s * s * s;
                w.off[size_t(i)] = at;
            }
            since += m;
            quiet += m;
            if (last) { for (; i < n; ++i) w.off[size_t(i)] = at; break; }
            if (hopEvery > 0 && since > hopEvery && i + 3.2 * mean + 15 < to) {
                Piece::Kind kind = Piece::Hop;
                if (chaos > 0) {  // never the same twice in a row
                    static constexpr Piece::Kind kinds[] = {Piece::Drop, Piece::Gap, Piece::Humps, Piece::Kick};
                    int pick = int(4 * luck());
                    if (pick == lately) pick = (pick + 1) % 4;
                    kind = kinds[lately = pick];
                }
                const int straight = chaos > 0 ? 17 : 14;
                w.pieces.push_back({kind, double(i + (kind == Piece::Humps ? 3 : 7)), chaos > 0 ? chaos * (0.8 + 0.4 * luck()) : 1});
                for (int j = 0; j < straight && i < n; ++j, ++i) w.off[size_t(i)] = at += slope;
                since = quiet = 0;
            } else if (chaos > 0 && quiet > 20 && i > from + 12) {  // the way through the next bends goes down into a hollow and up again
                w.pieces.push_back({Piece::Dip, double(i), chaos * (0.8 + 0.4 * luck())});
                quiet = 0;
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
