// The three difficulties: what is ridden for the player holds up, and what is left to them still counts. Run from anywhere.
#include "Coach.h"
#include "Courses.h"
#include "GameUi.h"
#include "Helper.h"
#include <cstdio>
#include <thread>
#include <vector>
using namespace board;
static int failed = 0;
#define CHECK(ok, ...) do { const bool good_ = (ok); failed += !good_; std::printf(good_ ? "pass  " : "FAIL  "); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static constexpr double DT = 1.0 / 120;

enum Hands { Off, Steering, Mashing };             // the feet: nothing, a newcomer following the run and braking, or anything at all
enum Body { Still, Leaning, WrongWay };            // and the body, in Medium
struct Rides { int finished = 0, fell = 0, caught = 0; };
static constexpr int many = 24;

static void ride(const Course& c, int level, Hands feet, Body body, unsigned seed, Rides& out) {
    unsigned n = seed * 2654435761u + 5u;
    const auto chance = [&] { n = n * 1664525u + 1013904223u; return double(n >> 8) / 8388608.0 - 1; };
    chance();
    BoardSim b;
    const Ground at = c.sample(0, c.startY + chance());
    b.reset(at.point, onPlane({1, 0.1 * chance(), 0}, at.normal), 2 + chance());
    Helper h;
    h.level = level;
    b.tune.assist = Helper::assistOf(level);
    const State& s = b.s;
    double stick = 0, want = 0, next = 0, lean = 0;
    bool braking = false;
    for (double t = 0; t < 300 && s.pos.x < c.length && s.fall == Fall::None; t += DT) {
        if (feet == Steering) {
            const double v = length(s.vel), look = std::max(8.0, v * 1.2);
            const double going = v < 1 ? std::atan2(s.heading.y * s.travel, s.heading.x * s.travel) : std::atan2(s.vel.y, s.vel.x);
            double ahead = s.pos.x + 1;  // where the run is that far on along its own way, which on a road across the hill is not far down
            for (double way = 0; way < look - 1; ++ahead) way += std::hypot(1.0, c.trackCentre(ahead + 1) - c.trackCentre(ahead));
            const double off = std::remainder(std::atan2(c.trackCentre(ahead) - s.pos.y, ahead - s.pos.x) - going, 6.2832), fast = 9 + seed % 6;
            braking = v > fast || (braking && v > 0.6 * fast);
            want = braking ? (off >= 0 ? 1 : -1) : std::max(-0.5, std::min(0.5, off * 1.3));
        } else if (feet == Mashing && t > next) { want = chance() > 0.6 ? 0 : std::max(-1.0, std::min(1.0, chance() * 1.3)); next = t + 0.8 + 0.5 * chance(); }
        const auto toward = [](double& v, double to) { v += std::max(-4 * DT, std::min(4 * DT, to - v)); };
        toward(stick, want);
        const double asked = s.balancedLean * s.travel / b.tune.maxLean;
        toward(lean, body == Leaning ? 0.25 * stick + 0.55 * asked : body == WrongWay ? -asked : 0);
        Input raw;
        raw.twist = stick; raw.lean = lean;
        const Ground g = c.sample(s.pos.x, s.pos.y);
        b.step(h.help(raw, raw, s, g, b.tune, DT), g, c, DT);
    }
    out.finished += s.pos.x >= c.length;
    out.fell += s.fall != Fall::None && s.fall != Fall::Collided;
    out.caught += s.fall == Fall::CaughtEdge;
}
static Rides rides(CourseId id, int level, Hands feet, Body body = Still) {
    const Course c(id);
    Rides each[4], all;
    std::vector<std::thread> some;
    for (int k = 0; k < 4; ++k) some.emplace_back([&, k] { for (int i = k; i < many; i += 4) ride(c, level, feet, body, unsigned(i + 1), each[k]); });
    for (std::thread& t : some) t.join();
    for (const Rides& e : each) { all.finished += e.finished; all.fell += e.fell; all.caught += e.caught; }
    return all;
}

