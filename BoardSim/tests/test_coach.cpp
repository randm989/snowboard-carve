#include "../core/Coach.h"
#include "../core/Boards.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <map>
#include <random>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static const double DT = 1.0 / 120;
using Player = std::function<Input(const State&, double)>;

struct Ride { BoardSim end; std::vector<BoardSim> before; std::vector<Input> inputs; Coach coach; };
static Ride ride(const Course& course, double speed, double seconds, const Player& player, bool goofy = false, Device device = Device::PlayStation) {
    Ride r;
    BoardSim sim;
    const Ground g = course.sample(0, 0);
    sim.reset(g.point, onPlane({1, 0, 0}, g.normal), speed * ridePace);
    r.coach.goofy = goofy;
    r.coach.device = device;
    r.coach.reset();
    for (double t = 0; t < seconds && sim.s.fall == Fall::None; t += DT) {
        const Input in = player(sim.s, t);
        r.before.push_back(sim);
        r.inputs.push_back(in);
        sim.step(in, course.sample(sim.s.pos.x, sim.s.pos.y), course, DT);
        r.coach.record(sim.s, in, DT);
    }
    r.end = sim;
    return r;
}

// Tries the advice without the coach's help: the same ride, changed only from `before` seconds ahead of the fall.
static bool holds(const Ride& r, const Course& course, const Advice& a) {
    const size_t n = r.before.size(), from = n - std::min(n, size_t(a.before / DT + 0.5));
    BoardSim sim = r.before[from];
    for (size_t i = from; i < n + 60; ++i) {
        Input in = r.inputs[std::min(i, n - 1)];
        if (a.kind == Advice::Twist) in.twist = 0;
        in.lean = std::max(-1.0, std::min(1.0, in.lean + a.lean * sim.s.travel));
        if (a.feet != 0) {
            const double feet = std::max(-1.0, std::min(1.0, in.right - in.left + a.feet));
            in.left = std::max(0.0, -feet); in.right = std::max(0.0, feet);
        }
        sim.step(in, course.sample(sim.s.pos.x, sim.s.pos.y), course, DT);
        if (sim.s.fall != Fall::None) return false;
    }
    return true;
}

// Weight and lean toward the heels, eased in and held.
static Player hold(bool goofy, double feet, double lean) {
    return [=](const State& s, double t) {
        const double h = goofy ? 1 : -1, k = std::min(1.0, t / 0.3);
        return Input{lean * h * k * s.travel, std::max(0.0, -feet * h * k), std::max(0.0, feet * h * k), 0};
    };
}

