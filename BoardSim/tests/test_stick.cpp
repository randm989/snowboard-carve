// The lean stick, which leans the rider toward where it points on the screen. Run from anywhere.
#include "Lessons.h"
#include "Pilot.h"
#include "RideCamera.h"
#include "StickLean.h"
#include <cstdio>
#include <utility>
using namespace board;
static int failed = 0;
#define CHECK(ok, ...) do { const bool good_ = (ok); failed += !good_; std::printf(good_ ? "pass  " : "FAIL  "); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static constexpr double DT = 1.0 / 120, DEG = 57.29578, wide = 0.185;

// A plain slope, the board at an angle to a slide straight down it.
static BoardSim across(double turned, double speed = 4) {
    BoardSim b;
    const double a = 10 / DEG;
    const Vec3 n{std::sin(a), 0, std::cos(a)}, down = onPlane({1, 0, 0}, n) * (1 / length(onPlane({1, 0, 0}, n)));
    b.reset({0, 0, 0}, down * std::cos(turned) + cross(n, down) * std::sin(turned), 0);
    b.s.up = n; b.s.vel = down * speed;
    return b;
}
// How far the rider ends up asked to lean down the hill, which is up the screen.
static double downhill(const BoardSim& b, const Input& in) { return in.lean * b.s.travel * cross(b.s.up, b.s.heading).x + in.fore * b.s.travel * b.s.heading.x; }

