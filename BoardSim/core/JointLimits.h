// JointLimits: how far a person's joints go, and how to read those angles off a pose. Standard
// C++17, no engine dependency. Riding poses, the body's give and the ragdoll all use this one table.
//
// Where the numbers come from, in degrees:
//   [C] CDC, Normal Joint Range of Motion Study, men and women of 20 to 44 (Soucie and others, 2011),
//       archive.cdc.gov/www_cdc_gov/ncbddd/jointrom. The larger of the two is used.
//   [A] American Academy of Orthopaedic Surgeons, as listed by Physiopedia, "Range of Motion Normative Values".
//   [V] US Code of Federal Regulations, 38 CFR 4.71a, for the neck and back.
//   [D] Australian Department of Veterans' Affairs, table 3.5.1, average ranges of joint movements.
//   [B] Mean peak plus one standard deviation over 152 landings in soft snowboard boots,
//       ojs.ub.uni-konstanz.de/cpa/article/view/5172.
//   [E] Our estimate, where no published figure was found.
#pragma once
#include "RiderBones.h"
#include <algorithm>
#include <array>

namespace rider {

// Left and right are the same joint in a mirror. Bending forward, outward and turning out are positive.
enum Motion {
    BackBend, BackSide, BackTurn,
    NeckBend, NeckSide, NeckTurn,
    HipBend, HipOut, HipTurn,
    KneeBend,
    AnkleBend, AnkleRoll, AnkleTurn,
    ArmRaise, ArmTurn,
    ElbowBend,
    MotionCount
};
struct Range { const char* name; double least, most; };
inline constexpr double degree = 3.14159265358979 / 180;
inline constexpr std::array<Range, MotionCount> ranges = {{
    {"back, bending", -30, 90},             // [V]
    {"back, to the side", -30, 30},         // [V]
    {"back, turning", -30, 30},             // [V]
    {"neck, bending", -45, 45},             // [V]
    {"neck, to the side", -45, 45},         // [V]
    {"neck, turning", -80, 80},             // [V]
    {"hip, bending", -18, 134},             // [C]
    {"hip, outward", -20, 40},              // [A]
    {"hip, turning out", -45, 45},          // [A]
    {"knee, bending", -2, 142},             // [C]
    {"ankle, shin forward", -15, 34},       // [B] forward. Back against the highback is [E]
    {"ankle, rolled in", -20, 37},          // [D] sole outward, [B] sole inward
    {"shin and ankle, turning out", -30, 40},  // [E] a bent knee lets the shin turn, the boot stops the ankle
    {"arm, raised", 0, 172},                // [C] forward. Less in other directions, see armLimit()
    {"arm, turning out", -70, 90},          // [A]
    {"elbow, bending", -5, 150},            // [C]
}};

// How far the upper arm can rise from hanging, by direction: 0 is straight out to the side, a quarter
// turn is forward, more is across the chest, and less than 0 is behind.
inline double armLimit(double toward) {
    // Behind 50 [A, 40 to 60], out 170 [A, 160 to 180], forward 172 [C], across the chest 30 [A] when hanging in to the body.
    static constexpr double at[] = {-180, -90, -30, 0, 90, 130, 180}, most[] = {30, 50, 120, 170, 172, 110, 30};
    const double t = toward / degree;
    for (int i = 0; i < 6; ++i)
        if (t <= at[i + 1]) return (most[i] + (most[i + 1] - most[i]) * std::max(0.0, t - at[i]) / (at[i + 1] - at[i])) * degree;
    return 30 * degree;
}

// A joint moves freely for most of its range, then resists more and more, and never passes the end.
inline double within(double angle, double least, double most) {
    const auto ease = [](double v, double end) {
        const double free = 0.8 * end, left = end - free;
        return v <= free || left <= 0 ? std::min(v, std::max(end, 0.0)) : free + left * (1 - std::exp(-(v - free) / left));
    };
    return angle >= 0 ? ease(angle, most) : -ease(-angle, -least);
}
inline double within(double angle, Motion m) { return within(angle, ranges[m].least * degree, ranges[m].most * degree); }

// ---------- reading angles ----------
struct Swing { double bend = 0, out = 0, turn = 0; };

// A limb that hangs down at rest. `way` is where it points in its parent's axes and `turn` how it is
// turned from rest there. `side` is 1 for the left limb and -1 for the right.
inline Quat hanging(double bend, double out, double side) { return about({1, 0, 0}, bend) * about({0, 1, 0}, -side * out); }
inline Swing swingOf(const Quat& turn, const Vec3& rest, double side) {
    const auto read = [&](const Vec3& way) {
        const Vec3 d = way * (1 / length(way));
        return Swing{std::atan2(d.y, -d.z), std::asin(std::max(-1.0, std::min(1.0, d.x * side))), 0};
    };
    Swing s = read(turn * rest);
    const Swing still = read(rest);
    const Quat left = hanging(s.bend, s.out, side).inverse() * turn * hanging(still.bend, still.out, side);
    s.turn = std::remainder(2 * std::atan2(left.z, left.w), 2 * 3.14159265358979) * side * -1;
    return s;
}
inline Quat swung(const Swing& s, const Vec3& rest, double side) {
    const Swing still = swingOf({}, rest, side);
    return hanging(s.bend, s.out, side) * about({0, 0, 1}, -s.turn * side) * hanging(still.bend, still.out, side).inverse();
}

// The upper arm by how high it is raised and which way, because those two limit each other.
struct Raised { double raise = 0, toward = 0, turn = 0; };
inline Quat raisedTo(double raise, double toward, double side) {
    return about({std::sin(toward), -side * std::cos(toward), 0}, raise);
}
inline Raised raisedOf(const Quat& turn, const Vec3& rest, double side) {
    const auto read = [&](const Vec3& way) {
        const Vec3 d = way * (1 / length(way));
        return Raised{std::acos(std::max(-1.0, std::min(1.0, -d.z))), std::atan2(d.y, d.x * side), 0};
    };
    Raised r = read(turn * rest);
    const Raised still = read(rest);
    const Quat left = raisedTo(r.raise, r.toward, side).inverse() * turn * raisedTo(still.raise, still.toward, side);
    r.turn = std::remainder(2 * std::atan2(left.z, left.w), 2 * 3.14159265358979) * -side;
    return r;
}
inline Quat raised(const Raised& r, const Vec3& rest, double side) {
    const Vec3 d = rest * (1 / length(rest));
    const double up = std::acos(-d.z), toward = std::atan2(d.y, d.x * side);
    return raisedTo(r.raise, r.toward, side) * about({0, 0, 1}, -r.turn * side) * raisedTo(up, toward, side).inverse();
}

// The back and neck: bent forward, then to the left, then turned to face left.
struct Trunk { double bend = 0, side = 0, turn = 0; };
inline Quat leaning(const Trunk& t) { return about({1, 0, 0}, -t.bend) * about({0, 1, 0}, t.side) * about({0, 0, 1}, -t.turn); }
inline Trunk leaningOf(const Quat& q) {
    const Vec3 z = q * Vec3{0, 0, 1};
    return {std::atan2(z.y, z.z), std::asin(std::max(-1.0, std::min(1.0, z.x))), std::atan2((q * Vec3{0, 1, 0}).x, (q * Vec3{1, 0, 0}).x)};
}

// How a hinge has folded: knees and elbows have one way to go.
inline Vec3 boneWay(Bone b) { return bones[b + 1].rest - bones[b].rest; }
inline double foldOf(const Vec3& upper, const Vec3& lower, const Vec3& axis) { return std::atan2(dot(cross(upper, lower), axis), dot(upper, lower)); }

// The boots are bolted on with the toes this far out.
inline constexpr double toesOut = 12 * degree;
struct Ankle { double bend = 0, roll = 0, turn = 0; };
// `foot` is how the foot is turned from rest in the shin's axes. It is read the other way round, as
// where the shin stands over the foot.
inline Quat standing(double bend, double roll, double side) { return about({1, 0, 0}, -bend) * about({0, 1, 0}, side * roll); }
inline Ankle ankleOf(const Quat& foot, Bone shin, double side) {
    const Quat out = about({0, 0, 1}, side * toesOut);
    const auto read = [&](const Quat& q) {
        const Vec3 up = q * (boneWay(shin) * (-1 / length(boneWay(shin))));
        return Ankle{std::atan2(up.y, up.z), std::asin(std::max(-1.0, std::min(1.0, up.x * side))), 0};
    };
    const Quat now = out * foot.inverse();
    Ankle a = read(now);
    const Ankle still = read(out);
    const Quat left = standing(a.bend, a.roll, side).inverse() * now * (standing(still.bend, still.roll, side).inverse() * out).inverse();
    a.turn = std::remainder(2 * std::atan2(left.z, left.w), 2 * 3.14159265358979) * side;
    return a;
}
inline Quat ankled(const Ankle& a, Bone shin, double side) {
    const Quat out = about({0, 0, 1}, side * toesOut);
    const Vec3 up = out * (boneWay(shin) * (-1 / length(boneWay(shin))));
    const Quat still = standing(std::atan2(up.y, up.z), std::asin(up.x * side), side);
    return (out.inverse() * standing(a.bend, a.roll, side) * about({0, 0, 1}, a.turn * side) * still.inverse() * out).inverse();
}

// ---------- keeping to them ----------
// Each takes how a part is turned from rest in its parent's axes and gives the nearest turn a person
// could make. `Limit` is within(), or stopped() for the hard end of the range.
inline double stopped(double angle, double least, double most) { return std::max(least, std::min(most, angle)); }
enum class Joints { Back, Neck, Hip, Ankle, Arm, Elbow, Knee };
template <class Limit>
Quat kept(Joints joint, const Quat& q, double side, const Limit& limit) {
    const auto to = [&](double v, Motion m) { return limit(v, ranges[m].least * degree, ranges[m].most * degree); };
    const bool left = side > 0;
    switch (joint) {
    case Joints::Back: { const Trunk t = leaningOf(q); return leaning({to(t.bend, BackBend), to(t.side, BackSide), to(t.turn, BackTurn)}); }
    case Joints::Neck: { const Trunk t = leaningOf(q); return leaning({to(t.bend, NeckBend), to(t.side, NeckSide), to(t.turn, NeckTurn)}); }
    case Joints::Hip: {
        const Vec3 rest = boneWay(left ? ThighL : ThighR);
        const Swing s = swingOf(q, rest, side);
        return swung({to(s.bend, HipBend), to(s.out, HipOut), to(s.turn, HipTurn)}, rest, side);
    }
    case Joints::Ankle: {
        const Bone shin = left ? CalfL : CalfR;
        const Ankle a = ankleOf(q, shin, side);
        return ankled({to(a.bend, AnkleBend), to(a.roll, AnkleRoll), to(a.turn, AnkleTurn)}, shin, side);
    }
    case Joints::Arm: {
        const Vec3 rest = boneWay(left ? UpperArmL : UpperArmR);
        const Raised r = raisedOf(q, rest, side);
        return raised({limit(r.raise, 0, armLimit(r.toward)), r.toward, to(r.turn, ArmTurn)}, rest, side);
    }
    default: return q;
    }
}
inline Quat eased(Joints joint, const Quat& q, double side) { return kept(joint, q, side, [](double v, double a, double b) { return within(v, a, b); }); }
inline Quat stopped(Joints joint, const Quat& q, double side) { return kept(joint, q, side, [](double v, double a, double b) { return stopped(v, a, b); }); }

// Every joint of a pose. Index by Motion, then 0 for the left and 1 for the right. The arm's raise is
// given as a share of how far it could go that way, times its largest range.
using JointAngles = std::array<std::array<double, 2>, MotionCount>;
template <class Pose>
JointAngles anglesOf(const Pose& pose) {
    const auto rel = [&](Bone from, Bone to) { return pose[size_t(from)].turn.inverse() * pose[size_t(to)].turn; };
    JointAngles a{};
    const Trunk back = leaningOf(rel(Pelvis, Spine3)), neck = leaningOf(rel(Spine3, Head));
    a[BackBend].fill(back.bend); a[BackSide].fill(back.side); a[BackTurn].fill(back.turn);
    a[NeckBend].fill(neck.bend); a[NeckSide].fill(neck.side); a[NeckTurn].fill(neck.turn);
    for (size_t i = 0; i < 2; ++i) {
        const double side = i ? -1 : 1;
        const Bone thigh = i ? ThighR : ThighL, calf = i ? CalfR : CalfL, foot = i ? FootR : FootL;
        const Bone upper = i ? UpperArmR : UpperArmL, lower = i ? LowerArmR : LowerArmL;
        const Swing hip = swingOf(rel(Pelvis, thigh), boneWay(thigh), side);
        a[HipBend][i] = hip.bend; a[HipOut][i] = hip.out; a[HipTurn][i] = hip.turn;
        a[KneeBend][i] = foldOf(pose[size_t(thigh)].turn * boneWay(thigh), pose[size_t(calf)].turn * boneWay(calf), pose[size_t(thigh)].turn * Vec3{-1, 0, 0});
        const Ankle ankle = ankleOf(rel(calf, foot), calf, side);
        a[AnkleBend][i] = ankle.bend; a[AnkleRoll][i] = ankle.roll; a[AnkleTurn][i] = ankle.turn;
        const Raised arm = raisedOf(rel(Spine3, upper), boneWay(upper), side);
        a[ArmRaise][i] = arm.raise / armLimit(arm.toward) * ranges[ArmRaise].most * degree; a[ArmTurn][i] = arm.turn;
        const Vec3 one = pose[size_t(upper)].turn * boneWay(upper), two = pose[size_t(lower)].turn * boneWay(lower);
        a[ElbowBend][i] = std::atan2(length(cross(one, two)), dot(one, two));
    }
    return a;
}

}  // namespace rider
