// Exposes BoardSim to the browser test page. Not needed in Unreal.
#include "../core/BoardSim.h"
using namespace board;
static BoardSim sim;
static Ground ground;
static double out[16];
#define EXPORT(n) extern "C" __attribute__((export_name(#n)))
EXPORT(reset) void reset(double slopeRad, double speed, int goofy) {
    ground.normal = {std::sin(slopeRad), 0, std::cos(slopeRad)};
    sim.goofy = goofy != 0;
    sim.reset({}, onPlane({1, 0, 0}, ground.normal), speed);
}
EXPORT(tune) void tune(double balance, double catchGrip, double sidecut) {
    sim.tune.balance = balance; sim.tune.catchGrip = catchGrip; sim.tune.sidecut = sidecut;
}
EXPORT(step) void step(double lean, double heel, double toe) { sim.step({lean, heel, toe}, ground, 1.0 / 120); }
EXPORT(state) double* state() {
    const State& s = sim.s;
    const double v[16] = {s.pos.x, s.pos.y, s.pos.z, s.heading.x, s.heading.y, s.heading.z, s.edge, s.lean,
                          length(s.vel), s.balancedLean, s.strain, s.slip, double(s.travel), double(s.fall),
                          double(s.catching), sim.tune.maxLean};
    for (int i = 0; i < 16; ++i) out[i] = v[i];
    return out;
}
