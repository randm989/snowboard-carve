// Everybody else on the hill as Ambience hears them: the other riders, and friends from other machines.
#pragma once
#include "Ambience.h"
#include "Company.h"

namespace board {

inline std::vector<Other> nearby(const Riders* riders, const Company* friends) {
    std::vector<Other> all;
    const auto add = [&](int id, const State& s, bool down) { all.push_back({id, s.pos, s.vel, s.skid, down, s.airborne}); };
    if (riders) for (const auto& p : riders->people()) add(p->id, p->sim.s, p->sim.s.fall != Fall::None);
    if (friends) for (const auto& m : friends->members()) if (m.second.ride.here()) add(-2 - m.first, m.second.ride.state(), m.second.ride.state().fall != Fall::None);
    return all;
}

// The snowcats at work that are near enough to be heard.
inline std::vector<Engine> engines(const Groomer* groomer, const Vec3& from) {
    std::vector<Engine> all;
    if (groomer) for (const auto& c : groomer->cats(from, AmbienceTuning{}.engineCarries)) all.push_back({c.pos, c.there});
    return all;
}

}  // namespace board
