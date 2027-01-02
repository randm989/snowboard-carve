// Finds the spots on a run that are worth a picture, and a place beside each for a photographer, as lines for core/PhotoSpots.h.
//   g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/tools/find_photos.cpp -o find_photos && ./find_photos [the most on one run] <number of the course>...
// Scripted riders go down, some of them over every jump. Where many of them fly, or lean hard into a turn at speed, is a spot. Then it
// tries places all around it, clear of where anybody rides, and keeps the one that sees them best, without a tree in between and with sky
// behind them if there is any. Look at the pictures afterwards: it knows nothing of taste.
#include "Photos.h"
#include "PhotoSights.h"
#include "Pilot.h"
#include "Scenery.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace board;

struct Point { Vec3 pos, vel, body; bool air; };
struct Event { bool air; Vec3 at; double worth, last; Vec3 goes; double from, to; Vec3 off, down; };  // at its best moment, and the stretch it takes
struct Spot { bool air; std::vector<Event> all; double worth = 0; Vec3 eye; double sees = -1e9, sky = 0; Vec3 dusk; double glows = -1e9; };  // and where to stand for the sun behind them

static void ride(const Course& c, double speed, double over, double lip, unsigned seed, std::vector<Point>& track, std::vector<Event>& events) {
    BoardSim b;
    const double x0 = lip > 0 ? std::max(0.0, lip - 110) : 0;
    const auto lane = [&](double x) {
        if (lip <= 0) return c.trackCentre(x) + over;
        const double k = std::max(0.0, std::min(1.0, 1 - std::max(x - lip - 45, 0.0) / 40)) * std::max(0.0, std::min(1.0, (x - x0) / 60 + 0.4));
        return c.trackCentre(x) + (over - c.trackCentre(x)) * k;
    };
    const auto start = [&](double x) { const Ground at = c.sample(x, lane(x)); b.reset(at.point, onPlane({1, 0, 0}, at.normal), speed * 0.7); };
    start(x0);
    PilotOptions o;
    o.speed = speed;
    if (lip > 0 || over != 0) o.lane = lane;
    Pilot pilot(c, skills::expert, seed, o);
    constexpr double dt = 1 / 120.0;
    Event now{};
    bool open = false;
    Vec3 left = b.s.pos;
    int falls = 0;
    const double end = lip > 0 ? std::min(c.length, lip + 70) : c.length;
    for (double t = 0; t < 420 && b.s.pos.x < end; t += dt) {
        b.step(pilot(b.s, dt), c.sample(b.s.pos.x, b.s.pos.y), c, dt);
        const State& s = b.s;
        if (s.fall != Fall::None || (t > 3 && length(s.vel) < 0.5)) { open = false; if (++falls > 25) break; start(std::min(end, s.pos.x + 12)); continue; }
        const Vec3 f = s.heading, r = cross(s.up, f), body = s.up * std::cos(s.lean) + r * std::sin(s.lean);
        if (int(t / dt) % 6 == 0) track.push_back({s.pos, s.vel, body, s.airborne});
        const double tilt = std::acos(std::max(-1.0, std::min(1.0, body.z))), v = std::hypot(s.vel.x, s.vel.y);
        // In the air until they land, and worth how long that was. Or leaning hard, and worth that and the speed.
        const bool air = s.airborne && s.airTime > 0.15, hard = !s.airborne && tilt > 0.45 && v > 6;
        if (open && (now.air ? !s.airborne : !hard)) { if (now.air ? now.last > 0.75 : now.last > 0.2) { now.to = s.pos.x; now.down = s.pos; events.push_back(now); } open = false; }
        if (!open && (air || hard)) { open = true; now = {air, s.pos, 0, 0, s.vel, s.pos.x, s.pos.x, left, s.pos}; }
        if (!s.airborne) left = s.pos;
        if (open && now.air) { now.last = s.airTime; if (const double high = s.pos.z - c.hill(s.pos.x, s.pos.y); high > now.worth) { now.worth = high; now.at = s.pos; now.goes = s.vel; } }
        if (open && !now.air) { now.last += dt; if (const double w = (tilt - 0.3) * v; w > now.worth) { now.worth = w; now.at = s.pos; now.goes = s.vel; } }
    }
}

