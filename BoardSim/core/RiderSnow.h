// Where a falling rider's body is, for the snow to give way to. Standard C++17.
#pragma once
#include "RiderPose.h"
#include "Snow.h"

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

}  // namespace rider
