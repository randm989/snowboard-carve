// BoardFlex: a snowboard is long, thin and springy, so its two ends and its twist each move on
// their own. Standard C++17, no engine dependency. It reads the ride and never changes it.
//
// Everything is on top of the even bend in rider::Figure::flex, and is made a little larger than
// life so that it can be read from behind.
#pragma once
#include "BoardSim.h"
#include "Boards.h"
#include "Courses.h"

namespace rider {

struct FlexTuning {
    double wobble = 6.5;      // how fast a free end swings, times a second
    double damping = 0.13;    // of a free end. 1 would not swing at all; snow under it adds more
    double slap = 2.0;        // how hard the ends are thrown up by a sudden load, m/s^2 for each m/s^2
    double release = 0.018;   // m the ends drop as the camber lets go on leaving the snow
    double pedal = 0.17;      // rad each way from pressing one foot and pulling the other
    double leadIn = 0.12;    // rad of twist per rad/s of edge change: the leading foot goes first
    double lean = 0.075;      // m that the end stood on bends, at a full lean toward it
    double plough = 0.35;     // m of bend for each m of snow over the leading tip
    double rocking = 0.08;    // rad the whole board tips onto that end
    double lift = 0.11;       // rad more when the other foot is pulled up as well
    double tuck = 0.22;       // rad it tips in the air, one foot pushing and the other pulled up
    double chatter = 0.014;   // m, sliding hard across ice
    double ripple = 0.007;    // m, the small unevenness that no snow is without, met at speed
    double most = 0.13;       // m, about where a real one would break
    double stands = 0.24;     // of the angle the board stands at on that end, how much that end bends back toward the snow
    double spreads = 0.36;    // and how much the other end bends up, so that it is one curve from end to end
    double sinks = 1.10;      // how much less steep the middle is for each rad of that: the lifted foot comes down
    double standsMost = 0.60; // rad, and neither end any further
    double landed = 0.60;     // how much of that there is right after a landing
    double settles = 0.9;     // s until the weight has settled into the rest
    double loads = 0.06;      // m the tail bends for an ollie, on top of the curve of the whole board
    double pops = 0.72;       // rad the board stands up on it
    double curls = 1.1;       // how much more the whole board bends with it than stood on one end
    double snaps = 0.055;     // m the ends are flung down as it springs straight off the snow
    double hangs = 0.16;      // s the nose then stays up, before the back foot brings the tail up level with it
};

class BoardFlex {
public:
    FlexTuning tune;
    double nose = 0, tail = 0;  // how far each end is bent up, m
    double stood = 0;           // how far the end that the board is stood up on is bent on top of that, rad
    double spread = 0;          // and the other end, rad
    double rock = 0;            // how far the whole board tips onto its nose, rad
    double loads = 0;           // how far the tail is loaded for an ollie, as it shows, 0 to 1
    double twist = 0;           // of the nose about the board's length, rad, positive pressing its right edge. The tail goes the other way

