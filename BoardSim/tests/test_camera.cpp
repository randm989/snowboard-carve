// Watches scripted rides through every camera and checks what a player would see: no snow or trees
// in the way, the way ahead in view, no swinging about. `test_camera report` also prints a table.
#include "../core/RideCamera.h"
#include "../core/RiderPose.h"
#include "../core/TrailRider.h"
#include "Pilot.h"
#include "some_levels.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <thread>
using namespace board;

static const double DT = 1.0 / 120;
static int failures = 0;
static void check(bool ok, const std::string& what) { if (!ok) { std::printf("FAIL %s\n", what.c_str()); ++failures; } }

struct Take { std::vector<State> states; };  // a ride, 120 a second
static Take film(const Course& c, const Vec3& at, const Vec3& way, double speed, double seconds, const std::function<Input(const State&)>& hands, double after = 0) {
    BoardSim b;
    const Ground g = c.sample(at.x, at.y);
    b.reset(g.point, onPlane(way, g.normal), speed);
    Take t;
    double down = 0;
    for (double s = 0; s < seconds && b.s.pos.x < c.length && down <= after; s += DT) {
        t.states.push_back(b.s);
        b.step(hands(b.s), c.sample(b.s.pos.x, b.s.pos.y), c, DT);
        if (b.s.fall != Fall::None) down += DT;
    }
    return t;
}

// Where a spot is in a 16:9 picture: -1 to 1 across and up, or far outside when behind.
struct Shown { double x, y; };
static Shown inPicture(const RideCamera& c, const Vec3& p) {
    const Vec3 f = (c.target - c.eye) * (1 / length(c.target - c.eye));
    Vec3 r = cross({0, 0, 1}, f);
    r = r * (1 / length(r));
    const Vec3 u = cross(f, r), d = p - c.eye;
    const double z = dot(d, f), k = std::tan(c.fov / 2 / 57.29578);
    if (z < 0.1) return {9, 9};
    return {dot(d, r) / z / k / (16.0 / 9), dot(d, u) / z / k};
}
// Straight across the woods, off every line, bending only round the trunks.
static Take cross(const Course& c, double x, double y, double way) {
    const Mountain& m = *c.mountain;
    Take t;
    State s;
    double at = way;
    for (int i = 0; i < 45 * 120; ++i) {
        double best = -1e9, to = way;
        for (int k = -8; k <= 8; ++k) {
            const double a = way + k * 0.1;
            double room = 1.2;
            for (double d = 1; d < 12; d += 0.5) {
                const double px = x + std::cos(a) * d, py = y + std::sin(a) * d;
                for (const Tree& tree : m.treesIn(Mountain::treeSquare(px), Mountain::treeSquare(py))) room = std::min(room, std::hypot(tree.x - px, tree.y - py) + d * 0.04);
            }
            const double worth = room * 3 - std::fabs(a - way) * 0.5 - std::fabs(a - at) * 0.5;
            if (worth > best) { best = worth; to = a; }
        }
        at += std::max(-1.5 * DT, std::min(1.5 * DT, to - at));
        const double v = 8, z = c.hill(x, y), nx = x + std::cos(at) * v * DT, ny = y + std::sin(at) * v * DT;
        if (nx < 60 || nx > Mountain::length - 60 || std::fabs(ny) > Mountain::halfWidth - 60) break;
        s.pos = {x, y, z};
        s.vel = {std::cos(at) * v, std::sin(at) * v, (c.hill(nx, ny) - z) / DT};
        s.heading = s.vel * (1 / length(s.vel));
        t.states.push_back(s);
        x = nx;
        y = ny;
    }
    return t;
}
static bool clearOfSnow(const Course& c, const Vec3& from, const Vec3& to) {
    for (int i = 1; i < 30; ++i) { const Vec3 p = from + (to - from) * (i / 30.0); if (c.hill(p.x, p.y) > p.z) return false; }
    return true;
}

