// Where a falling rider's body is, for the snow to give way to. Standard C++17.
#pragma once
#include "RiderPose.h"
#include "Snow.h"
#include "SoundFeel.h"

namespace rider {

// The parts that can meet the snow, and how thick they are in metres.
inline constexpr struct { Bone bone; double radius; } bulk[] = {
    {Pelvis, 0.17}, {Spine2, 0.17}, {Spine3, 0.18}, {Head, 0.14}, {LowerArmL, 0.07}, {LowerArmR, 0.07}, {HandL, 0.07}, {HandR, 0.07},
    {CalfL, 0.09}, {CalfR, 0.09}, {FootL, 0.10}, {FootR, 0.10}, {BoardNose, 0.08}, {Board, 0.08}, {BoardTail, 0.08},
};

inline std::vector<board::Limb> limbsOf(const Animator& animator, const board::State& s, double sink) {
    const Vec3 right = cross(s.up, s.heading);
    std::vector<board::Limb> limbs;
    const auto add = [&](const Vec3& p, double radius) { limbs.push_back({s.pos - s.up * sink + s.heading * p.x + right * p.y + s.up * p.z, radius}); };
    // The board is thin, so its round parts lie on top of its lowest edge, or it would dig a hollow and stand over it.
    const auto onEdge = [&](const Vec3& p) {
        const double low = 0.01 + board::Tuning{}.halfWidth * std::fabs((animator.pose[size_t(Board)].turn * Vec3{0, 1, 0}).z);
        return p + Vec3{0, 0, std::max(0.0, 0.08 - low)};
    };
    for (const auto& part : bulk) {
        const Vec3& p = animator.pose[size_t(part.bone)].pos;
        add(part.bone == Board || part.bone == BoardNose || part.bone == BoardTail ? onEdge(p) : p, part.radius);
    }
    // The board is long, so it needs more than its three bones to scrape the snow along its whole length, close enough to leave no rake marks.
    const Vec3& middle = animator.pose[size_t(Board)].pos;
    for (Bone end : {BoardNose, BoardTail})
        for (double k : {0.2, 0.4, 0.6, 0.8}) add(onEdge(middle + (animator.pose[size_t(end)].pos - middle) * k), 0.08);
    return limbs;
}
// The hands of a rider who is up, where one of them drags in the snow.
inline std::vector<board::Limb> handsOf(const Animator& animator, const board::State& s, double sink) {
    const Vec3 right = cross(s.up, s.heading);
    std::vector<board::Limb> hands;
    for (int i = 0; i < 2; ++i) {
        const Vec3 p = animator.fingers(i);
        hands.push_back({s.pos - s.up * sink + s.heading * p.x + right * p.y + s.up * p.z, 0.07 * animator.trailing(i)});
        if (hands.back().radius < 0.04) hands.back().radius = 0;  // too light a touch to leave a mark
    }
    return hands;
}
// Call each frame after Animator::update. While the rider is up, only a hand in the snow does anything.
inline void tumble(const Animator& animator, const board::State& s, const board::Course& course, board::Snow& snow, double dt) {
    if (const Bone boot = animator.pushing(); boot != Root && s.fall == board::Fall::None) {
        // The figure looks along Y, over the board's right side, and a goofy one over its left.
        const Vec3 right = cross(s.up, s.heading), toes = animator.pose[size_t(boot)].turn * Vec3{0, 1, 0};
        const Vec3 way = s.heading * toes.x + right * toes.y, p = animator.pose[size_t(boot)].pos, at = s.pos + s.heading * p.x + right * p.y + way * 0.03;
        snow.print(at.x, at.y, std::atan2(way.y, way.x), 0.15, 0.055, 0.06, course);
    }
    if (s.fall == board::Fall::None) snow.comb(handsOf(animator, s, snow.sink), course, dt);
    else if (!animator.movedOn()) snow.tumble(limbsOf(animator, s, snow.sink), course, dt);
}
// Somebody else, sunk by `sink`, if they are on the fine snow. `was` is theirs to keep.
inline void tumble(const Animator& animator, const board::State& s, const board::Course& course, board::Snow& snow, double dt, double sink, std::vector<board::Limb>& was) {
    if (animator.movedOn()) return;
    if (s.fall != board::Fall::None && snow.reaches(s.pos.x, s.pos.y, 1)) snow.tumble(limbsOf(animator, s, sink), was, course, dt);
    else if (s.fall == board::Fall::None && s.handDown > 0 && snow.reaches(s.pos.x, s.pos.y, 2)) snow.comb(handsOf(animator, s, sink), was, course, dt);
    else was.clear();
}

// What a falling rider has on the snow, for SoundFeel. Call each frame after Animator::update.
inline board::Touching touching(const Animator& animator, const board::State& s, const board::Course& course) {
    board::Touching t;
    if (s.fall == board::Fall::None) return t;
    const Vec3 right = cross(s.up, s.heading);
    double low[2] = {1, 1};  // board and body: the least gap to the snow, m
    t.kneeling = animator.leaning();
    const double kneels = t.kneeling ? 0.09 : 0;  // on all fours a shin is drawn this far above the snow it rests on, m
    for (const auto& part : bulk) {
        if (part.bone == FootL || part.bone == FootR) continue;  // they are strapped to the board
        const Vec3& p = animator.pose[size_t(part.bone)].pos;
        const Vec3 at = s.pos + s.heading * p.x + right * p.y + s.up * p.z;
        const double top = course.height(at.x, at.y), hill = course.hill(at.x, at.y);
        double off = (at.z - (top > hill + 2 ? hill : top)) * s.up.z - part.radius;  // a tree is not snow
        if (!course.paths.empty()) { const board::Ground g = course.under(at); off = dot(at - g.point, g.normal) - part.radius; }
        switch (part.bone) {
            case HandL: t.gap[board::Touching::HandL] = t.kneeling ? animator.handUp(0) : off; break;
            case HandR: t.gap[board::Touching::HandR] = t.kneeling ? animator.handUp(1) : off; break;
            case LowerArmL: t.gap[board::Touching::ElbowL] = t.kneeling ? 1 : off; break;
            case LowerArmR: t.gap[board::Touching::ElbowR] = t.kneeling ? 1 : off; break;
            case CalfL: t.gap[board::Touching::KneeL] = off - kneels; break;
            case CalfR: t.gap[board::Touching::KneeR] = off - kneels; break;
            case BoardNose: t.gap[board::Touching::Nose] = off; break;
            case BoardTail: t.gap[board::Touching::Tail] = off; break;
            default: break;
        }
        const bool ofBoard = part.bone == Board || part.bone == BoardNose || part.bone == BoardTail;
        double& gap = low[ofBoard ? 0 : 1];
        gap = std::min(gap, off);
    }
    const auto on = [](double gap) { return std::max(0.0, std::min(1.0, (0.08 - gap) / 0.05)); };
    t.board = on(low[0]); t.body = on(low[1]);
    const Ragdoll& doll = animator.ragdoll();
    const auto along = [&](const Vec3& v) { return length(v - s.up * dot(v, s.up)); };
    const Vec3 body = doll.awake ? doll.speed() : s.vel;
    t.bodySpeed = along(body);
    if (doll.awake) for (int part : {Ragdoll::Hips, Ragdoll::Chest}) t.bodySpeed = std::max(t.bodySpeed, along(doll.speedOf(part)));  // rolling over
    t.boardSpeed = along(doll.awake ? doll.speedOf(Ragdoll::Deck) : s.vel);
    t.into = -dot(body, s.up);
    return t;
}

}  // namespace rider
