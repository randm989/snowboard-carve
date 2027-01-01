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
// a jump, the middle of a dip, the first crest of three humps. The jumps: a small smooth one; a kicker with a step behind its lip; a ledge
// to drop off; a gap; a table top; and a step up onto higher snow. A small one has a `size` of less than 1.
struct Piece {
    enum Kind { Hop, Kick, Drop, Gap, Table, Up, Dip, Humps } kind = Hop;
    double at = 0, size = 1;
    bool jump() const { return kind <= Up; }
    bool shows() const { return jump() && kind != Hop; }  // the wood stands back from its landing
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
    // Riders come at one jump at 35 km/h and at 70, and fly 4 m or 14. So its landing falls away at one slope for `lands` m from the lip, whoever
    // comes, and only then goes back to where the run would be (Josh, 2026-12-31: every one of them was overcleared, and they felt like rollers).
    double lands = 19, eased = 47;
    double lastLands = 17, lastEased = 29;  // behind the kicker at the end, where there is less room
    double drop = 1.1;        // how far one that leaves another run falls away at once
    double reach = 4.6;       // nothing changes further out than this

    // For big turns that are held for seconds: a wider floor, and a bank that stands as high all along the outside of each.
    void bigTurns(double floor) { tread = floor; straight = 0.010; bent = 0.032; share = 2.4; lift = 1.05; bend = 1.2; reach = 5.2; }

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
    // How much lighter a bank looks than the lane at its foot, 0 to 1. It fades `over` so many metres: more than two on
    // The Mountain, where the ground ahead is drawn in squares of one and a sharper border showed as a row of triangles. Boards polish the lane most, and in one grey a bank looked flat from behind.
    double brightens(double out, double slope, double wide = 0, double over = 0.8) const { return 0.9 * ease((out - tread - wide + (over > 1 ? 0.3 : 0)) / over) * ease(slope / 0.4); }
    // The same fade on the other side of the lane, where that is drawn in such wide squares.
    double softens(double out, double wide = 0) const { return ease((std::fabs(out) - tread - wide + 0.5) / 2.0); }
    // How much of the soft snow that lies beside the run is trodden down there, 0 to 1. What is under it goes on level, so a
    // rider who strays off the line sinks in and doesn't climb a wall. The last kicker stands clear of it.
    double trodden(double out, double slope, double left, double wide = 0) const { return packed(out, slope, wide) * (1 - kick(left)); }

    // One jump, against the floor it stands on. The run up is `run` m long, curved most of the way, and ends in a sharp lip `high` above the floor.
    // Behind that the snow steps down by `notch`, and goes on to the top of the landing, `gap` m past the lip and `top` high.
    struct Shape { double run, high, notch, gap, top; };
    static Shape shapeOf(Piece::Kind k) {
        switch (k) {
            case Piece::Kick: return {5.5, 1.25, 0.50, 2.0, 0.62};
            case Piece::Drop: return {4.0, 0.35, 0.85, 2.0, -0.55};
            case Piece::Gap: return {4.8, 1.10, 0.85, 5.2, 0.66};
            case Piece::Table: return {4.8, 1.22, 0, 4.4, 0.98};
            case Piece::Up: return {5.5, 1.10, 0.20, 5.0, 1.25};
            default: return {4.5, 0.95, 0.20, 1.8, 0.66};
        }
    }
    static double runUp(double run, double high, double left) {  // `left` metres before the lip
        const double t = run - left, soft = 0.7 * run, up = high / (run - soft / 2);
        return t <= 0 ? 0 : t < soft ? up * t * t / (2 * soft) : up * (t - soft / 2);
    }
    // How far the end of a landing lies below the floor. The snow has to go on down on its way back up to that, or whoever stops there is stuck.
    static double under(double grade, double back) { return std::max(0.15, std::min(1.3, 0.55 * back * (grade - 0.085))); }
    static double fallsAway(const Shape& j, double past, double ends, double back, double low) {
        if (past >= back) return 0;
        const double slope = (j.top + low) / (ends - j.gap), landing = j.top - slope * (past - j.gap);
        if (past > ends) { const double t = (past - ends) / (back - ends), h = t * t * (3 - 2 * t); return -low * (1 - h) - slope * (back - ends) * t * (1 - t) * (1 - t) * std::exp(-6 * t); }
        const double foot = j.high - j.notch, deck = past < 0.7 ? j.high - j.notch * smooth(0, 0.7, past) : foot + (j.top - foot) * smooth(0.7, j.gap, past);
        if (past < j.gap - 1) return deck;
        // The top of the landing is round, so that a board that comes down on it isn't bent.
        const double t = std::min(1.0, (past - j.gap + 1) / 2), knuckle = past < j.gap ? deck : j.top;
        return knuckle * (1 - t * t * (3 - 2 * t)) + landing * t * t * (3 - 2 * t);
    }