int main(int argc, char** argv) {
    const int most = argc > 1 ? std::atoi(argv[1]) : 8;
    for (int a = 2; a < argc; ++a) {
        const Course c{CourseId(std::atoi(argv[a]))};
        const Level& level = levelOf(c.id);
        const Layout l = level.layout();
        const Scenery scenery(c);
        const Vec3 sun = photoSun(daylights[lightFor(c.id)]);
        std::vector<Photos::Sight> things;  // of the whole run
        for (const TreePlace& t : scenery.trees) { static constexpr double tall[] = {7.1, 6.2, 5.2, 2.3, 5.1}; things.push_back({{t.x, t.y, t.z}, tall[t.kind] * t.scale, 2.6 * t.scale}); }
        for (int k = 0; k < Scenery::KindCount; ++k) {
            if (k == Scenery::Chair || k == Scenery::Marker || k == Scenery::ShrubBare || k == Scenery::ShrubTuft || k == Scenery::Rope || scenery.placements[k].empty()) continue;
            double high = 0, wide = 0;
            for (const Shape::Vertex& v : scenery.shapes[k].vertices) { high = std::max(high, double(v.z)); wide = std::max(wide, 2 * std::hypot(double(v.x), double(v.y))); }
            for (const Placement& it : scenery.placements[k]) if (high * it.scale > 0.9) things.push_back({{it.x, it.y, it.z}, high * it.scale, wide * it.scale});
        }
        struct Job { double speed, over, lip; };
        std::vector<Job> jobs;
        for (double v : {11.0, 14.0, 17.0}) for (double side : {0.0, -3.0, 3.0}) jobs.push_back({v, side, 0});
        for (const Table& t : l.tables) for (double v : {12.0, 15.0}) jobs.push_back({v, t.y, t.lip});
        for (const FlowJump& j : l.jumps) for (double v : {11.0, 15.0}) jobs.push_back({v, j.y, j.lip});
        std::vector<std::vector<Point>> tracks(jobs.size());
        std::vector<std::vector<Event>> found(jobs.size());
        const auto split = [](size_t n, const auto& job) {
            std::atomic<size_t> next{0};
            std::vector<std::thread> crew;
            for (unsigned k = 0; k < std::max(1u, std::thread::hardware_concurrency()); ++k) crew.emplace_back([&] { for (size_t i; (i = next++) < n;) job(i); });
            for (auto& t : crew) t.join();
        };
        split(jobs.size(), [&](size_t i) { ride(c, jobs[i].speed, jobs[i].over, jobs[i].lip, unsigned(i + 1), tracks[i], found[i]); });
        std::vector<Point> ridden;
        for (const auto& t : tracks) ridden.insert(ridden.end(), t.begin(), t.end());
        // Those close together are one spot.
        std::vector<Spot> spots;
        for (const auto& f : found) for (const Event& e : f) {
            if (e.at.x < 25 || e.at.x > c.length - 15) continue;
            Spot* to = nullptr;
            for (Spot& s : spots) if (s.air == e.air && std::hypot(s.all[0].at.x - e.at.x, s.all[0].at.y - e.at.y) < 12) { to = &s; break; }
            if (!to) { spots.push_back({e.air, {}}); to = &spots.back(); }
            to->all.push_back(e);
        }
        for (Spot& s : spots) {
            double sum = 0;
            for (const Event& e : s.all) sum += e.air ? 2.5 * e.last + 0.8 * std::min(4.0, e.worth) : 0.45 * e.worth;
            s.worth = sum / double(s.all.size()) + 0.35 * std::min(6.0, double(s.all.size()));
        }
        std::sort(spots.begin(), spots.end(), [](const Spot& p, const Spot& q) { return p.worth > q.worth; });
        if (spots.size() > 40) spots.resize(40);
        split(spots.size(), [&](size_t i) {
            Spot& s = spots[i];
            std::vector<Vec3> at;  // some of them
            Vec3 goes{}, mid{};
            for (const Event& e : s.all) { goes = goes + e.goes; mid = mid + e.at; if (at.size() < 5) at.push_back(e.at); }
            mid = mid * (1.0 / double(s.all.size()));
            const double way = std::atan2(goes.y, goes.x);
            for (double far : s.air ? std::vector<double>{13, 17, 22, 28, 35, 43} : std::vector<double>{6, 8, 11, 14, 18, 23}) for (int k = -20; k <= 20; ++k) {  // from behind only for the sun
                const double turn = way + k * 0.15, x = mid.x + far * std::cos(turn), y = mid.y + far * std::sin(turn);
                if (x < 5 || x > c.length + 60 || std::fabs(y) > c.halfWidth + 6) continue;
                const double steep = std::hypot(c.hill(x + 0.5, y) - c.hill(x - 0.5, y), c.hill(x, y + 0.5) - c.hill(x, y - 0.5));
                if (steep > 0.9) continue;
                double room = 99;
                for (const Point& p : ridden) room = std::min(room, std::hypot(p.pos.x - x, p.pos.y - y));
                if (room < (s.air ? 4.5 : 3.2)) continue;
                bool stands = true;
                for (const TreePlace& t : scenery.trees) if (std::hypot(t.x - x, t.y - y) < 1.9) { stands = false; break; }
                for (const Feature& f : c.features) if (x > f.x0 - 1 && x < f.x1 + 1 && y > f.y0 - 1 && y < f.y1 + 1) { stands = false; break; }
                if (!stands) continue;
                const Vec3 eye{x, y, c.hill(x, y) + Photos::eyes};
                double seen = 0, clear = 0;
                for (const Vec3& p : at) {
                    const Vec3 body = p + Vec3{0, 0, 0.4}, d = body - eye;
                    const double sky = Photos::sky(c, eye, body) * length(d), flat = std::hypot(d.x, d.y);
                    bool hidden = sky < -0.9 * length(d);
                    for (const TreePlace& t : scenery.trees) {
                        const double along = ((t.x - eye.x) * d.x + (t.y - eye.y) * d.y) / (flat * flat), off = std::fabs((t.x - eye.x) * d.y - (t.y - eye.y) * d.x) / flat;
                        if (along > 0 && along < 1 && off < 1.1 * t.scale + 0.5) { hidden = true; break; }
                    }
                    for (const Feature& f : c.features) for (double k2 = 0.1; k2 < 0.9 && !hidden; k2 += 0.1) { const Vec3 q = eye + d * k2; if (q.x > f.x0 - 0.5 && q.x < f.x1 + 0.5 && q.y > f.y0 - 0.5 && q.y < f.y1 + 0.5 && f.kind != Feature::Ramp && f.kind != Feature::Lead) hidden = true; }
                    seen += !hidden;
                    clear += std::max(-2.0, std::min(1.5, sky));
                }
                seen /= double(at.size());
                clear /= double(at.size());
                // From ahead and to one side is best, and not from so far that the lens has to reach.
                // And of a jump, both where they leave the snow and where they land, near enough together that the rider isn't a speck.
                double whole = 0;
                if (s.air) {
                    int n = 0;
                    for (const Event& e : s.all) {
                        if (++n > 5) break;
                        const auto sees = [&](const Vec3& q) { return Photos::sky(c, eye, {q.x, q.y, c.hill(q.x, q.y) + 0.5}) > -1; };
                        const Vec3 off = e.off - eye, down = e.down - eye;
                        const double away = length(e.at - eye), spread = std::acos(std::max(-1.0, std::min(1.0, dot(off, down) / length(off) / length(down)))) + 3 / away;
                        const double share = 1.8 / away / (2 * std::tan(std::min(1.5, spread) * 0.55));
                        whole += (1.5 * sees(e.off) + 2.5 * sees(e.down) + 30 * std::min(0.2, share) - 8 * (spread > 1.3)) / std::min<double>(5, double(s.all.size()));
                    }
                }
                // What the picture would hold, as the photographer makes it.
                Photos lens;
                lens.sun = sun;
                for (const Photos::Sight& it : things) if (std::hypot(it.foot.x - x, it.foot.y - y) < 110) lens.sights.push_back(it);
                Photographer who{x, y, {}, 0, 0, 0, 0, 0, 1};
                who.wants = s.air ? Photographer::Air : Photographer::Carve;
                who.high = s.air ? 9.5 : 5;
                State there;
                there.pos = s.all[0].at;
                there.vel = s.all[0].goes;
                there.up = {0, 0, 1};
                const Photo made = lens.frame(c, who, there, Photo::Passing);
                // Would it be worth looking at with nobody in it (Josh)? With a few things standing in it at different distances, mostly yes.
                const double wide = std::cos(std::atan(std::tan(made.fov / 114.59) * 0.9));
                const Vec3 ahead = made.target - eye;
                double near = 0, back = 0;
                for (const Photos::Sight& it : lens.sights) {
                    const Vec3 to = it.foot + Vec3{0, 0, it.tall / 2} - eye;
                    const double deep = length(to), part = it.tall / deep / (2 * std::tan(made.fov / 114.59));  // of the picture's height
                    if (deep < 5 || part < 0.08 || part > 0.8 || dot(to, ahead) < wide * deep * length(ahead)) continue;
                    (deep < 1.5 * length(s.all[0].at - eye) ? near : back) += std::min(1.0, 3 * part);
                }
                whole += 1.2 * std::min(2.0, near) + 1.2 * std::min(2.0, back);
                if (!s.air) whole += 3 * ((made.with & (Photo::Thing | Photo::Sun)) > 0);
                if ((made.with & Photo::Sun) && seen > 0.9) {
                    const Vec3 d = there.pos - eye;
                    bool covered = false;
                    for (const TreePlace& t : scenery.trees) { const double along = ((t.x - x) * sun.x + (t.y - y) * sun.y) / std::hypot(sun.x, sun.y), off = std::fabs((t.x - x) * sun.y - (t.y - y) * sun.x) / std::hypot(sun.x, sun.y); covered = covered || (along > 0 && along < 90 && off < 1.5 * t.scale + 0.04 * along); }
                    const double glows = 30 * std::min(0.2, 1.8 / length(d) / (2 * std::tan(made.fov / 114.59))) + 1.5 * clear + 1.5 * ((made.with & Photo::Thing) > 0);
                    if (!covered && glows > s.glows) { s.glows = glows; s.dusk = eye; }
                }
                const double worth = whole + 9 * seen + 1.6 * clear - 1.1 * std::fabs(std::fabs(k * 0.15) - 0.65) - 0.04 * far;
                if (std::abs(k) <= 11 && seen > 0.9 && worth > s.sees) { s.sees = worth; s.eye = eye; s.sky = clear; }
            }
        });
        // The best first, and then others far enough from those that are taken.
        std::vector<Spot> kept;
        std::sort(spots.begin(), spots.end(), [](const Spot& p, const Spot& q) { return p.worth + 0.7 * p.sky > q.worth + 0.7 * q.sky; });
        const double apart = std::max(70.0, c.length / (most + 2.0));
        for (double least : {3.4, 2.4}) for (const Spot& s : spots) {  // and lesser ones only if there is next to nothing else
            if (least < 3 && kept.size() >= 3) break;
            if (s.sees < 0 || s.worth < least + 0.6 * s.air || int(kept.size()) >= most) continue;
            bool lone = true;
            for (const Spot& k : kept) lone = lone && std::fabs(k.all[0].at.x - s.all[0].at.x) > apart;
            if (lone) kept.push_back(s);
        }
        std::sort(kept.begin(), kept.end(), [](const Spot& p, const Spot& q) { return p.all[0].at.x < q.all[0].at.x; });
        std::printf("    // %s\n", level.name);
        for (const Spot& s : kept) {
            double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9, x = 0, y = 0;
            for (const Event& e : s.all) { x0 = std::min(x0, e.from); x1 = std::max(x1, e.to); y0 = std::min(y0, e.at.y); y1 = std::max(y1, e.at.y); x += e.at.x / double(s.all.size()); y += e.at.y / double(s.all.size()); }
            std::printf("    {CourseId(%d), %s, %.1f, %.1f, %.0f, %.0f, %.0f, %.0f, %.0f},  // %zu rides, worth %.1f, at %.0f %.0f, sky %.1f m\n", int(c.id), s.air ? "Air" : "Carve", s.eye.x, s.eye.y, std::max(0.0, x0 - 12), x1 + 14, y0 - 9, y1 + 9, x + (s.air ? 10 : 9),
                        s.all.size(), s.worth, x, y, s.sky);
        }
        // Where the sun stands behind them, the three best.
        std::sort(spots.begin(), spots.end(), [](const Spot& p, const Spot& q) { return p.glows + p.worth > q.glows + q.worth; });
        for (size_t i = 0; i < std::min<size_t>(3, spots.size()); ++i) if (const Spot& s = spots[i]; s.glows > -1e8) {
            double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9, x = 0;
            for (const Event& e : s.all) { x0 = std::min(x0, e.from); x1 = std::max(x1, e.to); y0 = std::min(y0, e.at.y); y1 = std::max(y1, e.at.y); x += e.at.x / double(s.all.size()); }
            std::printf("    {%d, %s, %.1f, %.1f, %.0f, %.0f, %.0f, %.0f, %.0f},  // the sun behind them, %zu rides, worth %.1f, glows %.1f\n", int(c.id), s.air ? "Air" : "Carve", s.dusk.x, s.dusk.y, std::max(0.0, x0 - 12), x1 + 14, y0 - 9, y1 + 9, x + (s.air ? 10 : 9), s.all.size(), s.worth, s.glows);
        }
        std::fflush(stdout);
    }
    return 0;
}
