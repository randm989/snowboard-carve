#include "../core/Courses.h"
#include "../core/DualSense.h"
#include "../core/SoundFeel.h"
#include "Pilot.h"
#include <array>
#include <cstdio>
using namespace board;
static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

struct Felt { TriggerForce left, right; Fall fall; double hardest[2] = {0, 0}; int slackInAir = 0, air = 0, chatter = 0; };
// The way before (see Trials.h), unless `past`.
template <class F> static Felt ride(CourseId id, double y, double speed, double secs, F input, bool past = false) {
    Course c(id); BoardSim sim; TriggerFeel feel; Felt r;
    feel.pastLean = past;
    const Ground start = c.sample(0, y);
    sim.reset(start.point, onPlane({1, 0, 0}, start.normal), speed * ridePace);
    for (int i = 0; i < int(secs * 120); ++i) {
        const Input in = input(sim.s, i / 120.0);
        const Ground g = c.sample(sim.s.pos.x, sim.s.pos.y);
        sim.step(in, g, 1.0 / 120);
        feel.update(sim.s, in, g.surface, sim.tune, 1.0 / 120);
        if (sim.s.airborne) { ++r.air; r.slackInAir += !feel.left.kind && !feel.right.kind; }
        r.hardest[0] = std::max(r.hardest[0], feel.left.kind == TriggerForce::Push ? feel.left.strength : 0);
        r.hardest[1] = std::max(r.hardest[1], feel.right.kind == TriggerForce::Push ? feel.right.strength : 0);
        r.chatter += feel.left.kind == TriggerForce::Chatter && sim.s.fall == Fall::None;
        r.left = feel.left; r.right = feel.right; r.fall = sim.s.fall;
    }
    return r;
}
// How far a trigger can be pulled before it is firm, 0 to 1, and 2 if nowhere.
static double loose(const TriggerForce& f) {
    if (f.kind == TriggerForce::Push) return 0;
    if (f.kind == TriggerForce::Wall) for (int i = 0; i < TriggerForce::zones; ++i) if (f.strength * f.along[i] > 0.06) return double(i) / TriggerForce::zones;
    return 2;
}
// A carve on one edge, at 0.4 of the trigger and with the lean that goes with it, which then changes to `lean` (rad,
// positive over that edge; unset, it stays matched) while the trigger goes to `pull`. Riding either end first.
struct Wall { double from = 2, other = 2, felt = 9, full = 9, biting = 9; };  // where each was firm at the end or the least it ever was, and when, s after the change
static Wall carving(int edge, int travel, double pull, double lean = 9, double secs = 0.5) {
    const Course c(CourseId::BunnyHill); BoardSim sim; TriggerFeel feel; SoundFeel sound; Wall w;
    const Ground start = c.sample(20, 0);
    sim.reset(start.point, onPlane({double(travel), 0, 0}, start.normal), travel * 9 * ridePace);
    for (int i = 0; i < int((0.9 + secs) * 120); ++i) {
        const double t = i / 120.0 - 0.9, p = t < 0 ? std::min(0.4, 2 * (t + 0.9)) : pull;
        const double held = (t < 0 || lean > 8 ? sim.s.balancedLean : lean * edge) * travel / 0.9;
        const Input in{held, edge < 0 ? p : 0, edge > 0 ? p : 0};
        const Ground g = c.sample(sim.s.pos.x, sim.s.pos.y);
        sim.step(in, g, 1.0 / 120);
        feel.update(sim.s, in, g.surface, sim.tune, 1.0 / 120);
        sound.update(sim.s, g.surface, 1.0 / 120);
        const TriggerForce &mine = edge < 0 ? feel.left : feel.right, &rest = edge < 0 ? feel.right : feel.left;
        w.other = std::min(w.other, loose(rest));
        w.from = loose(mine);
        if (w.felt > 8 && mine.kind) w.felt = t;
        if (w.full > 8 && mine.kind && mine.along[9] > 0.99) w.full = t;
        if (t > 0 && w.biting > 8 && sound.level[SoundFeel::Biting] > 0.1) w.biting = t;
    }
    return w;
}
// From a flat board onto an edge, stick and trigger together and matched, `over` s long, then back and onto the other.
// How many steps anything was felt.
static int rolling(double speed, double over, double pull, double lean) {
    const Course c(CourseId::BunnyHill); BoardSim sim; TriggerFeel feel; int felt = 0;
    const Ground start = c.sample(20, 0);
    sim.reset(start.point, onPlane({1, 0, 0}, start.normal), speed);
    for (int i = 0; i < 120 * 2; ++i) {
        const double t = i / 120.0, to = std::min(1.0, t / over) - 2 * std::max(0.0, std::min(1.0, (t - 1) / over));
        const Input in{lean * to, std::max(0.0, -pull * to), std::max(0.0, pull * to)};
        const Ground g = c.sample(sim.s.pos.x, sim.s.pos.y);
        sim.step(in, g, 1.0 / 120);
        feel.update(sim.s, in, g.surface, sim.tune, 1.0 / 120);
        felt += feel.left.kind || feel.right.kind;
    }
    return sim.s.fall == Fall::None ? felt : 999;
}
// What the controller is told, for riders of every kind who press as unevenly as people do, on `id` at `speed`. A push that
// is gone from one place in less than `quick` is one that a finger falls through.
struct Steps { int hardest = 0, pushes = 0, drops = 0; };
static void uneven(CourseId id, const Skill& skill, unsigned seed, double speed, Steps& out) {
    const double quick = 0.15;
    const Course c(id); BoardSim sim; TriggerFeel feel; Skill k = skill; k.noise = 0.12; k.speed = speed;
    Pilot pilot(c, k, seed);
    const Ground start = c.start();
    sim.reset(start.point, onPlane({1, 0, 0}, start.normal), speed);
    std::array<std::array<int, 10>, 2> now{}, was{};
    std::array<std::array<double, 10>, 2> firmAt{};
    for (auto& f : firmAt) f.fill(-9);
    for (int i = 0; i < 25 * 120 && sim.s.pos.x < c.length; ++i) {
        const Input in = pilot(sim.s, 1.0 / 120);
        const Ground g = c.sample(sim.s.pos.x, sim.s.pos.y);
        sim.step(in, g, c, 1.0 / 120);
        feel.update(sim.s, in, g.surface, sim.tune, 1.0 / 120);
        if (sim.s.fall != Fall::None) break;
        uint8_t report[dualsense::outputSize];
        dualsense::write(feel.left, feel.right, 0, 0, report);
        for (int hand = 0; hand < 2; ++hand) {
            const uint8_t* b = report + (hand ? 11 : 22);
            const uint32_t strong = uint32_t(b[3]) | uint32_t(b[4]) << 8 | uint32_t(b[5]) << 16 | uint32_t(b[6]) << 24;
            for (int z = 0; z < 10; ++z) {
                int& n = now[size_t(hand)][size_t(z)]; int& w = was[size_t(hand)][size_t(z)]; double& at = firmAt[size_t(hand)][size_t(z)];
                n = b[0] == 0x21 && (b[1] | b[2] << 8) >> z & 1 ? 1 + int(strong >> 3 * z & 7) : 0;
                out.hardest = std::max(out.hardest, n);
                out.pushes += n > 1 && w <= 1;
                if (n > 1) at = i / 120.0;
                out.drops += n == 0 && w > 0 && i / 120.0 - at < quick;
                w = n;
            }
        }
    }
}
int main() {
    auto carve = [](double side, double trig) { return [=](const State& s, double) { return Input{s.balancedLean / 0.9, side < 0 ? trig : 0, side > 0 ? trig : 0}; }; };
    auto flat = ride(CourseId::BunnyHill, 0, 5, 1, [](const State&, double) { return Input{}; });
    CHECK(flat.hardest[0] + flat.hardest[1] < 0.05, "a flat board leaves both triggers slack");
    auto light = ride(CourseId::BunnyHill, 0, 6, 1, carve(1, 0.3)), firm = ride(CourseId::BunnyHill, 0, 6, 1, carve(1, 0.6)), heel = ride(CourseId::BunnyHill, 0, 6, 1, carve(-1, 0.6));
    CHECK(light.right.kind == TriggerForce::Push && firm.right.strength > light.right.strength + 0.03 && firm.left.strength == 0, "holding an edge pushes back, more for a firmer one: %.2f, %.2f", light.right.strength, firm.right.strength);
    CHECK(std::fabs(heel.left.strength - firm.right.strength) < 0.02 && heel.right.strength == 0, "both edges feel the same, each on its own trigger");
    auto stop = ride(CourseId::BunnyHill, 0, 8, 1.6, [](const State& s, double t) { const double e = s.slipAngle > 1.0 ? 0.6 : 0.25; return Input{std::min(-0.2, s.balancedLean * s.travel / 0.9), e, 0, t < 0.2 || s.slipAngle > 1.2 ? 0.0 : -1.0}; });
    CHECK(stop.chatter > 40 && stop.fall == Fall::None, "scrubbing in a stop chatters: %d steps, last %.2f at %.0f Hz", stop.chatter, stop.left.strength, stop.left.hertz);
    // Sideways on the heels, then the weight goes over to the toes that lead.
    auto caught = ride(CourseId::BunnyHill, 0, 8, 1.6, [](const State& s, double t) { const bool now = t > 1.0; return Input{now ? -0.3 : std::min(-0.2, s.balancedLean * s.travel / 0.9), now ? 0 : s.slipAngle > 1.0 ? 0.6 : 0.25, now ? 0.6 : 0, t < 0.2 || s.slipAngle > 1.2 ? 0.0 : -1.0}; });
    CHECK(caught.hardest[1] == TriggerFeel{}.most && caught.fall != Fall::None, "a catch is felt on the leading side, no harder than anything else");
    auto jump = ride(CourseId::Park, 4, 9, 5, [](const State&, double) { return Input{}; });
    CHECK(jump.air > 10 && jump.slackInAir == jump.air, "slack in the air: %d steps", jump.air);

    // ---------- firm only past the lean ----------
    for (int edge : {-1, 1}) for (int travel : {1, -1}) {
        const char* const name = edge < 0 ? (travel > 0 ? "left edge" : "left edge, riding switch") : travel > 0 ? "right edge" : "right edge, riding switch";
        const Wall matched = carving(edge, travel, 0.4), within = carving(edge, travel, 0.4, 0.35);
        CHECK(matched.felt > 8 && matched.other > 1 && within.felt > 8 && within.biting > 8, "%s: a carve that the lean can carry is loose on both triggers, and does not sound of biting", name);
        const Wall over = carving(edge, travel, 0.9, 0.35);
        CHECK(over.felt > 0.09 && over.full < 0.35 && over.from >= 0.4 && over.from < 0.9, "%s: pressed past it, nothing for %.2f s, all of it by %.2f s, from %.1f of the pull on. Biting is heard at %.2f s", name, over.felt, over.full, over.from, over.biting);
        const Wall little = carving(edge, travel, 0.9, 0.15), most = carving(edge, travel, 0.9, 0.5);
        CHECK(little.from < over.from && most.from > over.from, "%s: with less lean it is firm from %.1f, with more from %.1f", name, little.from, most.from);
        const Wall wrong = carving(edge, travel, 0.4, -0.35);
        CHECK(wrong.from <= 0.1 && wrong.full < 0.5 && wrong.other > 1, "%s: leaning the other way it is firm all the way, by %.2f s, and the trigger that saves it is loose throughout", name, wrong.full);
    }
    {
        auto sideways = [](const State& s, double t) { const double e = s.slipAngle > 1.0 ? 0.35 : 0.25; return Input{std::min(-0.2, s.balancedLean * s.travel / 0.9), e, 0, t < 0.2 || s.slipAngle > 1.2 ? 0.0 : -1.0}; };
        int felt = 0;
        for (double speed : {6.0, 10.0, 14.0}) for (double over : {0.08, 0.2, 0.4}) felt += rolling(speed, over, 0.35, speed < 8 ? 0.15 : speed < 12 ? 0.3 : 0.45);
        CHECK(felt == 0, "from flat onto an edge and across to the other, slow or quick, nothing is felt: %d steps", felt);
        const auto slid = ride(CourseId::BunnyHill, 0, 8, 1.2, sideways, true);
        CHECK(slid.fall == Fall::None && !slid.right.kind && !slid.left.kind, "nor in a sideways slide that the lean goes with");
        const auto up = ride(CourseId::Park, 4, 9, 5, [](const State&, double) { return Input{}; }, true);
        CHECK(up.air > 10 && up.slackInAir == up.air, "and slack in the air");
        State s; s.vel = {8, 0, 0}; s.load = 9.81;
        CHECK(TriggerFeel::tooMuch(s, surfaces::metal, Tuning{}, 1, 0.06) > 1 && TriggerFeel::tooMuch(s, surfaces::groomed, Tuning{}, 1, 0.06) < 0.35, "the same light press that snow takes is far too much on metal");
    }
    for (double speed : {6.0, 12.0, 20.0, 28.0}) {
        Steps all;
        for (CourseId id : {CourseId::BunnyHill, CourseId::LongCarve}) for (unsigned seed = 1; seed <= 6; ++seed) uneven(id, seed % 2 ? skills::beginner : skills::expert, seed, speed, all);
        CHECK(all.pushes > 0 && all.hardest <= 2 && all.drops == 0, "at %.0f m/s uneven hands meet it %d times, never over step %d of 8, and it falls away suddenly %d times", speed, all.pushes, all.hardest, all.drops);
    }
    uint8_t out[dualsense::outputSize], in[dualsense::inputSize] = {0x01, 255, 128, 0, 128, 51, 255, 0, 0x28};
    dualsense::write({TriggerForce::Push, 1, 0}, {TriggerForce::Chatter, 0.5, 40}, 0, 0, out);
    const uint8_t hard[11] = {0x21, 0xFF, 0x03, 0xFF, 0xFF, 0xFF, 0x3F}, buzz[11] = {0x26, 0xFF, 0x03, 0xDB, 0xB6, 0x6D, 0x1B, 0, 0, 40};
    CHECK(out[0] == 2 && !std::memcmp(out + 22, hard, 11) && !std::memcmp(out + 11, buzz, 11), "PS5 trigger bytes, left and right in their places");
    TriggerForce wall{TriggerForce::Wall, 1, 0};
    wall.along[8] = 0.5; wall.along[9] = 1;
    dualsense::write({}, wall, 0, 0, out);
    const uint8_t late[11] = {0x21, 0x00, 0x03, 0, 0, 0, 0x3B};
    CHECK(!std::memcmp(out + 11, late, 11), "a wall is only sent for the part of the pull it is in");
    dualsense::Pad pad;
    CHECK(dualsense::read(in, 64, pad) && pad.leftX == 1 && pad.rightX == -1 && std::fabs(pad.l2 - 0.2) < 1e-9 && pad.r2 == 1 && pad.buttons == dualsense::Cross, "PS5 sticks, triggers and buttons");
    in[2] = 255; in[9] = 0x20;
    CHECK(dualsense::read(in, 64, pad) && pad.leftY == 1 && pad.buttons == (dualsense::Cross | dualsense::Options), "PS5 left stick down, and Options");
    in[2] = 0; in[9] = 0x10;
    CHECK(dualsense::read(in, 64, pad) && pad.buttons == (dualsense::Cross | dualsense::Create), "PS5 Create");
    in[9] = 0xCC;
    const uint32_t up = dualsense::Up, right = dualsense::Right, down = dualsense::Down, left = dualsense::Left;
    const uint32_t ways[] = {up, up | right, right, right | down, down, down | left, left, left | up, 0};
    bool turned = true;
    for (int way = 0; way < 9; ++way) { in[8] = uint8_t(way); turned = turned && dualsense::read(in, 64, pad) && pad.buttons == ways[way]; }
    CHECK(turned && pad.leftY == -1, "PS5 D-pad, all eight ways and none, and no other button taken for Options");
    in[8] = 8; in[9] = 0x01;
    CHECK(dualsense::read(in, 64, pad) && pad.buttons == dualsense::L1, "PS5 L1");
    in[9] = 0x02;
    CHECK(dualsense::read(in, 64, pad) && pad.buttons == dualsense::R1, "PS5 R1");
    const uint8_t older[dualsense::inputSize] = {0x01, 255, 128, 0, 128, 0x22, 0x20, 0, 51, 255};
    CHECK(dualsense::read(older, 64, pad, true) && pad.leftX == 1 && pad.rightX == -1 && std::fabs(pad.l2 - 0.2) < 1e-9 && pad.r2 == 1 && pad.buttons == (dualsense::Cross | dualsense::Options | right), "PS4 sticks, triggers and buttons");
    dualsense::writeOlder(1, 0.2, out);
    CHECK(out[0] == 5 && out[1] == 1 && out[4] == 51 && out[5] == 255, "PS4 rumble bytes");
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