struct Seen {
    double n = 0, tight = 0, tree = 0, inTree = 0, lowest = 9, board = 0, one = 0, two = 0, jolt = 0, swaps = 0, longest = 0, ran = 0, ahead = 0, behind = 0, casts = 0, foot = 0, head = 0, chest = 0, covered = 0, gone = 0, goneFor = 0, goneLongest = 0, thins = 0, way = 0, bodied = 0;
    std::vector<double> sides;
    std::vector<double> rates;
    double rate(double share) { if (rates.empty()) return 0; std::sort(rates.begin(), rates.end()); return rates[size_t(share * double(rates.size() - 1))]; }
};
// How much of the picture is snow still to come, and how much is behind the board.
static void cast(const RideCamera& cam, const Course& c, const State& s, Seen& out) {
    const Vec3 f = (cam.target - cam.eye) * (1 / length(cam.target - cam.eye));
    Vec3 r = cross({0, 0, 1}, f);
    r = r * (1 / length(r));
    const Vec3 u = cross(f, r);
    const double k = std::tan(cam.fov / 2 / 57.29578), v = std::max(0.1, std::hypot(s.vel.x, s.vel.y));
    for (int i = 0; i < 18; ++i) for (int j = 0; j < 7; ++j) {
        const Vec3 d = f + r * ((j - 3) / 3.5 * k * 16 / 9) + u * ((i - 8.5) / 9 * k);
        out.casts += 1;
        for (double t = 1; t < 90; t *= 1.06) {
            const Vec3 p = cam.eye + d * t;
            if (c.hill(p.x, p.y) < p.z) continue;
            ((p.x - s.pos.x) * s.vel.x + (p.y - s.pos.y) * s.vel.y > 0 && v > 0.2 ? out.ahead : out.behind) += 1;
            break;
        }
    }
}
static void watch(const Course& c, const Take& t, int style, Seen& out, int every = 2) {
    if (t.states.empty()) return;
    RideCamera cam;
    cam.style = style;
    cam.restart(t.states[0], t.states[0].heading, c);
    const auto stands = [&] { return cam.raised * (1 - cam.closed) - cam.closed; };  // -1 down among the trees, 0 in the open, 1 up over the ground ahead
    double yaw = 0, was = 0, turn = stands();
    double thin[RideCamera::thinMost] = {};
    int way = 0;
    double z1 = cam.eye.z, z2 = z1;
    for (size_t i = size_t(every); i < t.states.size(); i += size_t(every)) {
        const State& s = t.states[i];
        cam.update(s, s.pos, {}, c, every * DT);
        const Vec3 d = cam.target - cam.eye;
        was = yaw;
        yaw = std::atan2(d.y, d.x);
        if (i > size_t(every)) out.rates.push_back(std::fabs(std::remainder(yaw - was, 6.2831853)) / (every * DT) * 57.29578);
        if (i > size_t(every) * 2) { const double a = (cam.eye.z - 2 * z1 + z2) / (every * DT * every * DT); out.jolt += a * a; }
        z2 = z1;
        z1 = cam.eye.z;
        out.n += 1;
        out.tight += stands();
        out.lowest = std::min(out.lowest, cam.eye.z - c.hill(cam.eye.x, cam.eye.y));
        const Vec3 chest = s.pos + Vec3{0, 0, 0.8};
        const bool hid = cam.blocked(cam.eye, chest, c) > 0.45;
        out.ran = hid ? out.ran + every * DT : 0;
        out.longest = std::max(out.longest, out.ran);
        out.tree += hid;
        const double covered = cam.covered(s.pos, c);
        out.covered += covered;
        out.gone += covered > 0.7;
        out.goneFor = covered > 0.7 ? out.goneFor + every * DT : 0;
        for (int k = 0; k < RideCamera::thinMost; ++k) {
            out.thins += cam.thinned[k].share > 0.5 && thin[k] <= 0.5;
            thin[k] = cam.thinned[k].share;
        }
        out.goneLongest = std::max(out.goneLongest, out.goneFor);
        out.inTree += cam.blocked(cam.eye, cam.eye + Vec3{0.01, 0, 0}, c) > 0.35;
        const auto see = [&](const Vec3& p) { const Shown q = inPicture(cam, p); return std::fabs(q.x) < 0.95 && std::fabs(q.y) < 0.95 && clearOfSnow(c, cam.eye, p); };
        out.board += see(s.pos + Vec3{0, 0, 0.12});
        if (i + 120 < t.states.size()) out.one += see(t.states[i + 120].pos + Vec3{0, 0, 0.12}); else out.one += 1;
        if (i + 240 < t.states.size()) out.two += see(t.states[i + 240].pos + Vec3{0, 0, 0.12}); else out.two += 1;
        const Shown board = inPicture(cam, s.pos), chestAt = inPicture(cam, chest);
        if (cam.closed > 0.7) for (size_t on = 80; on <= 300 && i + on < t.states.size(); on += 20) {  // among trees: how much of the way ahead the rider stands in front of
            const Shown q = inPicture(cam, t.states[i + on].pos), low = inPicture(cam, s.pos), top = inPicture(cam, s.pos + Vec3{0, 0, 1.65});
            const double wide = 0.28 / (std::tan(cam.fov / 2 / 57.29578) * 16 / 9 * std::max(1.0, length(s.pos - cam.eye)));
            out.way += 1;
            out.bodied += std::fabs(q.x - low.x - (top.x - low.x) * (q.y - low.y) / std::max(1e-3, top.y - low.y)) < wide && q.y > low.y && q.y < top.y;
        }
        out.foot += board.y;
        out.chest += chestAt.y;
        out.head += inPicture(cam, s.pos + Vec3{0, 0, 1.6}).y;
        out.sides.push_back(std::fabs(chestAt.x));
        if (i % 60 < size_t(every)) cast(cam, c, s, out);
        // Turned round by more than a third of the way from one view to the next.
        if (way >= 0 && stands() < turn - 0.33) { out.swaps += way > 0; way = -1; turn = stands(); }
        else if (way <= 0 && stands() > turn + 0.33) { out.swaps += way < 0; way = 1; turn = stands(); }
        else if (way > 0) turn = std::max(turn, stands());
        else if (way < 0) turn = std::min(turn, stands());
    }
}

