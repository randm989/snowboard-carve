// RiderPose: turns the ride into a pose for every bone of the rider. Standard C++17, no
// engine dependency. It only reads the simulation and never changes it.
//
// There are no clips. Each frame the lean, edge, twist, load, slip and strain in
// board::State are turned into a Figure (hips, spine, hands and board), which is smoothed
// so arms and head trail the hips, then solved into bones with the feet fixed to the board.
// A fall blends from wherever the rider was into a short sequence of Figures for that fall.
//
// Output is in the rider's frame: origin under the board, X along the board's heading,
// Y right, Z out of the snow (Unreal axes), in metres. Each bone's rotation is relative to
// the model's rest pose, so in Unreal a bone's component-space rotation is
//     turn * referenceRotation
#pragma once
#include "BoardSim.h"
#include <array>
#include <initializer_list>

namespace rider {
using board::Vec3;
using board::cross;
using board::dot;
using board::length;

struct Quat {
    double x = 0, y = 0, z = 0, w = 1;
    Quat operator*(const Quat& o) const {
        return {w * o.x + x * o.w + y * o.z - z * o.y, w * o.y - x * o.z + y * o.w + z * o.x,
                w * o.z + x * o.y - y * o.x + z * o.w, w * o.w - x * o.x - y * o.y - z * o.z};
    }
    Vec3 operator*(const Vec3& v) const {
        const Vec3 u{x, y, z}, t = cross(u, v) * 2;
        return v + t * w + cross(u, t);
    }
    Quat inverse() const { return {-x, -y, -z, w}; }
};
inline Quat about(const Vec3& axis, double angle) {
    const double s = std::sin(angle / 2);
    return {axis.x * s, axis.y * s, axis.z * s, std::cos(angle / 2)};
}

enum Bone {
    Root, Board, BoardNose, BoardTail, Pelvis, Spine1, Spine2, Spine3, Neck, Head,
    ClavicleL, UpperArmL, LowerArmL, HandL, ClavicleR, UpperArmR, LowerArmR, HandR,
    ThighL, CalfL, FootL, ThighR, CalfR, FootR,
    ScarfA1, ScarfA2, ScarfA3, ScarfA4, ScarfA5, ScarfB1, ScarfB2, ScarfB3, ScarfB4, ScarfB5,
    BoneCount
};

struct BoneInfo {
    const char* name;  // Unreal mannequin names where there is one, so bought animation can be retargeted
    int parent;
    Vec3 rest;         // where it starts in the rest pose, facing +Y with the left foot toward the nose
};
inline constexpr BoneInfo bones[BoneCount] = {
    {"root", -1, {0, 0, 0}},
    {"board", Root, {0, 0, 0.012}},
    {"board_nose", Board, {0.42, 0, 0.012}},
    {"board_tail", Board, {-0.42, 0, 0.012}},
    {"pelvis", Root, {0, -0.03, 0.97}},
    {"spine_01", Pelvis, {0, -0.035, 1.06}},
    {"spine_02", Spine1, {0, -0.04, 1.18}},
    {"spine_03", Spine2, {0, -0.04, 1.31}},
    {"neck_01", Spine3, {0, -0.035, 1.51}},
    {"head", Neck, {0, -0.02, 1.60}},
    {"clavicle_l", Spine3, {0.03, -0.03, 1.45}},
    {"upperarm_l", ClavicleL, {0.19, -0.04, 1.445}},
    {"lowerarm_l", UpperArmL, {0.385, -0.05, 1.235}},
    {"hand_l", LowerArmL, {0.565, -0.02, 1.055}},
    {"clavicle_r", Spine3, {-0.03, -0.03, 1.45}},
    {"upperarm_r", ClavicleR, {-0.19, -0.04, 1.445}},
    {"lowerarm_r", UpperArmR, {-0.385, -0.05, 1.235}},
    {"hand_r", LowerArmR, {-0.565, -0.02, 1.055}},
    {"thigh_l", Pelvis, {0.10, -0.03, 0.93}},
    {"calf_l", ThighL, {0.18, -0.01, 0.53}},
    {"foot_l", CalfL, {0.26, -0.045, 0.14}},
    {"thigh_r", Pelvis, {-0.10, -0.03, 0.93}},
    {"calf_r", ThighR, {-0.18, -0.01, 0.53}},
    {"foot_r", CalfR, {-0.26, -0.045, 0.14}},
    {"scarf_a_01", Spine3, {0.06, -0.15, 1.50}},
    {"scarf_a_02", ScarfA1, {0.06, -0.28, 1.50}},
    {"scarf_a_03", ScarfA2, {0.06, -0.41, 1.50}},
    {"scarf_a_04", ScarfA3, {0.06, -0.54, 1.50}},
    {"scarf_a_05", ScarfA4, {0.06, -0.67, 1.50}},
    {"scarf_b_01", Spine3, {-0.05, -0.15, 1.47}},
    {"scarf_b_02", ScarfB1, {-0.05, -0.26, 1.47}},
    {"scarf_b_03", ScarfB2, {-0.05, -0.37, 1.47}},
    {"scarf_b_04", ScarfB3, {-0.05, -0.48, 1.47}},
    {"scarf_b_05", ScarfB4, {-0.05, -0.59, 1.47}},
};

struct BonePose {
    Vec3 pos;
    Quat turn;  // from the rest pose
};

// A whole body in a few numbers. X runs along the board toward the rider's left foot, Y
// toward the toes, Z up. Goofy riders are the same Figure turned round at the end.
// Forward tips toward the toes, side tips toward the left foot, turn faces the left foot.
struct Figure {
    double yaw = 0;  // everything, about the board's middle
    Vec3 board{0, 0, 0};
    double boardForward = 0, boardSide = 0, boardTurn = 0, flex = 0;
    Vec3 hips{0, -0.05, 0.86};
    double hipsForward = 0, hipsSide = 0, hipsTurn = 0;
    double chestForward = 0, chestSide = 0, chestTurn = 0;  // on top of the hips
    double headForward = 0, headSide = 0, headTurn = 0;     // on top of the chest
    // From the middle of the chest, in its own axes.
    Vec3 left{0.42, 0.15, -0.28}, right{-0.42, 0.15, -0.28};
    double knees = 0.35;  // how far apart they point
};
inline constexpr int figureSize = sizeof(Figure) / sizeof(double);
static_assert(sizeof(Figure) == 27 * sizeof(double), "Figure must hold only doubles");
inline double* numbers(Figure& f) { return &f.yaw; }
inline const double* numbers(const Figure& f) { return &f.yaw; }

// One moment of a sequence. At a hit the body arrives at full speed and stops there.
struct Key {
    double time;
    Figure figure;
    bool hit = false;
};

class Animator {
public:
    bool goofy = false;
    // Poses per second, for the drawn look of the trailer: 12 is "on twos". 0 is smooth.
    double posesPerSecond = 0;
    std::array<BonePose, BoneCount> pose;

