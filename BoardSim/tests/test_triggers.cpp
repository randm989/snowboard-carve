#include "../core/Courses.h"
#include "../core/DualSense.h"
#include <cstdio>
using namespace board;
static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

struct Felt { TriggerForce left, right; Fall fall; double hardest[2] = {0, 0}; int slackInAir = 0, air = 0, chatter = 0; };
template <class F> static Felt ride(CourseId id, double y, double speed, double secs, F input) {
    Course c(id); BoardSim sim; TriggerFeel feel; Felt r;
    const Ground start = c.sample(0, y);
    sim.reset(start.point, onPlane({1, 0, 0}, start.normal), speed * ridePace);
    for (int i = 0; i < int(secs * 120); ++i) {
        sim.step(input(sim.s, i / 120.0), c.sample(sim.s.pos.x, sim.s.pos.y), 1.0 / 120);
        feel.update(sim.s, 1.0 / 120);
        if (sim.s.airborne) { ++r.air; r.slackInAir += !feel.left.kind && !feel.right.kind; }
        r.hardest[0] = std::max(r.hardest[0], feel.left.kind == TriggerForce::Push ? feel.left.strength : 0);
        r.hardest[1] = std::max(r.hardest[1], feel.right.kind == TriggerForce::Push ? feel.right.strength : 0);
        r.chatter += feel.left.kind == TriggerForce::Chatter && sim.s.fall == Fall::None;
        r.left = feel.left; r.right = feel.right; r.fall = sim.s.fall;
    }
    return r;
}
int main() {
    auto carve = [](double side, double trig) { return [=](const State& s, double) { return Input{s.balancedLean / 0.9, side < 0 ? trig : 0, side > 0 ? trig : 0}; }; };
    auto flat = ride(CourseId::BunnyHill, 0, 5, 1, [](const State&, double) { return Input{}; });
    CHECK(flat.hardest[0] + flat.hardest[1] < 0.05, "a flat board leaves both triggers slack");
    auto light = ride(CourseId::BunnyHill, 0, 6, 1, carve(1, 0.3)), firm = ride(CourseId::BunnyHill, 0, 6, 1, carve(1, 0.6)), heel = ride(CourseId::BunnyHill, 0, 6, 1, carve(-1, 0.6));
    CHECK(light.right.kind == TriggerForce::Push && firm.right.strength > light.right.strength + 0.1 && firm.left.strength == 0, "holding an edge pushes back, more for a firmer one: %.2f, %.2f", light.right.strength, firm.right.strength);
    CHECK(std::fabs(heel.left.strength - firm.right.strength) < 0.02 && heel.right.strength == 0, "both edges feel the same, each on its own trigger");
    auto stop = ride(CourseId::BunnyHill, 0, 8, 1.6, [](const State& s, double t) { const double e = s.slipAngle > 1.0 ? 0.6 : 0.25; return Input{std::min(-0.2, s.balancedLean * s.travel / 0.9), e, 0, t < 0.2 || s.slipAngle > 1.2 ? 0.0 : -1.0}; });
    CHECK(stop.chatter > 40 && stop.fall == Fall::None, "scrubbing in a stop chatters: %d steps, last %.2f at %.0f Hz", stop.chatter, stop.left.strength, stop.left.hertz);
    // Sideways on the heels, then the weight goes over to the toes that lead.
    auto caught = ride(CourseId::BunnyHill, 0, 8, 1.6, [](const State& s, double t) { const bool now = t > 1.0; return Input{now ? -0.3 : std::min(-0.2, s.balancedLean * s.travel / 0.9), now ? 0 : s.slipAngle > 1.0 ? 0.6 : 0.25, now ? 0.6 : 0, t < 0.2 || s.slipAngle > 1.2 ? 0.0 : -1.0}; });
    CHECK(caught.hardest[1] == 1 && caught.fall != Fall::None, "a catch goes hard on the leading side");
    auto jump = ride(CourseId::Park, 4, 9, 5, [](const State&, double) { return Input{}; });
    CHECK(jump.air > 10 && jump.slackInAir == jump.air, "slack in the air: %d steps", jump.air);
    uint8_t out[dualsense::outputSize], in[dualsense::inputSize] = {0x01, 255, 128, 0, 128, 51, 255, 0, 0x28};
    dualsense::write({TriggerForce::Push, 1, 0}, {TriggerForce::Chatter, 0.5, 40}, 0, 0, out);
    const uint8_t hard[11] = {0x21, 0xFF, 0x03, 0xFF, 0xFF, 0xFF, 0x3F}, buzz[11] = {0x26, 0xFF, 0x03, 0xDB, 0xB6, 0x6D, 0x1B, 0, 0, 40};
    CHECK(out[0] == 2 && !std::memcmp(out + 22, hard, 11) && !std::memcmp(out + 11, buzz, 11), "PS5 trigger bytes, left and right in their places");
    dualsense::Pad pad;
    CHECK(dualsense::read(in, 64, pad) && pad.leftX == 1 && pad.rightX == -1 && std::fabs(pad.l2 - 0.2) < 1e-9 && pad.r2 == 1 && pad.buttons == dualsense::Cross, "PS5 sticks, triggers and buttons");
    in[2] = 255; in[9] = 0x20;
    CHECK(dualsense::read(in, 64, pad) && pad.leftY == 1 && pad.buttons == (dualsense::Cross | dualsense::Options), "PS5 left stick down, and Options");
    in[2] = 0; in[9] = 0xDF;
    const uint32_t up = dualsense::Up, right = dualsense::Right, down = dualsense::Down, left = dualsense::Left;
    const uint32_t ways[] = {up, up | right, right, right | down, down, down | left, left, left | up, 0};
    bool turned = true;
    for (int way = 0; way < 9; ++way) { in[8] = uint8_t(way); turned = turned && dualsense::read(in, 64, pad) && pad.buttons == ways[way]; }
    CHECK(turned && pad.leftY == -1, "PS5 D-pad, all eight ways and none, and no other button taken for Options");
    const uint8_t older[dualsense::inputSize] = {0x01, 255, 128, 0, 128, 0x22, 0x20, 0, 51, 255};
    CHECK(dualsense::read(older, 64, pad, true) && pad.leftX == 1 && pad.rightX == -1 && std::fabs(pad.l2 - 0.2) < 1e-9 && pad.r2 == 1 && pad.buttons == (dualsense::Cross | dualsense::Options | right), "PS4 sticks, triggers and buttons");
    dualsense::writeOlder(1, 0.2, out);
    CHECK(out[0] == 5 && out[1] == 1 && out[4] == 51 && out[5] == 255, "PS4 rumble bytes");
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