    // The floor `left` metres before the lip of the kicker at the end, against the snow around. Behind the lip it falls away.
    double floorAt(double left, double grade = 0) const {
        if (left < 0) return fallsAway({ramp, lip, 0.4, 2.0, lip - 0.45}, -left, lastLands, lastEased, 0.12 + under(std::min(grade, 0.15), lastEased - lastLands));
        if (left > ramp) return -dig - dip * ease((ramp + into - left) / into);
        return -dig - dip + runUp(ramp, lip + dig + dip, left);
    }
    // A line begins with a drop off the run it leaves, and only slowly comes back up to where it would be (Josh, 2026-12-30: like a drop-in).
    double startAt(double in) const { return in <= 0 ? 0 : -drop * smooth(3, 9, in) * (1 - smooth(9, 42, in)); }
    double behind() const { return lastEased; }
    // How much wider the landing is than the kicker, and how much of the rest of the run is still there.
    double widens(double left) const { return left < 0 ? 1.9 * ease(-left / 4) : 0; }
    double fades(double left) const { return left < 0 ? 1 - ease((-left - 5) / (behind() - 5)) : 1; }
    // How much of the way there the kicker is all that counts, 0 to 1.
    double kick(double left) const { return ease((ramp + into - left) / 6); }
    static double smooth(double from, double to, double x) { return ease((x - from) / (to - from)); }
    double before(const Piece& p) const { return p.jump() ? shapeOf(p.kind).run : p.kind == Piece::Dip ? 6 : 3; }
    double after(const Piece& p) const { return p.jump() ? eased : p.kind == Piece::Dip ? 6 : 14.5; }
    // What a piece adds to the floor, `left` metres before its place, on a run that drops `grade` a metre.
    double pieceAt(const Piece& p, double left, double grade) const {
        if (left > before(p) || left < -after(p)) return 0;
        const double past = -left, big = p.size * std::max(0.75, std::min(1.0, 0.13 / std::max(0.01, grade))) * std::max(0.75, std::min(1.0, grade / 0.105));  // lower where a run is steep, and where few come fast
        if (p.jump()) {
            Shape j = shapeOf(p.kind);
            if (p.kind == Piece::Up && grade < 0.14) j = {5.0, 0.85, 0.06, 5.0, 1.10};  // nobody has the speed for a higher one there
            const double by = p.kind == Piece::Drop ? p.size * std::max(0.6, std::min(1.5, grade / 0.125)) : big;  // a steep run can drop away further
            j.high *= by; j.notch *= by; j.top *= by;
            return past <= 0 ? runUp(j.run, j.high, left) : fallsAway(j, past, lands, eased, under(grade, eased - lands) + (p.kind == Piece::Drop ? 0.25 * by : 0));
        }
        if (p.kind == Piece::Dip) { const double c = std::cos(3.14159265358979 * past / 12); return -0.46 * p.size * c * c; }
        double z = 0;  // no two humps alike, nor as far apart
        for (const auto& [crest, half, high] : {std::array<double, 3>{0, 3.0, 0.30}, {5.4, 2.8, 0.43}, {11.4, 3.1, 0.34}})
            if (const double t = std::fabs(past - crest) / half; t < 1) { const double c = std::cos(1.5707963267949 * t); z += high * c * c; }
        return big * z;
    }
    double widens(const Piece& p, double left) const {
        return !p.jump() ? 0 : left < 2 && left > -after(p) ? (p.kind == Piece::Hop ? 1.0 : 1.4) * ease((2 - left) / 3) * ease((left + after(p)) / 20) : 0;
    }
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
        int bends = 0, lately = -1, earlier = -1;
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
                if (chaos > 0) {  // never the same as one of the last two
                    static constexpr Piece::Kind kinds[] = {Piece::Drop, Piece::Gap, Piece::Table, Piece::Humps, Piece::Up, Piece::Kick};
                    int pick = int(6 * luck());
                    while (pick == lately || pick == earlier) pick = (pick + 1) % 6;
                    earlier = lately;
                    kind = kinds[lately = pick];
                }
                const int straight = kind == Piece::Humps ? 17 : 24;  // room to land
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

    // Few and big turns, each held for two to four seconds, as on a real one (see `Layout::treeTurns`). `grade(i)` is how steep the hill is:
    // the gentler it is, the less the line turns across it, or riders would stop there. Every fourth turn is followed by a straight with room for a jump.
    template <class Grade> static Winding big(int n, int from, int to, const Grade& grade, unsigned seed) {
        Winding w;
        w.off.assign(size_t(std::max(0, n)), 0);
        const auto luck = [&] { seed = seed * 1664525u + 1013904223u; return double(seed >> 8) / 16777216.0; };
        const double rad = 3.14159265358979 / 180, step = 0.1;
        double along = std::max(0, from), out = 0, was = 0, way = luck() < 0.5 ? -1 : 1;
        to = std::min(n, to);
        int next = int(along);
        const auto draw = [&](double until, double length) {
            double turned = 0;
            constexpr double whole = 0.7;  // the mean of `held`
            for (double d = 0; d < length && along < n; d += step) {
                const double t = (d + step / 2) / length, held = TreeRunShape::ease(t / 0.3) * TreeRunShape::ease((1 - t) / 0.3);
                turned = std::min(1.0, turned + held * step / (whole * length));
                const double heading = (was + (until - was) * turned) * rad;
                along += step * std::cos(heading); out += step * std::sin(heading);
                for (; next <= along && next < n; ++next) w.off[size_t(next)] = out;
            }
            was = until;
        };
        for (int turns = 1;; ++turns, way = -way) {
            if (along + 46 > to) { draw(0, std::max(14.0, (to - along) * 0.9)); break; }
            double steep = 1;
            for (int ahead = 0; ahead <= 40; ahead += 5) steep = std::min(steep, std::max(0.02, grade(int(along) + ahead)));
            const double most = std::acos(std::max(0.62, std::min(0.965, 0.105 / steep))) / rad;
            // Back toward the middle if it has strayed.
            draw(std::max(-52.0, std::min(52.0, way * most * (0.86 + 0.14 * luck()) - 1.6 * out)), 28 + 8 * luck() + (turns == 1 ? -6 : 0));
            if (turns % 4 == 0 && along + 100 < to) { draw(-0.8 * out, 18); draw(was, 34); }
        }
        for (; next < n; ++next) w.off[size_t(next)] = out;
        const double rest = out;
        for (int i = std::max(0, from); i < n; ++i) w.off[size_t(i)] -= rest * TreeRunShape::ease(double(i - from) / std::max(1, to - from));
        return w;
    }
};

}  // namespace board