int main() {
    { const auto up = StickLean::feet(0.10, 0.99), side = StickLean::feet(0.94, 0.34), corner = StickLean::feet(0.71, 0.71), rest = StickLean::feet(0.05, -0.06);
      CHECK(up.press > 0.95 && up.twist < 0.02, "the feet's stick straight up, with a thumb's stray: presses %.2f, twists %.2f", up.press, up.twist);
      CHECK(side.twist > 0.95 && side.press < 0.25, "and to the side: twists %.2f, presses %.2f", side.twist, side.press);
      double worst = 0;
      for (double a = -1.57; a < 1.57; a += 0.02) { const double y = std::cos(a), x = std::sin(a), k = std::max(std::fabs(x), y); if (y > 0.55) worst = std::max(worst, std::fabs(StickLean::sideOf(StickLean::feet(x, y)) - x / k * std::min(1.0, k * std::hypot(x, y) / k))); }
      CHECK(worst < 0.02, "and over the top, how far it went to the side can be told again, to %.3f", worst);
      CHECK(corner.press > 0.95 && corner.twist > 0.95 && rest.press == 0 && rest.twist == 0, "a corner is all of both, and at rest it is neither"); }

    {   // hands swapped: only the words change here, the host reads the other stick
        StickLean stick;
        const std::string said = "Lean right [left stick], then twist left [right stick]. Left stick, sticky, [right stick] up.";
        CHECK(stick.worded(said) == said, "the usual sticks are named as they are");
        stick.swapped = true;
        CHECK(stick.worded(said) == "Lean right [right stick], then twist left [left stick]. Right stick, sticky, [left stick] up." && stick.worded(stick.worded(said)) == said, "swapped: %s", stick.worded(said).c_str());
        Lessons lessons; lessons.stick = &stick; lessons.device = Device::PlayStation; lessons.choose(Lessons::Deep);
        const Course hill(CourseId::BunnyHill); BoardSim b; const Ground g = hill.sample(60, 0); b.reset(g.point, onPlane({1, 0, 0}, g.normal), 5);
        lessons.update(b.s, DT);
        const std::string swapped = lessons.view().say;
        stick.swapped = false; lessons.update(b.s, DT);
        const std::string usual = lessons.view().say;
        CHECK(swapped != usual && swapped == StickLean::swap(usual), "a lesson follows at once: \"%s\", then \"%s\"", swapped.c_str(), usual.c_str());
    }
    std::printf("Winding up for a jump\n");
    {
        // A second of leaning, the button and the stick, then the stick held over after letting go. Seconds, with what the stick does in each part.
        struct Ride { BoardSim b; StickLean stick; Input in; double wound = 0, moved = 0, kept = 0, air = 0, stray = 0, later = 0; };
        const auto ride = [](double carve, double lead, double push, bool holds, bool feetRight = false) {
            Ride r; r.b = across(0, 8); r.stick.reset({1, 0, 0}); bool up = false; double since = 0;
            const double a = 10 / DEG;
            for (int i = 0; i < 480; ++i) {
                const double t = i * DT; Input hand;
                hand.lean = t < 1 - lead ? carve : t < 1.7 || holds ? push : 0;
                hand.jump = t >= 1 && t < 1.7;
                if (feetRight) hand.twist = std::exchange(hand.lean, 0);  // the sticks swapped: the left one is the twist already
                const Input was = r.in; r.in = r.stick.aim(hand, r.b.s, wide, DT);
                if (t >= 1 && t < 1.7) { if (hand.jump && t > 1 + DT) r.moved = std::max(r.moved, std::fabs(r.in.lean - was.lean)); r.kept = r.in.lean; }
                Ground g; g.normal = {std::sin(a), 0, std::cos(a)}; g.point = {r.b.s.pos.x, r.b.s.pos.y, -std::tan(a) * r.b.s.pos.x};
                r.b.step(r.in, g, DT);
                r.wound = std::max(r.wound, std::fabs(r.b.s.wind));
                if (r.b.s.airborne) up = true, r.air += DT, r.stray = std::max(r.stray, std::fabs(r.in.lean));
                else if (up && (since += DT) > 1) { r.later = r.in.lean; break; }
            }
            return r;
        };
        const Ride plain = ride(0, 0, 1, true), early = ride(0, 0.05, 1, true), carving = ride(0.3, 0, 0.3, true), further = ride(0.3, 0, 1, false), other = ride(0.3, 0, -1, false), swapped = ride(0, 0, 1, false, true);
        const double most = Tuning().windMost;
        CHECK(plain.wound > 0.95 * most && plain.kept == 0, "the left stick winds up all the way (%.2f of %.2f) and leans nobody", plain.wound, most);
        CHECK(plain.air > 0.3 && plain.stray < 0.01 && plain.b.s.fall == Fall::None, "still held over in the air, it is no lean (%.2f) and the landing holds", plain.stray);
        CHECK(plain.later > 0.8, "a second after landing it leans again (%.2f)", plain.later);
        CHECK(early.wound > 0.9 * most && early.kept < 0.4, "pushed just before the button, it winds up all the same (%.2f), leaning %.2f", early.wound, early.kept);
        CHECK(carving.wound < 0.01 && std::fabs(carving.kept - 0.3) < 0.02, "jumping out of a carve winds up nothing, and the lean stays (%.2f)", carving.kept);
        CHECK(further.wound > 0.95 * most && other.wound > 0.95 * most, "out of a carve it still winds up fully, either way (%.2f, %.2f)", further.wound, other.wound);
        CHECK(std::fabs(further.kept - 0.3) < 0.02 && std::fabs(other.kept - 0.3) < 0.02 && std::max(further.moved, other.moved) < 0.02, "and the lean doesn't move meanwhile (%.2f, %.2f)", further.kept, other.kept);
        CHECK(swapped.wound > 0.95 * most, "with the sticks swapped the left one winds up too (%.2f)", swapped.wound);
    }

    std::printf("Where the stick points\n");
    for (int travel : {1, -1}) for (double turned : {-90.0, 90.0}) {
        BoardSim b = across(turned / DEG); b.s.travel = travel;
        StickLean stick; stick.reset({1, 0, 0});
        const Input back = stick.aim({0, 0, 0, 0, -0.8}, b.s, wide, DT), side = stick.aim({0.8, 0, 0, 0, 0}, b.s, wide, DT);
        CHECK(downhill(b, back) < -0.75 && std::fabs(back.fore) < 0.05, "board %3.0f degrees, %s: pulling back leans into the hill", turned, travel > 0 ? "nose first" : "switch");
        CHECK(std::fabs(side.lean) < 0.05 && std::fabs(side.fore) > 0.7, "      and to the side leans along the board");
    }
    for (int travel : {1, -1}) {
        BoardSim b = across(travel > 0 ? 0 : 180 / DEG); b.s.travel = travel;
        StickLean stick; stick.reset({1, 0, 0});
        const Input right = stick.aim({0.6, 0, 0, 0, 0}, b.s, wide, DT), back = stick.aim({0, 0, 0, 0, -0.6}, b.s, 0, DT);
        CHECK(std::fabs(right.lean - 0.6) < 0.01 && std::fabs(back.fore + 0.6) < 0.01, "running straight %s, both ways to lean are the same", travel > 0 ? "nose first" : "switch");
    }
    {   // the words follow
        BoardSim b = across(90 / DEG); StickLean stick; stick.reset({1, 0, 0}); stick.aim({}, b.s, 0, DT);
        CHECK(stick.across(1, 1) == StickLean::Down && stick.across(-1, 1) == StickLean::Up && stick.along(true, 1) == StickLean::Left, "nose to the right: the right-hand side is back, and back from the nose is left");
        stick.onScreen = false;
        CHECK(stick.across(1, 1) == StickLean::Right && stick.across(1, -1) == StickLean::Left && stick.along(true, -1) == StickLean::Down, "the older way names the board's own sides");
    }

    for (double turned : {-50.0, 50.0}) {  // the tail swung out: up is still onto the front foot, not a fall down the hill
        BoardSim b = across(turned / DEG); StickLean stick; stick.reset({1, 0, 0});
        const Input up = stick.aim({0, 0, 0, 0, 0.9}, b.s, wide, DT);
        CHECK(up.fore > 0.8 && std::fabs(up.lean) < 0.1, "board %3.0f degrees: pushing up puts the weight on the front foot (%.2f) and leans to no side (%.2f)", turned, up.fore, up.lean);
    }

    std::printf("\nOn the hill\n");
    {   // a stick held to the side through a turn, both ways
        double end[2][2];
        for (const bool screen : {false, true}) {
            BoardSim b = across(0, 8); StickLean stick; stick.onScreen = screen; stick.reset({1, 0, 0});
            double fore = 0; int i = 0;
            for (; i < 360 && b.s.fall == Fall::None; ++i) {
                const double k = std::min(1.0, i / 60.0);
                const Input in = stick.aim({0.5 * k, 0, 0.42 * k, 0, 0}, b.s, wide, DT);
                fore = std::max(fore, std::fabs(in.fore));
                b.step(in, {b.s.up, b.s.pos, surfaces::groomed}, DT);
            }
            end[screen][0] = b.s.pos.x; end[screen][1] = b.s.pos.y;
            CHECK(i == 360 && fore < 0.1, "%s: a held carve holds for 3 s, weight along the board at most %.2f", screen ? "by the screen" : "by the board ", fore);
        }
        CHECK(std::hypot(end[0][0] - end[1][0], end[0][1] - end[1][1]) < 0.6, "and both end %.2f m apart", std::hypot(end[0][0] - end[1][0], end[0][1] - end[1][1]));
    }
    for (const double speed : {5.0, 8.0, 11.0}) for (const double side : {1.0, -1.0}) {  // to the side until the board comes round, then pull back
        BoardSim b = across(0, speed); StickLean stick; stick.reset({1, 0, 0});
        int i = 0; double lean = 0, up = 0, edge = 0;
        for (; i < 1200 && b.s.fall == Fall::None && length(b.s.vel) > 0.4; ++i) {
            const double turned = std::acos(std::max(-1.0, std::min(1.0, b.s.heading.x))), round = std::min(1.0, turned / 1.3);
            lean += std::max(-3 * DT, std::min(3 * DT, 0.3 * side * std::cos(1.57 * round) - lean));
            up += std::max(-3 * DT, std::min(3 * DT, -0.3 * std::sin(1.57 * round) - up));
            edge += std::max(-1.5 * DT, std::min(1.5 * DT, (turned > 1.05 ? 0.45 : 0.25) * std::min(1.0, i / 36.0) - edge));
            const Input in = stick.aim({lean, 0, 0, turned < 1.25 ? side : 0, up}, b.s, wide, DT);
            b.step({in.lean, side < 0 ? edge : 0, side > 0 ? edge : 0, in.twist, in.fore}, {b.s.up, b.s.pos, surfaces::groomed}, DT);
        }
        CHECK(b.s.fall == Fall::None && length(b.s.vel) <= 0.4, "a stop from %2.0f m/s on the %s edge, pulling back: %.1f s and %.0f m", speed, side > 0 ? "right" : "left", i * DT, b.s.pos.x);
    }
    for (const double speed : {5.0, 8.0}) {  // the feet's stick held up, the tail flicked from side to side twice a second, the edge let off as the board comes through
        BoardSim b = across(0, speed); StickLean stick; stick.reset({1, 0, 0});
        double hand = 0, swung = 0; int i = 0, flicks = 0;
        for (; i < 720 && b.s.fall == Fall::None; ++i) {
            const double way = i / 60 % 2 ? -1 : 1, turned = std::atan2(b.s.heading.y, b.s.heading.x) * DEG;
            if (i > 0 && i % 60 == 0) swung += std::fabs(turned), ++flicks;
            const double slides = std::asin(std::max(-1.0, std::min(1.0, b.s.slip / std::max(1.0, length(b.s.vel))))) * DEG, wanted = std::max(-1.0, std::min(1.0, -slides / 30));
            hand += std::max(-0.14, std::min(0.14, wanted - hand));
            const Input in = stick.aim({0.25 * hand, 0, 0, std::max(-1.0, std::min(1.0, (way * 45 - turned) / 20)), 0, false, 0.95}, b.s, wide, DT);
            b.step({in.lean, std::max(0.0, -hand) * 0.35, std::max(0.0, hand) * 0.35, in.twist, in.fore, false, in.feet}, {b.s.up, b.s.pos, surfaces::groomed}, DT);
        }
        CHECK(b.s.fall == Fall::None && swung / flicks > 30, "flicking the tail every half second at %.0f m/s: %.0f degrees to each side, %s", speed, swung / flicks, b.s.fall == Fall::None ? "still up" : "down");
    }
    {   // the way the ride is going against what the camera shows
        double worst = 0, sum = 0; int n = 0;
        for (const CourseId id : {CourseId::BunnyHill, CourseId::BoarderCross, CourseId::TreeRun, CourseId::Powder}) {
            const Course c(id); BoardSim b; Ground g = c.sample(0, c.startY);
            b.reset(g.point, onPlane({1, 0, 0}, g.normal), 5);
            Pilot rider(c, skills::expert, 3); RideCamera eye; eye.restart(b.s, {1, 0, 0}, c);
            StickLean stick; stick.reset({1, 0, 0});
            for (int i = 0; i < 120 * 40 && b.s.fall == Fall::None && b.s.pos.x < c.length; ++i) {
                g = c.sample(b.s.pos.x, b.s.pos.y);
                b.step(rider(b.s, DT), g, c, DT);
                stick.aim({}, b.s, 0, DT);
                if (i % 2) continue;
                eye.update(b.s, b.s.pos, {}, c, 2 * DT);
                const Vec3 look = eye.target - eye.eye;
                BoardSim ahead = b; ahead.s.heading = onPlane(Vec3{look.x, look.y, 0}, b.s.up); ahead.s.heading = ahead.s.heading * (1 / length(ahead.s.heading)); ahead.s.travel = 1;
                StickLean copy = stick; const Input off = copy.aim({1, 0, 0, 0, 0}, ahead.s, 0, 0);
                const double angle = std::asin(std::min(1.0, std::fabs(off.fore))) * DEG;
                worst = std::max(worst, angle); sum += angle; ++n;
            }
        }
        CHECK(sum / n < 10, "the screen and the way the ride goes differ by %.0f degrees on average, %.0f at most", sum / n, worst);
    }
    for (const double speed : {5.0, 8.0}) {  // and in a stop, down to a crawl
        const Course c(CourseId::BunnyHill); BoardSim b; Ground g = c.sample(60, 0);
        b.reset(g.point, onPlane({1, 0, 0}, g.normal), speed);
        RideCamera eye; eye.restart(b.s, {1, 0, 0}, c); StickLean stick; stick.reset({1, 0, 0});
        double edge = 0, worst = 0;
        for (int i = 0; i < 1200 && b.s.fall == Fall::None && length(b.s.vel) > 0.3; ++i) {
            const double turned = std::atan2(b.s.heading.y, b.s.heading.x);
            edge += std::max(-1.5 * DT, std::min(1.5 * DT, (turned > 1.05 ? 0.45 : 0.3) - edge));
            stick.aim({}, b.s, 0, DT);
            b.step({0.3 * std::min(1.0, i / 20.0) * b.s.travel, 0, edge, turned < 1.25 ? 1.0 : 0, 0}, c.sample(b.s.pos.x, b.s.pos.y), c, DT);
            if (i % 2) eye.update(b.s, b.s.pos, {}, c, 2 * DT);
            const Vec3 look = eye.target - eye.eye;
            StickLean copy = stick; const Input back = copy.aim({0, 0, 0, 0, -1}, b.s, 0, 0);
            const double shown = turned + std::atan2(-back.lean * b.s.travel, -back.fore * b.s.travel);
            worst = std::max(worst, std::fabs(std::remainder(shown - std::atan2(look.y, look.x), 6.283185307)) * DEG);
        }
        CHECK(b.s.fall == Fall::None && worst < 25, "stopping from %.0f m/s they differ by %.0f degrees at most", speed, worst);
    }
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