int main(int argc, char** argv) {
    const bool report = argc > 1 && !std::strcmp(argv[1], "report");
    const char* only = argc > 1 && !report ? argv[1] : nullptr;  // the key of one level
    {
        std::ifstream f("BoardSim/data/mountain.bin", std::ios::binary);
        const std::vector<char> data((std::istreambuf_iterator<char>(f)), {});
        check(theMountain().load(reinterpret_cast<const uint8_t*>(data.data()), data.size()), "the mountain did not load; run this from the repository root");
    }
    struct Reel { std::string name; const Course* course; std::vector<Take> takes; };
    std::vector<Reel> reels;
    std::vector<std::unique_ptr<Course>> courses;
    for (const Level& l : someLevels()) {
        if (only && std::strcmp(only, l.key)) continue;
        if (l.id == CourseId::Impossible || l.id == CourseId::Blasting) continue;  // see test_paths.cpp and test_blasts.cpp
        courses.push_back(std::make_unique<Course>(l.id));
        const Course& c = *courses.back();
        if (c.mountain) {
            const Mountain& m = *c.mountain;
            Reel groomed{"mountain, groomed", &c, {}}, trees{"mountain, tree lines", &c, {}};
            for (const Trail& t : m.trails) {
                TrailRider r;
                r.start(t, 5);
                const Trail::Point a = t.points[5], b = t.points[11];
                const Tuning tune;
                (t.groomed ? groomed : trees).takes.push_back(film(c, {a.x, a.y, 0}, {b.x - a.x, b.y - a.y, 0}, 5, 45, [&](const State& s) { return r.finished() ? Input{} : r.ride(s, tune, DT); }));
            }
            reels.push_back(groomed);
            reels.push_back(trees);
            Reel woods{"mountain, thick woods", &c, {}};
            for (int i = 0; i < 24; ++i) woods.takes.push_back(cross(c, 300 + 95.0 * i, (i * 7 % 24 - 12) * 150, (i % 5 - 2) * 0.35));
            reels.push_back(woods);
            continue;
        }
        Reel reel{l.key, &c, {}};
        for (unsigned seed = 1; seed <= (!std::strcmp(l.key, "big-park") || !std::strcmp(l.key, "goat-path") ? 12u : !std::strcmp(l.key, "big-park-two") || !std::strcmp(l.key, "knuckles") ? 8u : 4u); ++seed) {  // their jumps differ too much between rides for four to say anything
            Pilot p(c, seed % 2 && l.id != CourseId::LostLine ? skills::intermediate : skills::expert, seed);
            reel.takes.push_back(film(c, {0, c.startY, 0}, {1, 0, 0}, 2, l.id == CourseId::LostLine ? 85 : 120, [&](const State& s) { return p(s, DT); }));
        }
        if (report) for (const Take& t : reel.takes) std::printf("%s: %.0f s, to %.0f of %.0f m\n", l.key, double(t.states.size()) * DT, t.states.back().pos.x, c.length);
        reels.push_back(std::move(reel));
    }

    if (report) std::printf("%-21s %-20s stand  swaps/min  treeInWay%% longest inTree%%  lowest  board%%  1s%%  2s%%  turn p50 p99 deg/s  shake  ahead%% behind%%  board  chest  head  aside p95\n", "", "");
    constexpr size_t styles = RideCamera::StyleCount;
    std::vector<Seen> seen(reels.size() * styles);
    std::atomic<size_t> next{0};
    std::vector<std::thread> hands;
    for (int i = 0; i < 4; ++i) hands.emplace_back([&] {
        for (size_t n; (n = next++) < seen.size();) for (const Take& t : reels[n / styles].takes) watch(*reels[n / styles].course, t, int(n % styles), seen[n]);
    });
    for (std::thread& h : hands) h.join();
    for (const Reel& r : reels) {
        const Rating sign = levelOf(r.course->id).rating;
        const bool steep = sign == Rating::Black || sign == Rating::DoubleBlack;  // there the snow drops out of sight in front of any camera, and this rider soon falls
        for (int style = 0; style < RideCamera::StyleCount; ++style) {
            Seen& v = seen[size_t(&r - reels.data()) * styles + size_t(style)];
            const double all = 100 / v.n;
            if (report) std::printf("%-21s %-20s %4.2f %8.1f %10.1f %8.2f %7.1f %8.2f %6.0f %5.0f %4.0f %8.0f %4.0f %10.1f %7.0f %6.0f %8.2f %6.2f %6.2f %6.2f\n", style ? "" : r.name.c_str(), RideCamera::nameOf(style), v.tight / v.n, v.swaps / (v.n / 3600),
                                    v.tree * all, v.longest, v.inTree * all, v.lowest, v.board * all, v.one * all, v.two * all, v.rate(0.5), v.rate(0.99), std::sqrt(v.jolt / v.n), 100 * v.ahead / v.casts, 100 * v.behind / v.casts, v.foot / v.n, v.chest / v.n, v.head / v.n, (std::sort(v.sides.begin(), v.sides.end()), v.sides[size_t(0.95 * double(v.sides.size() - 1))]));
            // Every mogul hides the far side of itself (most on Knuckles, where they are chest high), a spine hides the gully behind it, and so do the bends of a narrow run, so there the snow ahead shows less from any camera. The powder that stands beside a tree line hides some of it too, and so do the mounds on a groomed run and the steeper farms.
            // In the crossed park it is 2.80 to 2.96 between the views, a percent less since riders lean by the screen in the air.
            // The tall lips of a narrow run hide the snow behind them until the rider is up there.
            // In its jumps the eye is low and has the rider in front of the sky, which is worth a little less snow ahead: 2.66 to 3.03.
            if (style < RideCamera::Middle) check(v.ahead > (r.course->id == CourseId::Knuckles ? 1.5 : steep ? 1.7 : r.name == "mountain, tree lines" ? 2.35 : r.name == "mountain, groomed" ? 2.6 : r.course->id == CourseId::LostLine || r.course->id == CourseId::TopToBottom || r.course->id == CourseId::HighWire || r.course->id == CourseId::Ricochet || r.course->id == CourseId::BoarderCross ? 2.8 : r.course->id == CourseId::BigParkTwo ? 2.6 : 3) * v.behind, r.name + ", " + RideCamera::nameOf(style) + ": too much snow already ridden");
            if (style == RideCamera::Steady) continue;
            const std::string who = r.name + ", " + RideCamera::nameOf(style) + ": ";
            check(v.lowest > 0.45, who + "went into the snow");
            check(v.board * all > 97, who + "lost sight of the board");
            // In both parks, the boarder cross and over the frozen river it goes up to see each landing over what is before it, and on Ricochet for its many lips, as on Easy Street for its waves and the way underground, and on Groundswell to see over the next wave.
            // On The Fold it goes up for the five gaps, which makes 2.8 to 3.6 now that riders sweep across it, and on Lopsided 2.4 to 2.6.
            // On The Goat Path the riders fall early, so there are 66 s to count in and one change more is 0.9 a minute.
            check(v.swaps / (v.n / 3600) < (r.name == "park" || r.name == "big-park" || r.name == "big-park-two" || r.name == "park-avenue" || r.name == "boarder-cross" || r.name == "frozen-river" || r.name == "ricochet" || r.name == "easy-street" || r.name == "groundswell" ? 5 : r.name == "goat-path" ? 7.5 : steep ? 7 : r.name == "top-to-bottom" ? 3 : r.name == "folding" ? 3.7 : r.name == "lopsided" ? 2.7 : 2.5), who + "keeps going up and down");
        }
    }

    // The same ride looks the same at any frame rate.
    for (const Reel& r : reels) {
        // Of a ride that ends early the first seconds are too much of it, so the longest one is taken.
        const std::vector<State>& s = std::max_element(r.takes.begin(), r.takes.end(), [](const Take& one, const Take& two) { return one.states.size() < two.states.size(); })->states;
        RideCamera a, b;
        a.restart(s[0], s[0].heading, *r.course);
        b.restart(s[0], s[0].heading, *r.course);
        // One may come down from the raised view some seconds before the other, where the way ahead is only just hidden. Both glide, so only the time differs.
        // And straight at a trunk either side is as good to step round it, so for a moment they may stand on different ones.
        double apart = 0, late = 0, astride = 0;
        for (size_t i = 4; i < s.size(); i += 4) {
            for (size_t k = i - 3; k <= i; ++k) a.update(s[k], s[k].pos, {}, *r.course, DT);
            b.update(s[i], s[i].pos, {}, *r.course, 4 * DT);
            if (std::fabs(a.raised - b.raised) > 0.1) late += 4 * DT;
            else { apart = std::max(apart, length(a.eye - b.eye)); astride += length(a.eye - b.eye) > 0.8 ? 4 * DT : 0; }
        }
        if (report) std::printf("%s: 30 against 120 frames a second, eyes at most %.2f m apart\n", r.name.c_str(), apart);
        check(astride < 1 && late < 0.25 * double(s.size()) * DT, r.name + ": depends on the frame rate");
    }

    for (const Reel& r : reels) for (int style = 0; style < RideCamera::StyleCount; ++style) {
        const Seen& v = seen[size_t(&r - reels.data()) * styles + size_t(style)];
        if (report && v.covered > 0) std::printf("%-21s %-20s rider hidden by trees: %.2f%% on average, all of them %.2f%% of the time, %.2f s at most, a tree thinned %.1f times a minute\n", r.name.c_str(), RideCamera::nameOf(style), 100 * v.covered / v.n, 100 * v.gone / v.n, v.goneLongest, v.thins / (v.n / 3600));
        if (report && v.way > 0) std::printf("%-21s %-20s among trees the rider stands in front of %.0f%% of the way ahead\n", r.name.c_str(), RideCamera::nameOf(style), 100 * v.bodied / v.way);
        check(style == RideCamera::Steady || (v.gone < 0.025 * v.n && v.goneLongest < 1.5), r.name + ", " + RideCamera::nameOf(style) + ": trees hide the rider");
    }
    if (only) { if (!failures) std::printf("camera: all good\n"); return failures > 0; }  // the rest is about other levels

    // Among trees it looks past the side the chest faces: to the right of a regular rider, to the left of a goofy one, the
    // other way when they ride switch, and it goes across without a jolt.
    {
        const Course woods(CourseId::TreeRun);
        for (bool goofy : {false, true}) {
            Pilot p(woods, skills::expert, 2);
            const Take t = film(woods, {0, woods.startY, 0}, {1, 0, 0}, 2, 40, [&](const State& s) { return p(s, DT); });
            RideCamera cam;
            cam.goofy = goofy;
            cam.restart(t.states[0], t.states[0].heading, woods);
            const double chest = goofy ? -1 : 1;
            double before = 0, after = 0, was = 0, fastest = 0;
            int turned = 0, n = 0, m = 0;
            for (State s : t.states) {
                if (s.fall != Fall::None || s.pos.x > 300) break;
                const bool across = s.pos.x > 180;  // from here on tail first
                if (across) { s.travel = -1; ++turned; }
                cam.update(s, s.pos, {}, woods, DT);
                const double x = inPicture(cam, s.pos + Vec3{0, 0, 0.8}).x;
                if (s.pos.x > 100 && !across) before += x, ++n;
                if (turned > 240) after += x, ++m;
                if (s.pos.x > 100) fastest = std::max(fastest, std::fabs(x - was) / DT);
                was = x;
            }
            if (report) std::printf("%s: the rider stands at %.2f of the picture, at %.2f riding switch, moving by %.2f a second at most\n", goofy ? "goofy" : "regular", before / std::max(1, n), after / std::max(1, m), fastest);
            check(n > 100 && before / n * chest < -0.12, "the view does not look past the rider's chest");
            check(m > 100 && after / m * chest > 0.12, "it stays on the wrong side of a rider who goes switch");
            check(fastest < 1.2, "it jumps from side to side");
        }
    }

    // A rider who hits a tree must still be in sight, and the edge that threw them.
    {
        const Course c(CourseId::HighWire);
        int hits = 0, hidden = 0;
        for (const Feature& f : c.features) {
            if (f.kind != Feature::Trunk || std::fabs(f.y0 - c.trackCentre(f.x0)) > 35) continue;
            if (++hits > 60) break;
            const Take t = film(c, {f.x0 - 7, f.y0 + 0.06 + 0.12 * (hits % 5), 0}, {1, 0, 0}, 8, 6, [](const State&) { return Input{}; }, 3);
            RideCamera cam;
            rider::Animator body;
            body.reset();
            cam.restart(t.states[0], t.states[0].heading, c);
            Vec3 lies;
            for (const State& s : t.states) {
                body.update(s, {}, Tuning{}, DT, false, &c);
                const Vec3 h = body.pose[rider::Pelvis].pos;
                lies = s.heading * h.x + cross(s.up, s.heading) * h.y + s.up * h.z;
                cam.update(s, s.pos, lies, c, DT);
            }
            const Vec3 at = t.states.back().pos + lies;
            hidden += t.states.back().fall != Fall::None && cam.blocked(cam.eye, cam.eye + (at - cam.eye) * (1 / 0.84), c) > 0.4;
        }
        if (report) std::printf("after hitting a tree: %d of %d bodies hidden by one\n", hidden, hits);
        check(hits > 10 && hidden * 10 <= hits, "trees hide fallen riders");
    }

    // Starting again leaves nothing of the last ride behind, and time standing still moves nothing.
    {
        const Reel& r = reels[0];
        const std::vector<State>& s = r.takes[0].states;
        RideCamera used, fresh;
        used.restart(s[0], s[0].heading, *r.course);
        for (const State& now : s) used.update(now, now.pos, {}, *r.course, DT);
        used.restart(s[0], s[0].heading, *r.course);
        fresh.restart(s[0], s[0].heading, *r.course);
        check(length(used.eye - fresh.eye) < 1e-9 && length(used.target - fresh.target) < 1e-9, "a restart remembers the last ride");
        const Vec3 eye = fresh.eye;
        for (int i = 0; i < 100; ++i) fresh.update(s[0], s[0].pos, {}, *r.course, 0);
        check(length(fresh.eye - eye) < 1e-9, "the view moves while the ride is held");
    }
    // The whole board shows in a jump, also turned across, once the view has had a moment to follow.
    {
        const Course park(CourseId::BigPark);
        for (int style = 0; style < RideCamera::StyleCount; ++style) for (double lip : {67.0, 187.0, 357.0}) for (double speed : {12.0, 18.0}) for (double twist : {0.0, 1.0}) {
            const Take t = film(park, {lip - 30, 8, 0}, {1, 0, 0}, speed, 3, [&](const State& s) { Input in; if (s.airborne && s.pos.x > lip) in.twist = twist; return in; });
            RideCamera cam;
            cam.style = style;
            cam.restart(t.states[0], {1, 0, 0}, park);
            int aloft = 0, cut = 0;
            double lowest = 9;
            for (const State& s : t.states) {
                cam.update(s, s.pos, {}, park, DT);
                if (s.fall != Fall::None || !s.airborne || s.pos.x < lip || s.airTime < 0.25) continue;
                double low = 9;
                for (double end : {-0.8, 0.8}) low = std::min(low, inPicture(cam, s.pos + s.heading * end).y);
                lowest = std::min(lowest, low);
                ++aloft;
                cut += low < (lip == 187 && speed < 15 ? -1.04 : -0.99);  // slower than people get there, the tip of the board may touch the edge
            }
            const std::string who = std::string("a jump, ") + RideCamera::nameOf(style) + ", lip " + std::to_string(int(lip)) + ", " + std::to_string(int(speed)) + " m/s: ";
            if (report) std::printf("%sboard at %.2f at the lowest\n", who.c_str(), lowest);
            check(aloft > 10, who + "no jump to watch");
            check(cut == 0, who + "part of the board is out of the picture");
        }
    }
    // A real jump looks high: the eye stays lower than it would, the landing is in sight once the rider is over the lip, and the picture
    // tilts no faster than it did before there was any of this. A hop is left alone.
    {
        struct Leap { CourseId run; double x, speed; };
        for (const Leap& leap : {Leap{CourseId::BigPark, 157, 12}, Leap{CourseId::BigPark, 157, 18}, Leap{CourseId::BigPark, 157, 26}, Leap{CourseId::BigPark, 327, 18}, Leap{CourseId::BigPark, 327, 28}}) {
            const Course c(leap.run);
            const Take t = film(c, {leap.x, 8, 0}, {1, 0, 0}, leap.speed, 4, [](const State&) { return Input{}; });
            size_t lip = 0, down = 0;  // of the longest flight
            for (size_t i = 1, from = 0; i < t.states.size(); ++i) {
                if (t.states[i].airborne && !t.states[i - 1].airborne) from = i;
                if (!t.states[i].airborne && t.states[i - 1].airborne && i - from > down - lip) { lip = from; down = i; }
            }
            const double flight = double(down - lip) * DT;
            double lowest[2] = {9, 9}, fastest[2] = {0, 0};
            int hidden = 0;
            for (int with = 0; with < 2; ++with) {
                RideCamera cam;
                cam.soar = with;
                cam.restart(t.states[0], {1, 0, 0}, c);
                double was = 0;
                for (size_t i = 1; i < t.states.size() && i < down + 120; ++i) {
                    const State& s = t.states[i];
                    cam.update(s, s.pos, {}, c, DT);
                    const double tilt = std::asin((cam.target.z - cam.eye.z) / length(cam.target - cam.eye)) * 57.29578;
                    if (i >= lip) fastest[with] = std::max(fastest[with], std::fabs(tilt - was) / DT);
                    was = tilt;
                    if (i < lip || i >= down) continue;
                    lowest[with] = std::min(lowest[with], cam.eye.z - s.pos.z);
                    const Vec3 lands = t.states[down].pos + Vec3{0, 0, 0.2};
                    const Shown q = inPicture(cam, lands);
                    if (with && double(i - lip) > 0.35 * double(down - lip)) hidden += std::fabs(q.x) > 0.95 || std::fabs(q.y) > 0.95 || !clearOfSnow(c, cam.eye, lands);
                }
            }
            const std::string who = "a flight of " + std::to_string(flight).substr(0, 4) + " s at " + std::to_string(int(leap.speed)) + " m/s: ";
            if (report) std::printf("%sthe eye is %.2f m over the board at the lowest, %.2f before, and tilts by %.0f deg/s at most, %.0f before\n", who.c_str(), lowest[1], lowest[0], fastest[1], fastest[0]);
            check(flight > 0.4, who + "no jump to watch");
            check(hidden == 0, who + "the landing is out of sight");
            check(flight < 0.75 || lowest[1] < lowest[0] - 0.2, who + "nothing of the height shows");
            check(fastest[1] < std::max(60.0, 1.15 * fastest[0]), who + "the view tilts too fast");
        }
    }
    if (!failures) std::printf("camera: all good\n");
    return failures > 0;
}