// The hill goes from one steepness to another over a few metres while the rider is turning, braking or going straight.
// How many of them are still up a few seconds later.
struct Bend { const char* name; double before, after, over; };
static int through(const Bend& bend, int level, bool grace, double* left = nullptr) {
    const auto steep = [&](double x) { const double t = std::max(0.0, std::min(1.0, (x - 40) / bend.over)); return std::tan((bend.before + (bend.after - bend.before) * t * t * (3 - 2 * t)) / 57.29578); };
    std::vector<double> z(8000);
    for (size_t i = 1; i < z.size(); ++i) z[i] = z[i - 1] - steep(double(i) * 0.05) * 0.05;
    int up = 0;
    for (const double speed : {7.0, 11.0, 15.0, 20.0}) for (const double stick : {0.0, 0.3, -0.3, 0.6, -0.6, 1.0, -1.0}) for (const double began : {0.3, 0.7}) {
        const auto under = [&](const Vec3& at) {
            Ground g;
            const double f = std::max(0.0, std::min(7998.0, at.x / 0.05));
            const size_t i = size_t(f);
            g.point = {at.x, at.y, z[i] + (z[i + 1] - z[i]) * (f - double(i))};
            const Vec3 n{steep(at.x), 0, 1};
            g.normal = n * (1 / length(n));
            return g;
        };
        BoardSim b;
        const Ground first = under({40 - speed * 1.3, 0, 0});
        b.reset(first.point, onPlane({1, 0, 0}, first.normal), speed);
        if (grace) b.tune.assist = Helper::assistOf(level);
        else b.tune.grace = b.tune.slopeGoes = 0;
        Helper h;
        h.level = level;
        double twist = 0, lean = 0;
        for (double t = 0; t < 7 && b.s.fall == Fall::None; t += DT) {
            twist += std::max(-5 * DT, std::min(5 * DT, (t > began ? stick : 0) - twist));
            lean += std::max(-4 * DT, std::min(4 * DT, 0.25 * twist + 0.6 * b.s.balancedLean * b.s.travel / b.tune.maxLean - lean));
            Input raw;
            raw.twist = twist; raw.lean = lean;
            const Ground g = under(b.s.pos);
            b.step(h.help(raw, raw, b.s, g, b.tune, DT), g, DT);
        }
        up += b.s.fall == Fall::None;
        if (left && b.s.pos.x > 85) *left = std::max(*left, b.eased());
    }
    return up;
}

