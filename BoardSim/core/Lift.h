// A chairlift as numbers: where its cable hangs and where every chair is at any moment. It reads the ground and never
// changes the ride. Chairs come down on the side of the run, slow down, swing round the big wheel at the bottom, go up on
// the far side and do the same at the top, so a rider can be picked up while still gliding down the hill and is set down
// again facing down it. LiftRide.h does that. Standard C++17, no engine dependency.
#pragma once
#include "BoardSim.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

namespace board {

class Lift {
public:
    static constexpr double apart = 4.4;        // m between the two cables, and so the width of the wheels
    static constexpr double towerHeight = 9.5;  // of the cable over the snow at a tower
    static constexpr double seat = 2.95;        // the seat hangs this far below the cable
    static constexpr double low = seat + 0.6;  // the cable over the snow in a station, where people sit down
    static constexpr double slow = 2.2;         // m/s in the stations
    static constexpr double yard = 12;          // m that a chair goes slowly before a wheel, and
    static constexpr double off = 5;            // after one
    static constexpr double hurry = 14;         // m to get up to speed in

    using Ground = std::function<double(double, double)>;
    struct Tower { double x, y, ground, cable; };
    // A chair: where it hangs from the cable, which way it goes and how it swings.
    struct Chair { Vec3 at; double yaw, swing, speed, along; bool up; };

    bool open = true;           // for riders. A closed one is only scenery
    double bx, by, tx, ty;      // the middles of the wheels at the bottom and the top
    double ux, uy;              // up the hill, level
    double rx, ry;              // and across it, to the side of the run
    double length;              // between the wheels
    std::vector<Tower> towers;  // without the stations
    int chairs = 0;

    // toRun: 1 if the run lies to the right of somebody going up, else -1. A tower stands about every 45 m, where `stand` finds the ground good (1), or else at the best spot near by. `clear` is the least room under the cable, m: 5 is enough where nobody rides under the chairs.
    Lift(double bx_, double by_, double tx_, double ty_, int toRun, double fast, double every, const Ground& ground, const std::function<double(double, double)>& stand = nullptr, double clear = 5)
        : bx(bx_), by(by_), tx(tx_), ty(ty_), fast_(fast) {
        length = std::hypot(tx - bx, ty - by);
        ux = (tx - bx) / length; uy = (ty - by) / length;
        rx = -uy * toRun; ry = ux * toRun;
        hang(ground, stand, clear);
        time(every);
    }

    double fast() const { return fast_; }
    double round() const { return 2 * length + 2 * turn; }  // the whole loop, m
    double period() const { return period_; }
    // A spot by how far up from the bottom wheel and how far toward the run it is.
    double xAt(double up, double aside) const { return bx + ux * up + rx * aside; }
    double yAt(double up, double aside) const { return by + uy * up + ry * aside; }
    double upOf(double x, double y) const { return (x - bx) * ux + (y - by) * uy; }
    double asideOf(double x, double y) const { return (x - bx) * rx + (y - by) * ry; }

    // Distances along the loop, counted from where a chair slows down for the bottom.
    double boards(double up) const { return yard - up; }                              // on the way in, `up` from the bottom wheel
    double leaves(double down) const { return yard + 2 * turn + length + down; }      // past the top wheel
    double yardEnd() const { return yard + turn + length; }                           // at the top wheel
    static double yardUp(double along) { return yard - along; }                       // how far it still has to the bottom wheel

    // Rounded off over the wheels of a tower, or every chair would jolt there.
    double cableAt(double up) const { return (taut(up - 2) + taut(up - 0.7) + taut(up + 0.7) + taut(up + 2)) / 4; }
    double taut(double up) const {
        up = std::max(knots_.front().up, std::min(knots_.back().up, up));
        const auto next = std::upper_bound(knots_.begin() + 1, knots_.end() - 1, up, [](double v, const Knot& k) { return v < k.up; });
        const Knot &a = *(next - 1), &b = *next;
        const double span = b.up - a.up, t = (up - a.up) / span;
        return a.z + (b.z - a.z) * t - 4 * a.sag * t * (1 - t);
    }