int main() {
    const Course hill(CourseId::BunnyHill);
    const auto advise = [&](Ride r) { return r.coach.advise(hill, r.end.tune).line; };
    const auto has = [](const std::string& line, const char* a, const char* b) { return line.find(a) != std::string::npos || line.find(b) != std::string::npos; };
    std::printf("Names the input that was off\n");
    for (bool goofy : {false, true}) {
        const char* heels = goofy ? "heels [R2]" : "heels [L2]";
        const std::string lean = advise(ride(hill, 6, 6, hold(goofy, 0.2, 0.8), goofy)), edge = advise(ride(hill, 6, 6, hold(goofy, 1.0, 0), goofy)), toes = advise(ride(hill, 6, 6, hold(goofy, -0.2, -0.8), goofy));
        CHECK(has(lean, "less lean over your heels", (std::string("more weight on your ") + heels).c_str()), "too much lean: %s", lean.c_str());
        CHECK(has(edge, "more lean over your heels", (std::string("less weight on your ") + heels).c_str()), "too much edge: %s", edge.c_str());
        CHECK(has(toes, "less lean over your toes", "more weight on your toes"), "the same on the toes: %s", toes.c_str());
    }
    { const std::string k = advise(ride(hill, 6, 6, hold(false, 0.2, 0.8), false, Device::Keyboard)); CHECK(has(k, "[A]", "[J]"), "on a keyboard: %s", k.c_str()); }
    { Ride r = ride(hill, 5, 5, hold(false, 0, 0)); CHECK(r.coach.advise(hill, r.end.tune).kind == Advice::None, "says nothing without a fall"); }
    { Ride r = ride(hill, 6, 6, hold(false, 0.2, 0.8)), q = r; int calls = 1;
      while (!q.coach.think(hill, q.end.tune, 2)) ++calls;
      CHECK(q.coach.advice().line == r.coach.advise(hill, r.end.tune).line && calls > 1, "spread over %d frames it says the same", calls); }

    { Ride r = ride(hill, 5, 9, [](const State& s, double t) { return hold(false, 0.2, 0.8)(s, std::max(0.0, t - 1)); }); r.coach.advise(hill, r.end.tune);
      const size_t n = r.coach.glimpses(); const Glimpse first = r.coach.glimpse(0), last = r.coach.glimpse(n - 1);
      CHECK(n > 150 && first.before > 1.4 && last.before < 0.02, "looks back over %.1f s", first.before);
      CHECK(std::fabs(last.lean) > 1 && std::fabs(last.saved) < 0.7, "the body went to %.2f rad; with the advice it stays at %.2f", last.lean, last.saved); }

    std::printf("\nLanding with the sticks back or up\n");
    for (const Device device : {Device::PlayStation, Device::Keyboard}) for (const double over : {-1.0, 1.0, 0.0}) {
        const Course park(CourseId::BoarderCross);
        int falls = 0, told = 0, wrong = 0; std::string line;
        for (double x = 20; x < park.length - 120; x += over > 0 ? 10 : 30)  // fewer fall leaning forward
            for (const double speed : {17.0, 21.0}) {
            const Ground g = park.sample(x, park.trackCentre(x));
            BoardSim sim;
            sim.tune.rears = 1;
            sim.tune.assist = Helper::assistOf(Helper::Medium);
            Helper helper; helper.level = Helper::Medium;
            StickLean hands; hands.reset({1, 0, 0});
            Boards::fit(sim.tune, Boards::Race);
            sim.reset(g.point, onPlane({1, 0, 0}, g.normal), speed);
            sim.s.board = Boards::Race;
            Coach coach; coach.device = device; coach.reset();
            double air = 0, since = 0;
            for (double t = 0; t < 7 && since < 1 && sim.s.fall == Fall::None; t += DT) {
                if (sim.s.airborne) air += DT; else if (since == 0) air = 0;
                Input raw;
                raw.fore = raw.feet = (since > 0 ? since < 0.6 : air > 0.05) ? over : 0;
                if (!sim.s.airborne) raw.lean = over == 0 && since > 0 ? 1 : std::max(-1.0, std::min(1.0, -0.1 * (sim.s.pos.y - park.trackCentre(sim.s.pos.x))));  // or down for another reason
                const Input aimed = hands.aim(raw, sim.s, device == Device::Keyboard ? 0 : 0.185, DT);
                const Input in = over == 0 ? raw : helper.help(raw, aimed, sim.s, park.beneath(sim.s), sim.tune, DT);
                sim.step(in, park.sample(sim.s.pos.x, sim.s.pos.y), park, DT);
                coach.record(sim.s, in, DT);
                if (since > 0 || (air > 0.3 && !sim.s.airborne)) since += DT;
            }
            if (since == 0 || sim.s.fall == Fall::None || sim.s.fall == Fall::Collided || sim.s.fall == Fall::Crumpled) continue;
            ++falls;
            const Advice a = coach.advise(park, sim.tune);
            if (a.kind != Advice::Landing) continue;
            ++told; line = a.line;
            wrong += a.line.find(over < 0 ? "too far back" : "too far forward") == std::string::npos;
        }
        if (over == 0) CHECK(falls > 5 && told == 0, "%d falls after landing centered say nothing about the landing", falls);
        // Forward, most go down sideways, or would have from that height anyway, and hear about that instead.
        else CHECK(falls > 10 && told > (over < 0 ? 0.6 : 0.2) * falls && !wrong, "%d of %d falls: %s", told, falls, line.c_str());
    }

    std::printf("\nWobbly riders on every course\n");
    int falls = 0, advised = 0, held = 0; double worst = 0, sum = 0, before = 0;
    std::map<std::string, int> said;
    for (int c = 0; c < 4; ++c) {
        const Course course{CourseId(c)};
        for (unsigned seed = 1; seed <= 150; ++seed) {
            std::mt19937 random(seed);
            std::uniform_real_distribution<double> any(-1, 1);
            double lean = 0, feet = 0, twist = 0;
            const Ride r = ride(course, 4 + 3 * std::fabs(any(random)), 20, [&](const State& s, double t) {
                if (std::fmod(t, 1.2) < DT) { feet = 0.5 * any(random); lean = (feet + 0.45 * any(random)) * s.travel; twist = any(random) > 0.4 ? any(random) : 0; }
                return Input{lean, std::max(0.0, -feet), std::max(0.0, feet), twist};
            }, seed % 2);
            const Fall fall = r.end.s.fall;
            if (fall == Fall::None || fall == Fall::Collided || fall == Fall::Crumpled) continue;
            ++falls;
            Coach coach = r.coach;
            const auto start = std::chrono::steady_clock::now();
            const Advice a = coach.advise(course, r.end.tune);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            worst = std::max(worst, ms); sum += ms;
            if (a.kind == Advice::None) continue;
            ++advised; before += a.before;
            held += holds(r, course, a);
            ++said[a.line];
        }
    }
    CHECK(falls > 200 && advised > 0.8 * falls, "%d of %d falls get advice", advised, falls);
    CHECK(held >= advised - 2, "%d of those %d, tried again on their own from a step earlier, stay up", held, advised);
    std::printf("      on average it could still be saved %.1f s before hitting the snow\n      %.2f ms a fall, %.2f at worst\n", before / std::max(1, advised), sum / std::max(1, falls), worst);
    for (const auto& s : said) std::printf("      %3d  %s\n", s.second, s.first.c_str());

    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