    void reset() { *this = Animator(goofy, posesPerSecond); }
    explicit Animator(bool goofy_ = false, double posesPerSecond_ = 0) : goofy(goofy_), posesPerSecond(posesPerSecond_) {
        for (int i = 0; i < BoneCount; ++i) pose[size_t(i)].pos = bones[i].rest;
    }

    // Call once a frame, after the simulation. Getting up plays while `rising` is set, from
    // the last fall, or from sitting on the snow if there was none.
    void update(const board::State& s, const board::Input& in, const board::Tuning& tune, double dt, bool rising = false) {
        dt = clamp(dt, 0, 0.05);
        clock_ += dt;
        const double face = goofy ? -1 : 1;
        board::State upright = s;  // what a rider getting up is aiming for
        if (rising) upright.lean = upright.edge = upright.strain = upright.yawRate = 0;
        const Figure wanted = ride(upright, in, tune, face, dt);
        if (rising) {
            if (riseTime_ < 0) { from_ = now_; riseTime_ = started_ ? 0 : 0.25; }  // already sitting if nothing came before
            riseTime_ += dt;
            now_ = rise(riseTime_, wanted);
            grounded_ = true;
            snapTo(now_);
        } else if (s.fall != board::Fall::None) {
            if (fallTime_ < 0) { from_ = now_; fallTime_ = 0; side_ = s.lean * face < 0 ? -1 : 1; ahead_ = s.travel * face; }
            fallTime_ += dt;
            now_ = fall(s.fall, fallTime_);
            grounded_ = true;
        } else {
            if (!started_ || fallTime_ >= 0) snapTo(wanted);
            fallTime_ = riseTime_ = -1;
            follow(wanted, dt);
            grounded_ = false;
        }
        started_ = true;

        wait_ -= dt;
        if (posesPerSecond > 0 && wait_ > 0) return;
        const double held = posesPerSecond > 0 ? 1 / posesPerSecond : dt;
        wait_ = posesPerSecond > 0 ? std::max(0.0, wait_ + held) : 0;
        solve(now_, face);
        hangScarf(s, held);
    }

    // Seconds until a rider told to rise is standing.
    static constexpr double riseSeconds = 1.9;
    const Figure& figure() const { return now_; }

private:
    static constexpr double pi = 3.14159265358979;
    static constexpr double thigh = 0.408, calf = 0.400, upperArm = 0.287, foreArm = 0.256;
    static constexpr int scarfPoints = 6;

    Figure now_, from_, speed_;
    double clock_ = 0, swing_ = 0, topple_ = 0, press_ = 0, wait_ = 0, fallTime_ = -1, riseTime_ = -1, side_ = 1, ahead_ = 1;
    bool started_ = false, grounded_ = false, hung_ = false;
    Vec3 scarf_[2][scarfPoints], scarfSpeed_[2][scarfPoints];  // in the world

