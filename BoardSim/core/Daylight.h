// The light for a ride, shared by the browser page and Unreal. Axes as in Courses.h.
#pragma once
#include "BoardSim.h"

namespace board {

struct Daylight {
    const char* name;
    double bearing;    // where the sun stands, in degrees: 0 is straight down the hill, positive to the right
    double elevation;  // degrees above the horizon
    double sun;        // the share of level snow's light that comes from the sun; the sky gives the rest
    double mist;       // 0 is clear air, 1 hides everything past a few turns
    double wash;       // how much ink the sky takes, 0 to 1
    double snowfall;   // 0 is none, 1 is heavy
    double night = 0;  // 0 while the sun is up, 1 in the dark
    double stands = elevation;  // where the sun itself is, in degrees: under the horizon after dusk, when `elevation` stays above it

    Vec3 toSun() const {
        const double b = bearing / 57.29578, e = elevation / 57.29578;
        return {std::cos(e) * std::cos(b), std::cos(e) * std::sin(b), std::sin(e)};
    }
    // Where the sun is painted. A high one would never be in the picture, which looks down the hill, so it is painted
    // lower than its light comes from: at 9 degrees for 34, at 7 for 17, and where it is when it sets.
    Vec3 paintedSun() const {
        const double b = bearing / 57.29578, e = (stands > 0 ? 9 * (1 - std::exp(-stands / 10)) : stands) / 57.29578;
        return {std::cos(e) * std::cos(b), std::cos(e) * std::sin(b), std::sin(e)};
    }
    // Direct light on a surface that faces the sun, where level snow gets 1 in all.
    double facing() const { return sun / std::sin(elevation / 57.29578); }
    // How light a rider is drawn where `lit` of the sun gets through, against open snow.
    double onRider(double lit) const { return 1 - sun * (1 - lit) * 0.8; }
    double sky() const { return 1 - sun; }
};

// The sun's share stays under half: any more and shaded snow turns to solid ink, and the ride can't be read.
// A low sun ahead of the rider throws shadows toward them, and shades every rise in the snow.
inline constexpr Daylight daylights[] = {
    {"Morning", -48, 17, 0.31, 0.25, 0.25, 0.0},
    {"Midday", 42, 40, 0.31, 0.10, 0.10, 0.0},
    {"Evening", 32, 9, 0.30, 0.40, 0.50, 0.0},
    {"Snowfall", -30, 35, 0.12, 0.85, 0.45, 1.0},
    {"Across", 92, 12, 0.40, 0.12, 0.20, 0.0},  // from the side, so that ridges down the hill have a bright and a dark face
    {"Night", -32, 14, 0.22, 0.22, 0.34, 0.0, 0.9, -16},  // the moon stands where its light comes from
};
inline constexpr int daylightCount = int(sizeof(daylights) / sizeof(daylights[0]));

}  // namespace board