    // `weight` is where the feet press, -1 over the tail to 1 over the nose.
    void ride(const board::State& s, const board::Input& in, const board::Course* course, double weight, double dt) {
        if (dt <= 0) return;
        bends_ = std::pow(board::Boards::at(s.board).bend, -0.7);
        twists_ = std::pow(board::Boards::at(s.board).torsion, -0.7);
        // Winding up a spin, a flip or a roll, or leaning on the nose, nobody is sat back over the tail, so it doesn't show as an ollie.
        // The wind-up unwinds as they push off, and until they have landed it counts as it was then.
        if (!s.airborne && s.spring <= 0) {
            const double winds = std::max({board::length(s.bow), std::fabs(s.wind) / std::max(0.01, windMost_), 1.5 * in.fore});
            winds_ += (smooth(winds / 0.4) - winds_) * (1 - std::exp(-dt / 0.06));
        }
        loads = s.tail * (1 - winds_);
        double toNose = 0, toTail = 0, toTwist = 0, toRock = 0, rough = 0;
        if (s.airborne) {
            if (s.hopped && s.airTime < 0.03 && loaded_ > 0.2) popped_ = std::max(popped_, loaded_), kick(-tune.snaps * loaded_, -tune.snaps * loaded_), loaded_ = 0;
            popped_ *= s.airTime < tune.hangs ? 1 : std::exp(-dt / 0.13);
            toRock = tune.tuck * s.feet - s.tuck - s.travel * 0.9 * tune.pops * popped_;  // less what the ride tips itself
        } else {
            // Lying over the ground: each end follows what is under it.
            if (course) {
                toNose = under(s, *course, 1);
                toTail = under(s, *course, -1);
            }
            // The end stood on is pressed into a curve, and the board rocks onto it so that the other one lifts.
            const double press = clamp(weight + s.feet, -1, 1);
            // Soft snow gives way under that end instead, and the ride tips the board itself, see State::trim.
            const double firm = std::max(0.0, 1 - s.sink / 0.04);
            (press > 0 ? toNose : toTail) += tune.lean * std::fabs(press) * firm;
            toRock = (tune.rocking * press + tune.lift * s.feet) * firm;
            loaded_ = loads;
            popped_ = 0;
            // Sat back for an ollie: the tail bends up. RiderPose stands the board up on it.
            (s.travel > 0 ? toTail : toNose) += tune.loads * loads;
            // Snow over the tip that leads pushes it back along the board, which bends it up.
            (s.travel > 0 ? toNose : toTail) += tune.plough * s.buried;
            const double g = clamp(s.load / 9.81, 0, 2);
            // The nose runs over each ripple first and the tail follows it.
            const double rolling = tune.ripple * std::min(1.0, g) * smooth(board::length(s.vel) / 9);
            toNose += rolling * ripple(s.pos + s.heading * 0.66);
            toTail += rolling * ripple(s.pos - s.heading * 0.66);
            toTwist = tune.pedal * clamp(in.twist, -1, 1) * std::min(1.0, g) + clamp(tune.leadIn * (s.edge - edge_) / dt * s.travel, -0.10, 0.10);
            // Skidding, the edge grabs and lets go all along the way. Hard snow does it most.
            const double loose = course ? course->surfaceAt(s.pos.x, s.pos.y).loose : 1;
            const double hard = clamp(1.25 - loose, 0.15, 1);
            rough = tune.chatter * hard * smooth(std::fabs(s.slip) / 4) * std::min(1.0, g) * smooth(std::fabs(s.edge) / 0.15);
        }
        // Stood up on one end, their weight bends it round until the foot over it is nearly down. A landing comes first.
        weighs_ = s.airborne ? tune.landed : weighs_ + (1 - weighs_) * (1 - std::exp(-dt / tune.settles));
        const double up = s.airborne ? 0 : std::fabs(s.reared + s.travel * tune.pops * loads), stands = up * smooth(up / 0.15) * bends_;
        const double asked = (1 + tune.curls * (s.airborne ? 0 : loads)) * weighs_ * (up > 0 ? stands + std::fabs(rock) * smooth(up / 0.15) : 0), bows = 1 - std::exp(-dt / 0.05);
        stood += (std::min(tune.standsMost, tune.stands * asked) - stood) * bows;
        spread += (std::min(tune.standsMost, tune.spreads * asked) - spread) * bows;
        // A sudden load throws both ends up, the first one to land most. Deep snow takes longer to
        // stop the same fall, so there it is a slow bow and not a slap. Taking off lets the camber go.
        const double load = s.airborne ? 0 : std::min(60.0, s.load);
        if (!s.airborne) {
            const double sudden = tune.slap * (load - load_) * dt;
            end_[0].speed += sudden * (s.travel > 0 ? 0.8 : 1.1);
            end_[1].speed += sudden * (s.travel > 0 ? 1.1 : 0.8);
        } else if (!loose_ && s.airTime > 0.05) {  // not on every ripple
            kick(-tune.release, -tune.release);
        }
        load_ += (load - load_) * (1 - std::exp(-dt / 0.3));
        loose_ = s.airborne && s.airTime > 0.05;
        edge_ = s.edge;
        // Snow under the board soaks up the swinging, the air does not.
        settle(toNose, toTail, toTwist, s.airborne ? tune.damping * 0.6 : tune.damping, dt);
        // Grabs about every 20 cm of sliding, held to what a screen can show.
        const double beat = clamp(std::fabs(s.slip) / 0.2, 6, 14) * 6.2832;
        shake_ += beat * dt;
        rock += (toRock - rock) * (1 - std::exp(-dt / (popped_ > 0.2 ? 0.03 : 0.10)));
        lying_ += ((s.airborne ? 0 : 1) - lying_) * (1 - std::exp(-dt / 0.04));
        show(rough * std::sin(shake_), rough * std::sin(shake_ * 1.13 + 2), rough * 2.2 * std::sin(shake_ * 0.87 + 1));
    }

