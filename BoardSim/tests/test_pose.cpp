// Checks that the rider's pose holds together through real rides and every fall.
// g++ -std=c++20 -O2 -IBoardSim/core BoardSim/tests/test_pose.cpp -o test_pose && ./test_pose
#include "../core/RiderPose.h"
#include "rides.h"
#include <cstdio>
#include <string>
using namespace rider;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    if (!ok && ++failures <= 20) std::printf("FAIL %s\n", what.c_str());
}

// Limbs keep their length, both feet stay on the board, and every number is finite.
static void holdsTogether(const Animator& a, const std::string& where) {
    const auto at = [&](int b) { return a.pose[size_t(b)].pos; };
    for (int b = 0; b < BoneCount; ++b) check(std::isfinite(length(at(b))) && std::isfinite(a.pose[size_t(b)].turn.w), where + ": " + bones[b].name + " is not a number");
    for (int b = 0; b < BoneCount; ++b) { const auto& q = a.pose[size_t(b)].turn; check(std::fabs(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w - 1) < 0.01, where + ": " + bones[b].name + " is skewed"); }
    for (int b : {LowerArmL, LowerArmR, CalfL, CalfR, Spine2, Spine3, Neck, Head}) {
        const double real = length(bones[b].rest - bones[bones[b].parent].rest);
        check(std::fabs(length(at(b) - at(bones[b].parent)) - real) < 0.025, where + ": " + bones[b].name + " stretched");
    }
    for (int foot : {FootL, FootR}) {
        const Vec3 onBoard = a.pose[Board].turn.inverse() * (at(foot) - at(Board));
        const Vec3 fitted = bones[foot].rest - bones[Board].rest;
        check(std::fabs(std::fabs(onBoard.x) - std::fabs(fitted.x)) < 0.05 && std::fabs(onBoard.z - fitted.z) < 0.05, where + ": " + bones[foot].name + " came off the board");
    }
}

