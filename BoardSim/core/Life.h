// Small living things beside the ride, shared by the browser page and Unreal: birds that leave one
// tree for another, snow that drops off branches, a hare, prints, breath in the cold, people on the
// lift. It reads the ride and never changes it. Whatever lands or walks goes through Snow.h, so its
// marks are real snow. Axes and units as in Courses.h. Standard C++17.
//
// Everything here should be missable: rare, small, and off to the side of where the rider looks.
#pragma once
#include "RiderPose.h"
#include "Scenery.h"
#include "Snow.h"
#include <unordered_map>

namespace board {

struct LifeTuning {
    int flocks = 2;                // of small birds near the rider; there is also one crow
    double shedEvery = 9;          // s between lumps of snow that fall by themselves
    double hareEvery = 50;         // s between hares
    double callEvery = 32;         // s between bird calls
    double trailCell = 56;         // m; the hill is split into squares this big,
    double trailChance = 0.5;      // and this share of them has an animal's trail
};

class Life {
public:
    // Everything to draw, made again by each draw(). Tones as in Scenery.h. It should cast no shadow:
    // the shadows are in it, laid on the snow.
    Shape mesh;
    LifeTuning tune;

    // How loud each was since the last hush(), 0 to 1.
    enum Sound { Flutter, Flump, Call, SoundCount };
    double heard[SoundCount] = {};
    void hush() { for (double& h : heard) h = 0; }

    Life(const Course& c, const Scenery& s) : course(c), scenery(s) {
        for (const TreePlace& t : s.trees) {
            const Fir fir{t.x, t.y, t.z, tallOf(t.kind) * t.scale, wideOf(t.kind) * t.scale, t.kind};
            squares_[square(fir.x, fir.y)].push_back(fir);
        }
        seed_ += uint32_t(c.id) * 7919u;
    }

    // The light the shadows fall in. shade may be null, for full sun everywhere.
    void setLight(const Daylight& day, const ShadeMap* shade) { toSun_ = day.toSun(); sun_ = day.sun; shade_ = shade; }

    // The rider has just been put somewhere.
    void reset(const State& s) {
        flocks_.clear();
        lumps_.clear();
        trails_.clear();
        hare_ = {};
        hare_.wait = random(8, 25);
        lastBrushed_ = {};
        shedWait_ = random(1.5, 4);
        callWait_ = random(6, 20);
        brushWait_ = breath_ = effort_ = trailWait_ = 0;
        for (int i = 0; i < tune.flocks + 1; ++i) {
            flocks_.push_back({});
            flocks_.back().crow = i == tune.flocks;
            flocks_.back().wait = i ? random(5, 15) : 0;
        }
        rider_ = s.pos;
        hush();
    }

    // The snow is as it was at a saved spot, so some prints in it may be missing.
    void restored() {
        for (Trail& t : trails_) for (Print& p : t.prints) p.pressed = false;
        lumps_.clear();
    }

    // Where the rider breathes out, and which way. Call before update, with the pose just drawn.
    void breathe(const rider::Animator& a, const State& s) {
        const rider::BonePose& head = a.pose[size_t(rider::Head)];
        const Vec3 right = cross(s.up, s.heading), front = head.turn * Vec3{0, 1, -0.1};
        const auto world = [&](const Vec3& v) { return s.heading * v.x + right * v.y + s.up * v.z; };
        facing_ = world(front);
        mouth_ = s.pos + world(head.pos) + facing_ * 0.15 + s.up * 0.06;
    }

    // Once a frame, after the ride and the snow have moved.
    void update(const State& s, Snow& snow, double dt) {
        if (dt <= 0) return;
        if (length(s.pos - rider_) > 15) reset(s);  // went back to a saved spot
        clock_ += dt;
        rider_ = s.pos;
        speed_ = s.fall == Fall::None ? length(s.vel) : 0;
        skid_ = s.airborne ? 0 : s.skid;
        const Vec3 flat{s.vel.x, s.vel.y, 0};
        way_ = length(flat) > 1.5 ? flat * (1 / length(flat)) : Vec3{1, 0, 0};
        for (Flock& f : flocks_) moveFlock(f, snow, dt);
        shed(snow, dt);
        moveLumps(snow, dt);
        moveHare(snow, dt);
        layTrails(snow, dt);
        puff(s, snow, dt);
        call(dt);
    }

    // Builds `mesh`. snow: for shadows to lie on top of. liftSeconds: the clock the chairs are drawn by.
    void draw(const Snow& snow, double liftSeconds) {
        mesh.vertices.clear();
        mesh.indices.clear();
        for (const Flock& f : flocks_) for (const Bird& b : f.birds) if (length(b.pos - rider_) < 140) {
            const size_t from = mesh.indices.size();
            drawBird(b, f.crow, f.home.open);
            if (b.mode == Bird::Fly) shadow(from, b.pos, snow);
        }
        drawHawk(snow);
        for (const Lump& l : lumps_) if (l.wait <= 0) {
            const size_t from = mesh.indices.size();
            const Vec3 f{std::cos(l.turn), std::sin(l.turn), 0}, u{-f.y * std::sin(l.roll), f.x * std::sin(l.roll), std::cos(l.roll)};
            blob(l.pos, f, u, {l.radius, l.radius * 0.85, l.radius * 0.8}, 0.93, 0.93, int(l.id));
            dim(from, l.pos);
            shadow(from, l.pos, snow);
        }
        if (hare_.mode != Hare::Away) {
            const size_t from = mesh.indices.size();
            drawHare(hare_);
            dim(from, hare_.pos);
            shadow(from, hare_.pos, snow);
        }
        drawPassengers(liftSeconds);
        drawSmoke();
    }

    // For tests.
    int flying() const { int n = 0; for (const Flock& f : flocks_) for (const Bird& b : f.birds) n += b.mode == Bird::Fly; return n; }
    int sitting() const { int n = 0; for (const Flock& f : flocks_) for (const Bird& b : f.birds) n += b.mode == Bird::Sit; return n; }
    int falling() const { int n = 0; for (const Lump& l : lumps_) n += l.wait <= 0; return n; }
    bool hareAbout() const { return hare_.mode != Hare::Away; }
    Vec3 harePlace() const { return hare_.pos; }
    Vec3 birdPlace(int flock) const { const Flock& f = flocks_[size_t(flock)]; return f.birds.empty() ? Vec3{} : f.birds[0].pos; }
    int printCount() const { int n = 0; for (const Trail& t : trails_) for (const Print& p : t.prints) n += p.pressed; return n; }
    Vec3 lumpPlace() const { for (const Lump& l : lumps_) if (l.wait <= 0) return l.pos; return {}; }
    Vec3 printPlace() const {  // the nearest
        Vec3 best;
        double off = 1e9;
        for (const Trail& t : trails_) for (const Print& p : t.prints) if (p.pressed && away(p.x, p.y, rider_) < off) { off = away(p.x, p.y, rider_); best = {p.x, p.y, ground(p.x, p.y)}; }
        return best;
    }
    void hareNow() { hare_.wait = 0; }

private:
    struct Fir { double x = 0, y = 0, z = 0, tall = 0, wide = 0; int kind = 0; bool open = false; };  // open: no tree, only snow to peck about on
    struct Perch { Vec3 at; double yaw = 0; };
    struct Bird {
        enum Mode { Sit, Startled, Fly } mode = Sit;
        Vec3 pos, vel, drift;
        double yaw = 0, wait = 0, beat = 0, open = 0, size = 1, flown = 0;
        Perch to;
    };
    struct Flock {
        std::vector<Bird> birds;
        Fir home;
        double wait = 0, calm = 0;  // s until it arrives, and until it moves on by itself
        int flights = 0;
        bool crow = false, leaving = false;
    };
    // A lump of snow on its way down from a branch, or rolling down the hill.
    struct Lump {
        Vec3 pos, vel;
        double radius = 0, turn = 0, roll = 0, spin = 0, wait = 0, age = 0, marked = 0;
        bool rolling = false;
        Fir from;  // the tree it is coming down
        uint32_t id = 0;
    };
    struct Hare {
        enum Mode { Away, Still, Run } mode = Away;
        Vec3 pos;
        double yaw = 0, wait = 0, bound = 0, stride = 0, ground = 0, run = 0;
        Fir to;
    };
    struct Print { double x, y, yaw, halfLong, halfWide, depth; bool pressed = false; };
    struct Trail { int i = 0, j = 0; std::vector<Print> prints; };

