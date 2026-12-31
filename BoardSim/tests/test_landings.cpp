// Small jumps on every run are worth taking: 0.5 to 1.5 s in the air, and no harder a landing than legs take with ease. The medium and big
// ones are in the parks (tests/test_board.cpp). Josh, 2026-12-27. Between trees every landing is higher and longer than its kicker (Josh, 2026-12-30).
// Deep snow and tree runs are ridden slowly, so jumps there give a little less to whoever only rolls over them.
// To see how every jump lands when it is ridden as part of its run, use playtest/landings.cpp.
#include "../core/Courses.h"
#include <cstdio>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

struct Landing { double air = 0, drop = 0, steeper = 0; bool up = true; };  // drop: onto level snow, that would be as hard, m. steeper: than the 30 m around, degrees

// Straight over it without touching the controls, and no further than a moment past the landing.
static Landing over(const Course& c, double from, double lip, double y, double along, double speed, bool hop = false) {
    BoardSim b;
    const double k = std::sqrt(1 + along * along), x0 = lip - from / k;
    const Ground at = c.sample(x0, y - along * from / k);
    b.reset(at.point, onPlane({1, along, 0}, at.normal), speed);
    Landing l;
    Vec3 falling;
    double landed = 0;
    for (int i = 0; i < 120 * 6 && landed < 0.4 && b.s.fall == Fall::None && b.s.pos.x < lip + 30; ++i) {
        Input in;
        if (const double left = (lip - b.s.pos.x) * k / (speed * ridePace); hop && left > 0.10) in.jump = left < 0.7;  // let go just before the lip
        b.step(in, c.sample(b.s.pos.x, b.s.pos.y), c, 1.0 / 120);
        const State& s = b.s;
        if (s.airborne) { if (landed == 0) l.air += 1.0 / 120; falling = s.vel; continue; }
        if (l.air < 0.1) { l.air = 0; continue; }
        if (landed == 0) {
            const auto slope = [&](double half) { return (c.sample(s.pos.x - half, s.pos.y - half * along).point.z - c.sample(s.pos.x + half, s.pos.y + half * along).point.z) / (2 * half * k); };
            const double m = slope(0.6), into = -(falling.z + m * std::hypot(falling.x, falling.y)) / std::sqrt(1 + m * m);
            l.drop = into * into / (2 * 9.81 * ridePace * ridePace);
            l.steeper = (std::atan(m) - std::atan(slope(15))) * 57.3;
        }
        landed += 1.0 / 120;
    }
    l.up = b.s.fall == Fall::None;
    return l;
}

