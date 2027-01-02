// The boards in Boards.h: the first is the ride as it always was, the others differ the way real ones do, and all of
// them get down the hill.
//   BoardSim/check.sh boards
#include "../core/Boards.h"
#include "../core/GameUi.h"
#include "../core/Helper.h"
#include "../core/Trials.h"
#include "Pilot.h"
#include "rides.h"
#include <cstdio>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static const double DT = 1.0 / 120;
enum { All = Boards::AllMountain, Soft = Boards::Soft, Stiff = Boards::Stiff, Wide = Boards::Wide, Race = Boards::Race, N = Boards::Count };

static Tuning on(int board) { Tuning t; Trials().ride(t); Boards::fit(t, board); return t; }
static Ground flat(const Surface& s = surfaces::groomed) { Ground g; g.surface = s; return g; }
static BoardSim going(int board, double speed, const Vec3& heading = {1, 0, 0}) {
    BoardSim b;
    b.tune = on(board);
    b.reset({}, heading, 0);
    b.s.vel = {speed, 0, 0};
    return b;
}

// Seconds for the edge to roll from full heels to full toes.
static double rolls(int board) {
    BoardSim b = going(board, 5);
    for (int i = 0; i < 60; ++i) b.step({0, 1, 0}, flat(), DT);
    const double from = b.s.edge;
    b.s = going(board, 5).s; b.s.edge = from;
    double t = 0;
    for (; b.s.edge < -0.9 * from && t < 2; t += DT) { b.s.lean = b.s.leanRate = 0; b.step({0, 0, 1}, flat(), DT); }
    return t;
}
// Radius of a carve on this much edge, with the body held where it balances, m.
static double radius(int board, double trigger, double speed) {
    BoardSim b = going(board, speed);
    double turned = 0, went = 0;
    for (int i = 0; i < 180; ++i) {
        b.s.lean = b.s.balancedLean; b.s.leanRate = 0;
        b.step({0, 0, trigger}, flat(), DT);
        if (i > 60) { turned += std::fabs(b.s.yawRate) * DT; went += length(b.s.vel) * DT; }
    }
    return went / turned;
}
// The fastest sideways drift, in a glide at 6 m/s, that a wrong edge can catch for a quarter of a second without putting the rider down, m/s.
static double trips(int board, int way = 1) {
    double held = 0;
    for (double drift = 0.5; drift < 6; drift += 0.1) {
        BoardSim b = going(board, 6, {double(way), 0, 0});
        Trials().ride(b.tune); Boards::fit(b.tune, board, way);
        b.s.vel = {6, drift * way, 0};  // the right-hand edge leads
        for (int i = 0; i < 240 && b.s.fall == Fall::None; ++i) b.step(i < 30 ? Input{0, 0, 0.3} : Input{0.02, 0, 0}, flat(), DT);
        if (b.s.fall != Fall::None) break;
        held = drift;
    }
    return held;
}
static double sinks(int board, double speed) {
    BoardSim b = going(board, speed);
    for (int i = 0; i < 240; ++i) { b.s.vel = {speed, 0, 0}; b.s.lean = b.s.leanRate = 0; b.step({0, 0, 0, 0, -0.4}, flat(surfaces::deep), DT); }
    return b.s.sink;
}
static double grips(int board, double speed) { return BoardSim::edgeHolds(on(board), 0.8, 0, speed); }
// Turning speed after a moment of twist on a light edge, rad/s.
static double swings(int board) {
    BoardSim b = going(board, 4);
    for (int i = 0; i < 18; ++i) { b.s.lean = b.s.balancedLean; b.s.leanRate = 0; b.step({0.1, 0, 0.2, 1}, flat(), DT); }
    return b.s.yawRate;
}

// How fast it ends up going straight down a groomed slope of 12 degrees, m/s.
static double runs(int board, int way = 1) {
    const double steep = 12 / 57.2958;
    BoardSim b;
    Trials().ride(b.tune); Boards::fit(b.tune, board, way);
    Ground g;
    g.normal = {std::sin(steep), 0, std::cos(steep)};
    b.reset({}, {way * std::cos(steep), 0, -way * std::sin(steep)}, 10 * way);
    for (int i = 0; i < 120 * 60; ++i) {
        g.point = {b.s.pos.x, b.s.pos.y, -std::tan(steep) * b.s.pos.x};
        b.s.lean = b.s.balancedLean; b.s.leanRate = 0;
        b.step({}, g, DT);
    }
    return length(b.s.vel);
}