    static double clamp(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
    static double smooth(double t) { t = clamp(t, 0, 1); return t * t * (3 - 2 * t); }
    static Vec3 unit(const Vec3& v) { const double l = length(v); return l > 1e-9 ? v * (1 / l) : Vec3{0, 0, 1}; }

    // ---------- riding ----------
    Figure ride(const board::State& s, const board::Input& in, const board::Tuning& tune, double face, double dt) {
        const double edge = s.edge * face, lean = s.lean * face;        // positive toward the toes
        const double ahead = s.travel * face;                           // positive when the left foot leads
        const double toe = clamp(std::sin(edge) / 0.75, 0, 1), heel = clamp(-std::sin(edge) / 0.75, 0, 1);
        const Vec3 right = cross(s.up, s.heading);
        const double speed = length(s.vel);
        const double pace = clamp(speed / 10, 0, 1);
        const double along = dot(s.vel, s.heading) * face, across = dot(s.vel, right) * face, rise = dot(s.vel, s.up);
        const double carve = std::max(toe, heel) * (1 - s.skid), scrape = std::max(toe, heel) * s.skid;
        const double shaken = clamp((s.strain - 0.45) / 0.6, 0, 1) * (s.airborne ? 0.4 : 1);
        swing_ += dt * (7 + 5 * shaken);
        // Which way the body is going over, and how much of it to throw the other way: +1 is
        // toppling over the toes. The arms point the player at the side that would save it.
        const double over = std::tanh((s.lean - s.balancedLean) * face / 0.08) * shaken;
        topple_ += (over - topple_) * (1 - std::exp(-dt / 0.10));

        Figure f;
        f.boardForward = edge;
        f.board = {0, 0, std::fabs(std::sin(edge)) * tune.halfWidth};
        // Knees take a moment to give, so a landing sinks in rather than snapping down.
        press_ += ((s.airborne ? 0 : clamp(s.load / tune.gravity - 1, -0.6, 3)) - press_) * (1 - std::exp(-dt / 0.06));
        const double press = press_;
        f.flex = clamp(0.05 * press + 0.05 * carve, -0.03, 0.14);

        // Legs: standing easily at rest, lower with speed, edge and load, tucked in the air
        // and reaching for the ground on the way down.
        double crouch = 0.07 + 0.07 * pace + 0.12 * carve + 0.10 * scrape + clamp(press * 0.12, -0.05, 0.26) + 0.06 * shaken;
        if (s.airborne) crouch = 0.24 - 0.14 * smooth(-rise / 4);
        const double height = 0.95 - crouch;

        // Hips go into the turn further than the chest does, so the body bends over the edge:
        // sitting back over the heels, or knees and hips driven over the toes.
        const double hipLean = lean * 1.05;
        f.hips = {0.03 * ahead * pace, std::sin(hipLean) * height - 0.04 - 0.15 * heel - 0.05 * crouch + 0.05 * toe, std::cos(hipLean) * height};
        f.hipsForward = lean * 0.85 + 0.12 + 1.1 * crouch + 0.10 * heel - 0.22 * toe;
        f.chestForward = 0.10 + 1.0 * crouch - lean * 0.45 + 0.30 * heel - 0.16 * toe;
        f.hipsSide = 0.05 * ahead * pace;
        f.chestSide = 0.05 * ahead * pace - 0.10 * ahead * scrape;
        f.knees = 0.35 + 0.2 * heel - 0.12 * toe;

        // Turned a little toward travel, more on the heels. In a twist the hips and
        // shoulders go first and the board follows; the shoulders also lead a carved turn.
        const double lead = clamp(-in.twist, -1, 1);
        const double turning = clamp(-s.yawRate * 0.12, -0.25, 0.25) * (1 - s.skid);
        f.hipsTurn = ahead * (0.20 + 0.12 * heel - 0.08 * toe) + 0.35 * lead + 0.5 * turning;
        f.chestTurn = ahead * (0.22 + 0.10 * heel) + 0.45 * lead + turning;

        // Eyes stay level and look where the rider is going.
        const double want = speed > 0.6 && std::fabs(along) + std::fabs(across) > 0.3 ? std::atan2(along, across) : ahead * pi / 2;
        const double look = across < 0 && want * ahead < 0 ? ahead * pi / 2 : want;
        f.headTurn = clamp(look - f.hipsTurn - f.chestTurn, -1.25, 1.25) * 0.92;
        f.headForward = clamp(-(f.hipsForward + f.chestForward) * 0.85, -0.95, 0.5);
        f.headSide = -0.5 * (f.hipsSide + f.chestSide);

        // Arms: relaxed and low, forward to balance a heel turn, the back one trailing to the
        // snow in a deep toe turn, wide in the air, and circling when balance is going.
        const double deep = smooth((std::fabs(lean) - 0.45) / 0.35) * toe;
        for (int i = 0; i < 2; ++i) {
            const double which = i ? -1 : 1;
            const bool front = which * ahead > 0;
            Vec3 h{which * (0.36 + 0.06 * pace), 0.16, -0.36};
            if (front) h = h + Vec3{which * 0.06, 0.02, 0.10};
            h = h + Vec3{0, 0.20, 0.10} * heel + Vec3{which * 0.06, -0.12, 0.10} * toe;
            h = h + Vec3{which * 0.05, 0.03, 0.16} * scrape;
            if (toe > 0) h = h + (front ? Vec3{which * 0.06, -0.04, 0.12} : Vec3{which * 0.02, 0.38, -0.12}) * deep;
            if (s.airborne) h = h + Vec3{which * 0.10, 0.02, 0.24} * smooth(s.airTime / 0.15);
            const double phase = swing_ + (i ? 2.4 : 0);
            h = h + Vec3{which * 0.10, 0.09 * std::cos(phase), 0.26 + 0.12 * std::sin(phase)} * shaken;
            // Flung clear of the body, up behind or straight out in front, so it reads from the camera.
            const Vec3 thrown = topple_ > 0 ? Vec3{which * 0.34, -0.50, 0.04} : Vec3{which * 0.24, 0.50, 0.30};
            h = h + (thrown + Vec3{0, 0.05 * std::cos(phase), 0.07 * std::sin(phase)} - h) * std::fabs(topple_);
            h.z += 0.008 * std::sin(clock_ * 1.7);
            (i ? f.right : f.left) = h;
        }
        const double sway = shaken * std::sin(swing_ * 0.8);
        f.chestForward += 0.10 * sway;
        f.chestSide += 0.08 * shaken * std::cos(swing_ * 0.6);
        f.hips.y -= 0.035 * sway + 0.05 * topple_;
        f.chestForward -= 0.22 * topple_;

        // Standing still: slow breathing.
        const double still = 1 - smooth(speed / 1.5);
        f.chestForward += 0.015 * still * std::sin(clock_ * 1.7);
        f.hips.z += 0.004 * still * std::sin(clock_ * 1.7 + 0.6);
        return f;
    }

    // Each part closes on its target like a weight on a spring. Hips are quick, arms are
    // loose and swing past. The board is never smoothed: it is exactly where the physics says.
    void follow(const Figure& wanted, double dt) {
        const auto chase = [&](double* at, double* speed, const double* to, int count, double frequency, double damping) {
            const double w = 2 * pi * frequency;
            const int steps = 1 + int(dt * w * 2);
            for (int i = 0; i < count; ++i)
                for (int k = 0; k < steps; ++k) {
                    const double h = dt / steps;
                    speed[i] += (w * w * (to[i] - at[i]) - 2 * damping * w * speed[i]) * h;
                    at[i] += speed[i] * h;
                }
        };
        const Figure& t = wanted;
        now_.yaw = 0;
        now_.board = t.board; now_.boardForward = t.boardForward; now_.boardSide = t.boardSide; now_.boardTurn = t.boardTurn;
        chase(&now_.flex, &speed_.flex, &t.flex, 1, 7, 0.4);
        chase(&now_.hips.x, &speed_.hips.x, &t.hips.x, 3, 7, 0.9);
        chase(&now_.hipsForward, &speed_.hipsForward, &t.hipsForward, 3, 6, 0.9);
        chase(&now_.chestForward, &speed_.chestForward, &t.chestForward, 3, 3.6, 0.7);
        chase(&now_.headForward, &speed_.headForward, &t.headForward, 3, 3.2, 0.85);
        chase(&now_.left.x, &speed_.left.x, &t.left.x, 6, 2.4, 0.55);
        chase(&now_.knees, &speed_.knees, &t.knees, 1, 4, 1);
    }

    void snapTo(const Figure& f) {
        now_ = f;
        speed_ = Figure();
        for (int i = 0; i < figureSize; ++i) numbers(speed_)[i] = 0;
    }

    // ---------- falling ----------
    static Figure play(const Figure& from, std::initializer_list<Key> list, double time) {
        std::array<Key, 10> k;
        int n = 1;
        k[0] = {0, from};
        for (const Key& key : list) k[size_t(n++)] = key;
        if (time >= k[size_t(n - 1)].time) return k[size_t(n - 1)].figure;
        size_t i = 0;
        while (time >= k[i + 1].time) ++i;
        const double span = k[i + 1].time - k[i].time, u = (time - k[i].time) / span;
        const auto slope = [&](size_t a, size_t b, int c) {
            return (numbers(k[b].figure)[c] - numbers(k[a].figure)[c]) / (k[b].time - k[a].time);
        };
        Figure out;
        for (int c = 0; c < figureSize; ++c) {
            const double here = slope(i, i + 1, c);
            // Through a key at the pace of its neighbours, but resting wherever it turns back.
            const auto through = [&](double before, double after) { return before * after <= 0 ? 0 : 2 * before * after / (before + after); };
            const double start = i == 0 ? here : k[i].hit ? here * 0.3 : through(slope(i - 1, i, c), here);
            const double end = k[i + 1].hit ? here * 1.4 : i + 2 < size_t(n) ? through(here, slope(i + 1, i + 2, c)) : 0;
            const double a = numbers(k[i].figure)[c], b = numbers(k[i + 1].figure)[c], u2 = u * u, u3 = u2 * u;
            numbers(out)[c] = a * (2 * u3 - 3 * u2 + 1) + start * span * (u3 - 2 * u2 + u) + b * (3 * u2 - 2 * u3) + end * span * (u3 - u2);
        }
        return out;
    }

    // Flat on the front, arms ahead, board on its toe edge behind.
    static Figure prone() {
        Figure f;
        f.board = {0, -0.12, 0.14}; f.boardForward = 1.35;
        f.hips = {0, 0.76, 0.14}; f.hipsForward = 1.52;
        f.chestForward = -0.10; f.headForward = -0.35; f.headTurn = 0.5;
        f.left = {0.30, 0.10, 0.42}; f.right = {-0.34, 0.12, 0.30};
        f.knees = 0.2;
        return f;
    }
    // Flat on the back, board on its heel edge.
    static Figure supine() {
        Figure f;
        f.board = {0, 0.10, 0.14}; f.boardForward = -1.25;
        f.hips = {0, -0.72, 0.14}; f.hipsForward = -1.45;
        f.chestForward = 0.12; f.headForward = 0.30; f.headTurn = -0.3;
        f.left = {0.52, -0.08, 0.02}; f.right = {-0.50, -0.08, 0.16};
        f.knees = 0.5;
        return f;
    }
    // Sitting on the snow, board across in front.
    static Figure seated() {
        Figure f;
        f.board = {0, 0.16, 0.12}; f.boardForward = -0.75;
        f.hips = {0, -0.42, 0.15}; f.hipsForward = -0.30;
        f.chestForward = 0.55; f.headForward = -0.10; f.headTurn = 0.5;
        f.left = {0.22, 0.40, -0.20}; f.right = {-0.36, -0.10, -0.42};
        f.knees = 0.5;
        return f;
    }

    // Each fall moves the way that balance was lost. side_ is +1 toward the toes.
    Figure fall(board::Fall kind, double t) const {
        const bool toes = side_ > 0;
        switch (kind) {
        case board::Fall::WashedOut: {
            // The board slides out from under a rider who settles into the snow, low and slow.
            if (toes) {
                Figure drop = prone(), prop = prone();
                drop.board = {0, -0.15, 0.10}; drop.boardForward = 0.95; drop.hips = {0, 0.18, 0.52}; drop.hipsForward = 0.75;
                drop.chestForward = -0.10; drop.left = {0.34, 0.42, 0.02}; drop.right = {-0.34, 0.42, -0.04};
                prop.hipsForward = 1.38; prop.chestForward = -0.62; prop.headForward = -0.35; prop.headTurn = 0.2;
                prop.left = {0.26, 0.36, 0.02}; prop.right = {-0.28, 0.34, 0.06};
                Figure slid = prop;
                slid.board.y -= 0.08; slid.hipsSide = 0.12;
                return play(from_, {{0.28, drop}, {0.55, prop, true}, {1.3, slid}}, t);
            }
            Figure sit = seated(), hip = seated();
            sit.board = {0, 0.12, 0.08}; sit.boardForward = -0.60; sit.hips = {-0.02, -0.42, 0.40}; sit.hipsForward = -0.35;
            sit.chestForward = 0.55; sit.left = {0.40, 0.42, 0.02}; sit.right = {-0.40, -0.28, -0.30};
            hip.board = {0.05, 0.30, 0.13}; hip.boardForward = -1.05; hip.hips = {-0.05, -0.48, 0.14}; hip.hipsForward = -0.72;
            hip.hipsSide = -0.25; hip.chestForward = 0.42; hip.chestSide = 0.15; hip.headForward = 0.15;
            hip.left = {0.40, 0.36, 0.08}; hip.right = {-0.44, -0.36, -0.44};
            Figure slid = hip;
            slid.board.y += 0.06; slid.left = {0.32, 0.30, -0.22};
            return play(from_, {{0.28, sit}, {0.50, hip, true}, {1.3, slid}}, t);
        }
        case board::Fall::OverEdged: {
            // The edge holds, so the rider is thrown over it and turns right over in the air.
            const Figure land = toes ? supine() : prone();
            const double total = side_ * (2 * pi - (toes ? 1.45 : 1.52));
            const auto tucked = [&](double turned, double out, double up) {
                Figure f;
                const double a = total * turned, reach = 0.58;
                f.hips = {0, side_ * out, up};
                f.hipsForward = a;
                f.board = f.hips - Vec3{0, std::sin(a) * reach, std::cos(a) * reach};
                f.boardForward = a + side_ * 0.15;
                f.chestForward = 0.55; f.headForward = 0.25;
                f.left = {0.46, 0.20, 0.10}; f.right = {-0.50, 0.12, 0.22};
                return f;
            };
            const auto landed = [&](double bounce) {
                Figure f = land;
                const double shift = side_ * 1.25 - land.hips.y;
                f.hips.y += shift; f.board.y += shift;
                f.hips.z += bounce; f.board.z += bounce * 1.8;
                f.hipsForward += side_ * 2 * pi; f.boardForward += side_ * 2 * pi;
                return f;
            };
            return play(from_, {{0.18, tucked(0.22, 0.45, 0.98)}, {0.36, tucked(0.48, 0.80, 1.12)}, {0.54, tucked(0.76, 1.08, 0.78)},
                                {0.70, landed(0), true}, {0.84, landed(0.10)}, {0.98, landed(0), true}, {1.4, landed(0)}}, t);
        }
        case board::Fall::CaughtEdge: {
            // The board stops dead. A straight body is slapped flat, then the legs whip up behind.
            Figure plank = toes ? prone() : supine(), flat = plank, whip = plank;
            plank.board = {0, 0, 0.10}; plank.boardForward = side_ * 0.80;
            plank.hips = {0, side_ * 0.62, 0.52}; plank.hipsForward = side_ * 1.05; plank.chestForward = side_ * -0.15;
            plank.left = {0.42, toes ? 0.10 : 0.25, 0.42}; plank.right = {-0.42, toes ? 0.10 : 0.25, 0.42};
            plank.headForward = side_ * -0.35;
            flat.hips.y = side_ * 0.84; flat.board.y = side_ * 0.02; flat.headForward = side_ * -0.45; flat.chestForward = side_ * -0.20;
            whip.hips.y = side_ * 0.84;
            if (toes) { whip.board = {0, 0.42, 0.62}; whip.boardForward = 2.75; whip.chestForward = -0.05; whip.headForward = 0.10; whip.hipsForward = 1.68; }
            else { whip.board = {0, -0.55, 0.92}; whip.boardForward = -2.70; whip.chestForward = 0.35; whip.headForward = 0.45; whip.hipsForward = -1.75; }
            Figure rest = toes ? prone() : supine();
            rest.hips.y = side_ * 0.88; rest.board.y = side_ * 0.06;
            return play(from_, {{0.09, plank}, {0.15, flat, true}, {0.42, whip}, {0.78, rest, true}, {1.2, rest}}, t);
        }
        case board::Fall::Crumpled: {
            // The legs fold and the rider drops straight down onto the board, then slumps.
            Figure fold, low;
            fold.board = {0, 0, 0}; fold.boardForward = side_ * 0.08; fold.flex = 0.16;
            fold.hips = {0, -0.16, 0.42}; fold.hipsForward = 0.55; fold.chestForward = 0.95; fold.headForward = 0.35;
            fold.left = {0.36, 0.30, -0.30}; fold.right = {-0.36, 0.30, -0.30}; fold.knees = 0.8;
            low = fold;
            low.hips = {0, -0.20, 0.34}; low.chestForward = 1.10; low.flex = -0.04;
            Figure slump;
            if (toes) {
                slump.board = {0, -0.28, 0.12}; slump.boardForward = 1.05; slump.hips = {0, 0.10, 0.46}; slump.hipsForward = 1.15;
                slump.chestForward = 0.35; slump.headForward = 0.40; slump.left = {0.22, 0.46, 0.06}; slump.right = {-0.22, 0.46, 0.02};
            } else {
                slump = seated();
                slump.hipsForward = 0.05; slump.chestForward = 0.85; slump.headForward = 0.45; slump.headTurn = 0;
                slump.left = {0.24, 0.36, -0.22}; slump.right = {-0.24, 0.36, -0.22};
            }
            return play(from_, {{0.13, fold, true}, {0.30, low}, {0.55, low}, {1.05, slump}}, t);
        }
        case board::Fall::Collided: {
            // The board stops and the body carries on over the end of it, swinging round to
            // land face down with the head pointing the way they were going.
            Figure pitch, over;
            pitch.board = {0, 0, 0.14}; pitch.boardSide = ahead_ * 0.35;
            pitch.hips = {ahead_ * 0.38, 0.05, 0.80}; pitch.hipsSide = ahead_ * 0.75; pitch.chestSide = ahead_ * 0.45;
            pitch.yaw = -ahead_ * 0.35; pitch.chestForward = 0.25;
            pitch.left = {0.50, 0.25, 0.12}; pitch.right = {-0.50, 0.25, 0.12};
            over.yaw = -ahead_ * 1.15; over.board = {0, -0.10, 0.52}; over.boardForward = 1.45; over.boardSide = ahead_ * 0.25;
            over.hips = {0, 0.62, 0.58}; over.hipsForward = 1.75; over.hipsSide = ahead_ * 0.15;
            over.left = {0.30, 0.25, 0.42}; over.right = {-0.30, 0.25, 0.42}; over.headForward = -0.2;
            Figure flat = prone();
            flat.yaw = -ahead_ * 1.45; flat.hips.y = 0.86; flat.board.y = 0.05; flat.board.z = 0.30; flat.boardForward = 1.9;
            Figure rest = flat;
            rest.board = {0, 0.06, 0.14}; rest.boardForward = 1.35; rest.left = {0.44, 0.10, 0.22};
            return play(from_, {{0.16, pitch}, {0.38, over}, {0.54, flat, true}, {0.85, rest, true}, {1.3, rest}}, t);
        }
        default: return from_;
        }
    }

    // Back onto the feet: from the front by way of hands and knees, from the back by sitting up.
    Figure rise(double t, const Figure& standing) const {
        Figure start = from_;
        start.hipsForward = std::remainder(start.hipsForward, 2 * pi);
        start.boardForward = std::remainder(start.boardForward, 2 * pi);
        Figure push, up = standing;
        up.board = {0, 0, 0}; up.boardForward = 0;
        push.board = {0, 0, 0.04}; push.boardForward = side_ > 0 && fallTime_ >= 0 ? 0.35 : -0.30;
        push.hips = {0, -0.16, 0.50}; push.hipsForward = 0.65; push.chestForward = 0.60; push.headForward = -0.55; push.knees = 0.6;
        if (side_ > 0 && fallTime_ >= 0) {
            Figure kneel;
            kneel.board = {0, -0.30, 0.12}; kneel.boardForward = 1.05; kneel.hips = {0, 0.14, 0.47}; kneel.hipsForward = 1.20;
            kneel.chestForward = 0.10; kneel.headForward = -0.55; kneel.left = {0.20, 0.52, 0.04}; kneel.right = {-0.20, 0.52, 0.04};
            push.left = {0.24, 0.45, -0.10}; push.right = {-0.24, 0.45, -0.10};
            return play(start, {{0.65, kneel}, {1.25, push}, {riseSeconds, up}}, t);
        }
        push.left = {0.30, 0.46, -0.12}; push.right = {-0.40, -0.12, -0.30};
        if (!started_) return play(seated(), {{0.3, seated()}, {0.7, seated()}, {1.25, push}, {riseSeconds, up}}, t);
        return play(start, {{0.65, seated()}, {1.25, push}, {riseSeconds, up}}, t);
    }

    // ---------- solving ----------
    // The turn that carries one pair of directions onto another.
    static Quat turnBetween(const Vec3& fromDir, const Vec3& fromPole, const Vec3& toDir, const Vec3& toPole) {
        const auto frame = [](const Vec3& dir, const Vec3& pole) {
            const Vec3 z = unit(dir), x = unit(pole - z * dot(pole, z)), y = cross(z, x);
            const double m[3][3] = {{x.x, y.x, z.x}, {x.y, y.y, z.y}, {x.z, y.z, z.z}};
            const double trace = m[0][0] + m[1][1] + m[2][2];
            Quat q;
            if (trace > 0) {
                const double s = 2 * std::sqrt(trace + 1);
                q = {(m[2][1] - m[1][2]) / s, (m[0][2] - m[2][0]) / s, (m[1][0] - m[0][1]) / s, s / 4};
            } else {
                const int i = m[0][0] > m[1][1] && m[0][0] > m[2][2] ? 0 : m[1][1] > m[2][2] ? 1 : 2, j = (i + 1) % 3, k = (i + 2) % 3;
                const double s = 2 * std::sqrt(std::max(1e-12, 1 + m[i][i] - m[j][j] - m[k][k]));
                double v[3];
                v[i] = s / 4; v[j] = (m[j][i] + m[i][j]) / s; v[k] = (m[k][i] + m[i][k]) / s;
                q = {v[0], v[1], v[2], (m[k][j] - m[j][k]) / s};
            }
            return q;
        };
        return frame(toDir, toPole) * frame(fromDir, fromPole).inverse();
    }

    static Quat tip(double forward, double side, double turn) {
        return about({1, 0, 0}, -forward) * about({0, 1, 0}, side) * about({0, 0, 1}, -turn);
    }

    void put(Bone b, const Vec3& pos, const Quat& turn) { pose[size_t(b)] = {pos, turn}; }
    // Carried along by its parent, with an extra turn of its own.
    void carry(Bone b, const Quat& extra = {}) {
        const BonePose& p = pose[size_t(bones[b].parent)];
        put(b, p.pos + p.turn * (bones[b].rest - bones[bones[b].parent].rest), p.turn * extra);
    }

    // Two bones from `from` to `to`, bent toward `pole`. Returns where the end really got to.
    Vec3 bend(Bone upper, Bone lower, Bone end, const Vec3& from, Vec3 to, const Vec3& pole, const Vec3& restPole, double a, double b) {
        const Vec3 way = unit(to - from);
        const double d = clamp(length(to - from), std::fabs(a - b) + 0.02, (a + b) * 0.998);
        to = from + way * d;
        const Vec3 out = unit(pole - way * dot(pole, way));
        const double x = (a * a - b * b + d * d) / (2 * d);
        const Vec3 joint = from + way * x + out * std::sqrt(std::max(0.0, a * a - x * x));
        put(upper, from, turnBetween(bones[lower].rest - bones[upper].rest, restPole, joint - from, out));
        put(lower, joint, turnBetween(bones[end].rest - bones[lower].rest, restPole, to - joint, out));
        return to;
    }

    void solve(Figure f, double face) {
        const Quat boardTurn = tip(f.boardForward, f.boardSide, f.boardTurn);
        const Quat hipsTurn = tip(f.hipsForward, f.hipsSide, f.hipsTurn);
        const auto ankle = [&](Bone foot) { return f.board + boardTurn * bones[foot].rest; };
        const auto hip = [&](Bone leg) { return f.hips + hipsTurn * (bones[leg].rest - bones[Pelvis].rest); };

        // Lying on the snow, nothing may sink into it.
        const auto liftBoard = [&] {
            double low = 0;
            for (double x : {-0.76, 0.76}) for (double y : {-0.13, 0.13}) low = std::min(low, (f.board + boardTurn * Vec3{x, y, 0.02}).z);
            f.board.z -= low;
        };
        if (grounded_) { f.hips.z = std::max(f.hips.z, 0.13); liftBoard(); }
        // Legs only reach so far. Riding, the hips come to the board; falling, the board comes along.
        for (int pass = 0; pass < 8; ++pass) {
            for (int i = 0; i < 2; ++i) {
                const Vec3 gap = ankle(i ? FootR : FootL) - hip(i ? ThighR : ThighL);
                const double d = length(gap), fit = clamp(d, 0.30, (thigh + calf) * 0.985);
                const Vec3 move = unit(gap) * (d - fit);
                if (grounded_) f.board = f.board - move; else f.hips = f.hips + move;
            }
            if (grounded_) liftBoard();
        }

        put(Root, {}, {});
        put(Board, f.board + boardTurn * bones[Board].rest, boardTurn);
        carry(BoardNose, about({0, 1, 0}, -f.flex));
        carry(BoardTail, about({0, 1, 0}, f.flex));
        put(Pelvis, f.hips, hipsTurn);

        const Quat third = tip(f.chestForward / 3, f.chestSide / 3, f.chestTurn / 3);
        carry(Spine1, third);
        carry(Spine2, third);
        carry(Spine3, third);
        carry(Neck, tip(f.headForward * 0.4, f.headSide * 0.4, f.headTurn * 0.35));
        carry(Head, tip(f.headForward * 0.6, f.headSide * 0.6, f.headTurn * 0.65));

        for (int i = 0; i < 2; ++i) {
            const double which = i ? -1 : 1;
            // Legs.
            const Bone foot = i ? FootR : FootL, leg = i ? ThighR : ThighL;
            const Vec3 kneeWay = boardTurn * Vec3{which * f.knees, 1, 0.25} + hipsTurn * Vec3{which * f.knees * 0.5, 0.6, 0};
            const Vec3 ankleAt = bend(leg, i ? CalfR : CalfL, foot, hip(leg), ankle(foot), kneeWay, {0, 1, 0}, thigh, calf);
            put(foot, ankleAt, boardTurn);

            // Arms. The shoulder rises and reaches a little with the hand.
            const Bone collar = i ? ClavicleR : ClavicleL, upper = i ? UpperArmR : UpperArmL, lower = i ? LowerArmR : LowerArmL, hand = i ? HandR : HandL;
            const Vec3 aim = i ? f.right : f.left;
            const double lift = clamp((aim.z + 0.05) * 0.9, -0.05, 0.4), reach = clamp((aim.y - 0.1) * 0.6, -0.25, 0.3);
            carry(collar, about({0, 1, 0}, -which * lift) * about({0, 0, 1}, which * reach));
            carry(upper);
            const BonePose chest = pose[Spine3];
            const Vec3 middle = chest.pos + chest.turn * Vec3{0, 0.03, 0.10};
            Vec3 target = middle + chest.turn * aim;
            const double floor = grounded_ ? 0.05 : 0.06;
            target.z = std::max(target.z, floor);
            const Vec3 elbowWay = chest.turn * Vec3{which * 0.55, -0.65, -0.45 + 0.5 * clamp(aim.z, 0, 0.5)};
            Vec3 from = pose[size_t(upper)].pos;
            const Vec3 wrist = bend(upper, lower, hand, from, target, elbowWay, {0, -1, 0}, upperArm, foreArm);
            put(hand, wrist, pose[size_t(lower)].turn * about({1, 0, 0}, 0.12));
            // An elbow under the snow is swung up out of it.
            if (pose[size_t(lower)].pos.z < 0.05) {
                bend(upper, lower, hand, from, wrist, elbowWay + Vec3{0, 0, 3}, {0, -1, 0}, upperArm, foreArm);
                pose[size_t(hand)].turn = pose[size_t(lower)].turn * about({1, 0, 0}, 0.12);
            }
        }

        if (grounded_) {  // rest the trunk and head on the snow rather than in it
            const Vec3 crown = pose[Head].pos + pose[Head].turn * Vec3{0, 0.02, 0.12};
            const double low = std::min({0.0, crown.z - 0.13, pose[Spine3].pos.z - 0.12, pose[CalfL].pos.z - 0.06, pose[CalfR].pos.z - 0.06});
            for (int b = Pelvis; b < ScarfA1; ++b) if (b != FootL && b != FootR) pose[size_t(b)].pos.z -= low;
            if (low < -1e-3) refit(boardTurn);
        }

        const Quat round = about({0, 0, 1}, f.yaw + (face < 0 ? pi : 0));
        for (int b = Board; b < ScarfA1; ++b) put(Bone(b), round * pose[size_t(b)].pos, round * pose[size_t(b)].turn);
        if (face < 0) {  // the board itself is not turned round, only the rider on it
            const Quat back = about({0, 0, 1}, pi);
            for (Bone b : {Board, BoardNose, BoardTail}) pose[size_t(b)].turn = pose[size_t(b)].turn * back;
            std::swap(pose[BoardNose].pos, pose[BoardTail].pos);
            std::swap(pose[BoardNose].turn, pose[BoardTail].turn);
        }
    }

    // After the body is lifted, the legs are bent again to meet the board.
    void refit(const Quat& boardTurn) {
        for (int i = 0; i < 2; ++i) {
            const Bone leg = i ? ThighR : ThighL, foot = i ? FootR : FootL;
            const Vec3 pole = boardTurn * Vec3{i ? -0.3 : 0.3, 1, 0.25};
            pose[size_t(foot)].pos = bend(leg, i ? CalfR : CalfL, foot, pose[size_t(leg)].pos, pose[size_t(foot)].pos, pole, {0, 1, 0}, thigh, calf);
        }
    }

    // ---------- scarf ----------
    // Two tails of points in the world, so speed, turns and falls trail them by themselves.
    void hangScarf(const board::State& s, double dt) {
        const Vec3 fwd = s.heading, up = s.up, right = cross(up, fwd);
        const auto out = [&](const Vec3& p) { return s.pos + fwd * p.x + right * p.y + up * p.z; };
        const auto in = [&](const Vec3& v) { return Vec3{dot(v, fwd), dot(v, right), dot(v, up)}; };
        const BonePose chest = pose[Spine3], neck = pose[Neck];
        for (int tail = 0; tail < 2; ++tail) {
            const Bone first = tail ? ScarfB1 : ScarfA1;
            const double piece = tail ? 0.11 : 0.13;
            Vec3* p = scarf_[tail];
            Vec3* v = scarfSpeed_[tail];
            const Vec3 knot = out(chest.pos + chest.turn * (bones[first].rest - bones[Spine3].rest));
            if (!hung_ || length(p[0] - knot) > 1.5) {
                const Vec3 hang = out(chest.pos + chest.turn * (bones[first].rest - bones[Spine3].rest + Vec3{0, -0.04, -0.12})) - knot;
                for (int i = 0; i < scarfPoints; ++i) { p[i] = knot + unit(hang) * (piece * i); v[i] = {}; }
            }
            const int steps = 1 + int(dt * 240);
            const double h = dt / steps;
            const Vec3 last = p[0];
            const double speed = length(s.vel);
            for (int k = 1; k <= steps; ++k) {
                Vec3 before[scarfPoints];
                for (int i = 0; i < scarfPoints; ++i) before[i] = p[i];
                p[0] = last + (knot - last) * (double(k) / steps);
                const double at = clock_ - dt + h * k;
                for (int i = 1; i < scarfPoints; ++i) {
                    // Air holds the cloth back, and at speed makes it ripple along its length.
                    const double wave = at * (9 + speed) - i * 1.1 + tail * 1.9;
                    const Vec3 ripple = right * (std::sin(wave) * 2.2 * speed) + up * (std::sin(wave * 0.7 + 1) * 1.8 * speed);
                    v[i] = v[i] + (Vec3{0, 0, -6.0} + ripple - v[i] * (2.2 + 0.25 * speed)) * h;
                    p[i] = p[i] + v[i] * h;
                }
                const Vec3 low = out(pose[Pelvis].pos), high = out(neck.pos);
                for (int pass = 0; pass < 4; ++pass)
                    for (int i = 1; i < scarfPoints; ++i) {
                        const Vec3 gap = p[i] - p[i - 1];
                        const Vec3 fix = unit(gap) * (length(gap) - piece);
                        if (i == 1) p[i] = p[i] - fix; else { p[i] = p[i] - fix * 0.6; p[i - 1] = p[i - 1] + fix * 0.4; }
                        // Outside the back, and above the snow.
                        const Vec3 spine = high - low;
                        const Vec3 near = low + spine * clamp(dot(p[i] - low, spine) / dot(spine, spine), 0, 1);
                        const double away = length(p[i] - near), keep = 0.19;
                        if (away < keep) p[i] = near + unit(p[i] - near) * keep;
                        const double height = dot(p[i] - s.pos, up);
                        if (height < 0.03) p[i] = p[i] + up * (0.03 - height);
                    }
                for (int i = 1; i < scarfPoints; ++i) v[i] = (p[i] - before[i]) * (1 / h);
            }
            for (int i = 0; i + 1 < scarfPoints; ++i) {
                const Vec3 way = unit(in(p[i + 1] - p[i]));
                Vec3 wide = i ? pose[size_t(first + i - 1)].turn * Vec3{1, 0, 0} : chest.turn * Vec3{1, 0, 0};
                if (length(cross(wide, way)) < 0.1) wide = chest.turn * Vec3{0, 0, 1};
                put(Bone(first + i), in(p[i] - s.pos), turnBetween({0, -1, 0}, {1, 0, 0}, way, wide));
            }
        }
        hung_ = true;
    }
};

}  // namespace rider