int main() {
    int count = 0;
    for (const Level& level : levels) {
        if (level.id == CourseId::Mountain || level.id == CourseId::Impossible || level.id == CourseId::Folding || level.id == CourseId::BunnyHill || level.id == CourseId::Park || level.id == CourseId::BigPark) continue;
        const Course c(level.id);
        int flat = 0;
        for (const Feature& f : c.features) if (f.kind == Feature::Ramp && std::none_of(c.tables().begin(), c.tables().end(), [&](const Table& t) { return std::fabs(t.lip - f.x1) < 0.1 && std::fabs(t.y - (f.y0 + f.y1) / 2) < 0.1; }))  // those have a landing of their own
            flat += std::none_of(c.features.begin(), c.features.end(), [&](const Feature& o) { return (o.kind == Feature::Box || o.kind == Feature::Rail) && o.x0 >= f.x1 && o.x0 < f.x1 + 6 && o.y0 < f.y1 && o.y1 > f.y0; });
        CHECK(flat == 0, "%s: %d kickers that drop off onto the flat", level.name, flat);
        for (const FlowJump& j : c.jumps()) {  // somebody at rest anywhere on one can start again
            double least = 9;
            for (double u = -j.shape.run; u < j.shape.back(); u += 0.25) { const double x = j.lip + u * std::cos(j.yaw), y = j.y + u * std::sin(j.yaw); if (!c.inRiver(x, y) && !c.inNotch(x, y)) { const Ground g = c.sample(x, y); least = std::min(least, (g.normal.x * std::cos(j.yaw) + g.normal.y * std::sin(j.yaw)) / g.normal.z - 1.25 * g.surface.glide); } }
            CHECK(least > -0.16, "%s, the jump at %.0f m: whoever stops on it can push over it (%.3f to spare)", level.name, j.lip, least);
        }
        const auto look = [&](const char* kind, double from, double lip, double y, double along, double least, std::initializer_list<double> speeds, bool hop = false) {
            double drop = 0, air = 0, steeper = 0;
            bool up = true;
            for (double v : speeds) { const Landing l = over(c, from, lip, y, along, v, hop); drop += l.drop / double(speeds.size()); air = std::max(air, l.air); steeper = std::max(steeper, l.steeper); up = up && l.up; }
            ++count;
            const bool stays = up || from < 7;  // the smallest lie across the hill now and then, where nobody stays up without hands
            CHECK(stays && air > least && air < 1.5 && drop < 2.2, "%s, the %s at %.0f m: up to %.2f s of air, lands as from %.2f m, on snow up to %.0f degrees steeper than what is around", level.name, kind, lip, air, drop, steeper);
        };
        // The jumps of a race are shaped for a rider who jumps off them. Whoever only glides comes down on top of them.
        // One over a ravine has to be reached with speed, which the hill above it gives. Whoever is slower goes round.
        for (const FlowJump& j : c.jumps()) {
            const double least = c.sample(j.lip - 4, j.y).surface.depth > 0.02 ? 0.35 : 0.5;
            const bool ravine = c.inNotch(j.lip + 0.45 * j.shape.gap, j.y);
            if (ravine) look("jump", j.shape.run + 1, j.lip, j.y, std::tan(j.yaw), least, {14.5, 16.0, 17.5}, level.race);
            else look("jump", j.shape.run + 1, j.lip, j.y, std::tan(j.yaw), least, {11.0, 12.5, 14.0}, level.race);
        }
        const auto carved = [&](const Curve& line, const std::vector<Piece>& pieces, double kicker) {
            const auto along = [&](double x) { return (line(x) - line(x - 3)) / 3; };
            // How high the way up is and how high the way down, against the slope around it, and how long.
            const auto big = [&](const char* kind, double lip) {
                const auto z = [&](double x) { return c.hill(x, line(x)); };
                const double fall = (z(lip - 24) - z(lip + 24)) / 48;
                double foot = 1e9, top = -1e9, low = 1e9, from = 0, to = 0, crest = 0;
                for (double u = -5.5; u <= 4; u += 0.1) { const double h = z(lip + u) + fall * u; if (u <= 0 && h < foot) { foot = h; from = u; } if (u >= -1 && h > top) { top = h; crest = u; } }
                for (double u = crest; u < 15; u += 0.1) if (const double h = z(lip + u) + fall * u; h < low) { low = h; to = u; }
                CHECK(top - low >= top - foot && to - crest >= 0.95 * (crest - from), "%s, the %s at %.0f m: %.1f m up over %.1f m, %.1f m down over %.1f m", level.name, kind, lip, top - foot, crest - from, top - low, to - crest);
            };
            for (const Piece& p : pieces) if (p.jump()) big("small jump", p.at);
            if (kicker > 0) big("kicker", kicker);
            for (const Piece& p : pieces) if (p.jump()) look("small jump", 6, p.at, line(p.at), along(p.at), 0.33, {7.5, 8.5, 9.5});
            if (kicker > 0) look("kicker", 8, kicker, line(kicker), along(kicker), 0.4, {9.0, 10.5, 12.0});
        };
        carved(level.layout().line, c.pieces(), c.kicker());
        for (const Way& w : c.ways()) if (w.carved) carved(w.line, w.pieces, w.kicker);
    }
    CHECK(count > 20, "%d jumps looked at", count);
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