    Chair chairAt(int i, double seconds) const {
        double speed = 0;
        Chair c = place(alongAt(i, seconds, &speed));
        c.speed = speed;
        c.swing = (0.015 + 0.015 * std::min(1.0, (speed - slow) / 1.5)) * std::sin(seconds * 1.3 + i * 2.4);
        return c;
    }
    double alongAt(int i, double seconds, double* speed = nullptr) const {
        double t = std::fmod(seconds + i * period_ / chairs, period_);
        if (t < 0) t += period_;
        size_t n = parts_.size() - 1;
        while (n > 0 && parts_[n].t > t) --n;
        const Part& p = parts_[n];
        const double in = t - p.t;
        if (speed) *speed = p.v + p.a * in;
        return p.s + p.v * in + p.a * in * in / 2;
    }
    // When a chair that starts out at 0 gets there, s. The other way round from alongAt.
    double timeAt(double s) const {
        size_t n = parts_.size() - 1;
        while (n > 0 && parts_[n].s > s) --n;
        const Part& p = parts_[n];
        const double far = s - p.s;
        return p.t + 2 * far / (p.v + std::sqrt(std::max(0.0, p.v * p.v + 2 * p.a * far)));
    }
    // How long ago a chair was there, s, less than nothing if it is on its way.
    double since(int i, double s, double seconds) const { return std::remainder(seconds + i * period_ / chairs - timeAt(s), period_); }

    // Where the middle of a board hangs under somebody sitting in a chair, on its left or right half.
    static Vec3 boardUnder(const Chair& c, double side) {
        const double c0 = std::cos(c.yaw), s0 = std::sin(c.yaw), f = 0.58, z = -(seat + 0.41), a = std::cos(c.swing), b = std::sin(c.swing);
        const double ahead = f * a - z * b, up = f * b + z * a, right = side * halfSeat;
        return c.at + Vec3{c0 * ahead - s0 * right, s0 * ahead + c0 * right, up};
    }
    static constexpr double halfSeat = 0.45;

    Chair place(double s) const {
        Chair c{};
        c.along = s;
        const double half = apart / 2, a = yard, b = a + turn, d = b + length, e = d + turn;
        double up, aside, wayUp = 0, wayAside = 0;  // where it is and which way it goes
        if (s < a) { up = a - s; aside = half; wayUp = -1; }
        else if (s < b) { const double g = (s - a) / half; up = -half * std::sin(g); aside = half * std::cos(g); wayUp = -std::cos(g); wayAside = -std::sin(g); }
        else if (s < d) { up = s - b; aside = -half; wayUp = 1; }
        else if (s < e) { const double g = (s - d) / half; up = length + half * std::sin(g); aside = -half * std::cos(g); wayUp = std::cos(g); wayAside = std::sin(g); }
        else { up = length - (s - e); aside = half; wayUp = -1; }
        c.at = {xAt(up, aside), yAt(up, aside), cableAt(up)};
        c.yaw = std::atan2(uy * wayUp + ry * wayAside, ux * wayUp + rx * wayAside);
        c.up = s >= b && s < d;
        return c;
    }