    static constexpr double pi = 3.14159265358979;
    static constexpr double squareSize = 16;
    const Course& course;
    const Scenery& scenery;
    std::unordered_map<int64_t, std::vector<Fir>> squares_;  // on the mountain the trees come from Mountain.h
    std::vector<Flock> flocks_;
    std::vector<Lump> lumps_;
    std::vector<Trail> trails_;
    Hare hare_;
    Fir lastBrushed_;
    Vec3 rider_, way_{1, 0, 0}, toSun_{0, 0, 1}, mouth_, facing_;
    const ShadeMap* shade_ = nullptr;
    double sun_ = 0, speed_ = 0, clock_ = 0;
    double shedWait_ = 0, brushWait_ = 0, kickWait_ = 0, skid_ = 0, callWait_ = 0, trailWait_ = 0, breath_ = 0, effort_ = 0;
    uint32_t seed_ = 11, nextId_ = 0;

    double random() { seed_ = seed_ * 1664525u + 1013904223u; return double(seed_ >> 8) / 16777216.0; }
    double random(double lo, double hi) { return lo + (hi - lo) * random(); }
    static double chance(int a, int b, int c) {  // the same every time
        uint32_t h = uint32_t(a) * 374761393u + uint32_t(b) * 668265263u + uint32_t(c) * 2147483629u;
        h = (h ^ (h >> 13)) * 1274126177u;
        h = (h ^ (h >> 16)) * 2246822519u;
        return double((h ^ (h >> 15)) >> 8) / 16777216.0;
    }
    static double clamp(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
    static double turnTo(double from, double to, double most) {
        const double d = std::remainder(to - from, 2 * pi);
        return from + clamp(d, -most, most);
    }
    static double away(double x, double y, const Vec3& from) { return std::hypot(x - from.x, y - from.y); }

    // ---------- trees and ground ----------
    static double tallOf(int kind) { static const double v[] = {9.0, 8.4, 7.4, 3.4, 6.0}; return v[kind]; }
    static double wideOf(int kind) { static const double v[] = {1.7, 1.3, 2.0, 0.9, 1.9}; return v[kind]; }
    static int64_t square(double x, double y) { return (int64_t(std::floor(x / squareSize)) << 32) ^ int64_t(uint32_t(int32_t(std::floor(y / squareSize)))); }

    template <class F> void treesNear(double x, double y, double within, F use) const {
        if (const Mountain* m = course.mountain) {
            for (int i = Mountain::treeSquare(x - within); i <= Mountain::treeSquare(x + within); ++i)
                for (int j = Mountain::treeSquare(y - within); j <= Mountain::treeSquare(y + within); ++j)
                    for (const Tree& t : m->treesIn(i, j)) {
                        const double tx = double(t.x), ty = double(t.y), size = double(t.size);
                        if (std::hypot(tx - x, ty - y) < within) use(Fir{tx, ty, 0, tallOf(t.kind) * size, wideOf(t.kind) * size, int(t.kind)});
                    }
            return;
        }
        for (double sx = std::floor((x - within) / squareSize); sx <= std::floor((x + within) / squareSize); ++sx)
            for (double sy = std::floor((y - within) / squareSize); sy <= std::floor((y + within) / squareSize); ++sy) {
                const auto found = squares_.find(square((sx + 0.5) * squareSize, (sy + 0.5) * squareSize));
                if (found == squares_.end()) continue;
                for (const Fir& t : found->second) if (std::hypot(t.x - x, t.y - y) < within) use(t);
            }
    }
    // One of the trees that `fits`, each as likely as the next. Its tall is 0 if there is none.
    template <class F> Fir pickTree(double x, double y, double within, F fits) {
        Fir best;
        int n = 0;
        treesNear(x, y, within, [&](const Fir& t) { if (fits(t) && random() * ++n < 1) best = t; });
        if (n) best.z = ground(best.x, best.y);
        return best;
    }
    double ground(double x, double y) const { return course.hill(x, y); }
    bool clear(double x, double y) const { return course.surfaceAt(x, y).loose > 0.7 && course.featureAt(x, y) < 0; }
    // The way downhill, as long as the hill is steep.
    Vec3 fall(double x, double y) const {
        const double e = 0.3;
        return {(ground(x - e, y) - ground(x + e, y)) / (2 * e), (ground(x, y - e) - ground(x, y + e)) / (2 * e), 0};
    }

    // ---------- birds ----------
    Perch perchOn(const Fir& t, bool top) {
        if (t.open) {
            const double turn = random(-pi, pi), out = 2.2 * std::sqrt(random()), x = t.x + out * std::cos(turn), y = t.y + out * std::sin(turn);
            return {{x, y, ground(x, y) + 0.01}, random(-pi, pi)};
        }
        if (top) return {{t.x, t.y, t.z + t.tall * 1.0}, random(-pi, pi)};
        const double up = random(0.35, 0.95), turn = random(-pi, pi), out = t.wide * (1 - up) * 0.95;
        return {{t.x + out * std::cos(turn), t.y + out * std::sin(turn), t.z + t.tall * up * 0.97}, turn + random(-0.8, 0.8)};
    }
    static bool holdsBirds(const Fir& t) { return t.tall > 4.5; }

    void settle(Flock& f, const Fir& home) {
        f.home = home;
        f.flights = 0;
        f.leaving = false;
        f.calm = random(14, 40);
        f.birds.assign(size_t(f.crow ? 1 : random(4, 9)), {});
        for (Bird& b : f.birds) {
            b.to = perchOn(home, f.crow);
            b.pos = b.to.at;
            b.yaw = b.to.yaw;
            b.wait = random(0, 3);
            b.size = f.crow ? 0.46 : random(0.17, 0.21);
            b.beat = random();
        }
    }

    void moveFlock(Flock& f, Snow& snow, double dt) {
        if (f.birds.empty()) {
            if ((f.wait -= dt) > 0) return;
            f.wait = 1;  // and look again, if there is no tree
            const Vec3 at = rider_ + way_ * (f.crow ? 60.0 : 42.0);
            const Fir t = pickTree(at.x, at.y, 30, [&](const Fir& c) { return holdsBirds(c) && away(c.x, c.y, rider_) > 20; });
            const double beside = std::fabs((t.x - rider_.x) * way_.y - (t.y - rider_.y) * way_.x);
            if (t.tall > 0 && (f.crow || beside < 16 || random() < 0.35)) { settle(f, t); return; }
            // An open run: some are down on the snow, off to one side of the way ahead.
            const double side = random() < 0.5 ? -1 : 1, off = side * random(5, 11);
            const double on = random(38, 50);
            const Vec3 spot = rider_ + Vec3{on * way_.x, on * way_.y * 0.4 + off, 0};  // a turn seldom keeps going where it points
            if (!f.crow && spot.x < course.length && std::fabs(spot.y) < Course::halfWidth && clear(spot.x, spot.y)) settle(f, {spot.x, spot.y, ground(spot.x, spot.y), 1, 1, 0, true});
            return;
        }
        const double off = away(f.home.x, f.home.y, rider_);
        const bool behind = (f.home.x - rider_.x) * way_.x + (f.home.y - rider_.y) * way_.y < 0;
        bool busy = false;
        for (const Bird& b : f.birds) busy = busy || b.mode != Bird::Sit;
        if (f.leaving ? off > 90 || !busy : !busy && (off > 130 || (behind && off > 55))) {  // out of sight
            f.birds.clear();
            f.wait = random(8, 26);
            return;
        }
        if (!busy && !f.leaving) {
            f.calm -= dt;
            const bool scared = speed_ > 1.5 && off < (f.home.open ? 11 : f.crow ? 9 : 6) + (f.home.open ? 1.5 : 0.8) * speed_;
            if (scared || (f.calm <= 0 && off < 70)) take(f, scared, snow);
        }
        for (Bird& b : f.birds) moveBird(b, f.crow, f.home.open, snow, dt);
    }

    // The whole flock leaves for another tree: on ahead, and to the side the rider is not on.
    void take(Flock& f, bool scared, Snow& snow) {
        const Vec3 side{-way_.y, way_.x, 0};
        const double across = (f.home.x - rider_.x) * side.x + (f.home.y - rider_.y) * side.y < 0 ? -1 : 1;
        const Vec3 at = Vec3{f.home.x, f.home.y, 0} + (scared ? way_ * 30.0 + side * (across * 10) : Vec3{0, 0, 0});
        const Vec3 woods = f.home.open ? Vec3{f.home.x + way_.x * 25, f.home.y < 0 ? -60.0 : 60.0, 0} : at;
        Fir t = pickTree(woods.x, woods.y, f.home.open ? 40 : 26, [&](const Fir& c) { return holdsBirds(c) && std::hypot(c.x - f.home.x, c.y - f.home.y) > 12 && away(c.x, c.y, rider_) > 14 && (!f.home.open || c.y * f.home.y > 0); });
        f.calm = random(18, 45);
        if (t.tall == 0 && !scared) return;
        if (t.tall == 0 || ++f.flights > 2) {  // had enough: off over the trees
            f.leaving = true;
            const Vec3 far = Vec3{f.home.x, f.home.y, 0} + way_ * 60.0 + side * (across * 110);
            t = {far.x, far.y, ground(far.x, far.y) + 14, 9, 8, 0};
        }
        // A little snow comes off the branches they leave.
        const Bird& first = f.birds[0];
        dust(first.pos, 7, snow);
        if (!f.home.open && random() < 0.6) dropLump(first.pos - Vec3{0, 0, 0.15}, {random(-0.3, 0.3), random(-0.3, 0.3), 0}, random(0.04, 0.07), 0.05);
        for (Bird& b : f.birds) {
            b.mode = Bird::Startled;
            b.wait = scared ? random(0, 0.45) : random(0, 1.6);
            b.to = perchOn(t, f.crow);
            const Vec3 from = b.pos - rider_;
            const Vec3 flee = Vec3{from.x, from.y, 0} * (1 / std::max(1.0, std::hypot(from.x, from.y)));
            b.vel = flee * (scared ? 3.0 : 1.0) + Vec3{random(-1, 1), random(-1, 1), random(2, 3.6)};
            b.drift = {random(-1, 1), random(-1, 1), random(-0.6, 0.9)};
        }
        f.home = t;
        hear(Flutter, first.pos, f.crow ? 0.5 : 0.8, 28);
    }

    void moveBird(Bird& b, bool crow, bool open, Snow& snow, double dt) {
        b.wait -= dt;
        if (b.mode == Bird::Startled && b.wait <= 0) { b.mode = Bird::Fly; b.flown = 0; }
        if (b.mode != Bird::Fly) {
            b.open = std::max(0.0, b.open - dt * 5);
            if (b.mode == Bird::Sit && b.wait <= 0) {  // looks about, and now and then flicks its wings
                b.wait = random(0.6, 4);
                b.yaw += random(-1.3, 1.3);
                if (random() < 0.12) b.open = 0.5;
                if (open && clear(b.pos.x, b.pos.y)) {  // hops on, and leaves small marks
                    snow.print(b.pos.x, b.pos.y, b.yaw, 0.04, 0.035, 0.022, course);
                    b.wait = random(0.25, 1.6);
                    b.pos = b.pos + Vec3{std::cos(b.yaw), std::sin(b.yaw), 0} * random(0.08, 0.2);
                    b.pos.z = ground(b.pos.x, b.pos.y) + snow.heightAt(b.pos.x, b.pos.y);
                }
            }
            return;
        }
        b.flown += dt;
        const Vec3 aim = b.to.at - b.pos;
        const double off = length(aim), level = std::hypot(aim.x, aim.y);
        if (off < 0.12 || b.flown > 25) {
            b.mode = Bird::Sit;
            b.pos = b.to.at;
            b.vel = {};
            b.wait = random(0.8, 3);
            return;
        }
        const double cruise = crow ? 8.5 : 9.5;
        const double going = std::min(cruise, 0.7 + off * 1.5);
        Vec3 want = aim + Vec3{0, 0, std::min(3.5, 0.3 * std::max(0.0, level - 5))};
        want = want * (going / std::max(0.01, length(want)));
        if (off > 7) want = want + b.drift + Vec3{0, 0, 0.8 * std::sin(b.flown * 6 + b.beat)};  // small birds rise and dip
        b.vel = b.vel + (want - b.vel) * (1 - std::exp(-dt * (off > 7 ? 2.0 : 7.0)));
        b.pos = b.pos + b.vel * dt;
        b.pos.z = std::max(b.pos.z, ground(b.pos.x, b.pos.y) + 0.8);
        b.yaw = turnTo(b.yaw, std::atan2(b.vel.y, b.vel.x), dt * 9);
        // A few beats, then a dip with the wings shut. A crow rows steadily and glides.
        b.beat += dt;
        const double part = std::fmod(b.beat, crow ? 2.2 : 0.62) / (crow ? 2.2 : 0.62);
        const bool rest = b.flown > 0.8 && off > 6 && part > (crow ? 0.75 : 0.66);
        b.open = clamp(b.open + (rest && !crow ? -9 : 9) * dt, 0, 1);
    }

    // ---------- snow off the branches ----------
    void dropLump(const Vec3& at, const Vec3& vel, double radius, double wait) { dropLump(at, vel, radius, wait, Fir{}); }
    void dropLump(const Vec3& at, const Vec3& vel, double radius, double wait, const Fir& from) {
        if (lumps_.size() >= 24) return;
        Lump l;
        l.pos = at;
        l.vel = vel;
        l.from = from;
        l.radius = radius;
        l.wait = wait;
        l.turn = random(-pi, pi);
        l.spin = random(-5, 5);
        l.id = ++nextId_;
        lumps_.push_back(l);
    }
    // Fine snow sifting down.
    void dust(const Vec3& at, int count, Snow& snow) {
        for (int i = 0; i < count; ++i)
            snow.sift(at + Vec3{random(-0.3, 0.3), random(-0.3, 0.3), random(-0.3, 0.1)}, {random(-0.4, 0.4), random(-0.4, 0.4), random(-0.8, 0.2)}, random(0.5e-5, 4e-5));
    }
    // One branch lets go, `up` of the way up the tree on the side toward `turn`.
    void unload(const Fir& t, double turn, double up, int count, Snow& snow) {
        const double out = t.wide * (1 - up) * 0.9;
        const Vec3 way{std::cos(turn), std::sin(turn), 0}, at{t.x + way.x * out, t.y + way.y * out, t.z + t.tall * up * 0.95};
        dust(at, 6 + count, snow);
        for (int i = 0; i < count; ++i) {
            const double big = random();
            dropLump(at + Vec3{random(-0.3, 0.3), random(-0.3, 0.3), 0}, way * random(0.2, 0.8), 0.045 + 0.085 * big * big, i * random(0.05, 0.22), t);
        }
    }

    void shed(Snow& snow, double dt) {
        if ((shedWait_ -= dt) <= 0) {
            shedWait_ = tune.shedEvery * random(0.4, 1.7);
            const Vec3 at = rider_ + way_ * (9 + 0.7 * speed_);
            const Fir t = pickTree(at.x, at.y, 10, [](const Fir& c) { return c.tall > 4.5; });
            if (t.tall > 0) unload(t, std::atan2(rider_.y - t.y, rider_.x - t.x) + random(-1.1, 1.1), random(0.3, 0.75), 1 + int(random(0, 2.6)), snow);
        }
        // A hard skid on a steep hill sends a few crumbs rolling on ahead.
        if ((kickWait_ -= dt) <= 0 && skid_ > 0.4 && speed_ > 3) {
            const Vec3 down = fall(rider_.x, rider_.y);
            kickWait_ = random(0.5, 1.6);
            if (length(down) > 0.2 && clear(rider_.x, rider_.y)) {
                dropLump(rider_ + down * 1.5 + Vec3{random(-0.5, 0.5), random(-0.5, 0.5), 0.05}, {}, random(0.022, 0.05), 0);
                lumps_.back().rolling = true;
                lumps_.back().vel = Vec3{way_.x, way_.y, 0} * (0.75 * speed_) + Vec3{random(-0.8, 0.8), random(-0.8, 0.8), 0};
            }
        }
        // Brushing past a tree shakes it.
        if ((brushWait_ -= dt) > 0 || speed_ < 2.5) return;
        Fir near;
        double best = 1.0;
        treesNear(rider_.x, rider_.y, 3.2, [&](const Fir& t) {
            const double gap = away(t.x, t.y, rider_) - t.wide * 0.8;
            if (gap < best && !(t.x == lastBrushed_.x && t.y == lastBrushed_.y)) { best = gap; near = t; }
        });
        if (near.tall <= 0) return;
        near.z = ground(near.x, near.y);
        lastBrushed_ = near;
        brushWait_ = 1.6;
        const double toward = std::atan2(rider_.y - near.y, rider_.x - near.x), on = std::atan2(way_.y, way_.x);
        unload(near, toward + 0.5 * std::remainder(on - toward, 2 * pi), random(0.18, 0.35), 2 + int(random(0, 2.5)), snow);
    }

    void moveLumps(Snow& snow, double dt) {
        for (size_t i = 0; i < lumps_.size();) {
            Lump& l = lumps_[i];
            if (l.wait > 0) { l.wait -= dt; ++i; continue; }
            l.age += dt;
            const bool done = l.rolling ? roll(l, snow, dt) : drop(l, snow, dt);
            if (!done) { ++i; continue; }
            l = lumps_.back();
            lumps_.pop_back();
        }
    }
    static double volumeOf(const Lump& l) { return 4.19 * l.radius * l.radius * l.radius * 0.45; }  // as if packed like the snow it lands on
    bool drop(Lump& l, Snow& snow, double dt) {
        l.vel = l.vel + (Vec3{0, 0, -9.81} - l.vel * (length(l.vel) * 9.81 / 90)) * dt;
        l.pos = l.pos + l.vel * dt;
        l.roll += l.spin * dt;
        if (const Fir& t = l.from; t.tall > 0) {  // it slides from branch to branch down the outside
            const double off = std::max(0.01, std::hypot(l.pos.x - t.x, l.pos.y - t.y)), edge = t.wide * clamp(1.03 - (l.pos.z - t.z) / t.tall, 0, 0.9) + l.radius;
            if (off < edge) {
                const Vec3 out{(l.pos.x - t.x) / off, (l.pos.y - t.y) / off, 0};
                l.pos = l.pos + out * std::min(edge - off, 2.5 * dt);
                l.vel = l.vel + out * (3.0 * dt);
                l.vel.z *= std::exp(-2.2 * dt);
                if (random() < 9 * dt) snow.sift(l.pos, l.vel * 0.3, random(0.4e-5, 2e-5));
            }
        }
        const double top = course.height(l.pos.x, l.pos.y) + snow.heightAt(l.pos.x, l.pos.y);
        if (l.pos.z - l.radius * 0.5 > top) return false;
        l.pos.z = top;
        hear(Flump, l.pos, std::min(1.0, 7 * l.radius), 14);
        // On a steep hill some of it does not stop.
        const Vec3 down = fall(l.pos.x, l.pos.y);
        const bool goesOn = length(down) > 0.22 && l.radius > 0.05 && random() < 0.5;
        snow.land(l.pos, l.radius, l.vel, volumeOf(l) * (goesOn ? 0.5 : 1), course);
        if (!goesOn) return true;
        l.rolling = true;
        l.radius *= 0.6;
        l.vel = down * 3.0;
        l.age = 0;
        return false;
    }
    // Down the hill, leaving a dotted groove, until the snow holds it.
    bool roll(Lump& l, Snow& snow, double dt) {
        const Vec3 down = fall(l.pos.x, l.pos.y);
        const double speed = std::hypot(l.vel.x, l.vel.y);
        l.vel = l.vel + down * (6.5 * dt) - l.vel * ((1.1 / std::max(0.3, speed) + 0.25) * dt);
        l.vel.z = 0;
        l.pos = l.pos + l.vel * dt;
        l.pos.z = ground(l.pos.x, l.pos.y) + snow.heightAt(l.pos.x, l.pos.y) + l.radius * 0.6;
        l.turn = std::atan2(l.vel.y, l.vel.x) + pi / 2;
        l.roll -= speed / l.radius * dt;
        l.marked += speed * dt;
        if (l.marked > l.radius * 1.7) {
            l.marked = 0;
            snow.print(l.pos.x, l.pos.y, std::atan2(l.vel.y, l.vel.x), l.radius * 1.1, l.radius * 0.8, l.radius * 0.45, course);
        }
        if (std::hypot(l.vel.x, l.vel.y) > 0.35 && l.age < 7 && away(l.pos.x, l.pos.y, rider_) < 40 && course.featureAt(l.pos.x, l.pos.y) < 0) return false;
        snow.rest(l.pos.x, l.pos.y, l.radius, volumeOf(l));
        return true;
    }

    // ---------- prints ----------
    // Four feet of a hare in one bound: the small front ones in line, the long back ones ahead of them.
    template <class F> static void harePrints(double x, double y, double yaw, F make) {
        const double c = std::cos(yaw), s = std::sin(yaw);
        const auto foot = [&](double along, double across, double l, double w, double d) { make(Print{x + c * along - s * across, y + s * along + c * across, yaw, l, w, d}); };
        foot(-0.30, 0.03, 0.055, 0.045, 0.035);
        foot(-0.10, -0.03, 0.055, 0.045, 0.035);
        foot(0.16, 0.11, 0.105, 0.055, 0.045);
        foot(0.18, -0.11, 0.105, 0.055, 0.045);
    }

    // The trail that starts in one square of the hill, the same on every ride. Hares go from tree to
    // tree and foxes cross the whole hill in one neat line.
    void makeTrail(Trail& t) {
        const int salt = int(course.id) * 31;
        const auto luck = [&](int k) { return chance(t.i, t.j, salt + k); };
        if (luck(0) > tune.trailChance) return;
        const bool hare = luck(1) < 0.6;
        double x = (t.i + luck(2)) * tune.trailCell, y = (t.j + luck(3)) * tune.trailCell;
        const double across = luck(4) < 0.5 ? 1 : -1;
        double bx = x + 70 * (luck(5) - 0.35), by = y + across * (34 + 34 * luck(6));
        const auto nearest = [&](double& px, double& py) {
            double best = 14;
            Fir found;
            treesNear(px, py, best, [&](const Fir& c) { const double d = std::hypot(c.x - px, c.y - py); if (d < best) { best = d; found = c; } });
            if (found.tall > 0) { px = found.x; py = found.y; }
        };
        if (hare) { nearest(x, y); nearest(bx, by); }
        const double far = std::hypot(bx - x, by - y);
        if (far < 15) return;
        const double ux = (bx - x) / far, uy = (by - y) / far, sway = 1.5 + 3 * luck(7), bends = 1 + int(3 * luck(8));
        const auto at = [&](double d) { const double w = sway * std::sin(d / far * pi * bends) * std::min(1.0, std::min(d, far - d) / 6); return Vec3{x + ux * d - uy * w, y + uy * d + ux * w, 0}; };
        int n = 0;
        for (double d = hare ? 1.2 : 0; d < far - 1.2; ++n) {
            const Vec3 p = at(d), q = at(d + 0.1);
            const double yaw = std::atan2(q.y - p.y, q.x - p.x);
            const auto keep = [&](const Print& f) {
                if (course.featureAt(f.x, f.y) < 0 && course.surfaceAt(f.x, f.y).loose > 0.7) t.prints.push_back(f);
            };
            if (hare) {
                harePrints(p.x, p.y, yaw, keep);
                d += 0.95 + 0.5 * chance(n, t.i, salt + 40 + t.j);
            } else {
                const double foot = n % 2 ? 0.025 : -0.025;
                keep(Print{p.x - std::sin(yaw) * foot, p.y + std::cos(yaw) * foot, yaw, 0.055, 0.05, 0.045});
                d += 0.33;
            }
        }
    }

    // Presses prints into the snow as the ride brings its square of snow over them.
    void layTrails(Snow& snow, double dt) {
        if ((trailWait_ -= dt) > 0) return;
        trailWait_ = 0.12;
        const int ci = int(std::floor(rider_.x / tune.trailCell)), cj = int(std::floor(rider_.y / tune.trailCell));
        for (size_t k = 0; k < trails_.size();) {
            if (std::abs(trails_[k].i - ci) <= 2 && std::abs(trails_[k].j - cj) <= 2) { ++k; continue; }
            std::swap(trails_[k], trails_.back());
            trails_.pop_back();
        }
        for (int i = ci - 2; i <= ci + 2; ++i)
            for (int j = cj - 2; j <= cj + 2; ++j) {
                bool have = false;
                for (const Trail& t : trails_) have = have || (t.i == i && t.j == j);
                if (have) continue;
                trails_.push_back({});
                trails_.back().i = i;
                trails_.back().j = j;
                makeTrail(trails_.back());
            }
        const double reach = Snow::size * Snow::cell / 2 - 0.4;
        for (Trail& t : trails_)
            for (Print& p : t.prints) {
                const double off = std::max(std::fabs(p.x - rider_.x), std::fabs(p.y - rider_.y));
                if (off > reach + 0.8) p.pressed = false;  // the snow there has been forgotten
                else if (off < reach && !p.pressed) { p.pressed = true; snow.print(p.x, p.y, p.yaw, p.halfLong, p.halfWide, p.depth, course); }
            }
    }

    // ---------- the hare ----------
    void moveHare(Snow& snow, double dt) {
        Hare& h = hare_;
        if (h.mode == Hare::Away) {
            if ((h.wait -= dt) > 0) return;
            h.wait = 2;
            const Vec3 at = rider_ + way_ * (24 + speed_);
            const Fir t = pickTree(at.x, at.y, 14, [&](const Fir& c) { return c.tall > 3 && away(c.x, c.y, rider_) > 16; });
            if (t.tall <= 0) return;
            const double turn = std::atan2(rider_.y - t.y, rider_.x - t.x) + random(-0.9, 0.9), out = t.wide * 0.75 + 0.5;
            h.pos = {t.x + out * std::cos(turn), t.y + out * std::sin(turn), 0};
            if (course.featureAt(h.pos.x, h.pos.y) >= 0) return;
            h.pos.z = ground(h.pos.x, h.pos.y);
            h.yaw = random(-pi, pi);
            h.mode = Hare::Still;
            h.to = t;
            return;
        }
        const double off = away(h.pos.x, h.pos.y, rider_);
        const bool behind = (h.pos.x - rider_.x) * way_.x + (h.pos.y - rider_.y) * way_.y < 0;
        if (off > 80 || (h.mode == Hare::Still && behind && off > 25) || h.run > 12) { h = {}; h.wait = tune.hareEvery * random(0.6, 1.6); return; }
        if (h.mode == Hare::Still) {
            h.pos.z = ground(h.pos.x, h.pos.y) + snow.heightAt(h.pos.x, h.pos.y);
            if (speed_ < 1.5 || off > 8 + 0.75 * speed_) return;
            // Off to a tree on its own side of the rider.
            const Vec3 side{-way_.y, way_.x, 0};
            const double across = (h.pos.x - rider_.x) * side.x + (h.pos.y - rider_.y) * side.y < 0 ? -1 : 1;
            const Vec3 at = h.pos + side * (across * 26) + way_ * 14.0;
            const Fir t = pickTree(at.x, at.y, 18, [&](const Fir& c) { return std::hypot(c.x - h.pos.x, c.y - h.pos.y) > 12; });
            h.to = t.tall > 0 ? t : Fir{at.x + side.x * across * 40, at.y + side.y * across * 40, 0, 5, 1, 0};
            h.mode = Hare::Run;
            h.bound = 0;
            h.run = 0;
            h.stride = 1.1;
        }
        h.run += dt;
        const double left = std::hypot(h.to.x - h.pos.x, h.to.y - h.pos.y);
        if (left < h.to.wide * 0.6 + 0.6) {  // behind the tree, and still again
            h.mode = Hare::Still;
            h.run = 0;
            h.pos.z = ground(h.pos.x, h.pos.y);
            return;
        }
        const double jink = left > 9 ? 0.5 * std::sin(h.run * 4.2) : 0;  // it never runs straight
        h.yaw = turnTo(h.yaw, std::atan2(h.to.y - h.pos.y, h.to.x - h.pos.x) + jink, dt * 7);
        const double before = h.bound;
        h.bound += dt * 3.1;
        const double step = h.stride * 3.1 * dt;
        h.pos.x += std::cos(h.yaw) * step;
        h.pos.y += std::sin(h.yaw) * step;
        const double t = h.bound - std::floor(h.bound);
        h.ground = ground(h.pos.x, h.pos.y) + snow.heightAt(h.pos.x, h.pos.y);
        h.pos.z = h.ground + 0.13 * h.stride * 4 * t * (1 - t);
        if (std::floor(h.bound) > std::floor(before)) {
            harePrints(h.pos.x, h.pos.y, h.yaw, [&](const Print& p) { snow.print(p.x, p.y, p.yaw, p.halfLong, p.halfWide, p.depth, course); });
            for (int i = 0; i < 4; ++i)
                snow.sift({h.pos.x, h.pos.y, h.ground + 0.04}, Vec3{std::cos(h.yaw), std::sin(h.yaw), 0} * random(-1.6, 0.4) + Vec3{random(-0.4, 0.4), random(-0.4, 0.4), random(0.4, 1.3)}, random(0.3e-5, 1.5e-5));
            h.stride = std::min(2.7, h.stride + 0.45);
        }
    }

    // ---------- breath ----------
    // Slow at rest, and faster for a while after working hard or falling.
    void puff(const State& s, Snow& snow, double dt) {
        const double work = s.fall != Fall::None ? 1 : clamp(length(s.vel) / 16 + 0.5 * std::min(1.0, s.strain), 0, 1);
        effort_ += (work - effort_) * (1 - std::exp(-dt / (work > effort_ ? 5.0 : 14.0)));
        const double every = 3.6 - 1.9 * effort_, out = 0.75, before = breath_;
        breath_ += dt;
        const int puffs = 8;
        for (int i = 0; i < puffs; ++i) {
            const double at = out * i / puffs;
            if (before <= at && breath_ > at) {
                const double strong = 1 - 0.12 * i;
                for (int k = 0; k < 2; ++k)
                    snow.breath(mouth_, s.vel * (s.fall == Fall::None ? 0.75 : 0) + facing_ * (1.1 * strong) + Vec3{random(-0.35, 0.35), random(-0.35, 0.35), random(0.4, 1.3)});
            }
        }
        if (breath_ > every) breath_ = 0;
    }

    // ---------- a hut with somebody in ----------
    // A thin column of smoke that leans with the wind, seen from far enough off to wonder about.
    void drawSmoke() {
        if (!course.mountain) return;
        constexpr int puffs = 36;
        constexpr double life = 11;  // seconds
        for (const Thing& t : course.mountain->things) {
            if (t.kind != Thing::Hut || away(t.x, t.y, rider_) > 400) continue;
            const double c = std::cos(t.yaw), k = std::sin(t.yaw), beat = clock_ / life * puffs;
            const Vec3 top{t.x - 0.6 * c - 2.0 * k, t.y - 0.6 * k + 2.0 * c, t.z + 3.35};  // its chimney is behind the ridge, to the right
            for (int i = 0; i < puffs; ++i) {
                const double from = std::floor(beat) - i, age = (beat - from) / puffs;  // 0 to 1
                if (age >= 1) continue;
                const int id = int(from) + 100;
                const double r = (0.16 + 0.45 * age) * std::min(1.0, 5 * (1 - age)) * (0.75 + 0.5 * chance(id, 1, 2)), sway = 0.5 * age * std::sin(from * 0.7 + clock_ * 0.5);
                blob(top + Vec3{sway + 2.6 * age * age, 0.6 * sway + 3.4 * age * age, 8.5 * age}, {1, 0, 0}, {0, 0, 1}, {r, r, r * 1.2}, 0.30 + 0.25 * age, 0.26 + 0.25 * age, id);
            }
        }
    }

    // ---------- sound ----------
    void hear(Sound what, const Vec3& at, double loud, double carries) {
        const double k = loud * clamp(1.15 - length(at - rider_) / carries, 0, 1);
        heard[what] = std::max(heard[what], k);
    }
    void call(double dt) {
        if ((callWait_ -= dt) > 0) return;
        callWait_ = tune.callEvery * random(0.5, 1.6);
        for (const Flock& f : flocks_) if (!f.crow && !f.birds.empty() && f.birds[0].mode == Bird::Sit) { hear(Call, f.birds[0].pos, random(0.35, 0.8), 110); return; }
    }

    // ---------- drawing ----------
    void face(Vec3 a, Vec3 b, Vec3 c, const Vec3& out, double tone) {
        Vec3 n = cross(b - c, a - c);
        const double l = length(n);
        if (l < 1e-10) return;
        n = n * (1 / l);
        if (dot(n, out) < 0) { std::swap(b, c); n = n * -1; }
        for (const Vec3& p : {a, b, c}) {
            mesh.indices.push_back(unsigned(mesh.vertices.size()));
            mesh.vertices.push_back({float(p.x), float(p.y), float(p.z), float(n.x), float(n.y), float(n.z), float(tone)});
        }
    }
    void thin(const Vec3& a, const Vec3& b, const Vec3& c, double tone) {  // seen from both sides
        const Vec3 n = cross(b - c, a - c);
        face(a, b, c, n, tone);
        face(a, b, c, n * -1, tone);
    }
    // A round body along f with u up. `rough` other than 0 breaks it up like a lump of snow.
    void blob(const Vec3& at, const Vec3& f, const Vec3& u, const Vec3& half, double above, double below, int rough = 0) {
        const Vec3 r = cross(u, f);
        const size_t first = mesh.vertices.size();
        constexpr int around = 6, rings = 4;
        const auto point = [&](int k, int i) {
            const double a = k * pi / rings, b = (i % around + (k % 2) * 0.5) * 2 * pi / around;
            const double s = rough ? 0.78 + 0.4 * chance(rough, k, k == 0 || k == rings ? 0 : i % around) : 1;
            return at + f * (half.x * std::cos(a) * s) + r * (half.y * std::sin(a) * std::cos(b) * s) + u * (half.z * std::sin(a) * std::sin(b) * s);
        };
        for (int k = 0; k < rings; ++k)
            for (int i = 0; i < around; ++i) {
                const Vec3 a = point(k, i), b = point(k, i + 1), c = point(k + 1, i), d = point(k + 1, i + 1), out = (a + b + c + d) * 0.25 - at;
                const double tone = dot(out, u) < -0.05 * half.z ? below : above;
                // Alternate rings are turned by half a step, so the squares split the other way.
                if (k % 2) { face(a, b, d, out, tone); face(a, d, c, out, tone); } else { face(a, b, c, out, tone); face(b, d, c, out, tone); }
            }
        for (size_t i = first; i < mesh.vertices.size(); ++i) {  // lit as something round, not cut like a stone
            Shape::Vertex& v = mesh.vertices[i];
            const Vec3 d{double(v.x) - at.x, double(v.y) - at.y, double(v.z) - at.z};
            Vec3 n = f * (dot(d, f) / (half.x * half.x)) + r * (dot(d, r) / (half.y * half.y)) + u * (dot(d, u) / (half.z * half.z));
            n = n * (1 / std::max(1e-9, length(n)));
            v.nx = float(n.x); v.ny = float(n.y); v.nz = float(n.z);
        }
    }

    // f, r, u: the bird's own axes. up: how high the wings are, radians.
    void bird(const Vec3& at, const Vec3& f, const Vec3& r, const Vec3& u, double size, double open, double up, double broad, double dark, double belly) {
        blob(at, f, u, {size * 0.34, size * 0.15, size * 0.16}, dark, belly);
        blob(at + f * (size * 0.33) + u * (size * 0.11), f, u, {size * 0.14, size * 0.12, size * 0.12}, dark, dark);
        const Vec3 beak = at + f * (size * 0.56) + u * (size * 0.09), brow = at + f * (size * 0.42) + u * (size * 0.10);
        thin(beak, brow + u * (size * 0.03), brow - u * (size * 0.03), 0.04);
        const Vec3 rump = at - f * (size * 0.28), tail = at - f * (size * 0.72) - u * (size * 0.03);
        const double fan = size * (0.05 + 0.07 * open);
        thin(rump + r * (size * 0.04), rump - r * (size * 0.04), tail + r * fan, dark);
        thin(rump - r * (size * 0.04), tail - r * fan, tail + r * fan, dark);
        for (double side : {-1.0, 1.0}) {
            if (open < 0.05) continue;
            const double half = size * broad * open;
            const Vec3 out = r * (side * std::cos(up)) + u * std::sin(up), tipOut = r * (side * std::cos(up * 0.5)) + u * std::sin(up * 0.5);
            const Vec3 a = at + f * (size * 0.18) + u * (size * 0.08) + r * (side * size * 0.08), b = a - f * (size * 0.34);
            const Vec3 c = a + out * (half * 0.5) + f * (size * 0.05), d = b + out * (half * 0.5);
            const Vec3 tip = c + tipOut * (half * 0.5) - f * (size * 0.22);
            thin(a, b, c, dark);
            thin(b, d, c, dark);
            thin(c, d, tip, dark);
        }
    }

    void drawBird(const Bird& b, bool crow, bool ground_) {
        const double climb = b.mode == Bird::Fly ? std::atan2(b.vel.z, std::max(1.0, std::hypot(b.vel.x, b.vel.y))) * 0.6 : ground_ ? (std::fmod(b.beat + clock_, 1.7) < 0.5 ? -0.5 : 0.25) : crow ? 0.45 : 0.6;
        const double c = std::cos(b.yaw), s = std::sin(b.yaw);
        const Vec3 f{c * std::cos(climb), s * std::cos(climb), std::sin(climb)}, r{-s, c, 0}, u = cross(f, r);
        const double rate = crow ? 3.6 : 11, glide = crow && std::fmod(b.beat, 2.2) > 1.65 ? 0.1 : 1;
        const double up = 0.15 + 0.95 * glide * std::sin(b.beat * 2 * pi * rate);
        const Vec3 at = b.pos + Vec3{0, 0, b.mode == Bird::Fly ? 0 : b.size * 0.16};
        bird(at, f, r, u, b.size, b.open, up, crow ? 1.05 : 0.8, 0.06, crow ? 0.06 : 0.62);
    }

    // One bird of prey turning slow circles over the valley, below the rider as often as not.
    // Sometimes its shadow slides across the run.
    void drawHawk(const Snow& snow) {
        const double t = clock_, turn = t * 0.21, wide = 38 + 8 * std::sin(t * 0.05);
        const Vec3 middle{hawkAt(rider_.x) + 95, 26 * std::sin(t * 0.031 + 1), 0};
        const Vec3 flat{middle.x + wide * std::cos(turn), middle.y + rider_.y * 0.6 + wide * std::sin(turn), 0};
        const Vec3 at{flat.x, flat.y, ground(flat.x, flat.y) * 0.3 + ground(middle.x, middle.y) * 0.7 + 21 + 3 * std::sin(t * 0.17)};
        const double yaw = turn + pi / 2, bank = 0.28;
        const Vec3 f{std::cos(yaw), std::sin(yaw), 0}, in{-std::cos(turn), -std::sin(turn), 0};
        const Vec3 r = in * std::cos(bank) + Vec3{0, 0, -std::sin(bank)}, u = cross(f, r);
        const double beats = std::fmod(t, 17) < 1.6 ? 0.45 * std::sin(t * 2 * pi * 2.1) : 0;
        const size_t from = mesh.indices.size();
        bird(at, f, r, u, 0.62, 1, 0.13 + beats, 1.15, 0.07, 0.3);
        shadow(from, at, snow);
    }
    // Keeps up with the ride in long slow slides, so it seems to stay over one place.
    double hawkX_ = 1e9, hawkClock_ = 0;
    double hawkAt(double x) {
        const double dt = clock_ - hawkClock_;
        hawkClock_ = clock_;
        if (std::fabs(hawkX_ - x) > 160) hawkX_ = x;
        return hawkX_ += (x - hawkX_) * (1 - std::exp(-std::max(0.0, dt) / 9));
    }

    void drawHare(const Hare& h) {
        const bool run = h.mode == Hare::Run;
        const double t = h.bound - std::floor(h.bound), stretch = run ? std::sin(t * pi) : 0, nod = run ? 0.22 * std::cos(t * pi) : 0.12;
        const Vec3 way{std::cos(h.yaw), std::sin(h.yaw), 0}, r{-way.y, way.x, 0}, up{0, 0, 1};
        const Vec3 f = way * std::cos(nod) + up * std::sin(nod), u = cross(f, r);
        const Vec3 at = h.pos + up * (run ? 0.15 : 0.12);
        const double pale = 0.74;
        blob(at, f, u, {0.17 + 0.07 * stretch, 0.10, 0.115 - 0.02 * stretch}, pale, 0.6);
        blob(at - f * 0.11 - u * 0.02, f, u, {0.10, 0.105, 0.10}, pale, 0.6);
        const double look = run ? 0 : 0.5 * std::sin(std::floor(clock_ / 2.3) * 2.1);
        const Vec3 face_ = f * std::cos(look) + r * std::sin(look), head = at + f * (0.19 + 0.06 * stretch) + u * (run ? 0.05 : 0.10);
        blob(head, face_, u, {0.075, 0.05, 0.055}, pale, 0.68);
        const double twitch = !run && std::fmod(clock_, 3.7) < 0.16 ? 0.35 : 0;
        for (double side : {-1.0, 1.0}) {
            const Vec3 root = head - face_ * 0.03 + r * (side * 0.022) + u * 0.04;
            const Vec3 lie = run ? f * -0.75 + u * 0.65 : f * (-0.2 - (side > 0 ? twitch : 0)) + u;
            const Vec3 mid = root + lie * 0.085 + r * (side * 0.012), tip = root + lie * 0.14 + r * (side * 0.015);
            thin(root - r * 0.014, root + r * 0.014, mid + r * 0.018, pale);
            thin(root - r * 0.014, mid + r * 0.018, mid - r * 0.018, pale);
            thin(mid - r * 0.018, mid + r * 0.018, tip, 0.04);  // black ends, all winter
            thin(head + face_ * 0.03 + r * (side * 0.045) + u * 0.022, head + face_ * 0.05 + r * (side * 0.040) + u * 0.018, head + face_ * 0.04 + r * (side * 0.043) + u * 0.034, 0.03);
        }
        // Legs: reaching apart in the air, gathered on the ground.
        const double reach = run ? 0.15 * stretch : 0;
        for (double side : {-1.0, 1.0}) {
            const Vec3 hip = at - f * 0.10 + r * (side * 0.06) - u * 0.05, paw = hip - f * (reach * 1.3) - up * (run ? 0.10 - 0.04 * stretch : 0.06);
            const Vec3 arm = at + f * 0.12 + r * (side * 0.04) - u * 0.05, hand = arm + f * (reach + 0.02) - up * (run ? 0.10 - 0.05 * stretch : 0.07);
            thin(hip + f * 0.04, hip - f * 0.04, paw, 0.66);
            thin(arm + f * 0.02, arm - f * 0.02, hand, 0.66);
        }
    }

    // Somebody on every fourth chair or so going up, with a board hanging off one foot.
    void drawPassengers(double seconds) {
        for (int i = 0; i < scenery.chairCount(); ++i) {
            const double luck = chance(i, int(course.id), 77);
            if (luck > 0.42) continue;
            const Placement p = scenery.chairAt(i, seconds);
            if (std::cos(p.yaw) > 0 || std::hypot(p.x - rider_.x, p.y - rider_.y) > 100) continue;
            const Vec3 f{std::cos(p.yaw), std::sin(p.yaw), 0}, r{-f.y, f.x, 0}, up{0, 0, 1};
            const int people = luck < 0.12 ? 2 : 1;
            for (int k = 0; k < people; ++k) {
                const double side = people == 2 ? (k ? 0.45 : -0.45) : 0.9 * (chance(i, 5, 78) - 0.5), tone = 0.07 + 0.22 * chance(i, k, 79);
                const double swing = 0.22 * std::sin(seconds * (1.5 + 0.7 * chance(i, k, 80)) + i * 2 + k), look = 0.9 * std::sin(std::floor(seconds / 3.1 + i + k * 0.5) * 1.9);
                const Vec3 seat = Vec3{p.x, p.y, p.z} + r * side - up * 2.88 + f * 0.05;
                blob(seat + up * 0.30, up, f * -1, {0.34, 0.21, 0.15}, tone, tone);
                blob(seat + up * 0.74, f * std::cos(look) + r * std::sin(look), up, {0.12, 0.11, 0.13}, 0.05, 0.12);
                for (double leg : {-1.0, 1.0}) {
                    const Vec3 hip = seat + r * (leg * 0.1), knee = hip + f * 0.46, foot = knee - up * 0.46 + f * (swing * (leg > 0 ? 1 : 0.7));
                    limb(hip, knee, 0.075, tone * 0.8);
                    limb(knee, foot, 0.06, tone * 0.8);
                    if (leg > 0) limb(foot - r * 0.72 - up * 0.10 + f * 0.1, foot + r * 0.72 - up * 0.02 - f * 0.1, 0.05, 0.05);
                }
            }
        }
    }
    void limb(const Vec3& a, const Vec3& b, double thick, double tone) {
        const Vec3 along = (b - a) * (1 / length(b - a)), side = std::fabs(along.z) > 0.7 ? Vec3{1, 0, 0} : Vec3{0, 0, 1};
        Vec3 u = side - along * dot(side, along);
        u = u * (1 / length(u));
        const Vec3 v = cross(along, u);
        const Vec3 rim[] = {u * thick, v * thick, u * -thick, v * -thick};
        for (int i = 0; i < 4; ++i) {
            const Vec3 p = rim[i], q = rim[(i + 1) % 4];
            face(a + p, a + q, b + q, p + q, tone);
            face(a + p, b + q, b + p, p + q, tone);
        }
    }

    double litAt(double x, double y) const { return shade_ ? shade_->at(x, y) : 1; }
    // Something pale near the ground is no brighter than the snow round it.
    void dim(size_t from, const Vec3& at) {
        const Vec3 down = fall(at.x, at.y), normal{down.x, down.y, 1};
        const double direct = clamp(dot(normal, toSun_) / length(normal) / toSun_.z, 0, 1) * litAt(at.x, at.y);
        for (size_t i = from; i < mesh.vertices.size(); ++i) mesh.vertices[i].tone *= float(1 - 0.85 * sun_ * (1 - direct));
    }

    // Lays the shadow of the triangles since `from` on the snow, down the sun's rays.
    void shadow(size_t from, const Vec3& at, const Snow& snow) {
        if (sun_ < 0.2) return;  // no edges to it under cloud
        // Where the ray through the middle meets the ground.
        Vec3 g = at;
        for (int i = 0; i < 5; ++i) {
            const double high = at.z - ground(g.x, g.y);
            g = at - toSun_ * (std::max(0.0, high) / toSun_.z);
        }
        const double z = ground(g.x, g.y), off = away(g.x, g.y, rider_);
        if (off > 110 || at.z - z > 60) return;
        const Vec3 down = fall(g.x, g.y);
        const Vec3 normal{down.x, down.y, 1};
        const Vec3 on{g.x, g.y, z + snow.heightAt(g.x, g.y) + 0.02 + 0.0015 * off};
        const double facing = dot(normal, toSun_);
        const double direct = facing / length(normal) / toSun_.z;  // against level snow
        if (facing < 0.05 || sun_ * direct * litAt(g.x, g.y) < 0.15) return;  // that snow is in shade already
        const double tone = 0.8 * (1 - 0.97 * sun_) / (1 - sun_ + sun_ * direct);
        const size_t to = mesh.indices.size();
        for (size_t i = from; i + 2 < to; i += 3) {
            Vec3 p[3];
            for (size_t k = 0; k < 3; ++k) {
                const Shape::Vertex& v = mesh.vertices[mesh.indices[i + k]];
                const Vec3 q{double(v.x), double(v.y), double(v.z)};
                p[k] = q - toSun_ * (dot(q - on, normal) / facing);
            }
            face(p[0], p[1], p[2], normal, tone);
        }
    }
};

}  // namespace board
