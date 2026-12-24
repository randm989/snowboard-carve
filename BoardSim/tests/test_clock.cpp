// The open mountain's clock and light: it only goes up, never jumps, and the light changes gently all day.
#include "../core/DayClock.h"
#include <cstdio>
using namespace board;
static int failed = 0;
static void check(bool ok, const char* what) { std::printf("%s  %s\n", ok ? "pass" : "FAIL", what); if (!ok) ++failed; }
int main() {
    using C = DayClock;
    const double from = 1.8e9;
    bool up = true, smooth = true, lit = true, still = true;
    double was = hoursAt(from), dusk = 0, sunUp = 0;
    Daylight before = daylightAt(was);
    for (double t = 0.1; t < 2 * C::wholeDay; t += 0.1) {
        const double now = hoursAt(from + t);
        up = up && now > was && now - was < 0.02;
        const Daylight d = daylightAt(now);
        const Vec3 a = d.toSun(), b = before.toSun(), p = d.paintedSun(), q = before.paintedSun();
        // By night, when nothing can be seen of it, the sun goes back to where it rises.
        smooth = smooth && std::abs(d.sun - before.sun) < 0.006 && std::abs(d.night - before.night) < 0.02 && std::abs(d.mist - before.mist) < 0.01 && std::abs(d.wash - before.wash) < 0.02;
        if (d.night < 0.5) still = still && length(a - b) < 0.01 && length(p - q) < 0.02;
        lit = lit && d.sun > 0 && d.sun < 0.5 && d.elevation >= 5 && std::isfinite(d.facing()) && std::abs(length(p) - 1) < 1e-9;
        const double hour = now - 24 * std::floor(now / 24);
        dusk += hour >= 17 && hour < 19 ? 0.1 : 0;
        sunUp += d.stands > 0 ? 0.1 : 0;
        was = now, before = d;
    }
    check(up, "time only goes up, and never jumps");
    check(smooth, "the light has no steps in it");
    check(still, "nor has the sun's path while it can be seen");
    check(lit, "the light always stands above the ground, and shaded snow keeps more than half");
    check(std::abs(dusk / 2 - C::duskSeconds) < 1, "five to seven in the evening takes five minutes");
    std::printf("      the sun is up for %.1f of %.1f minutes\n", sunUp / 120, C::wholeDay / 60);
    check(std::abs(daylightAt(17).stands) < 6 && daylightAt(17).stands > 0, "at five the sun is about to set");
    check(daylightAt(18).stands < 0 && daylightAt(18).night > 0.1, "at six it has set");
    check(daylightAt(12).night == 0 && daylightAt(24 * 1.5e6 + 12).elevation > 30, "noon is noon on any day");
    std::printf("%d failed\n", failed);
    return failed != 0;
}
