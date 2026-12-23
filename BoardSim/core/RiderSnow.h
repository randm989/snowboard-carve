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

// Call each frame after Animator::update. Does nothing while the rider is up.
inline void tumble(const Animator& animator, const board::State& s, const board::Course& course, board::Snow& snow, double dt) {
    if (s.fall == board::Fall::None) return;
    const Vec3 right = cross(s.up, s.heading);
    std::vector<board::Limb> limbs;
    const auto add = [&](const Vec3& p, double radius) { limbs.push_back({s.pos - s.up * snow.sink + s.heading * p.x + right * p.y + s.up * p.z, radius}); };
    for (const auto& part : bulk) add(animator.pose[size_t(part.bone)].pos, part.radius);
    // The board is long, so it needs more than its three bones to scrape the snow along its whole length.
    const Vec3& middle = animator.pose[size_t(Board)].pos;
    for (Bone end : {BoardNose, BoardTail})
        for (double k : {0.33, 0.67}) add(middle + (animator.pose[size_t(end)].pos - middle) * k, 0.08);
    snow.tumble(limbs, course, dt);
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
        const double off = (at.z - (top > hill + 2 ? hill : top)) * s.up.z - part.radius;  // a tree is not snow
        switch (part.bone) {
            case HandL: t.gap[board::Touching::HandL] = t.kneeling ? animator.handUp(0) : off; break;
            case HandR: t.gap[board::Touching::HandR] = t.kneeling ? animator.handUp(1) : off; break;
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