    // How many strangers sit in a chair, and on which side when it is one: 1 is their right.
    static double chance(int a, int b) {
        unsigned h = unsigned(a) * 374761393u + unsigned(b) * 668265263u + 77u * 2246822519u;
        h = (h ^ (h >> 13)) * 1274126177u;
        h = (h ^ (h >> 16)) * 2246822519u;
        return double((h ^ (h >> 15)) >> 8) / 16777216.0;
    }
    static int strangers(int chair) { const double luck = chance(chair, 77); return luck > 0.42 ? 0 : luck < 0.10 ? 2 : 1; }
    static double strangerSide(int chair) { return chance(chair, 78) < 0.5 ? -1 : 1; }
    static double seatOf(int chair, int nth) { return strangers(chair) == 2 ? (nth ? 1 : -1) : strangerSide(chair); }
    // One of them, from riding in at the bottom until they are away at the top. `board` is the middle of their board, `way`
    // where they face, and `seated` how far they are into the chair, 0 to 1.
    struct Stranger { bool here = false; Vec3 board, way; double seated = 0, speed = 0; };
    static constexpr double getsOn = 6;     // m before the bottom wheel, where their chair takes them
    static constexpr double getsOff = 1;    // m past the top one
    Stranger stranger(int i, double side, double seconds, const Ground& snow) const {
        Stranger p;
        const double on = since(i, boards(getsOn), seconds), gone = since(i, leaves(getsOff), seconds);
        const auto onSnow = [&](double up, double aside, double wayUp, double wayAside) {
            p.board = {xAt(up, aside), yAt(up, aside), 0};
            p.board.z = snow(p.board.x, p.board.y);
            const double l = std::max(1e-6, std::hypot(wayUp, wayAside));
            p.way = {(ux * wayUp + rx * wayAside) / l, (uy * wayUp + ry * wayAside) / l, 0};
            p.here = true;
        };
        const auto ease = [](double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); };
        const double half = apart / 2, mine = sideAcross(side, false);
        if (on < 0 && on > -7) {  // rides in and stands still for a moment
            const double left = std::max(0.0, -on - 1.6);
            onSnow(getsOn + 0.9 * left * left - 0.58, half + mine + 0.12 * left * left, -1, -0.25 * std::min(1.0, left));
            p.speed = 1.8 * left;
            return p;
        }
        if (gone >= 0 && gone < 7) {
            const double down = getsOff + 0.58 + slow * gone + 0.35 * gone * gone, out = std::min(3.0, 0.55 * gone * gone);
            onSnow(length - down, half + mine + out, -1, out < 3 ? 0.4 * std::min(1.0, gone) : 0);
            p.seated = 1 - ease(gone / 0.5);
            p.speed = slow + 0.7 * gone;
        } else if (since(i, boards(getsOn), seconds) >= 0 || gone < 0) {
            // Anywhere between the two. Chairs on their way down are empty.
            const double along = alongAt(i, seconds);
            if (along < boards(getsOn) || along > leaves(getsOff)) return p;
            p.here = true;
            p.seated = ease(on >= 0 ? on / 0.45 : 1);
        } else return p;
        if (p.seated > 0) {
            const Chair c = chairAt(i, seconds);
            const Vec3 at = boardUnder(c, side);
            if (p.seated == 1) p.board = at;
            else if (gone >= 0 && gone < 7) p.board.z += (at.z - p.board.z) * p.seated;
            else p.board = {at.x, at.y, snow(at.x, at.y) + (at.z - snow(at.x, at.y)) * p.seated};
            if (gone < 0 || gone >= 7) p.way = {std::cos(c.yaw), std::sin(c.yaw), 0};
        }
        return p;
    }
    // How far a half of the chair is toward the run, going up or down.
    double sideAcross(double side, bool up) const {
        const double right = ux * ry - uy * rx;  // 1 if the run is to the right of somebody going up
        return side * halfSeat * (up ? right : -right);
    }

private:
    static constexpr double pi = 3.14159265358979, turn = pi * apart / 2;
    struct Knot { double up, z, sag; };             // the sag is that of the span after it
    struct Part { double s, t, v, a; };             // of the loop, at one acceleration
    std::vector<Knot> knots_;
    std::vector<Part> parts_;
    double fast_, period_ = 1;

