// The photographers: who is taken, when, and whether what has to be in the picture is.
#include "Boards.h"
#include "Courses.h"
#include "Life.h"
#include "Photos.h"
#include "PhotoSights.h"
#include "Pilot.h"
#include "../core/Snow.h"
#include <cstdio>
#include <memory>
using namespace board;

static constexpr double DT = 1 / 120.0;
static int failed = 0;
#define CHECK(ok, ...) do { const bool is = ok; failed += !is; std::printf(is ? "pass  " : "FAIL  "); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static bool shows(const Photo& p, const Vec3& at) {
    const Vec3 d0 = p.target - p.eye, f = d0 * (1 / length(d0)), r0 = cross({0, 0, 1}, f), r = r0 * (1 / length(r0)), u = cross(f, r), d = at - p.eye;
    const double z = dot(d, f), tall = std::tan(p.fov / 114.59);
    return z > 0 && std::fabs(dot(d, u) / z) < tall && std::fabs(dot(d, r) / z) < tall * p.shape;
}

// Down to `to`, over the edge at y or along the run's own line.
struct Went { Photos photos; std::vector<State> at; State end; double finish = 0; };
static Went go(const Course& c, double y, bool over, double speed, double to, bool lies = false) {
    const double from = levels_::kennysCliff - 40;
    Went w;
    const Ground at = c.sample(from, y);
    BoardSim b;
    b.reset(at.point, onPlane({1, 0, 0}, at.normal), speed);
    PilotOptions o;
    o.speed = 11;
    o.lane = [&](double x) { return over ? y + (c.trackCentre(x) - y) * std::max(0.0, std::min(1.0, (x - levels_::kennysCliff - 50) / 60)) : c.trackCentre(x); };
    Pilot pilot(c, skills::expert, 3, o);
    for (double t = 0; t < 60 && b.s.pos.x < to; t += DT) {
        Input in = pilot(b.s, DT);
        if (b.s.airborne) in.fore = 0.7;
        b.step(in, c.sample(b.s.pos.x, b.s.pos.y), c, DT);
        if (lies && b.s.pos.x > levels_::kennysCliff + 9 && b.s.fall == Fall::None) b.s.fall = Fall::OverNose;
        if (w.photos.step(c, b.s, b.tune, DT)) w.at.push_back(b.s);
        if (b.s.fall != Fall::None && !lies) break;
        if (lies && length(b.s.vel) < 0.1 && b.s.pos.x > levels_::kennysCliff + 9) break;
    }
    w.end = b.s;
    return w;
}