    // In a fall the board is knocked about with the body. `hit` is how hard, m/s along its own up.
    void tumble(double hit, double dt) {
        if (dt <= 0) return;
        if (std::fabs(hit) > 0.6) kick(clamp(hit, -5, 5) * 0.012, clamp(hit, -5, 5) * 0.015);
        settle(0, 0, 0, tune.damping, dt);
        stood *= std::exp(-dt / 0.10);
        spread *= std::exp(-dt / 0.10);
        rock *= std::exp(-dt / 0.10);
        show(0, 0, 0);
    }

private:
    struct Spring {
        double at = 0, speed = 0;
        void step(double to, double w, double damping, double h) {
            speed += (w * w * (to - at) - 2 * damping * w * speed) * h;
            at += speed * h;
        }
    };
    Spring end_[2], turn_;
    double lying_ = 0;  // 1 with snow under it
    double weighs_ = 1;  // how much of their weight has settled since they landed
    double edge_ = 0, shake_ = 0;
    double load_ = 9.81;
    double bends_ = 1, twists_ = 1;  // how far this board gives, against the first
    bool loose_ = false;
    double winds_ = 0;  // how much they are winding something up, 0 to 1
    static inline const double windMost_ = board::Tuning{}.windMost;
    double loaded_ = 0, popped_ = 0;  // how far the tail was bent just now, and how much of an ollie that still shows in the air

    static double clamp(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
    static double smooth(double t) { t = clamp(t, 0, 1); return t * t * (3 - 2 * t); }

    void show(double front, double back, double turn) {
        const auto held = [&](double at) { return clamp(at < 0 ? at * (1 - 0.7 * lying_) : at, -0.05, tune.most); };  // the snow stops an end from swinging down
        nose = held((end_[0].at + front) * bends_);
        tail = held((end_[1].at + back) * bends_);
        twist = clamp((turn_.at + turn) * twists_, -0.25, 0.25);
    }
    // Sets an end swinging this far.
    void kick(double front, double back) {
        const double w = tune.wobble * 6.2832;
        end_[0].speed += front * w;
        end_[1].speed += back * w;
    }
    void settle(double front, double back, double turn, double damping, double dt) {
        const double w = tune.wobble * 6.2832;
        const int steps = 1 + int(dt * w * 4);
        for (int i = 0; i < steps; ++i) {
            end_[0].step(front, w, damping, dt / steps);
            end_[1].step(back, w * 0.93, damping, dt / steps);  // no two ends are quite the same
            turn_.step(turn, w * 0.8, damping * 2.5, dt / steps);
        }
    }

    // Unevenness of the snow at a place, -1 to 1. The same place always gives the same.
    static double ripple(const board::Vec3& p) {
        return 0.5 * std::sin(p.x * 4.1 + 1.3 * std::sin(p.y * 0.9)) + 0.3 * std::sin(p.x * 2.3 + p.y * 3.1) + 0.2 * std::sin(p.x * 6.7 - p.y * 2.2);
    }

    // How far the ground under one end stands above the plane the board lies in.
    static double under(const board::State& s, const board::Course& course, double end) {
        const board::Vec3 p = s.pos + s.heading * (0.66 * end);
        const double rise = !course.spatial() ? (course.height(p.x, p.y) - p.z) * s.up.z : course.rise(p, s.up);
        return std::fabs(rise) > 0.5 ? 0 : clamp(rise, -0.02, 0.09);  // a trunk or the drop off a box is not a bump
    }
};

}  // namespace rider