struct Down { int falls = 0, finished = 0; };
static Down descend(int board, CourseId id, const Skill& skill, int riders, int level) {
    const Course c(id);
    Down all;
    for (int seed = 1; seed <= riders; ++seed) {
        BoardSim b;
        b.tune = on(board);
        b.tune.assist = Helper::assistOf(level);
        PilotOptions o;
        o.sidecut = b.tune.sidecut;
        Pilot pilot(c, skill, unsigned(seed), o);
        Helper helper;
        helper.level = level;
        const Ground start = c.sample(0, c.startY);
        b.reset(start.point, onPlane({1, 0, 0}, start.normal), 2 * b.tune.pace);
        for (int i = 0; i < 120 * 150 && b.s.fall == Fall::None && b.s.pos.x < c.length; ++i) {
            const Ground g = c.sample(b.s.pos.x, b.s.pos.y);
            const Input in = pilot(b.s, DT);
            b.step(helper.help(in, in, b.s, g, b.tune, DT), g, c, DT);
        }
        all.falls += b.s.fall != Fall::None;
        all.finished += b.s.pos.x >= c.length;
    }
    return all;
}

// The model is drawn as wide as the ride has it, and what is left of a bigger base is length.
static void drawn() {
    bool fits = true;
    rider::Animator a;
    for (int i = 0; i < N; ++i) {
        const Deck& d = Boards::at(i), &first = Boards::at(All);
        const Boards::Size z = Boards::size(i);
        fits = fits && std::fabs(z.across * first.halfWidth - d.halfWidth) < 1e-9 && std::fabs(z.along * z.across - d.base) < 1e-9 && std::fabs(Boards::size(i, 1).along + Boards::size(i, -1).along - 2 * z.along) < 1e-9;
        State s;
        s.board = i;
        a.reset();
        for (int k = 0; k < 60; ++k) a.update(s, {}, on(i), 1.0 / 60);
        const Vec3 between = a.pose[size_t(rider::BoardNose)].pos - a.pose[size_t(rider::BoardTail)].pos, rest = rider::bones[rider::BoardNose].rest - rider::bones[rider::BoardTail].rest;
        fits = fits && std::fabs(length(between) / length(rest) - z.along) < 0.02 && a.stretch(rider::Board).y == z.across && a.stretch(rider::FootL).y == 1;
    }
    CHECK(fits && Boards::size(All).along == 1 && Boards::size(All).across == 1, "each board is drawn at its own size, and the first as it was (wide: %.2f longer, %.2f wider)", Boards::size(Wide).along, Boards::size(Wide).across);
}

