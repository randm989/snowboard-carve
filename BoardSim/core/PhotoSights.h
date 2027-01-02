// What stands near the photographers that can go in a picture with the rider: trees, rocks, lift towers, huts and whatever else is drawn
// beside a run. For Photos::sights, once for each run. Standard C++17, no engine dependency.
#pragma once
#include "Photos.h"
#include "Scenery.h"

namespace board {

inline std::vector<Photos::Sight> photoSights(const Course& c, const Scenery& around) {
    std::vector<Photos::Sight> all;
    const auto& who = c.photographers();
    if (who.empty()) return all;
    const auto near = [&](double x, double y) {
        for (const Photographer& p : who) if (std::hypot(x - p.x, y - p.y) < 110) return true;
        return false;
    };
    for (const TreePlace& t : around.trees) if (near(t.x, t.y)) {
        static constexpr double tall[] = {7.1, 6.2, 5.2, 2.3, 5.1};
        all.push_back({{t.x, t.y, t.z}, tall[t.kind] * t.scale, 2.6 * t.scale});
    }
    for (int k = 0; k < Scenery::KindCount; ++k) {
        if (k == Scenery::Chair || k == Scenery::Marker || k == Scenery::ShrubBare || k == Scenery::ShrubTuft || k == Scenery::Rope || around.placements[k].empty()) continue;
        double high = 0, wide = 0;
        for (const Shape::Vertex& v : around.shapes[k].vertices) { high = std::max(high, double(v.z)); wide = std::max(wide, 2 * std::hypot(double(v.x), double(v.y))); }
        for (const Placement& it : around.placements[k]) if (high * it.scale > 0.9 && near(it.x, it.y)) all.push_back({{it.x, it.y, it.z}, high * it.scale, wide * it.scale});
    }
    return all;
}

// The sun as it is painted, if it is up and not behind falling snow.
inline Vec3 photoSun(const Daylight& day) { return day.night > 0.5 || day.snowfall > 0.3 || day.stands <= 0 ? Vec3{} : day.paintedSun(); }

}  // namespace board
