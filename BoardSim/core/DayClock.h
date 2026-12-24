// The time of day on the open mountain, and the light it brings. Every other level keeps one light of Daylight.h.
#pragma once
#include "Daylight.h"

namespace board {

// The mountain's clock: 24 * day + hour, so 17.5 is half past five on the first day and 32 is eight the next morning.
// It only ever goes up. It is read off the computer's own clock (seconds since 1970, UTC), so friends who ride together
// have the same time without sending it, and starting a ride again does not turn it back.
// The day is quick, the dusk slow enough to watch, and the night short.
struct DayClock {
    static constexpr double dayBreaks = 7, duskFalls = 17, nightFalls = 19;
    static constexpr double daySeconds = 13 * 60, duskSeconds = 5 * 60, nightSeconds = 2 * 60;
    static constexpr double wholeDay = daySeconds + duskSeconds + nightSeconds;
};

inline double hoursAt(double unixSeconds) {
    using C = DayClock;
    const double day = std::floor(unixSeconds / C::wholeDay);
    double t = unixSeconds - day * C::wholeDay, hour;  // each day here starts at daybreak
    if (t < C::daySeconds) hour = C::dayBreaks + t / C::daySeconds * (C::duskFalls - C::dayBreaks);
    else if ((t -= C::daySeconds) < C::duskSeconds) hour = C::duskFalls + t / C::duskSeconds * (C::nightFalls - C::duskFalls);
    else hour = C::nightFalls + (t - C::duskSeconds) / C::nightSeconds * (24 + C::dayBreaks - C::nightFalls);
    return day * 24 + hour;
}

// The light at a time of hoursAt. Downhill is south, so the sun comes up on the rider's left and sets on their right,
// and is ahead of them all day.
inline Daylight daylightAt(double hours) {
    const double hour = hours - 24 * std::floor(hours / 24);
    const double rises = 6.6, sets = 17.4, high = 34;
    const double turn = std::sin(3.14159265 * (hour - rises) / (sets - rises));
    const double sun = high * (hour > rises - 3 && hour < sets + 3 ? turn : -0.8);  // where it stands, below the horizon too
    const double across = std::max(0.0, std::min(1.0, (hour - rises) / (sets - rises)));

    // What the light is like for a sun this high, from deep night to noon.
    struct Key { double sun, share, mist, wash, night; };
    static constexpr Key keys[] = {
        {-16, 0.03, 0.30, 0.34, 1.00}, {-6, 0.03, 0.34, 0.42, 0.60}, {-1, 0.06, 0.38, 0.52, 0.22}, {2, 0.20, 0.40, 0.52, 0.06},
        {5, 0.30, 0.40, 0.50, 0.00}, {10, 0.30, 0.36, 0.45, 0.00}, {17, 0.31, 0.25, 0.25, 0.00}, {34, 0.31, 0.10, 0.10, 0.00}};
    constexpr int last = int(sizeof(keys) / sizeof(keys[0])) - 1;
    int i = 0;
    while (i < last - 1 && sun > keys[i + 1].sun) ++i;
    const Key &a = keys[i], &b = keys[i + 1];
    const double t = std::max(0.0, std::min(1.0, (sun - a.sun) / (b.sun - a.sun)));
    const auto between = [t](double from, double to) { return from + (to - from) * t; };

    // Shadows longer than those of a sun at 8 degrees would only be streaks, and slow to draw, so the light stops there and fades instead.
    Daylight day{"Hour", -50 + 88 * across, std::max(8.0, sun), between(a.share, b.share), between(a.mist, b.mist), between(a.wash, b.wash), 0.0};
    if (hour < 12) day.wash = std::min(day.wash, 0.34);  // mornings are cold: the paper only warms late in the day
    day.night = between(a.night, b.night);
    day.stands = sun;
    return day;
}

}  // namespace board