int main() {
    for (const Bend& bend : {Bend{"a drop-off", 5, 30, 6}, Bend{"a runout", 30, 5, 6}, Bend{"a sharp runout", 25, 8, 3}}) for (const int level : {int(Helper::Beginner), int(Helper::Medium)}) {
        double left = 0;
        const int with = through(bend, level, true, &left), without = through(bend, level, false);
        CHECK(with >= 55 && with >= without, "%s, %s: %d of 56 ride through it, %d without any of that", Helper::nameOf(level), bend.name, with, without);
        CHECK(left < 0.05, "and later there is %.2f of the grace left", left);
    }
    CHECK(Helper::assistOf(Helper::Expert) == 0, "expert has no assist");
    for (const CourseId id : {CourseId::BunnyHill, CourseId::MineRoad, CourseId::LongCarve, CourseId::Gully, CourseId::TopToBottom}) {
        const char* name = levelOf(id).key;
        const Rides good = rides(id, Helper::Beginner, Steering), any = rides(id, Helper::Beginner, Mashing);
        CHECK(good.finished >= many - 2, "beginner, %s: steering gets %d of %d down", name, good.finished, many);
        CHECK(any.fell <= 1, "beginner, %s: %d of %d lose their balance steering any which way", name, any.fell, many);
    }
    int caught = 0;
    for (const CourseId id : {CourseId::BunnyHill, CourseId::LongCarve, CourseId::CatTrack, CourseId::TopToBottom}) {
        const char* name = levelOf(id).key;
        const Rides good = rides(id, Helper::Medium, Steering, Leaning), wrong = rides(id, Helper::Medium, Steering, WrongWay), none = rides(id, Helper::Medium, Mashing);
        CHECK(good.finished >= many / 2, "medium, %s: leaning into the turns gets %d of %d down", name, good.finished, many);
        CHECK(wrong.fell >= many - 2, "medium, %s: leaning the wrong way throws %d of %d", name, wrong.fell, many);
        caught += good.caught + wrong.caught + none.caught;
    }
    CHECK(caught == 0, "medium: %d edges caught in all of those", caught);

    {   // Expert is the player's own hands and nothing else.
        Helper h;
        const State s;
        const Ground g = Course(CourseId::BunnyHill).sample(10, 0);
        const Input raw{0.1, 0.2, 0.3, 0.4, 0.5, true, 0.6}, aimed{-0.3, 0.2, 0.3, 0.4, -0.1, true, 0.6}, in = h.help(raw, aimed, s, g, Tuning{}, DT);
        CHECK(in.lean == aimed.lean && in.left == aimed.left && in.right == aimed.right && in.twist == aimed.twist && in.fore == aimed.fore && in.jump && in.feet == aimed.feet, "expert: everything goes through untouched");
    }
    {   // Beginner: whichever stick they push first.
        const Ground g = Course(CourseId::BunnyHill).sample(10, 0);
        State s;
        s.up = g.normal; s.heading = onPlane({1, 0, 0}, g.normal); s.vel = s.heading * 6;
        Helper one, other;
        one.level = other.level = Helper::Beginner;
        const Input twists{0, 0, 0, 0.6}, leans{0.6}, a = one.help(twists, twists, s, g, Tuning{}, DT), b = other.help(leans, leans, s, g, Tuning{}, DT);
        CHECK(a.twist == b.twist && a.lean == b.lean && a.twist > 0.1, "beginner: either stick steers");
    }
    {   // Medium: forward and back are the player's as well, of the body and of the feet.
        const Course c(CourseId::LongCarve);
        const auto rider = [&](double fore, double feet, double twist, double& pitch) {
            BoardSim b;
            const Ground at = c.sample(20, c.trackCentre(20));
            b.reset(at.point, onPlane({1, 0, 0}, at.normal), 7);
            Helper h;
            h.level = Helper::Medium;
            b.tune.assist = Helper::assistOf(h.level);
            double t = 0;
            for (; t < 4 && b.s.fall == Fall::None; t += DT) {
                Input raw;
                raw.fore = fore; raw.feet = feet; raw.twist = t > 0.6 ? twist : 0; raw.lean = b.s.balancedLean * b.s.travel / b.tune.maxLean;
                const Ground g = c.sample(b.s.pos.x, b.s.pos.y);
                b.step(h.help(raw, raw, b.s, g, b.tune, DT), g, c, DT);
                pitch = b.s.pitch;
                if (twist != 0 ? std::fabs(b.s.heading.y) > 0.8 : t > 1.5) break;
            }
            return b.s.fall == Fall::None ? t - 0.6 : 99;
        };
        double on = 0, off = 0, none = 0;
        rider(0.7, 0, 0, on); rider(-0.7, 0, 0, off);
        CHECK(on > 0.05 && off < -0.05, "medium: the body leans forward to %.2f and back to %.2f", on, off);
        const double front = rider(0, 1, 1, none), even = rider(0, 0, 1, none), back = rider(0, -1, 1, none);
        CHECK(front < 0.8 * even && front < back && back < 2.5, "medium: the board comes across in %.2f s over the front foot, %.2f s evenly, %.2f s over the back foot", front, even, back);
    }
    for (const double feet : {-1.0, -0.5, 0.0, 0.5, 1.0}) {  // and whichever foot is pressed, all of the stick stops them
        const Course c(CourseId::LongCarve);
        BoardSim b;
        const Ground at = c.sample(20, c.trackCentre(20));
        b.reset(at.point, onPlane({1, 0, 0}, at.normal), 7);
        Helper h;
        h.level = Helper::Medium;
        b.tune.assist = Helper::assistOf(h.level);
        for (double t = 0; t < 7 && b.s.fall == Fall::None; t += DT) {
            Input raw;
            raw.feet = feet; raw.twist = 1; raw.lean = b.s.balancedLean * b.s.travel / b.tune.maxLean;
            const Ground g = c.sample(b.s.pos.x, b.s.pos.y);
            b.step(h.help(raw, raw, b.s, g, b.tune, DT), g, c, DT);
        }
        CHECK(b.s.fall == Fall::None && length(b.s.vel) < 0.5, "medium: feet at %.1f, braking leaves %.1f m/s", feet, length(b.s.vel));
    }
    {   // What is kept from one start of the game to the next.
        ui::GameUi old, again, fresh;
        old.load("goofy=1\nswap=1\nsticks=1\ntime.bunny-hill=30\n");
        CHECK(!old.settings.swapSticks && old.settings.goofy && old.settings.level == Helper::Expert, "a save from before leans with the left stick too, and stays expert");
        old.settings.swapSticks = true; old.settings.level = Helper::Medium;
        again.load(old.save());
        CHECK(again.settings.swapSticks && again.settings.level == Helper::Medium, "and a choice made since is kept");
        CHECK(!fresh.settings.swapSticks, "the left stick leans for somebody new");
        again.startRide(1, 0);
        CHECK(again.control() == Helper::Expert, "a lesson is ridden with full control");
        again.startRide(1);
        CHECK(again.control() == Helper::Medium, "and a level with what was chosen");
    }
    std::printf(failed ? "%d failed\n" : "All good\n", failed);
    return failed != 0;
}
