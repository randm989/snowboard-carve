// The rider's skeleton: every bone, where it rests, and the little rotation maths it needs.
// Standard C++17, no engine dependency. Axes as in Unreal, in metres.
#pragma once
#include "BoardSim.h"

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
// The same turn as an axis times an angle, the short way round.
inline Vec3 spin(const Quat& q) {
    const double way = q.w < 0 ? -1 : 1, s = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z);
    const double angle = 2 * std::atan2(s, q.w * way), by = s > 1e-9 ? way * angle / s : 2 * way;
    return {q.x * by, q.y * by, q.z * by};
}
inline Quat spun(const Vec3& v) {
    const double angle = length(v);
    return angle > 1e-9 ? about(v * (1 / angle), angle) : Quat{v.x / 2, v.y / 2, v.z / 2, 1};
}
inline Quat unit(const Quat& q) {
    const double by = 1 / std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return {q.x * by, q.y * by, q.z * by, q.w * by};
}
inline Vec3 cap(const Vec3& v, double most) { const double l = length(v); return l > most ? v * (most / l) : v; }
inline Quat between(const Quat& a, const Quat& b, double share) { return unit(spun(spin(b * a.inverse()) * share) * a); }
// The turn that carries X, Y and Z onto these three.
inline Quat axes(const Vec3& x, const Vec3& y, const Vec3& z) {
    const double m[3][3] = {{x.x, y.x, z.x}, {x.y, y.y, z.y}, {x.z, y.z, z.z}};
    const double trace = m[0][0] + m[1][1] + m[2][2];
    if (trace > 0) {
        const double s = 2 * std::sqrt(trace + 1);
        return {(m[2][1] - m[1][2]) / s, (m[0][2] - m[2][0]) / s, (m[1][0] - m[0][1]) / s, s / 4};
    }
    const int i = m[0][0] > m[1][1] && m[0][0] > m[2][2] ? 0 : m[1][1] > m[2][2] ? 1 : 2, j = (i + 1) % 3, k = (i + 2) % 3;
    const double s = 2 * std::sqrt(std::max(1e-12, 1 + m[i][i] - m[j][j] - m[k][k]));
    double v[3];
    v[i] = s / 4; v[j] = (m[j][i] + m[i][j]) / s; v[k] = (m[k][i] + m[i][k]) / s;
    return {v[0], v[1], v[2], (m[k][j] - m[j][k]) / s};
}

enum Bone {
    Root, Board, BoardNose, BoardTail, Pelvis, Spine1, Spine2, Spine3, Neck, Head,
    ClavicleL, UpperArmL, LowerArmL, HandL, ClavicleR, UpperArmR, LowerArmR, HandR,
    ThighL, CalfL, FootL, ThighR, CalfR, FootR,
    ScarfA1, ScarfA2, ScarfA3, ScarfA4, ScarfA5, ScarfB1, ScarfB2, ScarfB3, ScarfB4, ScarfB5,
    BindingL, BindingR,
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
    {"foot_l", CalfL, {0.26, -0.025, 0.14}},
    {"thigh_r", Pelvis, {-0.10, -0.03, 0.93}},
    {"calf_r", ThighR, {-0.18, -0.01, 0.53}},
    {"foot_r", CalfR, {-0.26, -0.025, 0.14}},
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
    // The bindings go with the boots, unless one has stepped out.
    {"binding_l", FootL, {0.26, -0.025, 0.14}},
    {"binding_r", FootR, {-0.26, -0.025, 0.14}},
};

struct BonePose {
    Vec3 pos;
    Quat turn;  // from the rest pose
};

}  // namespace rider