int main() {
    const double dt = 1.0 / 60;
    // The scripted rides, both stances. Riding, nothing may jump between frames.
    for (const board::Ride& ride : board::rides) for (bool goofy : {false, true}) {
        const board::Course course(ride.course);
        board::BoardSim sim;
        const board::Ground start = course.sample(0, ride.y);
        sim.reset(start.point, board::onPlane({1, 0, 0}, start.normal), 2 * board::ridePace);
        Animator rider(goofy);
        Vec3 head, hand;
        int landed = -100;
        for (int i = 0; i < int(ride.seconds * 60); ++i) {
            const double t = i * dt, wave = t < ride.wait ? 0 : ride.period > 0 ? std::sin((t - ride.wait) * 6.283185307179586 / ride.period) : 1;
            const board::Input in{ride.lean * wave, wave > 0 ? ride.left * wave : ride.right * -wave, wave > 0 ? ride.right * wave : ride.left * -wave, ride.twist * wave};
            const bool flew = sim.s.airborne;
            for (int k = 0; k < 2; ++k) sim.step(in, course.sample(sim.s.pos.x, sim.s.pos.y), course, dt / 2);
            if (flew && !sim.s.airborne) landed = i;
            rider.update(sim.s, in, sim.tune, dt);
            holdsTogether(rider, ride.name);
            // As seen, from the board but not turned with it: a lump tips the board in one frame, and not the rider.
            const auto seen = [&](Bone b) { const Vec3& p = rider.pose[b].pos; return sim.s.heading * p.x + cross(sim.s.up, sim.s.heading) * p.y + sim.s.up * p.z; };
            if (i > 0 && sim.s.fall == board::Fall::None) {
                // The board stops falling at once and the body doesn't, so just after a landing it may sink faster.
                check(length(seen(Head) - head) < (i - landed < 6 ? 0.18 : 0.13) * board::ridePace, std::string(ride.name) + ": the head jumped");
                check(length(seen(HandL) - hand) < 0.25 * board::ridePace, std::string(ride.name) + ": the hand jumped");
            }
            head = seen(Head); hand = seen(HandL);
        }
    }
    // The board snapped from side to side: the shoulders and arms go round the other way, smoothly, whatever
    // the frame rate, and in a calm carve none of that is seen.
    for (bool goofy : {false, true}) for (int fps : {30, 60, 144}) {
        board::State s;
        const board::Tuning tune;
        s.vel = {10, 0, 0}; s.travel = 1; s.load = tune.gravity;
        Animator rider(goofy);
        double heading = 0, most[2] = {0, 0};
        const auto across = [&] {  // the line of the shoulders, turned from the board, to the left when above 0
            const Vec3 d = rider.pose[UpperArmL].pos - rider.pose[UpperArmR].pos;
            return std::atan2(-d.y * (goofy ? -1 : 1), d.x * (goofy ? -1 : 1));
        };
        double calm = 0;
        Vec3 hand;
        for (int i = 0; i < 4 * fps; ++i) {
            const double t = double(i) / fps, flick = std::fmod(t - 1, 0.7);
            const int turn = t < 1 ? 0 : int((t - 1) / 0.7);
            s.yawRate = t < 1 ? 0.5 * std::sin(6.28 * t) : flick < 0.25 ? (turn % 2 ? -1 : 1) * (turn ? 6 : 3) : 0;
            s.skid = t < 1 ? 0 : 1;
            heading -= s.yawRate / fps;
            s.heading = {std::cos(heading), std::sin(heading), 0};
            rider.update(s, {}, tune, 1.0 / fps);
            holdsTogether(rider, "flick");
            if (t < 1) calm = across();
            else if (turn && flick >= 0.25 && flick < 0.35) most[turn % 2] = across();
            const Vec3 now = rider.pose[HandR].pos - rider.pose[Spine3].pos;
            if (i > fps / 2) check(length(now - hand) * fps < 9, "flick: the hand jumped");
            hand = now;
        }
        check(most[0] - most[1] > 0.6, "flick: the shoulders stayed with the board");
        check(most[0] > calm + 0.15 && most[1] < calm - 0.05, "flick: the shoulders went round only one way");
        if (fps == 60) std::printf("  flick, %s: shoulders %.0f to %.0f degrees, %.0f in a calm carve\n", goofy ? "goofy" : "regular", most[1] * 57.3, most[0] * 57.3, calm * 57.3);
    }
    // Losing balance, the rider fights for it with the feet where they are. Over the toes the hips go
    // back and the hands and head go forward, over the heels the hands go forward too, and the arms
    // circle. Saved, it all goes away again. Past saving, the hands go where the fall will land.
    for (bool goofy : {false, true}) for (int side : {-1, 1}) for (double middle : {-0.4, 0.0, 0.4}) {
        const double face = goofy ? -1 : 1;
        const bool toes = side * face > 0;
        board::State s;
        board::Tuning tune;
        s.load = tune.gravity;
        s.vel = {8 * board::ridePace, 0, 0};
        s.lean = s.balancedLean = middle;
        Animator rider(goofy);
        const std::string where = std::string(toes ? "over the toes" : "over the heels") + " from a lean of " + std::to_string(middle) + (goofy ? ", goofy" : "");
        // Toward the toes, from the board.
        const auto hands = [&] { return (rider.pose[HandL].pos.y + rider.pose[HandR].pos.y) / 2 * face; };
        const auto part = [&](Bone b) { return rider.pose[b].pos.y * face; };
        for (int i = 0; i < 90; ++i) rider.update(s, {}, tune, dt);
        const double handsBefore = hands(), hipsBefore = part(Pelvis), headBefore = part(Head);
        s.balancedLean = middle - side * 0.3;  // the same body, with the support gone from under it
        s.strain = 1;
        double handsMoved = 0, hipsMoved = 0, headMoved = 0, low = 9, high = -9;
        for (int i = 0; i < 100; ++i) {
            rider.update(s, {}, tune, dt);
            holdsTogether(rider, "toppling");
            if (i < 40) continue;
            handsMoved += (hands() - handsBefore) / 60; hipsMoved += (part(Pelvis) - hipsBefore) / 60; headMoved += (part(Head) - headBefore) / 60;
            low = std::min(low, rider.pose[HandL].pos.z); high = std::max(high, rider.pose[HandL].pos.z);
        }
        check(handsMoved > 0.03, where + ": the hands went " + std::to_string(handsMoved) + " m forward");
        if (toes) check(hipsMoved < -0.06 && headMoved > hipsMoved + 0.12, where + ": the hips went " + std::to_string(hipsMoved) + " and the head " + std::to_string(headMoved));
        check(high - low > 0.2, where + ": the arms circle only " + std::to_string(high - low) + " m");
        Animator saved = rider;
        s.strain = 0; s.balancedLean = middle;
        for (int i = 0; i < 90; ++i) saved.update(s, {}, tune, dt);
        const double left = (saved.pose[HandL].pos.y + saved.pose[HandR].pos.y) / 2 * face - handsBefore;
        check(std::fabs(left) < 0.03, where + ": a save leaves the hands " + std::to_string(left) + " m off");
        s.strain = 2; s.balancedLean = middle - side * 0.3; s.leanRate = 2.5 * side;
        for (int i = 0; i < 40 && std::fabs(s.lean) < 1.15; ++i) { s.lean += s.leanRate * dt; rider.update(s, {}, tune, dt); }
        const Quat chest = rider.pose[Spine3].turn;
        for (Bone b : {HandL, HandR}) {
            const Vec3 hand = chest.inverse() * (rider.pose[b].pos - rider.pose[Spine3].pos);
            check(toes ? hand.y > 0.25 && hand.z > 0.05 : hand.y < 0.12 && hand.z < 0.05, where + ": a hand meets the snow from " + std::to_string(hand.y) + ", " + std::to_string(hand.z));
        }
    }
    // The sole meets the snow. Its underside, bent the way the model is, across weights and edges.
    for (double edge : {0.0, 0.3, -0.6, 0.9}) for (double weight : {0.0, 1.0, 1.6}) {
        board::State s;
        board::Tuning tune;
        s.edge = edge; s.lean = edge; s.vel = {8 * board::ridePace, 0, 0}; s.load = weight * tune.gravity; s.airborne = weight == 0;
        Animator rider;
        for (int i = 0; i < 90; ++i) rider.update(s, {}, tune, dt);
        const auto side = [&](double x) {  // of the edge that is down, or the middle of a flat board
            const double u = std::fabs(x) / boardContact, wide = edge == 0 ? 0 : (0.126 + 0.024 * u * u) * (edge > 0 ? 1 : -1);
            const Vec3 rest{x, wide, boardCamber * (1 - u * u)};
            const auto by = [&](Bone b) { return rider.pose[b].pos + rider.pose[b].turn * (rest - bones[b].rest); };
            return (by(Board) * (1 - u) + by(x > 0 ? BoardNose : BoardTail) * u).z;
        };
        const double middle = side(0), nose = side(0.589), half = side(-0.3);
        const std::string where = "edge " + std::to_string(edge) + ", " + std::to_string(weight) + " g";
        if (weight == 0) check(middle - nose > 0.012 * std::cos(edge) - 0.024 * std::sin(std::fabs(edge)) - 0.002, where + ": no camber in the air");
        else for (double z : {middle, half, nose}) check(std::fabs(z) < 0.016, where + ": the sole is " + std::to_string(z * 1000) + " mm off the snow");
    }
    // The board is springy: a landing sets the ends swinging and they come to rest, a bump lifts only
    // the end that is on it, and pressing one foot while pulling the other twists it. Goofy or not.
    for (bool goofy : {false, true}) {
        board::State s;
        board::Tuning tune;
        s.load = tune.gravity;
        s.vel = {6, 0, 0};
        const std::string who = goofy ? "goofy: " : "regular: ";
        Animator rider(goofy);
        const auto tip = [&](Bone b) { return (rider.pose[b].turn.inverse() * rider.pose[Board].turn * Vec3{0, 0, 1}); };
        s.vel = {};
        for (int i = 0; i < 60; ++i) rider.update(s, {}, tune, dt);
        const double rest = rider.boardFlex().nose;
        check(std::fabs(rest) < 1e-3 && std::fabs(rider.boardFlex().twist) < 1e-3, who + "the board is not still when standing");
        s.airborne = true; s.load = 0;
        for (int i = 0; i < 20; ++i) { s.airTime += dt; s.vel.z = -3; rider.update(s, {}, tune, dt); }
        s.airborne = false; s.load = tune.gravity; s.vel.z = 0;
        double most = 0, last = 0;
        int swings = 0;
        for (int i = 0; i < 60; ++i) {
            s.load = tune.gravity + 30 * std::exp(-i * dt / tune.absorbTime);  // 3 m/s of falling, stopped
            rider.update(s, {}, tune, dt);
            const double at = rider.boardFlex().nose;
            most = std::max(most, at);
            if (at * last < 0) ++swings;
            last = at;
        }
        check(most > 0.03 && most < 0.12 && swings >= 4 && std::fabs(last) < 0.004, who + "a landing bends it " + std::to_string(most) + " m, " + std::to_string(swings) + " swings, " + std::to_string(last) + " left");
        for (int i = 0; i < 60; ++i) rider.update(s, {0, 0, 0, 1}, tune, dt);
        check(tip(BoardNose).y * tip(BoardTail).y < 0 && std::fabs(tip(BoardNose).y) > 0.1, who + "a twist does not twist the board");
        // Lying level across a slope that rises behind it, only the tail has ground pushing up on it.
        const board::Course course(board::CourseId::BunnyHill);
        board::State level;
        level.load = tune.gravity;
        level.pos = course.sample(20, 0).point;
        Animator lying(goofy);
        for (int i = 0; i < 60; ++i) lying.update(level, {}, tune, dt, false, &course);
        holdsTogether(lying, who + "a bump");
        const double apart = lying.boardFlex().tail - lying.boardFlex().nose;
        check(apart > 0.05, who + "ground under one end bends both alike: " + std::to_string(apart));
    }
    // The body gives with a landing and comes back: lower at the hips first, the back folding after,
    // and all of it gone in two seconds. A push spread over a longer time, as deep snow does, bends it less.
    {
        const auto land = [&](double over, bool lively, std::array<double, 4>& out) {
            board::State s;
            board::Tuning tune;
            Animator rider, plain;
            rider.lively = lively;
            plain.lively = false;
            s.vel = {8 * board::ridePace, 0, 0};
            double low = 0, fold = 0, lowAt = 0, foldAt = 0, left = 0;
            for (int i = 0; i < 180; ++i) {
                const double t = i * dt - 0.5;
                s.airborne = t < 0; s.airTime = std::min(0.5, i * dt);
                s.load = t < 0 ? 0 : tune.gravity + 3 / over * std::exp(-t / over);  // 3 m/s of falling, stopped
                for (Animator* a : {&rider, &plain}) a->update(s, {}, tune, dt);
                holdsTogether(rider, "landing");
                if (t < 0) continue;
                const double drop = plain.figure().hips.z - rider.figure().hips.z, bent = rider.figure().chestForward - plain.figure().chestForward;
                if (drop > low) { low = drop; lowAt = t; }
                if (bent > fold) { fold = bent; foldAt = t; }
                left = std::max(std::fabs(drop), std::fabs(bent));
            }
            out = {low, foldAt - lowAt, left, fold};
        };
        std::array<double, 4> hard, soft, off;
        land(0.08, true, hard); land(0.35, true, soft); land(0.08, false, off);
        check(hard[0] > 0.06 && hard[3] > 0.15 && hard[1] > 0.02 && hard[2] < 0.02, "a landing gives " + std::to_string(hard[0]) + " m, folds " + std::to_string(hard[3]) + " rad " + std::to_string(hard[1]) + " s later, leaving " + std::to_string(hard[2]));
        check(soft[0] < hard[0] * 0.8, "a soft landing gives as hard as a hard one: " + std::to_string(soft[0]));
        check(off[0] == 0 && off[3] == 0, "other riders pay for it too");
    }
    // Every fall, each way: ends down on the snow but not under it, then gets back up.
    const char* names[] = {"", "washed out", "over-edged", "caught edge", "crumpled", "collided", "over the nose"};
    for (int kind = 1; kind <= 6; ++kind) for (int side : {-1, 1}) {
        const std::string where = std::string(names[kind]) + (side < 0 ? " heels" : " toes");
        board::State s;
        board::Tuning tune;
        s.load = tune.gravity;
        s.vel = {5, 0, 0};
        Animator rider;
        for (int i = 0; i < 60; ++i) rider.update(s, {}, tune, dt);
        s.fall = board::Fall(kind);
        s.lean = 1.2 * side;
        s.vel = {};
        for (int i = 0; i < 120; ++i) {
            rider.update(s, {}, tune, dt);
            holdsTogether(rider, where);
            for (int b = Pelvis; b < ScarfA1; ++b) check(rider.pose[size_t(b)].pos.z > -0.06, where + ": " + bones[b].name + " under the snow");
        }
        check(rider.pose[Pelvis].pos.z < 0.6 && rider.pose[Head].pos.z < 1.1, where + ": still standing");
        for (int i = 0; i < 180; ++i) { rider.update(s, {}, tune, dt, true); holdsTogether(rider, where + " getting up"); }
        check(rider.pose[Head].pos.z > 1.3, where + ": did not get up");
    }
    // Real falls at speed on real ground, bumps, banks and trees included. The body lands on the
    // snow, stays with the ride, ends up still, and is the same every time.
    for (board::CourseId id : {board::CourseId::BunnyHill, board::CourseId::BoarderCross, board::CourseId::TreeRun, board::CourseId::Park}) {
        const board::Course course(id);
        for (int kind = 1; kind <= 6; ++kind) for (int side : {-1, 1}) for (double speed : {2.0, 7.0, 13.0}) {
            const std::string where = std::string(names[kind]) + (side < 0 ? " heels" : " toes") + " at " + std::to_string(int(speed)) + " m/s on level " + std::to_string(int(id));
            const board::Ground start = course.sample(20, 1);
            board::BoardSim sim;
            sim.reset(start.point, board::onPlane({1, 0, 0}, start.normal), speed);
            Animator rider, again;
            for (int i = 0; i < 40; ++i) rider.update(sim.s, {}, sim.tune, dt, false, &course);
            sim.s.fall = board::Fall(kind);
            sim.s.lean = 0.6 * side;
            Vec3 hips;
            double moved = 0, deepest = 0, astray = 0;
            for (int i = 0; i < 540; ++i) {
                for (int k = 0; k < 2; ++k) sim.step({}, course.sample(sim.s.pos.x, sim.s.pos.y), course, dt / 2);
                rider.update(sim.s, {}, sim.tune, dt, false, &course);
                if (i == 30) again = rider;  // as a saved spot would
                else if (i > 30 && i < 90) again.update(sim.s, {}, sim.tune, dt, false, &course);
                if (i == 89) check(length(again.pose[Head].pos - rider.pose[Head].pos) == 0, where + ": a copy fell differently");
                holdsTogether(rider, where);
                const Vec3 right = cross(sim.s.up, sim.s.heading);
                for (Bone b : {Pelvis, Spine3, Head, HandL, HandR, CalfL, CalfR}) {
                    const Vec3& p = rider.pose[size_t(b)].pos;
                    const Vec3 at = sim.s.pos + sim.s.heading * p.x + right * p.y + sim.s.up * p.z;
                    deepest = std::min(deepest, at.z - course.hill(at.x, at.y));
                }
                astray = std::max(astray, length(rider.pose[Pelvis].pos));
                moved = length(rider.pose[Pelvis].pos - hips) / dt;
                hips = rider.pose[Pelvis].pos;
            }
            check(deepest > -0.15, where + ": went " + std::to_string(-deepest) + " m under the snow");
            check(astray < 4.5, where + ": strayed " + std::to_string(astray) + " m from the ride");
            check(length(sim.s.vel) > 0 || moved < 0.4, where + ": never lay still");
        }
    }
    // Each kind has to read as itself when it comes from the mistake that causes it.
    {
        const board::Course course(board::CourseId::BunnyHill);
        const board::Ground start = course.sample(20, 0);
        std::array<std::array<Vec3, 3>, 7> early{}, later{};
        for (int kind = 1; kind <= 6; ++kind) {
            board::BoardSim sim;
            Animator rider;
            const bool sideways = kind == int(board::Fall::CaughtEdge);
            board::Input in;
            if (kind == int(board::Fall::WashedOut)) in = {1, 0, 0.1};   // hard lean, hardly any edge
            if (kind == int(board::Fall::OverEdged)) in = {0.05, 0, 1};  // the other way round
            sim.reset(start.point, board::onPlane(sideways ? Vec3{0, -1, 0} : Vec3{1, 0, 0}, start.normal), 7);
            if (sideways) sim.s.vel = board::onPlane({7, 0, 0}, start.normal);
            if (kind == int(board::Fall::Crumpled)) { sim.s.pos.z += 7; sim.s.airborne = true; }  // more than legs can take (Tuning::legLimit)
            int since = 0;
            for (int i = 0; i < 600 && since < 28; ++i) {
                for (int k = 0; k < 2; ++k) sim.step(in, course.sample(sim.s.pos.x, sim.s.pos.y), course, dt / 2);
                // There is no tree or deep snow here for the last two.
                if (i == 40 && kind >= int(board::Fall::Collided)) { sim.s.fall = board::Fall(kind); if (kind == int(board::Fall::Collided)) sim.s.vel = sim.s.vel * -0.1; }
                rider.update(sim.s, in, sim.tune, dt, false, &course);
                rider.holdBack(sim.s, dt);
                if (sim.s.fall == board::Fall::None) continue;
                ++since;
                if (since != 12 && since != 27) continue;
                const auto world = [&](const Vec3& v) { return sim.s.heading * v.x + cross(sim.s.up, sim.s.heading) * v.y + sim.s.up * v.z; };
                (since == 12 ? early : later)[size_t(kind)] = {world(rider.pose[Pelvis].pos - rider.pose[Board].pos), world(rider.pose[Head].pos - rider.pose[Pelvis].pos), world(rider.pose[Spine3].turn * Vec3{0, 1, 0})};
            }
            check(int(sim.s.fall) == kind, std::string(names[kind]) + " did not come about: " + names[int(sim.s.fall)]);
        }
        for (const auto& shape : {early, later}) for (size_t a = 1; a <= 6; ++a) for (size_t b = a + 1; b <= 6; ++b) {
            double apart = 0;
            for (size_t i = 0; i < 3; ++i) apart += length(shape[a][i] - shape[b][i]);
            check(apart > 0.7, std::string(names[a]) + " and " + names[b] + " look alike: " + std::to_string(apart));
        }
    }
    // Told to get up, the rider does it from however they lie: over onto the stomach, round until the board is below
    // the head, and up. Then a quarter turn in the air, and they ride down the hill nose first, balancing alone for
    // a moment. A friend's figure, which only sees the ride, does too.
    {
        int falls = 0, never = 0, again = 0, uphill = 0, jumped = 0, friends = 0, apart = 0, askew = 0, propped = 0, backs = 0;
        double taking = 0, longest = 0;
        for (board::CourseId id : {board::CourseId::BunnyHill, board::CourseId::BoarderCross, board::CourseId::TreeRun}) {
            const board::Course course(id);
            for (int k = 0; k < 24; ++k) {
                const board::Ground start = course.sample(40 + 25 * (k % 4), k % 3 - 1);
                board::BoardSim sim;
                sim.reset(start.point, board::onPlane({1, k % 2 ? 0.5 : -0.5, 0}, start.normal), 4 + 3 * (k % 4));
                Animator rider(k % 2), seen(k % 2);
                const board::Input bad{k % 3 == 0 ? 1.0 : k % 3 == 1 ? -1.0 : 0.0, k % 2 ? 0.9 : 0, k % 2 ? 0 : 0.9};
                int down = -1, up = -1;
                bool lower = true, crawled = false, fell = false, back = false, elbows = false, landed = false;
                std::array<Vec3, BoneCount> was{}, moved{};
                double jump = 0;
                for (int i = 0; i < 1800 && (up < 0 || i < up + 130); ++i) {
                    for (int q = 0; q < 2; ++q) sim.step(down < 0 ? bad : board::Input{}, course.sample(sim.s.pos.x, sim.s.pos.y), course, dt / 2);
                    if (sim.s.fall != board::Fall::None && down < 0) down = i;
                    if (down < 0 && i > 900) break;
                    if (down >= 0 && i == down + 120) sim.s.rising = true;
                    rider.update(sim.s, {}, sim.tune, dt, false, &course);
                    seen.update(sim.s, {}, sim.tune, dt, false, &course);
                    const auto world = [&](const Vec3& p) { return sim.s.pos + sim.s.heading * p.x + cross(sim.s.up, sim.s.heading) * p.y + sim.s.up * p.z; };
                    if (sim.s.rising && !rider.ragdoll().awake) {
                        // On snow as good as flat (RiderPose, `steep`) nobody swings round first: there is no downhill to speak of.
                        if (!crawled) lower = std::hypot(sim.s.up.x, sim.s.up.y) < 0.09 || dot(world(rider.pose[Head].pos) - world(rider.pose[Board].pos), Vec3{sim.s.up.x, sim.s.up.y, 0}) < 0.05;
                        crawled = true;
                    }
                    if (sim.s.rising && rider.ragdoll().awake) {
                        const auto above = [&](Bone b) { const Vec3 p = world(rider.pose[size_t(b)].pos); return p.z - course.hill(p.x, p.y); };
                        back = back || (i == down + 160 && dot(rider.pose[Spine3].turn * Vec3{0, 1, 0}, Vec3{0, 0, 1}) > 0.7);
                        elbows = elbows || (above(LowerArmL) < 0.12 && above(LowerArmR) < 0.12 && above(Head) > above(Pelvis) + 0.25 && dot(rider.pose[Spine3].turn * Vec3{0, 1, 0}, Vec3{0, 0, 1}) > 0.5);
                    }
                    if (up >= 0 && !landed && !sim.s.airborne) {
                        landed = true;
                        const Vec3 fallLine = board::onPlane({0, 0, -1}, sim.s.up);
                        // within 25 degrees: the hop is aimed down the slope they lay on, and on a curved bank it is another where they land
                        askew += sim.s.travel != 1 || (id != board::CourseId::TreeRun && length(fallLine) > 0.05 && dot(sim.s.heading, fallLine) < 0.90 * length(fallLine));
                    }
                    for (size_t b = Pelvis; b < ScarfA1; ++b) {
                        const Vec3 at = world(rider.pose[b].pos), step = at - was[b];
                        if (crawled && sim.s.rising) jump = std::max(jump, length(step - moved[b]));
                        was[b] = at;
                        moved[b] = step;
                    }
                    if (down >= 0) holdsTogether(rider, "getting up");
                    rider.holdBack(sim.s, dt);
                    if (down >= 0 && up < 0 && sim.s.fall == board::Fall::None) { up = i; longest = std::max(longest, (i - down) * dt - 2); taking += (i - down) * dt - 2; }
                    fell = fell || (up >= 0 && sim.s.fall != board::Fall::None);
                }
                if (down < 0) continue;
                ++falls;
                backs += back;
                propped += back && elbows;
                never += up < 0;
                again += fell;
                uphill += !lower;
                jumped += jump > 0.2;
                friends += seen.pose[Head].pos.z < 1.1;
                apart += up >= 0 && !fell && length(seen.pose[Head].pos - rider.pose[Head].pos) > 0.3;
            }
        }
        check(falls > 50 && never == 0, std::to_string(never) + " of " + std::to_string(falls) + " never got up");
        check(taking / falls < 5, "getting up takes " + std::to_string(taking / falls) + " s on average, and it should be brisk");
        check(longest < 12, "getting up took " + std::to_string(longest) + " s");
        check(again <= 2, std::to_string(again) + " fell again within 2 s without touching anything");
        check(askew == 0, std::to_string(askew) + " did not land pointing down the hill with the usual foot in front");
        check(backs > 5 && propped >= backs - 4, std::to_string(propped) + " of " + std::to_string(backs) + " who lay on their back got onto their elbows");
        check(uphill == 0,
              std::to_string(uphill) + " got up with the head downhill");
        check(jumped <= 1, std::to_string(jumped) + " jumped on the way up");
        check(friends <= again && apart <= 1, std::to_string(friends) + " friends' figures stayed down, " + std::to_string(apart) + " differ from the rider's own");
    }
    // Whatever the frame rate does, even frames in no time at all, every bone stays a real place and a real turn.
    // Its ends come out of the scarf round the neck, also for somebody who waits on a slope and whose way isn't square to it.
    for (const bool goofy : {false, true}) for (const bool held : {false, true}) for (const double slope : {0.0, 0.1, 0.25}) {
        rider::Animator rider(goofy);
        board::State s;
        s.up = board::Vec3{slope, 0, 1} * (1 / std::hypot(slope, 1.0));
        s.heading = {1, 0, 0};
        rider.panel.on = held;
        for (int i = 0; i < 30; ++i) rider.update(s, board::Input{}, board::Tuning{}, 1.0 / 60, false, nullptr);
        const auto& chest = rider.pose[rider::Spine3];
        const double off = length(rider.pose[rider::ScarfA1].pos - chest.pos - chest.turn * (rider::bones[rider::ScarfA1].rest - rider::bones[rider::Spine3].rest));
        check(off < 0.005, "the ends of the scarf hang from the neck on a slope of " + std::to_string(slope) + ": " + std::to_string(off) + " m off");
    }

    // Upside down in a flip it stays as long as it is: no floor may push it down past the rider.
    {
        const board::Course course(board::CourseId::BunnyHill);
        board::BoardSim sim;
        rider::Animator rider;
        double most = 0;
        for (int i = 0; i < 180; ++i) {
            const double a = 2 * 3.14159265 * i / 120.0, x = 60 + 10 * i / 120.0;
            sim.s.airborne = i > 30;
            const double turn = sim.s.airborne ? a : 0;
            sim.s.pos = {x, 0, course.height(x, 0) + (sim.s.airborne ? 4 : 0)};
            sim.s.vel = {10, 0, 0};
            sim.s.heading = {std::cos(turn), 0, std::sin(turn)};
            sim.s.up = {-std::sin(turn), 0, std::cos(turn)};
            rider.update(sim.s, {}, sim.tune, 1 / 120.0, false, &course);
            if (i > 40) most = std::max(most, length(rider.pose[rider::ScarfA5].pos - rider.pose[rider::ScarfA1].pos));
        }
        check(most < 0.9, "the scarf keeps its length in a flip: " + std::to_string(most) + " m");
    }

    // The wind of the ride: the scarf hangs when slow, stands back and flutters harder the faster it goes, on any machine.
    for (double fps : {30.0, 60.0, 144.0}) {
        double lastDrop = 1e9, lastFlutter = 0, jump = 0, close = 1e9;
        bool trails = true, flutters = true;
        for (double speed : {1.0, 4.0, 8.0, 15.0, 22.0}) {
            rider::Animator rider;
            board::State s;
            s.vel = {speed, 0, 0};
            s.load = 9.81;
            double drop = 0, flutter = 0;
            int n = 0;
            board::Vec3 tip;
            for (int i = 0; i < 14 * fps; ++i) {
                s.pos.x += speed / fps;
                rider.update(s, {}, board::Tuning{}, 1 / fps);
                const board::Vec3 end = rider.pose[rider::ScarfA5].pos, spine = rider.pose[rider::Spine2].pos;
                if (i > 3 * fps) {
                    drop += rider.pose[rider::ScarfA1].pos.z - end.z;
                    flutter += board::length(end - tip) * fps;
                    jump = std::max(jump, board::length(end - tip) * fps);
                    close = std::min(close, board::length(end - spine));
                    ++n;
                }
                tip = end;
            }
            trails = trails && drop / n < lastDrop + 0.03;
            flutters = flutters && flutter / n > lastFlutter;
            lastDrop = drop / n;
            lastFlutter = flutter / n;
        }
        const std::string at = " at " + std::to_string(int(fps)) + " frames a second";
        check(trails && lastDrop < 0.1, "the scarf trails higher with speed" + at + ", " + std::to_string(lastDrop) + " m low flat out");
        check(flutters && lastFlutter > 1.5, "the scarf flutters more with speed" + at + ", " + std::to_string(lastFlutter) + " m/s flat out");
        check(jump < 12 && close > 0.12, "the scarf neither jumps nor goes through the back" + at + ", " + std::to_string(jump) + " m/s, " + std::to_string(close) + " m");
    }

    // Bumpy ground is the hard part: the snow under the board there keeps tipping while the hands walk round.
    for (board::CourseId id : {board::CourseId::BoarderCross, board::CourseId::TreeRun}) {
        const board::Course course(id);
        int broken = 0, up = 0, falls = 0;
        for (int k = 0; k < 40; ++k) {
            const board::Ground start = course.sample(40 + 5 * k, k % 3 - 1);
            board::BoardSim sim;
            sim.reset(start.point, board::onPlane({1, k % 2 ? 0.5 : -0.5, 0}, start.normal), 3 + k % 12);
            Animator rider(k % 2);
            bool sound = true;
            int down = -1;
            for (int i = 0; i < 3000 && (down < 0 || sim.s.fall != board::Fall::None); ++i) {
                const double step = i % 7 == 3 ? 0 : i % 11 == 5 ? 0.05 : i % 5 == 0 ? 0.002 : dt;
                for (double left = step; left > 1e-9; left -= 1.0 / 120)
                    sim.step(down < 0 ? board::Input{k % 3 - 1.0, k % 2 * 0.9, 0.9 - k % 2 * 0.9} : board::Input{}, course.sample(sim.s.pos.x, sim.s.pos.y), course, std::min(left, 1.0 / 120));
                if (sim.s.fall != board::Fall::None && down < 0) down = i;
                if (down >= 0 && i == down + 1 + 20 * (k % 8)) sim.s.rising = true;
                rider.update(sim.s, {}, sim.tune, step, false, &course);
                rider.holdBack(sim.s, step);
                for (const BonePose& b : rider.pose) sound = sound && length(b.pos) < 20 && std::fabs(std::sqrt(b.turn.x * b.turn.x + b.turn.y * b.turn.y + b.turn.z * b.turn.z + b.turn.w * b.turn.w) - 1) < 1e-4;
            }
            broken += !sound;
            falls += down >= 0;
            up += down >= 0 && sim.s.fall == board::Fall::None;
        }
        check(broken == 0 && falls > 25 && up == falls, std::to_string(broken) + " of " + std::to_string(falls) + " falls with uneven frames broke the body, and " + std::to_string(up) + " got up");
    }
    // The hands get between the rider and the snow: a slow fall onto the toes meets it with them first.
    {
        const board::Course course(board::CourseId::BunnyHill);
        board::BoardSim sim;
        const board::Ground start = course.sample(0, 0);
        sim.reset(start.point, board::onPlane({1, 0, 0}, start.normal), 4);
        Animator rider;
        for (int i = 0; i < 40; ++i) rider.update(sim.s, {}, sim.tune, dt, false, &course);
        sim.s.fall = board::Fall::WashedOut;
        sim.s.lean = 0.6;
        double hands = 9;
        for (int i = 0; i < 90 && !rider.ragdoll().touched; ++i) {
            for (int k = 0; k < 2; ++k) sim.step({}, course.sample(sim.s.pos.x, sim.s.pos.y), course, dt / 2);
            rider.update(sim.s, {}, sim.tune, dt, false, &course);
            hands = std::min({hands, rider.pose[HandL].pos.z, rider.pose[HandR].pos.z});
        }
        check(hands < 0.12, "a hand does not meet the snow before the body: " + std::to_string(hands));  // and caught on them, the body may not touch it at all
    }
    // At walking pace a fall is caught: hands and knees forward, seat and hands back, with the head off the snow.
    // At speed it is a tumble with both hands behind the head and the elbows in front.
    for (bool goofy : {false, true}) for (int side : {-1, 1}) for (double pace : {1.0, 15.0}) {
        const board::Course course(board::CourseId::BunnyHill);
        const board::Ground start = course.sample(70, course.trackCentre(70));
        const bool slow = pace < 5, toes = side * (goofy ? -1 : 1) > 0;
        const std::string where = std::string(slow ? "slow" : "fast") + " fall over the " + (toes ? "toes" : "heels") + (goofy ? ", goofy" : "");
        board::BoardSim ride;
        ride.reset(start.point, board::onPlane({0.95, 0.3, 0}, start.normal), pace);
        Animator rider(goofy);
        board::Input push;
        push.lean = 0.9 * side;
        double falling = 0, headLow = 9, handLow = 9, shielded = 0, together = 0;
        for (int i = 0; i < 60 * 10 && falling < 2.5; ++i) {
            for (int k = 0; k < 2; ++k) ride.step(push, course.sample(ride.s.pos.x, ride.s.pos.y), course, dt / 2);
            rider.update(ride.s, push, ride.tune, dt, false, &course);
            if (ride.s.fall != board::Fall::None) {
                falling += dt;
                const Vec3 right = cross(ride.s.up, ride.s.heading);
                const auto above = [&](Bone b) {
                    const Vec3 p = rider.pose[b].pos, at = ride.s.pos + ride.s.heading * p.x + right * p.y + ride.s.up * p.z;
                    const board::Ground under = course.sample(at.x, at.y);
                    return dot(at - under.point, under.normal);
                };
                headLow = std::min(headLow, above(Head));
                handLow = std::min({handLow, above(HandL), above(HandR)});
                if (falling > 0.35 && falling < 0.9) {
                    const Quat chest = rider.pose[Spine3].turn;
                    const auto from = [&](Bone b) { return chest.inverse() * (rider.pose[b].pos - rider.pose[Head].pos); };
                    together += 1;
                    shielded += from(HandL).y < 0 && from(HandR).y < 0 && length(from(HandL)) < 0.32 && length(from(HandR)) < 0.32 && from(LowerArmL).y > 0 && from(LowerArmR).y > 0;
                }
            }
            rider.holdBack(ride.s, dt);
        }
        check(falling > 2, where + ": never fell");
        if (slow) check(headLow > 0.25 && handLow < 0.12, where + ": the head came down to " + std::to_string(headLow) + " m and the hands to " + std::to_string(handLow));
        else check(shielded > 0.6 * together, where + ": the head was covered for only " + std::to_string(shielded / together));
        std::printf("  %s: head %.2f m, hands %.2f m, covered %.2f\n", where.c_str(), headLow, handLow, shielded / std::max(1.0, together));
    }
    // Beside a tree the body ends up next to the trunk, not in it, the ride stays with it, and then it lies still.
    {
        const board::Course course(board::CourseId::TreeRun);
        int falls = 0, inside = 0, creeping = 0, raised = 0, twitching = 0, standing = 0;
        double strayed = 0;
        for (const board::Feature& f : course.features) {
            if (f.kind != board::Feature::Trunk || f.x0 < 40 || falls >= 60) continue;
            const int kind = 1 + (falls + falls / 5) % 4;  // every kind on every side
            const double x = (f.x0 + f.x1) / 2, y = (f.y0 + f.y1) / 2, speed = 4 + falls * 7 % 9;
            board::BoardSim sim;
            const board::Ground start = course.sample(x - 1.5 - speed / 4, y - 0.7 + 0.35 * (falls % 5));
            bool taken = false;  // another tree stands where the rider would begin
            course.trunksNear(start.point.x, start.point.y, 1.5, [&](double tx, double ty, double half) { taken = taken || std::hypot(start.point.x - tx, start.point.y - ty) < half + 0.5; });
            if (taken) continue;
            sim.reset(start.point, board::onPlane({1, 0, 0}, start.normal), speed);
            Animator rider(falls % 2);
            for (int i = 0; i < 4; ++i) rider.update(sim.s, {}, sim.tune, dt, false, &course);
            sim.s.fall = board::Fall(kind);
            sim.s.lean = falls % 4 < 2 ? 0.8 : -0.8;
            ++falls;
            Vec3 lay;
            double fastest = 0;
            for (int i = 0; i < 600; ++i) {
                for (int k = 0; k < 2; ++k) sim.step({}, course.sample(sim.s.pos.x, sim.s.pos.y), course, dt / 2);
                rider.update(sim.s, {}, sim.tune, dt, false, &course);
                rider.holdBack(sim.s, dt);
                if (rider.ragdoll().awake) strayed = std::max(strayed, length(rider.ragdoll().middle() - sim.s.pos));
                if (i == 420) lay = rider.ragdoll().middle();
                if (i == 180) standing += rider.pose[Pelvis].pos.z > 0.6;
                if (i > 480) for (int part : {Ragdoll::Deck, Ragdoll::Hips, Ragdoll::ShinL, Ragdoll::ShinR}) fastest = std::max(fastest, length(rider.ragdoll().speedOf(part)));
            }
            creeping += length(rider.ragdoll().middle() - lay) > 0.1;
            double low = 9;  // the board's lowest corner
            for (const Vec3& tip : {Vec3{0.77, 0, 0.09}, Vec3{-0.77, 0, 0.09}, Vec3{0.59, 0.145, 0}, Vec3{0.59, -0.145, 0}, Vec3{-0.59, 0.145, 0}, Vec3{-0.59, -0.145, 0}}) {
                const Vec3 at = rider.ragdoll().at(Ragdoll::Deck, tip);
                low = std::min(low, at.z - course.hill(at.x, at.y));
            }
            raised += low > 0.15;
            twitching += fastest > 0.3;
            bool in = false;
            for (Bone b : {Pelvis, Spine3, Head}) {
                const Vec3& p = rider.pose[b].pos;
                const Vec3 at = sim.s.pos + sim.s.heading * p.x + cross(sim.s.up, sim.s.heading) * p.y + sim.s.up * p.z;
                course.trunksNear(at.x, at.y, 1, [&](double tx, double ty, double half) { in = in || std::hypot(at.x - tx, at.y - ty) < half; });
            }
            inside += in;
        }
        check(falls == 60 && inside == 0, std::to_string(inside) + " bodies came to rest inside a trunk");
        check(raised <= 1, std::to_string(raised) + " bodies came to rest with the board in the air");
        check(standing <= 2,  // one or two may stay propped up between a trunk and the cut edge of the packed line; which is chance, a start 0.02 m/s faster changes it
              std::to_string(standing) + " bodies were still on their feet after 3 s");
        check(twitching <= 1, std::to_string(twitching) + " bodies were still twitching after 8 s");
        check(creeping <= 2, std::to_string(creeping) + " bodies were still creeping after 7 s");
        check(strayed < 6.5, "the ride left the body behind by " + std::to_string(strayed) + " m");
    }
    std::printf(failures ? "%d pose checks failed\n" : "All pose checks passed\n", failures);
    return failures != 0;
}