    void hang(const Ground& ground, const std::function<double(double, double)>& stand, double clear) {
        // The highest snow under the chairs, which are wide.
        const auto snow = [&](double up) {
            double z = -1e9;
            for (double aside : {-3.2, -2.2, -1.2, 0.0, 1.2, 2.2, 3.2}) z = std::max(z, ground(xAt(up, aside), yAt(up, aside)));
            return z + 0.12;  // and what rides and storms leave on it
        };
        const double half = apart / 2, flat = yard + 2;
        // A station's cable follows the slope there, high enough for its highest bump.
        const auto station = [&](double from, double to) {
            const double a = snow(from), b = snow(to);
            double bump = 0;
            for (int i = 0; i <= 12; ++i) { const double t = i / 12.0; bump = std::max(bump, snow(from + (to - from) * t) - (a + (b - a) * t)); }
            return std::pair<double, double>{a + bump + low, b + bump + low};
        };
        const auto bottom = station(-half, flat), top = station(length - flat, length + half);
        const double first = flat + 20, last = length - flat - 20;
        const int spans = std::max(1, int(std::lround((last - first) / 45)));
        for (int i = 0; i <= spans; ++i) {
            const double want = first + (last - first) * i / spans;
            double up = want;
            if (stand) {
                double best = stand(xAt(up, 0), yAt(up, 0));
                for (int k = 0; k <= 34 && best < 1; ++k) {
                    const double at = std::max(first - 4, std::min(last - 8, want + (k % 2 ? 1 : -1) * (k / 2 + 1) * 1.5));
                    if (const double good = stand(xAt(at, 0), yAt(at, 0)); good > best) { best = good; up = at; }
                }
            }  // no nearer to a station, or the cable climbs too steeply, and out of the way of whoever gets off
            const double x = xAt(up, 0), y = yAt(up, 0), z = ground(x, y);
            towers.push_back({x, y, z, z + towerHeight});
        }
        const auto lay = [&] {
            knots_.clear();
            knots_.push_back({-half, bottom.first, 0});
            knots_.push_back({flat, bottom.second, 0});
            for (const Tower& t : towers) knots_.push_back({upOf(t.x, t.y), t.cable, 0});
            knots_.push_back({length - flat, top.first, 0});
            knots_.push_back({length + half, top.second, 0});
            for (size_t i = 1; i + 2 < knots_.size(); ++i) { const double span = (knots_[i + 1].up - knots_[i].up) / 45; knots_[i].sag = 1.1 * span * span; }
        };
        lay();
        // Raise the towers on both sides of any rise that a chair would touch.
        const double from = upOf(towers.front().x, towers.front().y), to = upOf(towers.back().x, towers.back().y);
        for (int pass = 0; pass < 4; ++pass) for (double up = flat; up < length - flat; up += 1.5) {
            const double room = up < from ? 3.6 + 1.4 * (up - flat) / (from - flat) : up > to ? 3.6 + 1.4 * (length - flat - up) / (length - flat - to) : clear;
            const double lacks = snow(up) + room - cableAt(up);
            if (lacks <= 0) continue;
            size_t n = 0;
            while (n + 1 < towers.size() && upOf(towers[n + 1].x, towers[n + 1].y) < up) ++n;
            towers[n].cable += lacks * 1.05;
            if (n + 1 < towers.size() && up > from) towers[n + 1].cable += lacks * 1.05;
            lay();
        }
    }

    // When each part of the loop is reached.
    void time(double every) {
        parts_.clear();
        double s = 0, t = 0;
        const auto go = [&](double far, double v0, double v1) {
            if (far <= 0) return;
            const double took = 2 * far / (v0 + v1);
            parts_.push_back({s, t, v0, (v1 - v0) / took});
            s += far; t += took;
        };
        const double crawl = yard + turn + off, between = length - yard - off - 2 * hurry;
        for (int side = 0; side < 2; ++side) {
            go(crawl, slow, slow);
            go(hurry, slow, fast_);
            go(between, fast_, fast_);
            go(hurry, fast_, slow);
        }
        period_ = t;
        chairs = std::max(4, int(period_ / every));
    }
};

}  // namespace board