int main() {
    // ---------- the board everybody knows ----------
    int same = 0, count = 0;
    for (const Ride& r : rides) { const BoardSim a = play(r), b = play(r, on(All)); same += a.s.pos.x == b.s.pos.x && a.s.pos.y == b.s.pos.y && a.s.lean == b.s.lean && a.s.fall == b.s.fall; ++count; }
    CHECK(same == count, "on the first board %d of %d reference rides are the same to the last bit", same, count);
    Tuning t = on(Stiff);
    Trials().ride(t); Boards::fit(t, Wide);
    Trials().ride(t); Boards::fit(t, Soft);
    Trials().ride(t); Boards::fit(t, All);
    int back = 0;
    for (const Ride& r : rides) { const BoardSim a = play(r), b = play(r, t); back += a.s.pos.x == b.s.pos.x && a.s.lean == b.s.lean; }
    CHECK(back == count, "and again after riding all the others");
    Tuning once = on(Wide), often = once;
    for (int i = 0; i < 500; ++i) { Trials().ride(often); Boards::fit(often, Wide); }
    CHECK(once.edgeTime == often.edgeTime && once.balance == often.balance && once.noseGive == often.noseGive, "a board stays the same however often it is fitted");

    // ---------- how the others differ ----------
    double roll[N], tight[N], trip[N], deep[N], slow[N], fast[N], swing[N];
    std::printf("\n%-14s %9s %9s %9s %9s %9s %9s %9s\n", "", "roll s", "carve m", "drift", "sink cm", "grip 6", "grip 16", "swing");
    for (int i = 0; i < N; ++i) {
        roll[i] = rolls(i); tight[i] = radius(i, 0.5, 7); trip[i] = trips(i); deep[i] = sinks(i, 6); slow[i] = grips(i, 6); fast[i] = grips(i, 16); swing[i] = swings(i);
        std::printf("%-14s %9.3f %9.1f %9.2f %9.1f %9.2f %9.2f %9.2f\n", Boards::at(i).name, roll[i], tight[i], trip[i], 100 * deep[i], slow[i], fast[i], swing[i]);
    }
    std::printf("\n");
    CHECK(tight[Soft] < 0.92 * tight[All] && tight[Stiff] > 1.08 * tight[All], "the soft one carves tighter and the stiff one wider");
    CHECK(swing[Soft] > 1.05 * swing[All] && swing[Stiff] < 0.95 * swing[All], "the soft one comes round sooner and the stiff one later");
    CHECK(trip[Soft] > 1.05 * trip[All] && trip[Stiff] < 0.95 * trip[All], "a wrong edge is forgiven at a faster drift on the soft one, and only at a slower one on the stiff one");
    CHECK(fast[Stiff] / slow[Stiff] > 1.05 && fast[Soft] / slow[Soft] < 0.95 && fast[All] == slow[All], "at speed the stiff one holds better and the soft one worse");
    CHECK(roll[Wide] > 1.3 * roll[All] && roll[Soft] == roll[All], "the wide one takes longer from edge to edge");
    CHECK(deep[Wide] < 0.92 * deep[All], "and rides higher in powder");

    // ---------- the race board ----------
    const double top = runs(Race), usual = runs(All);
    std::printf("race: %.1f m/s down 12 degrees where the first does %.1f, %.1f backwards; a wrong edge at %.1f m/s, %.1f backwards\n", top, usual, runs(Race, -1), trip[Race], trips(Race, -1));
    CHECK(top > 1.04 * usual && top < 1.12 * usual, "the race board is faster, but not so much that every jump is overshot");
    CHECK(tight[Race] > tight[Stiff] && fast[Race] > fast[Stiff] && trip[Race] < trip[All], "turns wider than the stiff one, holds better at speed and forgives less");
    CHECK(runs(Race, -1) < 0.97 * top && trips(Race, -1) < trip[Race], "and backwards it is slower and trips sooner");
    for (int i = 0; i < Race; ++i) CHECK(runs(i, -1) == runs(i) || std::fabs(runs(i, -1) - runs(i)) < 1e-6, "%s rides the same both ways", Boards::at(i).name);

    // ---------- landings ----------
    const auto most = [](int board, double steep, double falls) {  // the fastest that it can come down at `falls` rad below level onto a slope of `steep` rad
        double v = 2;
        for (; v < 60; v += 0.1) {
            BoardSim b;
            Boards::fit(b.tune, board);
            const Vec3 n{std::sin(steep), 0, std::cos(steep)};
            b.reset({0, 0, 0.01}, {n.z, 0, -n.x}, v);
            b.s.airborne = true; b.s.up = n; b.s.vel = {v * std::cos(falls), 0, -v * std::sin(falls)};
            for (int i = 0; i < 60; ++i) { Ground g; g.normal = n; g.point = {b.s.pos.x, b.s.pos.y, -std::tan(steep) * b.s.pos.x}; b.step({}, g, DT); }
            if (b.s.fall == Fall::Crumpled) break;
        }
        return v;
    };
    double flat[N], hill[N];
    for (int i = 0; i < N; ++i) flat[i] = most(i, 0, 0.8), hill[i] = most(i, 0.5, 0.8);
    CHECK(std::fabs(flat[Stiff] - flat[All]) < 0.35 && flat[Soft] > flat[All], "legs land as fast a fall on the stiff board as on the first: onto the flat %.1f and %.1f m/s, soft %.1f", flat[Stiff], flat[All], flat[Soft]);
    CHECK(hill[All] > 1.8 * flat[All] && most(All, 0.8, 0.8) > 59, "what counts is the speed into the slope: the same fall onto 29 degrees may be %.1f m/s, and along the slope any speed", hill[All]);

    // ---------- all of them get down ----------
    const struct { CourseId id; const Skill& skill; const char* name; } hills[] = {
        {CourseId::BunnyHill, skills::beginner, "Bunny Hill, beginner"}, {CourseId::BunnyHill, skills::expert, "Bunny Hill, expert"}, {CourseId::BoarderCross, skills::expert, "Boarder Cross, expert"}};
    for (const auto& h : hills) {
        Down d[N];
        std::printf("%-24s", h.name);
        for (int i = 0; i < N; ++i) { d[i] = descend(i, h.id, h.skill, 20, Helper::Expert); std::printf("  %s %d of 20", Boards::at(i).name, d[i].finished); }
        std::printf("\n");
        // Of 100 riders the first gets 70 down Boarder Cross and the race board 31, before it turned slower on the spot (Trials::Swing) and 32 after.
        for (int i = 1; i < N; ++i) CHECK(d[i].finished >= d[All].finished - (i == Race ? 11 : 7), "%s on the %s board", h.name, Boards::at(i).name);
    }
    for (int level : {Helper::Beginner, Helper::Medium}) for (int i = 0; i < N; ++i) {
        const Down d = descend(i, CourseId::BunnyHill, skills::expert, 12, level), first = descend(All, CourseId::BunnyHill, skills::expert, 12, level);
        CHECK(d.finished >= first.finished - 3, "%s on the %s board: %d of 12 get down, %d on the first", Helper::nameOf(level), Boards::at(i).name, d.finished, first.finished);
    }

    drawn();

    // ---------- choosing one ----------
    ui::GameUi menu;
    CHECK(menu.board() == All, "a new player has the first board");
    menu.settings.everything = true;  // test_progress earns them
    menu.settings.board = Wide;
    ui::GameUi later;
    later.load(menu.save());
    CHECK(later.board() == Wide, "the choice is kept");
    later.load("board=99\n");
    CHECK(later.board() == N - 1, "and a number that is no board does no harm");
    menu.startRide(1, 0);
    CHECK(menu.board() == All, "lessons are on the first board");
    menu.startRide(1);
    CHECK(menu.board() == Wide, "and after them the player has their own again");

    std::printf(failed ? "\n%d failed\n" : "\nall good\n", failed);
    return failed != 0;
}