int main() {
    const Course c(CourseId::KennysRun);
    CHECK(c.photographers().size() == 1, "somebody with a camera stands at Kenny's Cliff");
    const Photographer& p = c.photographers()[0];
    const Vec3 eye = Photos::eyeOf(c, p);
    std::printf("      eye %.1f %.1f %.1f\n", eye.x, eye.y, eye.z);
    for (double x : {4.0, 8.0, 16.0}) for (double y : {-8.0, 0.0, 8.0}) { const double at = levels_::kennysCliff + x; CHECK(Photos::sky(c, eye, {at, y, c.hill(at, y) + 0.9}) > -1, "they can see the snow below the cliff at %.0f m past the edge, y %.0f", x, y); }
    for (double speed : {2.5, 4.0, 5.0, 8.0, 12.0}) for (double y : {-8.0, 0.0, 7.0}) {
        const Went w = go(c, y, true, speed, levels_::kennysCliff + 60);
        if (w.at.empty()) std::printf("      ended at %.1f %.1f, fall %d, %.1f m/s\n", w.end.pos.x, w.end.pos.y, int(w.end.fall), length(w.end.vel));
        CHECK(w.at.size() >= 1 && w.photos.album[0].kind == Photo::Flying, "from %.0f m/s at y %.0f: %zu taken", speed, y, w.at.size());
        if (w.at.empty()) continue;
        const State& s = w.at[0];
        const Photo& f = w.photos.album[0];
        bool all = shows(f, s.pos) && shows(f, s.pos + Vec3{0, 0, 1.8});
        for (const Vec3& v : p.shows) all = all && shows(f, {v.x, v.y, c.hill(v.x, v.y) + v.z});
        const double sky = Photos::sky(c, eye, s.pos) * 57.3;
        const double tall = 1.8 / length(s.pos - eye) / (2 * std::tan(f.fov / 114.59));
        CHECK(w.at.size() == 1 && (f.with & (Photo::Landing | Photo::Asked)) && (f.with & (Photo::Takeoff | Photo::Asked)) && tall > 0.055, "  with the takeoff and the landing, somebody standing is %.0f%% of its height (%d, %zu taken)", tall * 100, f.with, w.at.size());
        // Whoever drops off at a crawl has the snow of the edge behind them, but never in front.
        CHECK(all && sky * length(s.pos - eye) / 57.3 > (speed < 8 ? -3.6 : -0.5) && s.pos.z > Photos::snow(c, s.pos.x, s.pos.y), "  after %.2f s in the air, %.1f m out, sky %.1f degrees under them, lens %.0f, %s in it", s.airTime, s.pos.x - levels_::kennysCliff, sky, f.fov, all ? "everything" : "not everything");
    }
    for (double speed : {4.0, 8.0}) { // The snow that comes off the board at the cliff still hangs beside them when the picture is taken.
        const Ground at = c.sample(levels_::kennysCliff - 42, 0);
        BoardSim b; b.reset(at.point, onPlane({1, 0, 0}, at.normal), speed);
        auto snow = std::make_unique<Snow>(); snow->reset(at.point);
        Photos photos; int hangs = 0;
        for (double t = 0; t < 30 && photos.album.empty() && b.s.fall == Fall::None && b.s.pos.x < levels_::kennysCliff + 40; t += DT) {
            Input in; in.lean = std::max(-1.0, std::min(1.0, b.s.balancedLean * b.s.travel / 0.9));
            const Ground g = snow->under(c.sample(b.s.pos.x, b.s.pos.y), b.s, b.tune, DT);
            b.step(in, g, c, DT); snow->step(b.s, b.tune, g, c, DT);
            if (!photos.step(c, b.s, b.tune, DT)) continue;
            hangs = 0;
            for (const Grain& one : snow->grains) hangs += one.powder() && one.age < 0.9 && length(one.pos - b.s.pos) < 5;  // thinned out by then, see spray.hlsl
        }
        CHECK(photos.album.size() == 1 && hangs > 60, "from %.0f m/s, %d puffs of fine snow hang beside them in the picture", speed, hangs);
    }
    { const Went w = go(c, 19, false, 5, levels_::kennysCliff + 60); const auto& all = w.photos.album; CHECK(all.size() == 1 && all.back().kind != Photo::Fallen, "down the chute: %zu, %s", all.size(), all.size() && all[0].kind == Photo::Flying ? "of a hop" : "as they pass"); }
    { const Went w = go(c, 0, true, 5, levels_::kennysCliff + 60, true); CHECK(w.at.size() >= 2 && w.photos.album.back().kind == Photo::Fallen && w.photos.album[w.at.size() - 2].kind != Photo::Fallen, "a fall is taken too, once"); }
    {   // The end: nobody steers, and they stand still soon enough.
        int stood = 0;
        double far = 0;
        for (int i = 0; i < 12; ++i) {
            const Course& r = c;
            const Ground at = r.sample(r.length - 2, r.trackCentre(r.length - 2) + i - 6);
            BoardSim b;
            b.reset(at.point, onPlane({1, 0.06 * (i - 6), 0}, at.normal), 8 + i);
            RunOut out;
            double t = 0;
            for (; t < 12 && b.s.fall == Fall::None; t += DT) {
                const bool on = out.on(r, b.s, b.s.pos.x > r.length ? 30 : 0);
                b.step(on ? out.ride(r, b.s, DT) : Input{}, r.sample(b.s.pos.x, b.s.pos.y), r, DT);
                if (on) out.slow(b.s, DT);
            }
            if (b.s.fall != Fall::None) std::printf("      %d fell, %d, after %.1f s at %.0f m\n", i, int(b.s.fall), t, b.s.pos.x - r.length);
            stood += b.s.fall == Fall::None && length(b.s.vel) < 0.01;
            if (length(b.s.vel) > 0.01) std::printf("      %d still at %.2f m/s, air %d, %.0f m on\n", i, length(b.s.vel), b.s.airborne, b.s.pos.x - r.length);
            far = std::max(far, b.s.pos.x - r.length);
        }
        CHECK(stood >= 11 && far < 60, "past the finish %d of 12 come to a stand by themselves, within %.0f m", stood, far);
    }
    {   // Every run: some of them, or none where there is nothing worth it. Each has somebody to take, and nobody rides into them.
        for (const Level& l : levels) {
            if (l.id == CourseId::Mountain || l.id == CourseId::KennysRun) continue;  // the first is slow to build and has none, the second was asked about above
            const Course r(l.id);
            const auto& all = r.photographers();
            if (all.empty()) continue;
            const auto sights = photoSights(r, Scenery(r));
            const Vec3 sun = photoSun(daylights[lightFor(l.id)]);
            CHECK(l.rating != Rating::Green && !l.story && all.size() <= 8, "%s has %zu", l.name, all.size());
            for (size_t i = 0; i < all.size(); ++i) {
                const Photographer& who = all[i];
                int got = 0, came = 0;
                double near = 1e9;
                const double mid = (who.y0 + who.y1) / 2, side = who.wants == Photographer::Air ? mid - r.trackCentre((who.x0 + who.x1) / 2) : 0;
                for (const auto& [speed, back] : {std::pair{13.0, 55.0}, {10.0, 45.0}, {16.0, 70.0}, {12.0, 30.0}}) {
                    const double from = std::max(2.0, who.x0 - back);
                    const Ground at = r.sample(from, r.trackCentre(from) + side);
                    BoardSim b;
                    b.reset(at.point, onPlane({1, 0, 0}, at.normal), speed);
                    PilotOptions o;
                    o.lane = [&](double x) { return r.trackCentre(x) + side; };
                    Pilot pilot(r, skills::expert, 9, o);
                    Photos photos;
                    photos.sights = sights;
                    photos.sun = sun;
                    bool there = false;
                    for (double t = 0; t < 40 && b.s.pos.x < who.x1 + 5 && b.s.fall == Fall::None; t += DT) {
                        b.step(pilot(b.s, DT), r.sample(b.s.pos.x, b.s.pos.y), r, DT);
                        there = there || b.s.pos.x > std::min(who.passes, who.x1 - 2);
                        near = std::min(near, std::hypot(b.s.pos.x - who.x, b.s.pos.y - who.y));
                        if (const Photo* f = photos.step(r, b.s, b.tune, DT); f && f->by == int(i) && f->kind != Photo::Fallen) { ++got; const double tall = 1.8 / length(b.s.pos - f->eye) / (2 * std::tan(f->fov / 114.59)); std::printf("      %s %.0f: %s%s%s%s%s, rider %.0f%%, lens %.0f\n", l.name, who.x, f->with & Photo::Takeoff ? "takeoff " : "", f->with & Photo::Landing ? "landing " : "", f->with & Photo::Line ? "line " : "", f->with & Photo::Sun ? "sun " : "", f->with & Photo::Thing ? "thing" : "", tall * 100, f->fov); CHECK(f->with && tall > 0.07 && shows(*f, b.s.pos) && Photos::sky(r, f->eye, b.s.pos + Vec3{0, 0, 1.2}) > -1, "  %s at %.0f m: the rider is in it", l.name, who.x); }
                    }
                    came += there;
                }
                CHECK(std::fabs(mid - r.trackCentre((who.x0 + who.x1) / 2)) < 25, "  %s at %.0f m: the run still goes by there", l.name, who.x);
                CHECK((got > 0 || !came) && near > 2, "  %s at %.0f m: %d taken of %d who got there, nobody closer than %.1f m", l.name, who.x, got, came, near);
            }
        }
        {
            Photos alone;
            const Vec3 lens{0, 0, 1.6}, at{20, 0, 0};
            const auto hides = [&](const Vec3& who) { alone.others = {who}; return alone.behind(lens, at); };
            CHECK(hides({5, 0, 0}) && hides({4, 1.2, 0}) && hides({14, 2.5, 0}) && !hides({5, 6, 0}) && !hides({24, 0, 0}) && !hides({-3, 0, 0}) && !hides({19, 2, 0}), "nobody is taken from behind somebody's back, but company beside or behind them is fine");
        }
        for (CourseId id : {CourseId::KennysRun, CourseId::HighWire, CourseId::Ricochet}) {  // animals at the special jumps, often but not always, and nobody meets a bear on the way
            const Course r(id);
            const Scenery around(r);
            for (const Photographer& who : r.photographers()) {
                if (who.lucky <= 0) continue;
                Life life(r, around);
                auto snow = std::make_unique<Snow>();
                int came[Life::GuestCount] = {};
                State s;
                for (int ride = 0; ride < 400; ++ride) {
                    s.pos = {who.wildX - 50, (who.y0 + who.y1) / 2, 0};
                    s.pos.z = r.hill(s.pos.x, s.pos.y);
                    s.vel = {8, 0, 0};
                    life.reset(s);
                    life.update(s, *snow, DT);
                    ++came[life.guest()];
                }
                const double share = 1 - came[Life::NoGuest] / 400.0;
                CHECK(std::fabs(share - who.lucky) < 0.08 && who.lucky < 0.5 && came[Life::Ravens] && came[Life::Eagle] && (who.denX != 0) == (came[Life::BearThere] > 0), "%s: animals at the jump at %.0f m in %.0f%% of rides (%d birds, %d ravens, %d eagles, %d bears)", levelOf(id).name, who.wildX, share * 100, came[1], came[2], came[3], came[4]);
                Photos near;
                near.wild = {{who.wildX, who.wildY, r.hill(who.wildX, who.wildY) + 2.5}};
                s.pos = {who.wildX, who.wildY + (who.wildY < who.y ? 5 : -5), 0};
                s.pos.z = r.hill(s.pos.x, s.pos.y) + 1.5;
                const Photo f = near.frame(r, who, s, Photo::Passing);
                CHECK((f.with & Photo::Wild) && shows(f, near.wild[0]), "  and birds there are in the picture");
            }
        }
        Photos photos;  // more chances than pictures
        const Course r(CourseId::Ricochet);
        photos.sights = photoSights(r, Scenery(r));
        for (int lap = 0; lap < 3; ++lap) for (const Photographer& who : r.photographers()) {
            State s;
            s.pos = {who.passes + 0.5, (who.y0 + who.y1) / 2, 0};
            s.pos.z = r.hill(s.pos.x, s.pos.y);
            s.vel = {8.0 + 2 * lap, 0, 0};
            s.fall = Fall::OverNose;
            photos.again();
            State first = s;
            first.fall = Fall::None;
            photos.step(r, first, Tuning{}, DT);
            for (int i = 0; i < 90; ++i) photos.step(r, s, Tuning{}, DT);
        }
        bool slots[Photos::most] = {};
        for (const Photo& f : photos.album) slots[f.slot] = true;
        bool each = true;
        for (bool b : slots) each = each && b;
        CHECK(photos.album.size() == Photos::most && each, "18 falls in front of a camera leave %zu pictures, each with a place of its own", photos.album.size());
    }
    return failed;
}
