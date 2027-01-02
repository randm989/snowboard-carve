// Small living things beside the ride, shared by the browser page and Unreal: birds that leave one
// tree for another, snow that drops off branches, a hare, now and then a bear, prints, breath in the
// cold, people on the lift. It reads the ride and never changes it. Whatever lands or walks goes through Snow.h, so its
// marks are real snow. Axes and units as in Courses.h. Standard C++17.
//
// Everything here should be missable: rare, small, and off to the side of where the rider looks.
#pragma once
#include "SlideWall.h"
#include "Blasts.h"
#include "Gusts.h"
#include "RiderPose.h"
#include "Scenery.h"
#include "Skin.h"
#include "Snow.h"
#include <unordered_map>

namespace board {

struct LifeTuning {
    int flocks = 2;                // of small birds near the rider; there is also one crow
    double shedEvery = 9;          // s between lumps of snow that fall by themselves
    double hareEvery = 50;         // s between hares
    double bearEvery = 110;        // s between bears, on the hills that have them
    double callEvery = 32;         // s between bird calls
    double rollEvery = 11;         // s between snowballs that start down a steep, sunny slope
    double rollChance = 0.35;      // share of the trailCell squares with old ones, where it is steep and sunny enough
    double trailCell = 56;         // m; the hill is split into squares this big,
    double trailChance = 0.5;      // and this share of them has an animal's trail
};

class Life {
public:
    // Everything to draw, made again by each draw(). Tones as in Scenery.h. Let the engine
    // cast its shadow, like the rider's: one laid on the snow gets an outline and darkens shade twice.
    Shape mesh;
    LifeTuning tune;
    Gusts gusts;
    Blasts* blasts = nullptr;  // the host's, on a hill with dynamite: drawn and heard from here
    // Clouds that come together in the way of somebody who falls off the land (Gone.h), so that they fall into the sky: from where, which way, and for how many s.
    void bank(const Vec3& from, const Vec3& way, double age) { bankFrom_ = from; bankWay_ = way; bankAge_ = age; }
    double rattled = 0;  // how loud the trees near the rider are in one, 0 to 1
    // What the gusts blow at the rider, m/s. For the scarf and the sound: nothing pushes the ride.
    Vec3 wind() const { return gusts.wind(rider_.x, rider_.y); }

    // How loud each was since the last hush(), 0 to 1.
    enum Sound { Flutter, Flump, Call, Bang, Crack, SoundCount };
    double heard[SoundCount] = {};
    void hush() { for (double& h : heard) h = 0; }

    // Models to stand in for the animals made of round shapes here, as Scenery::give is for things. See Skin.h.
    enum Animal { BearSkin, HareSkin, AnimalCount };
    static bool give(Animal which, const uint8_t* data, size_t size) { return skins()[which].read(data, size); }

    Life(const Course& c, const Scenery& s) : course(c), scenery(s) {
        for (const TreePlace& t : s.trees) {
            const Fir fir{t.x, t.y, t.z, tallOf(t.kind) * t.scale, wideOf(t.kind) * t.scale, t.kind};
            squares_[square(fir.x, fir.y)].push_back(fir);
        }
        seed_ += uint32_t(c.id) * 7919u;
        leaveThings();
    }

    // The light it all stands in. shade may be null, for full sun everywhere.
    void setLight(const Daylight& day, const ShadeMap* shade) { toSun_ = day.toSun(); sun_ = day.sun; shade_ = shade; }

    // Which animals are at the special jumps changes with this. A host gives another number each time; without one every ride is alike, for the tests.
    void shuffle(uint32_t with) { guestSeed_ ^= with * 2654435761u; }
    enum Guest { NoGuest, Birds, Ravens, Eagle, BearThere, GuestCount };
    Guest guest() const { return guest_; }     // who came to the special jump ahead
    void guestNow(Guest who) { wished_ = who; }  // for tests and filming: the next one brings these
    // The middle of them, or nowhere.
    bool guestPlace(Vec3& at) const {
        if (guest_ == Eagle) { at = eagle_; return eagleOn_; }
        if (guest_ == BearThere) { at = bearPlace(); return !bears_.empty(); }
        if (guests_.birds.empty()) return false;
        at = {};
        for (const Bird& b : guests_.birds) at = at + b.pos * (1.0 / double(guests_.birds.size()));
        return true;
    }

    // Where animals are to be seen just now, one place for a flock. For the photographers, who like to have them in the picture.
    void wild(std::vector<Vec3>& out) const {
        out.clear();
        Vec3 at;
        if (guest_ != BearThere && guestPlace(at)) out.push_back(at);
        for (const Flock& f : flocks_) {
            at = {};
            int up = 0;
            for (const Bird& b : f.birds) if (b.mode == Bird::Fly || f.home.open) { at = at + b.pos; ++up; }
            if (up) out.push_back(at * (1.0 / up));
        }
        for (const Bear& b : bears_) out.push_back(b.pos + Vec3{0, 0, 0.6});
        if (hare_.mode != Hare::Away) out.push_back(hare_.pos);
    }

    // The rider has just been put somewhere.
    void reset(const State& s) {
        flocks_.clear();
        guests_ = {};
        guest_ = NoGuest;
        host_ = -1;
        eagleOn_ = false;
        lumps_.clear();
        trails_.clear();
        hare_ = {};
        hare_.wait = random(8, 25);
        bears_.clear();
        bearPrints_.clear();
        bearWait_ = random(3, 45);
        lastBrushed_ = {};
        shedWait_ = random(1.5, 4);
        callWait_ = random(6, 20);
        gusts.clear();
        rattled = 0;
        rollWait_ = rollLuck(2, 7);
        rollPrints_.clear();
        for (Left& t : left_) t.gone = false;
        for (Print& p : playPrints_) p.pressed = false;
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
        for (Print& p : bearPrints_) p.pressed = false;
        for (Print& p : playPrints_) p.pressed = false;
        for (Print& p : rollPrints_) p.pressed = false;
        lumps_.clear();
    }

    // Where the rider breathes out, and which way. Call before update, with the pose just drawn.
    void breathe(const rider::Animator& a, const State& s) {
        const rider::BonePose& head = a.pose[size_t(rider::Head)];
        const Vec3 right = cross(s.up, s.heading), front = head.turn * Vec3{0, 1, -0.1};
        const auto world = [&](const Vec3& v) { return s.heading * v.x + right * v.y + s.up * v.z; };
        facing_ = world(front);
        mouth_ = s.pos + world(head.pos) + facing_ * 0.15 + s.up * 0.06;
        held_ = a.panel.on;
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
        banged_ = 0;
        if (blasts) std::swap(banged_, blasts->bang);
        heard[Bang] = std::max(heard[Bang], banged_);
        if (blasts) { heard[Crack] = std::max(heard[Crack], blasts->snaps.crack); blasts->snaps.crack = 0; }
        for (Flock& f : flocks_) moveFlock(f, snow, dt);
        moveGuests(s, snow, dt);
        shed(snow, dt);
        startRoller(dt);
        moveLumps(snow, dt);
        moveHare(snow, dt);
        moveBears(snow, dt);
        blow(snow, dt);
        passThings();
        layTrails(snow, dt);
        if (!course.cabin.inside) puff(s, snow, dt);  // close to the camera in there, it would hide their face
        rush(s, snow, dt);
        call(dt);
        share();
    }

    // Builds `mesh`. snow: what the feet stand on. liftSeconds: the clock the chairs are drawn by.
    void draw(const Snow& snow, double liftSeconds) {
        mesh.vertices.clear();
        mesh.indices.clear();
        for (const Flock& f : flocks_) for (const Bird& b : f.birds) if (length(b.pos - rider_) < 140) {
            drawBird(b, f.crow, f.home.open);
        }
        for (const Bird& b : guests_.birds) if (length(b.pos - rider_) < 140) drawBird(b, guests_.crow, guests_.home.open);
        if (eagleOn_) drawEagle();
        drawHawk();
        for (const Gusts::Swirl& s : gusts.swirls) drawSwirl(s);
        for (const Lump& l : lumps_) if (l.wait <= 0) drawLump(l);
        for (const Trail& t : trails_) for (const Lump& l : t.balls) if (away(l.pos.x, l.pos.y, rider_) < 45) drawLump(l);
        if (hare_.mode != Hare::Away) {
            const size_t from = mesh.indices.size();
            drawHare(hare_);
            dim(from, hare_.pos);
        }
        for (const Left& t : left_) if (!t.gone && away(t.pos.x, t.pos.y, rider_) < 130) {
            const size_t from = mesh.indices.size();
            drawThing(t, snow);
            if (t.kind == Left::Snowman) dim(from, t.pos);
        }
        for (const Bear& b : bears_) if (away(b.pos.x, b.pos.y, rider_) < 130) {
            drawBear(b, snow);
        }
        if (blasts) drawBlasts();
        drawSlide();
        drawBank();
        drawBurial();
        drawPassengers(liftSeconds);
        drawSmoke();
        drawMadeSnow();
    }

    // For tests.
    int flying() const { int n = 0; for (const Flock& f : flocks_) for (const Bird& b : f.birds) n += b.mode == Bird::Fly; return n; }
    int sitting() const { int n = 0; for (const Flock& f : flocks_) for (const Bird& b : f.birds) n += b.mode == Bird::Sit; return n; }
    int rolling() const { int n = 0; for (const Lump& l : lumps_) n += l.wait <= 0 && l.grows; return n; }
    Vec3 rollPlace() const { for (const Lump& l : lumps_) if (l.wait <= 0 && l.grows) return l.pos; return {}; }
    double rollSize() const { for (const Lump& l : lumps_) if (l.wait <= 0 && l.grows) return l.radius; return 0; }
    int rested() const { int n = 0; for (const Trail& t : trails_) n += int(t.balls.size()); return n; }
    Vec3 restPlace() const {  // the nearest snowball that has stopped
        Vec3 best;
        double off = 1e9;
        for (const Trail& t : trails_) for (const Lump& l : t.balls) if (away(l.pos.x, l.pos.y, rider_) < off) { off = away(l.pos.x, l.pos.y, rider_); best = l.pos; }
        return best;
    }
    void rollNow() { rollWait_ = 0; }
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
    std::vector<int> emptyAlso;  // and others
    int emptyChair = -1;  // drawn by somebody else: the player's own, from LiftRide
    void hareNow() { hare_.wait = 0; }
    int bearCount() const { return int(bears_.size()); }
    Vec3 bearPlace() const { return bears_.empty() ? Vec3{} : bears_[0].pos; }
    int bearDoing() const { return bears_.empty() ? -1 : int(bears_[0].mode); }
    int thingCount() const { int n = 0; for (const Left& t : left_) n += !t.gone; return n; }
    Vec3 thingPlace(int i) const { return size_t(i) < left_.size() ? left_[size_t(i)].pos : Vec3{}; }
    void gustNow() { gusts.now(); }
    void bearTo(double x, double y) {  // the first one, and any cubs with it
        if (bears_.empty()) return;
        const Vec3 by{x - bears_[0].pos.x, y - bears_[0].pos.y, 0};
        for (Bear& b : bears_) { b.pos = b.pos + by; b.pos.z = ground(b.pos.x, b.pos.y); }
    }
    void bearNow(int doing = -1) { if (bears_.empty()) bearWait_ = 0; bearWish_ = doing; }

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
        bool grows = false;  // damp enough to pick up the snow it rolls over
        Fir from;  // the tree it is coming down
        uint32_t id = 0;
    };
    struct Hare {
        enum Mode { Away, Still, Run } mode = Away;
        Vec3 pos;
        double yaw = 0, wait = 0, bound = 0, stride = 0, ground = 0, run = 0;
        Fir to;
    };
    // Bears sit about, nose in the snow, roll on their backs, amble on, and now and then run for the
    // joy of it. They want nothing from the rider and keep off the way ahead. Cubs follow the first.
    struct Bear {
        enum Mode { Sit, Nose, Rest, Roll, Walk, Run } mode = Sit;
        Vec3 pos;                       // on the snow, under its middle
        double yaw = 0, aim = 0;        // the way it faces, and wants to
        double size = 1, tone = 0.08;
        double wait = 0, speed = 0, step = 0;  // s left of this, m/s, and strides taken
        double sit = 0, low = 0, over = 0, nose = 0;  // how far into each posture, 0 to 1
        double look = 0, puff = 0, clock = 0;
        mutable Vec3 muzzle;            // where it was last drawn
        bool lively = false, bothered = false;
    };
    // Left by people: a snowman, a lost mitten put up on a stick where its owner might see it.
    struct Left { enum Kind { Snowman, Mitten } kind; Vec3 pos; double yaw, size; bool gone; };
    struct Print { double x, y, yaw, halfLong, halfWide, depth; bool pressed = false; };
    struct Trail { int i = 0, j = 0; std::vector<Print> prints; std::vector<Lump> balls; };

    static constexpr double pi = 3.14159265358979;
    static constexpr double squareSize = 16;
    const Course& course;
    const Scenery& scenery;
    std::unordered_map<int64_t, std::vector<Fir>> squares_;  // on the mountain the trees come from Mountain.h
    std::vector<Flock> flocks_;
    std::vector<Lump> lumps_;
    std::array<std::vector<Shape::Vertex>, 4> billows_;
    SlideWall wall_;
    std::vector<Trail> trails_;
    Hare hare_;
    std::vector<Bear> bears_;
    std::vector<Print> bearPrints_, rollPrints_;
    double rollWait_ = 0;
    double bearWait_ = 0;
    int bearWish_ = -1;
    std::vector<Left> left_;
    std::vector<Print> playPrints_;
    Fir lastBrushed_;
    Vec3 bankFrom_, bankWay_;
    double bankAge_ = 0;
    Vec3 rider_, way_{1, 0, 0}, toSun_{0, 0, 1}, mouth_, facing_;
    const ShadeMap* shade_ = nullptr;
    double sun_ = 0, speed_ = 0, clock_ = 0, banged_ = 0;
    double floodWait_ = 0, rushWait_ = 0, sprayWait_ = 0, shedWait_ = 0, brushWait_ = 0, kickWait_ = 0, skid_ = 0, callWait_ = 0, trailWait_ = 0, breath_ = 0, effort_ = 0;
    bool held_ = false;
    Flock guests_;
    Guest guest_ = NoGuest, wished_ = NoGuest;
    int host_ = -1;  // the photographer whose jump is next
    bool eagleOn_ = false;
    double eagleT_ = 0, eagleUp_ = 0;
    Vec3 eagle_, eagleWay_;
    uint32_t guestSeed_ = 77;
    double guestLuck() { guestSeed_ = guestSeed_ * 1664525u + 1013904223u; return double(guestSeed_ >> 8) / 16777216.0; }
    double guestLuck(double lo, double hi) { return lo + (hi - lo) * guestLuck(); }
    uint32_t seed_ = 11, rollSeed_ = 23, nextId_ = 0;

    double random() { seed_ = seed_ * 1664525u + 1013904223u; return double(seed_ >> 8) / 16777216.0; }
    double rollLuck(double lo, double hi) { rollSeed_ = rollSeed_ * 1664525u + 1013904223u; return lo + (hi - lo) * double(rollSeed_ >> 8) / 16777216.0; }  // its own, so that the birds do not depend on snowballs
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
            if (!f.crow && spot.x < course.length && std::fabs(spot.y) < course.halfWidth && clear(spot.x, spot.y)) settle(f, {spot.x, spot.y, ground(spot.x, spot.y), 1, 1, 0, true});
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
            const bool scared = (banged_ > 0.2 && off < 90) || (speed_ > 1.5 && off < (f.home.open ? 11 : f.crow ? 9 : 6) + (f.home.open ? 1.5 : 0.8) * speed_);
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

    // ---------- the special jumps ----------
    // A few photographers have a jump where animals are about more often (Photographer::lucky). They are there before the rider is, and do
    // what they would anyway: birds sit by the lip and go up as somebody comes off it, an eagle glides by behind, a bear looks on. Luck is
    // drawn once for each ride past, with its own numbers, so that nothing else on the hill changes.
    void moveGuests(const State& s, Snow& snow, double dt) {
        const auto& all = course.photographers();
        if (host_ < 0) {
            for (size_t i = 0; i < all.size(); ++i) {
                const Photographer& p = all[i];
                const double on = p.wildX - s.pos.x;
                if (p.lucky <= 0 || on < 4 || on > 85 || std::fabs(s.pos.y - p.wildY) > 50) continue;
                host_ = int(i);
                guest_ = NoGuest;
                const double luck = guestLuck(), which = guestLuck();
                const bool den = p.denX != 0 && bears_.empty();
                if (wished_ != NoGuest) guest_ = wished_;
                else if (luck < p.lucky) guest_ = which < 0.3 ? Birds : which < 0.62 ? Ravens : which < 0.85 || !den ? Eagle : BearThere;
                wished_ = NoGuest;
                guests_ = {};
                eagleOn_ = false;
                if (guest_ == Birds || guest_ == Ravens) {
                    guests_.crow = guest_ == Ravens;
                    guests_.home = {p.wildX, p.wildY, ground(p.wildX, p.wildY), 1, 1, 0, true};
                    guests_.birds.assign(size_t(guests_.crow ? guestLuck(2, 4.99) : guestLuck(6, 11.99)), {});
                    for (Bird& b : guests_.birds) {
                        const double turn = guestLuck(-pi, pi), out = (guests_.crow ? 2.6 : 2.0) * std::sqrt(guestLuck());
                        b.pos = {p.wildX + out * std::cos(turn), p.wildY + out * std::sin(turn), 0};
                        b.pos.z = ground(b.pos.x, b.pos.y) + 0.01;
                        b.to = {b.pos, guestLuck(-pi, pi)};
                        b.yaw = b.to.yaw;
                        b.wait = guestLuck(0, 3);
                        b.size = guests_.crow ? guestLuck(0.42, 0.5) : guestLuck(0.18, 0.23);
                        b.beat = guestLuck();
                    }
                }
                if (guest_ == Eagle) { eagleOn_ = true; eagleT_ = -on / std::max(2.0, s.vel.x) - 0.5; eagleUp_ = guestLuck(1.5, 4); const double a = guestLuck(-0.5, 0.5); eagleWay_ = {std::cos(a) * 11, std::sin(a) * 11, -0.9}; }
                if (guest_ == BearThere) {
                    Bear b;
                    b.pos = {p.denX, p.denY, ground(p.denX, p.denY)};
                    b.yaw = b.aim = std::atan2(p.wildY - p.denY, p.wildX - p.denX);  // to see who comes
                    b.size = guestLuck(0.95, 1.15);
                    b.tone = guestLuck(0.17, 0.27);
                    begin(b, Bear::Sit);
                    b.wait = 60;
                    b.sit = 1;
                    bears_.push_back(b);
                }
                break;
            }
            if (host_ < 0) return;
        }
        const Photographer& p = all[size_t(host_)];
        const double on = p.wildX - s.pos.x, v = std::max(2.0, s.vel.x);
        const bool off = s.airborne && s.airTime > 0.04 && s.pos.x > p.x0 && s.pos.x < p.x1 && std::fabs(on) < 25;
        if (!guests_.birds.empty()) {
            if (!guests_.leaving && (off || on < 0.45 * v || away(p.wildX, p.wildY, s.pos) < 2.5)) {
                guests_.leaving = true;
                const double aside = p.wildY < p.y ? -1 : 1;  // away from the camera, and on beside the rider
                hear(Flutter, guests_.birds[0].pos, 0.9, 35);
                for (Bird& b : guests_.birds) {
                    b.mode = Bird::Startled;
                    b.wait = guestLuck(0, 0.22);
                    b.vel = {guestLuck(2, 4) + 0.3 * v, aside * guestLuck(-0.5, 1.5), guestLuck(3.2, 5.2)};
                    b.drift = {guestLuck(-1.5, 1.5), guestLuck(-1.5, 1.5), guestLuck(0, 1.8)};
                    b.to.at = {p.wildX + guestLuck(60, 80), p.wildY + aside * guestLuck(15, 45), 0};
                    b.to.at.z = ground(p.wildX, p.wildY) + guestLuck(2, 9);
                }
            }
            for (Bird& b : guests_.birds) moveBird(b, guests_.crow, guests_.home.open, snow, dt);
        }
        if (eagleOn_) {
            // It passes the lip a moment after the rider leaves it, so it comes sooner or later as they ride faster or slower.
            eagleT_ += dt * (on > 0 && !off ? clamp(1 + 1.5 * (-on / v - 0.5 - eagleT_), 0.4, 1.9) : 1);
            eagle_ = Vec3{p.wildX + 2, p.wildY, ground(p.wildX, p.wildY) + eagleUp_} + eagleWay_ * eagleT_;
            eagle_.z = std::max(eagle_.z, ground(eagle_.x, eagle_.y) + 2.5);
            if (eagleT_ > 12) eagleOn_ = false;
        }
        if (on < -60 || on > 110) { guests_ = {}; guest_ = NoGuest; eagleOn_ = false; host_ = -1; }
    }
    void drawEagle() {
        const Vec3 f = unit(eagleWay_), r = unit(cross({0, 0, 1}, f)), u = cross(f, r);
        const double beats = std::fmod(clock_, 5) < 0.9 ? 0.4 * std::sin(clock_ * 2 * pi * 1.9) : 0;
        bird(eagle_, f, r, u, 0.72, 1, 0.13 + beats, 1.2, 0.06, 0.2);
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
        l.vel = l.vel + down * (6.5 * dt) - l.vel * ((1.1 / std::max(0.3, speed) + (l.grows ? 0.8 : 0.25)) * dt);
        l.vel.z = 0;
        l.pos = l.pos + l.vel * dt;
        l.pos.z = ground(l.pos.x, l.pos.y) + snow.heightAt(l.pos.x, l.pos.y) + l.radius * 0.6;
        l.turn = std::atan2(l.vel.y, l.vel.x) + pi / 2;
        l.roll -= speed / l.radius * dt;
        l.marked += speed * dt;
        if (l.grows) l.radius = std::min(biggest, l.radius + growth * speed * dt);
        if (l.marked > l.radius * (l.grows ? apart : 1.7)) {
            l.marked = 0;
            const double yaw = std::atan2(l.vel.y, l.vel.x);
            if (l.grows) {  // its trail is still there when the rider comes back
                if (rollPrints_.size() >= 600) rollPrints_.erase(rollPrints_.begin(), rollPrints_.begin() + 100);
                rollPrints_.push_back(dent(l.pos.x, l.pos.y, yaw, l.radius));
            } else {
                snow.print(l.pos.x, l.pos.y, yaw, l.radius * 1.1, l.radius * 0.8, l.radius * 0.45, course);
            }
        }
        if (std::hypot(l.vel.x, l.vel.y) > 0.35 && l.age < (l.grows ? 14 : 7) && away(l.pos.x, l.pos.y, rider_) < 40 && course.featureAt(l.pos.x, l.pos.y) < 0) return false;
        snow.rest(l.pos.x, l.pos.y, l.radius, volumeOf(l));
        return true;
    }

    // ---------- snowballs that start by themselves ----------
    // Sun loosens the snow on a steep slope. A bit drops off a tree or a hump, rolls, and picks up
    // more as it goes, until it is too heavy for the slope or the slope ends.
    // It is never quite round, so it presses hard once a turn and leaves a row of dents.
    static constexpr double growth = 0.0065, biggest = 0.17;  // m of radius for each metre rolled, and at most
    static constexpr double apart = 3.0;                      // from one dent to the next, in radii
    static Print dent(double x, double y, double yaw, double radius) { return {x, y, yaw, radius * 1.15, radius * 0.7, radius * 0.24}; }
    // Steep, loose, in the sun, and away from where people ride.
    bool sheds(double x, double y) const {
        if (sun_ <= 0.05 || x < 5 || x > course.length - 10 || !clear(x, y)) return false;
        if (course.mountain ? course.mountain->packed(x, y) > 0.1 : std::fabs(y - course.trackCentre(x)) < 0.8 * course.trackHalf(x)) return false;
        const Vec3 down = fall(x, y);
        return length(down) > 0.25 && dot(Vec3{down.x, down.y, 1}, toSun_) / std::sqrt(1 + dot(down, down)) > 0.8 * toSun_.z && litAt(x, y) > 0.5;
    }
    void startRoller(double dt) {
        if ((rollWait_ -= dt) > 0) return;
        rollWait_ = 0.7;  // look again soon, if this is no place for it
        const double side = rollLuck(0, 1) < 0.5 ? -1 : 1, on = rollLuck(6, 14) + speed_ * 1.2, off = side * rollLuck(4, 11);
        const double x = rider_.x + way_.x * on - way_.y * off, y = rider_.y + way_.y * on + way_.x * off;
        if (!sheds(x, y) || lumps_.size() > 18) return;
        rollWait_ = tune.rollEvery * rollLuck(0.5, 1.6);
        for (int i = 0, n = 1 + int(rollLuck(0, 2.4)); i < n; ++i) {
            const uint32_t birds = seed_;
            dropLump({x + rollLuck(-0.6, 0.6), y + rollLuck(-0.6, 0.6), ground(x, y)}, fall(x, y) * 2.0 + Vec3{rollLuck(-0.2, 0.2), rollLuck(-0.2, 0.2), 0}, rollLuck(0.025, 0.05), i * rollLuck(0.2, 0.9));
            seed_ = birds;
            lumps_.back().rolling = lumps_.back().grows = true;
        }
    }
    // Those that came down earlier, the same on every ride: a few side by side, each at the end of its trail.
    void addRolled(Trail& t) const {
        for (int k = 0; k < 3; ++k) {
            const auto luck = [&](int n) { return chance(t.i, t.j, 5000 + int(course.id) * 31 + k * 97 + n); };
            const double x0 = (t.i + luck(1)) * tune.trailCell, y0 = (t.j + luck(2)) * tune.trailCell;
            if (luck(0) > tune.rollChance || !sheds(x0, y0)) continue;
            for (int b = 0, n = 2 + int(luck(3) * 3); b < n; ++b) {
                Lump l;
                double x = x0 + 5 * (luck(10 + b) - 0.5), y = y0 + 5 * (luck(20 + b) - 0.5), marked = 0;
                Vec3 way = fall(x, y);
                l.radius = 0.03 + 0.03 * luck(30 + b);
                const double far = 6 + 14 * luck(40 + b);
                for (double gone = 0; gone < far;) {
                    const Vec3 down = fall(x, y);
                    if (length(down) < 0.17 || !clear(x, y)) break;
                    way = way * 0.7 + down * 0.3;
                    const double wander = 0.16 * std::sin(gone * (0.7 + 0.6 * luck(70 + b)) + 6 * luck(80 + b));  // and wobbles
                    way = way + Vec3{-way.y, way.x, 0} * wander;
                    const double step = 0.3, l1 = 1 / length(way), yaw = std::atan2(way.y, way.x);
                    for (double s = 0; s < step; s += l.radius * apart - marked, marked = 0) {
                        if (s + l.radius * apart - marked > step) { marked += step - s; break; }
                        const double at = s + l.radius * apart - marked;
                        t.prints.push_back(dent(x + way.x * l1 * at, y + way.y * l1 * at, yaw, l.radius));
                    }
                    x += way.x * l1 * step;
                    y += way.y * l1 * step;
                    gone += step;
                    l.radius = std::min(biggest, l.radius + growth * step);
                    l.turn = yaw + pi / 2;
                }
                if (t.prints.empty() || l.radius < 0.06 || !clear(x, y)) continue;
                l.pos = {x, y, ground(x, y) + l.radius * 0.55};
                l.roll = 6 * luck(50 + b);
                l.id = uint32_t(1 + 1000 * luck(60 + b));
                t.balls.push_back(l);
            }
        }
    }
    void drawLump(const Lump& l) {
        const size_t from = mesh.indices.size();
        const Vec3 f{std::cos(l.turn), std::sin(l.turn), 0}, u{-f.y * std::sin(l.roll), f.x * std::sin(l.roll), std::cos(l.roll)};
        blob(l.pos, f, u, {l.radius, l.radius * 0.85, l.radius * 0.8}, 0.93, 0.93, int(l.id), l.radius > 0.07 && away(l.pos.x, l.pos.y, rider_) < 15 ? 2 : 1);
        dim(from, l.pos);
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
        bool made = false;  // one square at a time, except at the start: they begin well out of sight
        const bool first = trails_.empty();
        for (int i = ci - 2; i <= ci + 2; ++i)
            for (int j = cj - 2; j <= cj + 2; ++j) {
                bool have = made && !first;
                for (const Trail& t : trails_) have = have || (t.i == i && t.j == j);
                if (have) continue;
                trails_.push_back({});
                trails_.back().i = i;
                trails_.back().j = j;
                makeTrail(trails_.back());
                addRolled(trails_.back());
                made = true;
            }
        for (Trail& t : trails_) press(t.prints, snow);
        press(bearPrints_, snow);
        press(playPrints_, snow);
        press(rollPrints_, snow);
    }
    void press(std::vector<Print>& prints, Snow& snow) const {
        const double reach = Snow::size * Snow::cell / 2 - 0.4;
        for (Print& p : prints) {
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

    // ---------- bears ----------
    // Not where people learn, nor among the park's metal and gates, nor above the trees.
    bool hasBears() const { return !course.treeless() && course.id != CourseId::BunnyHill && course.id != CourseId::FallingLeaf && course.id != CourseId::Park && course.id != CourseId::BigPark && course.id != CourseId::BigParkTwo && course.id != CourseId::ParkAvenue && course.id != CourseId::BoarderCross; }
    bool wild(double x, double y) const {
        if (!clear(x, y) || length(fall(x, y)) > 0.75) return false;
        return course.mountain ? course.mountain->groomed(x, y) < 0.05 : std::fabs(y - course.trackCentre(x)) > 7;
    }
    // Which side of the rider's way it is on, and how far off that line and along it.
    struct Beside { Vec3 out; double off, along; };
    Beside beside(const Vec3& at) const {
        const Vec3 side{-way_.y, way_.x, 0}, d{at.x - rider_.x, at.y - rider_.y, 0};
        const double off = dot(d, side);
        return {side * (off < 0 ? -1.0 : 1.0), std::fabs(off), dot(d, way_)};
    }

    void arrive() {
        const Vec3 at = rider_ + way_ * (56 + speed_);
        const Fir t = pickTree(at.x, at.y, 28, [&](const Fir& c) { return c.tall > 4 && away(c.x, c.y, rider_) > 48 && beside({c.x, c.y, 0}).off < 26; });
        const double turn = std::atan2(rider_.y - t.y, rider_.x - t.x) + random(-1.3, 1.3), out = t.wide + 2.8;
        Vec3 spot{t.x + out * std::cos(turn), t.y + out * std::sin(turn), 0};
        // On the mountain some clearings away from the runs always have one, for whoever goes looking.
        bool found = false;
        if (course.mountain) for (size_t i = 0; i < course.mountain->quiet.size(); i += 2) {
            const auto& q = course.mountain->quiet[i];
            const double off = away(q.x, q.y, rider_);
            if (off > 45 && off < 105) { spot = {q.x, q.y, 0}; found = true; break; }
        }
        if (!found && (t.tall <= 0 || !wild(spot.x, spot.y) || beside(spot).off < 6)) return;
        spot.z = ground(spot.x, spot.y);
        const int cubs = random() < 0.3 ? 1 + int(random() < 0.4) : 0;
        const double tone = random(0.17, 0.27), yaw = random(-pi, pi);
        for (int i = 0; i <= cubs; ++i) {
            Bear b;
            const double round = yaw + 2.2 * i;
            b.pos = i ? spot + Vec3{std::cos(round), std::sin(round), 0} * 2.5 : spot;
            b.pos.z = ground(b.pos.x, b.pos.y);
            b.yaw = b.aim = i ? random(-pi, pi) : yaw;
            b.size = i ? random(0.42, 0.5) : random(0.9, 1.1);
            b.tone = i ? tone + 0.03 : tone;
            b.lively = !i && random() < 0.4;
            b.clock = random(0, 50);
            begin(b, i ? Bear::Sit : random() < 0.6 ? Bear::Sit : random() < 0.4 ? Bear::Roll : Bear::Rest);
            b.sit = b.mode == Bear::Sit;
            b.low = b.mode != Bear::Sit;
            b.over = b.mode == Bear::Roll;
            bears_.push_back(b);
        }
        // The way it came, so that there are tracks to follow to it.
        bearPrints_.clear();
        Vec3 p = spot;
        double back = std::atan2(t.y - spot.y, t.x - spot.x) + (random() < 0.5 ? 1.4 : -1.4), bend = random(-0.05, 0.05);
        for (int n = 0; n < 90; ++n) {
            back += bend + 0.08 * std::sin(n * 0.21);
            p = p + Vec3{std::cos(back), std::sin(back), 0} * 0.34;
            const double side = n % 2 ? 0.2 : -0.2;
            leave({p.x - std::sin(back) * side, p.y + std::cos(back) * side, back + pi, 0.15, 0.11, 0.075});
        }
    }
    void leave(const Print& p) {
        if (!clear(p.x, p.y)) return;
        if (bearPrints_.size() >= 500) bearPrints_.erase(bearPrints_.begin(), bearPrints_.begin() + 100);
        bearPrints_.push_back(p);
    }
    void begin(Bear& b, Bear::Mode m) {
        static const double least[] = {9, 4, 12, 5, 5, 4}, most[] = {24, 9, 30, 9, 11, 7};
        b.mode = m;
        b.wait = random(least[m], most[m]);
        const double k = b.size;
        if (m == Bear::Sit) leave({b.pos.x - 0.4 * k * std::cos(b.yaw), b.pos.y - 0.4 * k * std::sin(b.yaw), b.yaw, 0.38 * k, 0.36 * k, 0.10 * k});
        if (m == Bear::Rest || m == Bear::Roll) leave({b.pos.x, b.pos.y, b.yaw, 0.85 * k, 0.42 * k, 0.12 * k});
    }

    void moveBears(Snow& snow, double dt) {
        if (bears_.empty()) {
            if (!hasBears() || (bearWait_ -= dt) > 0) return;
            bearWait_ = 1.5;  // and look again, if there is no good place
            arrive();
            return;
        }
        const Beside lead = beside(bears_[0].pos);
        const double off = away(bears_[0].pos.x, bears_[0].pos.y, rider_);
        if (off > 125 || (lead.along < 0 && off > 60)) {
            bears_.clear();
            bearWait_ = tune.bearEvery * random(0.6, 1.6);
            return;
        }
        for (size_t i = 0; i < bears_.size(); ++i) moveBear(bears_[i], i ? &bears_[0] : nullptr, i, snow, dt);
    }

    void moveBear(Bear& b, const Bear* mother, size_t number, Snow& snow, double dt) {
        const double k = b.size, near = away(b.pos.x, b.pos.y, rider_);
        const Beside from = beside(b.pos);
        const double outward = std::atan2(from.out.y, from.out.x), along = std::atan2(way_.y, way_.x);
        b.clock += dt;
        b.wait -= dt;
        if (mother) {  // keeps close, a little behind, and plays when she stops
            const double round = mother->yaw + pi + (number % 2 ? 0.55 : -0.7);
            const Vec3 to = mother->pos + Vec3{std::cos(round), std::sin(round), 0} * (2.5 * mother->size) - b.pos;
            const double gap = std::hypot(to.x, to.y);
            if (gap > (b.speed > 0.1 ? 0.5 : 1.6)) {
                b.aim = std::atan2(to.y, to.x);
                const Bear::Mode m = gap > 3.5 || mother->mode == Bear::Run ? Bear::Run : Bear::Walk;
                if (b.mode != m) begin(b, m);
                b.wait = 1;
            } else if (b.mode >= Bear::Walk || b.wait <= 0) begin(b, random() < 0.4 ? Bear::Roll : random() < 0.5 ? Bear::Nose : Bear::Sit);
        } else {
            const bool ahead = from.along > -2 && from.along < 38 && speed_ > 1.5;
            if (bearWish_ >= 0) { begin(b, Bear::Mode(bearWish_)); b.aim = outward; bearWish_ = -1; }
            if (ahead && from.off < 8.5) {  // in the way: moves over, in good time
                if (b.mode < Bear::Walk) begin(b, Bear::Walk);
                if (from.along < 2.2 * speed_ && from.off < 6 && b.mode != Bear::Run) begin(b, Bear::Run);
                b.aim = outward;
                b.wait = std::max(b.wait, 2.0);
            } else if (b.lively && ahead && from.along < 30) {  // runs along beside for a while, and off into the trees
                b.lively = false;
                begin(b, Bear::Run);
                b.aim = along + std::remainder(outward - along, 2 * pi) * 0.22;
            } else if (!b.bothered && near < 14 && b.mode < Bear::Walk && speed_ > 1.5) {  // has had enough of being looked at, or has not noticed
                b.bothered = true;
                if (random() < 0.5) { begin(b, Bear::Walk); b.aim = outward + random(-0.5, 0.5); }
            } else if (b.wait <= 0) {
                if (b.mode < Bear::Walk) { begin(b, Bear::Walk); b.aim = b.yaw + random(-1.2, 1.2); }
                else if (b.mode == Bear::Run) begin(b, Bear::Walk);
                else { const double r = random(); begin(b, r < 0.12 ? Bear::Run : r < 0.42 ? Bear::Nose : r < 0.75 ? Bear::Sit : r < 0.87 ? Bear::Rest : Bear::Roll); }
            }
        }
        // Up first, then off.
        const auto ease = [&](double& v, double to, double rate) { v += clamp(to - v, -rate * dt, rate * dt); };
        ease(b.sit, b.mode == Bear::Sit, 1.1);
        ease(b.low, b.mode == Bear::Rest || b.mode == Bear::Roll, 0.9);
        ease(b.over, b.mode == Bear::Roll && b.low > 0.7, 0.9);
        ease(b.nose, b.mode == Bear::Nose, 1.4);
        const bool up = b.sit + b.low + b.over < 0.35;
        const double going = !up ? 0 : b.mode == Bear::Run ? 8.2 * (0.45 + 0.55 * k) : b.mode == Bear::Walk ? 1.25 * (0.5 + 0.5 * k) * (mother ? 1.5 : 1) : 0;
        b.speed += (going - b.speed) * (1 - std::exp(-dt * (going > b.speed ? 1.3 : 2.4)));
        if (b.speed < 0.03) b.speed = 0;
        if (b.speed > 0) {
            // Round the trees and off anything that is not snow.
            const Vec3 f{std::cos(b.yaw), std::sin(b.yaw), 0}, side{-f.y, f.x, 0};
            const double see = 1.5 + 0.7 * b.speed;
            double push = 0;
            treesNear(b.pos.x + f.x * see, b.pos.y + f.y * see, see + 1, [&](const Fir& t) {
                const Vec3 d{t.x - b.pos.x, t.y - b.pos.y, 0};
                const double across = dot(d, side), on = dot(d, f), room = t.wide * 0.8 + 0.6 * k;
                if (on > -0.3 && std::fabs(across) < room) push += (across > 0 ? -1 : 1) * (1.2 - 0.5 * std::fabs(across) / room);
            });
            if (!mother && !wild(b.pos.x + f.x * (see + 1), b.pos.y + f.y * (see + 1)) && b.mode == Bear::Walk && from.off > 8.5) b.aim += 1.5 * dt;
            const double wander = b.mode == Bear::Walk ? 0.35 * std::sin(b.clock * 0.5) : 0.12 * std::sin(b.clock * 1.3);
            b.yaw = turnTo(b.yaw, b.aim + wander + clamp(push, -1.4, 1.4), dt * (b.mode == Bear::Run ? 2.2 : 1.3));
            b.pos = b.pos + f * (b.speed * dt);
            const Gait g = gait(b);
            const double before = b.step;
            b.step += b.speed * dt / g.stride;
            for (int i = 0; i < 4; ++i) {
                if (std::floor(b.step + g.at[i]) == std::floor(before + g.at[i])) continue;
                const double fore = (i % 2 ? 0.5 : -0.55) * k + g.stride * g.down / 2, across = (i < 2 ? -0.19 : 0.19) * k;
                const Vec3 foot = b.pos + f * fore + side * across;
                leave({foot.x, foot.y, b.yaw, 0.15 * k, 0.115 * k, (0.07 + 0.05 * g.run) * k});
                if (near > 45) continue;
                const Vec3 on{foot.x, foot.y, ground(foot.x, foot.y) + 0.05};
                const int thrown = g.run > 0.4 ? 7 : 1;
                for (int n = 0; n < thrown; ++n)
                    snow.sift(on, f * (b.speed * random(0.1, 0.7)) + side * random(-1, 1) + Vec3{0, 0, random(0.4, 1 + 2.2 * g.run)}, random(0.6e-5, 4e-5) * k);
                if (g.run > 0.4 && clear(foot.x, foot.y)) snow.land(on, 0.07 * k, f * (b.speed * 0.4) + Vec3{0, 0, 2}, 2e-4 * k, course);
            }
        }
        b.pos.z = ground(b.pos.x, b.pos.y);
        // It watches whoever is near for a moment, and otherwise looks about.
        double look = 0.7 * std::sin(std::floor(b.clock / 3.4) * 2.3);
        if (near < 26 && b.mode != Bear::Run) look = clamp(std::remainder(std::atan2(rider_.y - b.pos.y, rider_.x - b.pos.x) - b.yaw, 2 * pi), -1.25, 1.25);
        b.look += ((b.mode == Bear::Run ? 0 : look) - b.look) * (1 - std::exp(-2.6 * dt));
        if (near < 30 && (b.puff += dt) > (b.mode == Bear::Run ? 0.9 : 3.8)) {
            b.puff = 0;
            const Vec3 d{std::cos(b.yaw + b.look), std::sin(b.yaw + b.look), 0};
            for (int n = 0; n < 5; ++n) snow.breath(b.muzzle, d * random(0.6, 1.2) + Vec3{random(-0.2, 0.2), random(-0.2, 0.2), random(0.1, 0.6)});
        }
        if (b.mode == Bear::Nose && b.nose > 0.9 && near < 40 && random() < 5 * dt)  // digging for something
            for (int n = 0; n < 3; ++n) snow.sift(b.muzzle, {random(-0.8, 0.8), random(-0.8, 0.8), random(0.5, 1.6)}, random(0.6e-5, 3e-5));
    }
    // Feet in the order left hind, left fore, right hind, right fore: when each comes down in a stride,
    // and for how much of it it stays there. A walk opens out into a gallop.
    struct Gait { double run, stride, down, at[4]; };
    static Gait gait(const Bear& b) {
        const double r = clamp((b.speed / (0.45 + 0.55 * b.size) - 1.6) / 4, 0, 1);
        return {r, (1.25 + 2.1 * r) * b.size, 0.64 - 0.34 * r, {0, 0.25 + 0.25 * r, 0.5 - 0.37 * r, 0.75 - 0.12 * r}};
    }

    // ---------- wind ----------
    // Trees that a gust reaches let go of some snow. See Gusts.h.
    void blow(Snow& snow, double dt) {
        if (!course.paths.empty()) return;  // no hill for it to blow along
        const auto shelter = [this](double x, double y) {
            double kept = 0;
            treesNear(x, y, 12, [&](const Fir& t) { kept += std::min(1.0, t.tall / 7) / 3; });
            return std::min(1.0, kept);
        };
        gusts.update(course, rider_, way_, speed_, dt, shelter, [this](double x, double y, double within, auto use) { treesNear(x, y, within, use); },
            [&](const Fir& found, double power, const Vec3& way) {
                rattled = std::max(rattled, power * clamp(1.1 - away(found.x, found.y, rider_) / 45, 0, 1));
                if (away(found.x, found.y, rider_) > 32) return;
                Fir t = found;
                t.z = ground(t.x, t.y);
                for (int i = 0; i < int(3 + 9 * power); ++i) {
                    const double up = random(0.35, 0.98), out = t.wide * (1 - up);
                    snow.sift({t.x + random(-out, out), t.y + random(-out, out), t.z + t.tall * up}, way * random(2, 5) + Vec3{random(-0.5, 0.5), random(-0.5, 0.5), random(-0.4, 0.7)}, random(0.8e-5, 5e-5));
                }
                if (t.tall > 4.5 && random() < 0.7 * power) unload(t, std::atan2(way.y, way.x) + random(-1, 1), random(0.3, 0.75), 1 + int(random(0, 2)), snow);
            });
        rattled *= std::exp(-1.1 * dt);
    }

    // ---------- left by people ----------
    void leaveThings() {
        if (course.mountain) return;
        const int id = int(course.id);
        const auto luck = [&](int k) { return chance(id, k, 501); };
        const auto put = [&](Left::Kind kind, double x, double off, double size) {
            const double side = luck(int(kind)) < 0.5 ? -1 : 1, y = course.trackCentre(x) + side * off;
            for (double ax : {-0.8, 0.0, 0.8}) if (!clear(x + ax, y) || course.featureAt(x + ax, y) >= 0) return false;
            bool free = true;
            treesNear(x, y, 3, [&](const Fir&) { free = false; });
            if (!free) return false;
            left_.push_back({kind, {x, y, ground(x, y)}, pi + (luck(9) - 0.5) * 1.2, size, false});
            return true;
        };
        // Where families go. The snowman looks up the hill, at whoever is coming.
        if (course.id == CourseId::BunnyHill || course.id == CourseId::LongCarve || course.id == CourseId::CatTrack || course.id == CourseId::TopToBottom || course.id == CourseId::LongWay || course.id == CourseId::Sidewinder || course.id == CourseId::MineRoad) {
            for (int i = 0; i < 12; ++i) {
                const double x = course.length * (0.14 + 0.3 * luck(20 + i));
                if (!put(Left::Snowman, x, 9 + 4 * luck(40 + i), 0.85 + 0.3 * luck(3))) continue;
                const Vec3 at = left_.back().pos;
                const double out = at.y < course.trackCentre(x) ? -1 : 1;
                angel(at.x + 3.6, at.y + out * 1.7, pi + 0.45 * out);
                if (course.id == CourseId::BunnyHill) angel(at.x + 4.3, at.y + out * 3.8, pi + 0.7 * out, 0.72);  // and a smaller one
                walk(at.x + 1.0, at.y + out * 0.5, at.x + 2.4, at.y + out * 1.2);
                break;
            }
        }
        if (course.id == CourseId::LongCarve || course.id == CourseId::TreeRun || course.id == CourseId::FallingLeaf)
            for (int i = 0; i < 12; ++i) if (put(Left::Mitten, course.length * (0.3 + 0.4 * luck(60 + i)), 6 + 5 * luck(80 + i), 1)) break;
    }
    // Somebody lay down here and waved their arms and legs. The feet are toward yaw.
    void angel(double x, double y, double yaw, double k = 1) {
        const double c = std::cos(yaw), s = std::sin(yaw);
        const auto part = [&](double along, double across, double turn, double l, double w, double d) {
            playPrints_.push_back({x + (c * along - s * across) * k, y + (s * along + c * across) * k, yaw + turn, l * k, w * k, d});
        };
        part(0, 0, 0, 0.34, 0.19, 0.075);
        part(-0.55, 0, 0, 0.13, 0.12, 0.07);
        for (double side : {-1.0, 1.0}) {
            for (int i = 0; i < 8; ++i) { const double a = side * (0.95 + 0.17 * i); part(-0.26 + 0.40 * std::cos(a), side * 0.12 + 0.40 * std::sin(a), a, 0.33, 0.085, 0.05); }
            for (int i = 0; i < 5; ++i) { const double a = side * (0.08 + 0.11 * i); part(0.26 + 0.46 * std::cos(a), side * 0.06 + 0.46 * std::sin(a), a, 0.44, 0.09, 0.05); }
        }
    }
    void walk(double x0, double y0, double x1, double y1) {  // in boots
        const double far = std::hypot(x1 - x0, y1 - y0), yaw = std::atan2(y1 - y0, x1 - x0);
        int n = 0;
        for (double d = 0; d < far; d += 0.38, ++n) {
            const double side = n % 2 ? 0.12 : -0.12;
            playPrints_.push_back({x0 + d * std::cos(yaw) - side * std::sin(yaw), y0 + d * std::sin(yaw) + side * std::cos(yaw), yaw, 0.15, 0.065, 0.06});
        }
    }
    // Ride through the snowman and that is the end of it.
    void passThings() {
        for (Left& t : left_) {
            if (t.gone || t.kind != Left::Snowman || speed_ < 1.5 || away(t.pos.x, t.pos.y, rider_) > 0.75 || rider_.z > t.pos.z + 1.2 * t.size) continue;
            t.gone = true;
            for (int i = 0; i < 16; ++i) {
                const double up = random(0.2, 1.4) * t.size;
                dropLump(t.pos + Vec3{random(-0.3, 0.3), random(-0.3, 0.3), up}, way_ * (speed_ * random(0.35, 1.05)) + Vec3{random(-1.8, 1.8), random(-1.8, 1.8), random(0.5, 3.2)}, random(0.05, 0.15), 0);
            }
            hear(Flump, t.pos, 1, 14);
        }
    }

    // ---------- the avalanche ----------
    // Fine snow that an avalanche blows ahead of itself, past the rider and on.
    void rush(const State& s, Snow& snow, double dt) {
        const Slide& a = course.slide;
        // Strokes of white and ink along its edge, thrown out from its foot and off its crest, wherever somebody may see it.
        if (a.on && a.power > 0.3) for (sprayWait_ += 150 * a.power * clamp(a.speed / 6, 0, 1) * dt; sprayWait_ >= 1; sprayWait_ -= 1) {
            const double half = course.trackHalf(std::max(0.0, a.front)), lane = Slide::lane(half), wide = course.halfWidth + 10;
            const double aside = a.watched ? random(-wide, wide) : (random() < 0.5 ? -1 : 1) * (lane + random(1, 14)), tip = a.at(aside, half);
            const double x = a.watched ? tip : random(std::max(a.front, s.pos.x - 6), std::max(s.pos.x, tip));
            if (x > tip + 1.5 || x < 0) continue;
            const double y = course.trackCentre(x) + aside, side = aside < 0 ? -1 : 1, high = SlideWall::tall(a, std::fabs(aside) - lane, a.front + a.arms - x, aside, a.rolled);
            const bool crest = random() < 0.45, beside = x < tip - 6;
            const double off = away(x, y, s.pos), much = off < 14 ? 0.004 : random(0.01, 0.09);
            snow.plume({x + (beside ? 0 : 1), y, ground(x, y) + (crest ? high * random(0.7, 1.05) : random(0.3, 2.5))}, {a.speed * 0.9 + random(2, 9), beside ? -side * random(1, 5) : random(-2, 2), crest ? random(1, 5) : random(2, 7)}, much);
        }
        // Over them: the picture fills with strokes of it, going down the hill faster than they ever did.
        if (const double over = s.pos.x - a.front; a.on && a.speed > 2 && over < 10 && over > -45)
            for (floodWait_ += (over > 3 ? 160 : 600) * a.power * dt; floodWait_ >= 1; floodWait_ -= 1) {
                const Vec3 at = s.pos + Vec3{random(-11, over > 3 ? -4 : 9), random(-10, 10), random(0.5, 3.5)};
                snow.plume(at, {a.speed * 0.8 + random(4, 12), random(-3, 3), random(-1, 3)}, random(0.004, 0.05));
            }
        const double gap = s.pos.x - a.front, much = a.on ? a.power * clamp(1 - (gap - 6) / 40, 0, 1) : 0;
        if (much <= 0) return;
        for (rushWait_ += 60 * much * dt; rushWait_ >= 1; rushWait_ -= 1) {
            const Vec3 at = s.pos + Vec3{random(-9, 3), random(-9, 9), random(0.3, 4)};
            snow.sift(at, {s.vel.x * 0.9 + random(6, 13), s.vel.y * 0.9 + random(-2, 2), random(-1, 1.5)}, random(1e-5, 6e-5));
        }
    }

    // ---------- breath ----------
    // Slow at rest, and faster for a while after working hard or falling. Riding leaves it behind: seen
    // from the back it would drift over the hat and scarf. So it stops early, and goes ahead of a rider who sets off.
    void puff(const State& s, Snow& snow, double dt) {
        if (held_) return;  // in a scene they hold still, and from the front it would hide their face
        const double work = s.fall != Fall::None ? 1 : clamp(length(s.vel) / 16 + 0.5 * std::min(1.0, s.strain), 0, 1);
        effort_ += (work - effort_) * (1 - std::exp(-dt / (work > effort_ ? 5.0 : 14.0)));
        const double every = 3.6 - 1.9 * effort_, out = 0.75, before = breath_;
        breath_ += dt;
        const int puffs = 8;
        const double seen = clamp((2 - length(s.vel)) / 1.5, 0, 1);
        for (int i = 0; i < puffs; ++i) {
            const double at = out * i / puffs;
            if (before <= at && breath_ > at) {
                const double strong = 1 - 0.12 * i;
                for (int k = 0; k < 2; ++k) if (random() < seen)
                    snow.breath(mouth_, s.vel * (s.fall == Fall::None ? 1.2 : 0) + facing_ * (1.1 * strong) + Vec3{random(-0.35, 0.35), random(-0.35, 0.35), random(0.4, 1.3)});
            }
        }
        if (breath_ > every) breath_ = 0;
    }

    // ---------- a hut with somebody in ----------
    // What snow guns blow: a cloud that swells out of the mouth and sinks to the edge of the run, short of its middle. It is solid, white with a grey
    // underside like the billows of an avalanche, so that it gets an outline: flecks and haze in white or grey were lost against the snow and the painted country behind.
    void drawMadeSnow() {
        constexpr int puffs = 44;
        constexpr double life = 1.7;  // seconds
        const double now = std::floor(clock_ * 12) / 12, beat = now / life * puffs;  // drawn anew twelve times a second, as swirls are
        for (const Sight& g : course.sights()) {
            if (g.kind != Sight::Gun || g.x < rider_.x - 15) continue;
            const double y = course.acrossAt(g), c = std::cos(g.yaw), d = std::sin(g.yaw), foot = ground(g.x, y);
            if (away(g.x, y, rider_) > 130) continue;
            const bool close = away(g.x, y, rider_) < 45;
            for (int i = 0; i < puffs; ++i) {
                const double from = std::floor(beat) - i, age = (beat - from) / puffs;  // 0 to 1
                if (age >= 1) continue;
                const int id = int(from) % 9000 + 100;
                const double out = 1.25 * g.scale + 9.5 * (1 - std::pow(1 - age, 1.5)), r = (0.30 + 1.25 * age) * std::min(1.0, 3.5 * (1 - age)) * (0.5 + 0.8 * chance(id, 1, 2)), aside = 3.0 * age * (chance(id, 2, 2) - 0.5);
                const double x = g.x + c * out - d * aside, at = y + d * out + c * aside, high = foot + 3.95 * g.scale + 1.4 * age + 3.2 * age * (chance(id, 3, 2) - 0.5), low = ground(x, at) + 0.4;
                billow({x, at, high + (low - high) * std::pow(age, 2.6)}, r, chance(id, 4, 2) * 6.28, close ? 2 : 1, false, 0.1);
            }
        }
    }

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

    // What the people on the hill need to know of all this, and what they ask for. See Moments.h.
    void share() {
        Moments& m = course.moments;
        m.animals.clear();
        for (const Bear& b : bears_) if (b.size > 0.7) m.animals.push_back({Moments::Animal::Bear, b.pos, b.speed > 0.3});
        if (hare_.mode != Hare::Away) m.animals.push_back({Moments::Animal::Hare, hare_.pos, hare_.mode == Hare::Run});
        for (const Moments::Flump& f : m.flumps) hear(Flump, f.at, f.loud, 110);
        m.flumps.clear();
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
    // One stroke of a loaded brush, and the thin line that its loose hairs leave beside it. It is drawn from its tail on,
    // and lifts off the paper the same way.
    void drawSwirl(const Gusts::Swirl& s) {
        const double since = gusts.drawing() - s.born, t = since / s.life;
        const Vec3 at = s.at + s.vel * since, eye = rider_ - way_ * 5;
        const Vec3 look = unit(Vec3{at.x - eye.x, at.y - eye.y, 0}), right = Vec3{-look.y, look.x, 0} * s.side;
        const double base = ground(at.x, at.y) + s.high, lead = 0.42;
        const int frame = int(std::lround(since * 12));
        const auto spot = [&](double u, double wider) {
            // Drawn anew each time, so no two drawings of it are quite the same.
            const double shake = 0.05 * s.size * std::sin(u * 9 + frame * 2.4 + s.seed % 7);
            if (u < lead) { const double k = 1 - u / lead; return right * (-s.run * k) + Vec3{0, 0, wider + shake + 0.4 * s.size * std::sin(k * 5.5) * k}; }
            const double k = (u - lead) / (1 - lead), turn = k * s.turns * 6.283, r = s.size * (1 - 0.72 * k) - wider;
            return right * (1.75 * r * std::sin(turn) + 0.9 * s.size * k) + Vec3{0, 0, s.size - r * std::cos(turn) + shake};
        };
        for (int line = 0; line < 2; ++line) {
            const double late = line * 0.1, from = ease((t - 0.38 - late) / 0.62), to = ease((t + 0.16 - late) / 0.6);
            if (to - from < 0.03) continue;
            const double wide = (line ? 0.025 : 0.08) * (0.6 + 0.5 * s.size / s.big) * s.big, wider = line ? 0.16 * s.size : 0;
            const int parts = 40;
            Vec3 a, b;
            for (int i = 0; i <= parts; ++i) {
                const double k = double(i) / parts, u = from + (to - from) * k;
                const Vec3 p = spot(u, wider), along = spot(std::min(1.0, u + 0.01), wider) - spot(std::max(0.0, u - 0.01), wider);
                const Vec3 over = unit(cross(look, along));
                // Right before the camera, which is some metres behind the rider, a stroke would be a big black shape: it thins to nothing.
                const double off = std::hypot(at.x + p.x - eye.x, at.y + p.y - eye.y), w = wide * ease((off - 5) / 7) * std::pow(std::max(0.0, std::sin(3.1416 * std::pow(k, 1.5))), 0.8) * (0.8 + 0.2 * std::sin(u * 31 + s.seed % 11 + frame));
                const Vec3 mid{at.x + p.x, at.y + p.y, base + p.z}, a1 = mid + over * w, b1 = mid - over * w;
                if (i) { face(a, b, b1, look * -1, 0.02); face(a, b1, a1, look * -1, 0.02); }
                a = a1; b = b1;
            }
        }
    }
    static Vec3 unit(const Vec3& v) { return v * (1 / std::max(1e-9, length(v))); }
    static double ease(double t) { t = clamp(t, 0, 1); return t * t * (3 - 2 * t); }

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
    // How finely a lump thrown up by a blast is worth drawing, by how large it is in the picture, or -1 for not at all. There are hundreds,
    // and all of them go to the graphics chip anew for each picture.
    int fineness(const Vec3& at, double radius) const {
        const double looks = radius / std::max(1.0, length(at - rider_));
        return looks > 0.030 ? 2 : looks > 0.010 ? 1 : looks > 0.002 ? 0 : -1;
    }
    // A round body along f with u up. `rough` other than 0 breaks it up like a lump of snow.
    void blob(const Vec3& at, const Vec3& f, const Vec3& u, const Vec3& half, double above, double below, int rough = 0, int fine = 1) {
        const Vec3 r = cross(u, f);
        const size_t first = mesh.vertices.size();
        const int around = fine > 0 ? 6 * fine : 5, rings = fine > 0 ? 4 * fine : 3;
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

    // A ball of an avalanche's cloud: round, like the billows of a painted cloud, and not broken like a lump. White on top
    // whichever way the sun is, or it would be lost against the paper, and grey below, darker than the paper, or it would look
    // like a hole in the picture. There are hundreds in every picture, so each is a copy of one that is worked out once.
    // Only the triangles that can be seen are kept: `rests` leaves out the underside of one that leans on the snow, and `aside` what
    // faces well away from the rider, for the camera is close by them. `aside` is how far away it still may face: 1 keeps all.
    void billow(const Vec3& at, double radius, double turn, int fine, bool rests, double aside) {
        std::vector<Shape::Vertex>& made = billows_[size_t(fine)];
        if (made.empty()) {
            static constexpr int cuts[][2] = {{5, 3}, {6, 4}, {9, 6}, {12, 8}};  // round it, and from top to bottom
            const int around = cuts[fine][0], rings = cuts[fine][1];
            const auto point = [&](int k, int i) {
                const double a = k * pi / rings, b = (i % around + (k % 2) * 0.5) * 2 * pi / around;
                return Vec3{std::cos(a), -1.05 * std::sin(a) * std::cos(b), 0.85 * std::sin(a) * std::sin(b)};
            };
            const size_t first = mesh.vertices.size();
            for (int k = 0; k < rings; ++k)
                for (int i = 0; i < around; ++i) {
                    const Vec3 a = point(k, i), b = point(k, i + 1), c = point(k + 1, i), d = point(k + 1, i + 1), out = (a + b + c + d) * 0.25;
                    const auto add = [&](const Vec3& p, const Vec3& q, const Vec3& r) { if (length(cross(q - p, r - p)) > 1e-6) face(p, q, r, out, 1); };  // at both ends half of them are only a line
                    if (k % 2) { add(a, b, d); add(a, d, c); } else { add(a, b, c); add(b, d, c); }
                }
            made.assign(mesh.vertices.begin() + long(first), mesh.vertices.end());
            for (Shape::Vertex& v : made) {
                const Vec3 n{v.x, v.y / (1.05 * 1.05), v.z / (0.85 * 0.85)};
                const double k = 1 / length(n);
                v.nx = float(n.x * k); v.ny = float(n.y * k); v.nz = float(n.z * k);
                v.tone = float(0.66 + 0.34 * clamp((v.nz + 0.45) / 0.5, 0, 1));
            }
            mesh.vertices.resize(first);
            mesh.indices.resize(mesh.indices.size() - made.size());
        }
        const float c = float(std::cos(turn)), s = float(std::sin(turn)), r = float(radius), x = float(at.x), y = float(at.y), z = float(at.z);
        const float sx = float(toSun_.x), sy = float(toSun_.y), sz = float(toSun_.z);
        const Vec3 to = at - (rider_ + Vec3{0, 0, 1.5}), eye = to * (1 / std::max(0.1, length(to)));
        const float ex = float(c * eye.x + s * eye.y), ey = float(c * eye.y - s * eye.x), ez = float(eye.z), most = float(3 * aside);  // the way the eye looks, turned as the ball is
        for (size_t i = 0; i + 2 < made.size(); i += 3) {
            const Shape::Vertex *t = &made[i];
            if (rests && t[0].nz < -0.3f && t[1].nz < -0.3f && t[2].nz < -0.3f) continue;
            if ((t[0].nx + t[1].nx + t[2].nx) * ex + (t[0].ny + t[1].ny + t[2].ny) * ey + (t[0].nz + t[1].nz + t[2].nz) * ez > most) continue;
            for (int k = 0; k < 3; ++k) {
                const Shape::Vertex& v = t[k];
                const float up = 1.3f * std::max(0.0f, std::min(1.0f, 0.5f + 1.1f * v.nz));
                const float nx = c * v.nx - s * v.ny + up * sx, ny = s * v.nx + c * v.ny + up * sy, nz = v.nz + up * sz, even = 1 / std::sqrt(std::max(1e-9f, nx * nx + ny * ny + nz * nz));
                mesh.indices.push_back(unsigned(mesh.vertices.size()));
                mesh.vertices.push_back({x + r * (c * v.x - s * v.y), y + r * (s * v.x + c * v.y), z + r * v.z, nx * even, ny * even, nz * even, v.tone});
            }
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
    void drawHawk() {
        const double t = clock_, turn = t * 0.21, wide = 38 + 8 * std::sin(t * 0.05);
        const Vec3 middle{hawkAt(rider_.x) + 95, 26 * std::sin(t * 0.031 + 1), 0};
        const Vec3 flat{middle.x + wide * std::cos(turn), middle.y + rider_.y * 0.6 + wide * std::sin(turn), 0};
        const Vec3 at{flat.x, flat.y, ground(flat.x, flat.y) * 0.3 + ground(middle.x, middle.y) * 0.7 + 21 + 3 * std::sin(t * 0.17)};
        const double yaw = turn + pi / 2, bank = 0.28;
        const Vec3 f{std::cos(yaw), std::sin(yaw), 0}, in{-std::cos(turn), -std::sin(turn), 0};
        const Vec3 r = in * std::cos(bank) + Vec3{0, 0, -std::sin(bank)}, u = cross(f, r);
        const double beats = std::fmod(t, 17) < 1.6 ? 0.45 * std::sin(t * 2 * pi * 2.1) : 0;
        bird(at, f, r, u, 0.62, 1, 0.13 + beats, 1.15, 0.07, 0.3);
    }
    // Keeps up with the ride in long slow slides, so it seems to stay over one place.
    double hawkX_ = 1e9, hawkClock_ = 0;
    double hawkAt(double x) {
        const double dt = clock_ - hawkClock_;
        hawkClock_ = clock_;
        if (std::fabs(hawkX_ - x) > 160) hawkX_ = x;
        return hawkX_ += (x - hawkX_) * (1 - std::exp(-std::max(0.0, dt) / 9));
    }

    static Skin* skins() { static Skin all[AnimalCount]; return all; }
    // The knee between two ends of a limb whose halves are `bone` long, out towards `bend`. The end comes closer if it is out of reach.
    static Vec3 kneeOf(const Vec3& joint, Vec3& end, double bone, Vec3 bend) {
        Vec3 reach = end - joint;
        const double far = std::max(1e-6, length(reach));
        if (far > 2 * bone * 0.99) { reach = reach * (2 * bone * 0.99 / far); end = joint + reach; }
        const double half = length(reach) / 2;
        const Vec3 a = reach * (1 / std::max(1e-6, 2 * half));
        bend = bend - a * dot(bend, a);
        bend = bend * (1 / std::max(1e-6, length(bend)));
        return joint + reach * 0.5 + bend * std::sqrt(std::max(0.0, bone * bone - half * half));
    }

    // The same moves as below, for the model.
    void dressHare(const Hare& h, const Skin& skin) {
        const bool run = h.mode == Hare::Run;
        const double t = h.bound - std::floor(h.bound), stretch = run ? std::sin(t * pi) : 0, nod = run ? 0.22 * std::cos(t * pi) : 0.10;
        const Vec3 way{std::cos(h.yaw), std::sin(h.yaw), 0}, r{-way.y, way.x, 0}, up{0, 0, 1};
        const Vec3 f = way * std::cos(nod) + up * std::sin(nod), u = cross(f, r);
        const Vec3 at = h.pos + up * (run ? 0.23 : 0.20);  // it sits a little when it is still
        Skin::Pose now[Skin::BoneCount];
        now[Skin::Body] = {at - f * (0.10 + 0.02 * stretch), at + f * (0.10 + 0.02 * stretch), r};
        const double look = run ? 0 : 0.5 * std::sin(std::floor(clock_ / 2.3) * 2.1);
        const Vec3 face_ = (f * std::cos(look) + r * std::sin(look)) * 0.87 - u * 0.5, side = r * std::cos(look) - f * std::sin(look);
        const Vec3 head = at + f * (0.225 + 0.03 * stretch) + u * 0.095;
        now[Skin::Head] = {head, head + face_ * 0.07, side};
        const double twitch = !run && std::fmod(clock_, 3.7) < 0.16 ? 0.35 : 0;
        for (int i = 0; i < 2; ++i) {
            const double out = i ? 1 : -1;
            const Vec3 root = skin.carried(skin.rest[Skin::Ear + i][0], Skin::Head, now[Skin::Head], 1);
            Vec3 lie = run ? f * -0.75 + u * 0.65 : f * (-0.2 - (i ? twitch : 0)) + u + r * (0.15 * out);
            lie = lie * (1 / length(lie));
            now[Skin::Ear + i] = {root, root + lie * 0.10, side};
        }
        // Legs: reaching apart in the air, gathered on the ground.
        const double reach = run ? 0.15 * stretch : 0;
        for (int i = 0; i < 4; ++i) {
            const bool fore = i % 2 != 0;
            const double out = i < 2 ? -1 : 1;
            const Vec3 joint = skin.carried(skin.rest[Skin::Leg + 3 * i][0], Skin::Body, now[Skin::Body], 1);
            Vec3 paw{joint.x, joint.y, h.pos.z + 0.015 + 0.06 * stretch};
            paw = paw + way * (fore ? reach + 0.01 : run ? -reach * 1.3 : 0.05) + r * (out * (fore ? 0 : 0.01));
            const Vec3 knee = kneeOf(joint, paw, fore ? 0.095 : 0.118, f * -1.0);
            now[Skin::Leg + 3 * i] = {joint, knee, r};
            now[Skin::Leg + 3 * i + 1] = {knee, paw, r};
            now[Skin::Leg + 3 * i + 2] = {paw, paw + (way - up * (run ? 0.7 * stretch : 0)) * 0.05, r};
        }
        skin.draw(mesh, now, 1, 1);
    }

    void drawHare(const Hare& h) {
        if (!skins()[HareSkin].corners.empty()) return dressHare(h, skins()[HareSkin]);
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

    void drawBear(const Bear& b, const Snow& snow) {
        const double k = b.size, c = std::cos(b.yaw), s = std::sin(b.yaw), tone = b.tone, dark = tone * 0.62;
        const int fine = away(b.pos.x, b.pos.y, rider_) < 24 && k > 0.6 ? 2 : 1;
        const Vec3 way{c, s, 0}, flat{-s, c, 0}, up{0, 0, 1};
        const auto mix = [](const Vec3& a, const Vec3& z, double t) { return a + (z - a) * t; };
        const auto on = [&](const Vec3& p, double high) { return Vec3{p.x, p.y, ground(p.x, p.y) + snow.heightAt(p.x, p.y) + high}; };
        const auto lump = [&](const Vec3& a, const Vec3& z, double more, double wide, double tall, double t) {  // a round thing from a to z
            const Vec3 d = z - a;
            const double l = std::max(1e-6, length(d));
            const Vec3 f = d * (1 / l), guess = std::fabs(dot(f, up)) > 0.9 ? way : up, r = cross(guess, f), u = cross(f, r * (1 / length(r)));
            blob((a + z) * 0.5, f, u, {l / 2 + more * k, wide * k, tall * k}, t, t);
        };
        const Gait g = gait(b);
        const double turn = b.step * 2 * pi, stir = 0.012 * std::sin(b.clock * 1.7);
        const double sit = b.sit * b.sit * (3 - 2 * b.sit), low = b.low * b.low * (3 - 2 * b.low), over = b.over * b.over * (3 - 2 * b.over);

        // Hips and shoulders, and the back between them.
        Vec3 hips = on(b.pos - way * (0.52 * k), (0.76 + 0.10 * g.run * std::sin(turn + 2.6)) * k);
        Vec3 front = on(b.pos + way * (0.48 * k), (0.78 + 0.13 * g.run * std::sin(turn - 0.4) + stir) * k);
        const Vec3 seat = on(b.pos - way * (0.4 * k), 0.33 * k);
        hips = mix(hips, seat, sit);
        front = mix(front, seat + (way * 0.40 + up * (0.78 + stir)) * k, sit);
        hips = mix(hips, on(b.pos - way * (0.5 * k), 0.30 * k), low);
        front = mix(front, on(b.pos + way * (0.45 * k), (0.31 + stir) * k), low);
        const Vec3 spine = front - hips, f = spine * (1 / length(spine)), lean = cross(f, flat), u0 = lean * (1 / length(lean));
        const double roll = over * (pi + 0.45 * std::sin(b.clock * 2.6));
        const Vec3 r = flat * std::cos(roll) + u0 * std::sin(roll), u = u0 * std::cos(roll) - flat * std::sin(roll);
        const Skin& skin = skins()[BearSkin];
        const bool dressed = !skin.corners.empty();
        Skin::Pose now[Skin::BoneCount];
        now[Skin::Body] = {hips, front, r};
        if (!dressed) {
        blob(hips + f * (0.10 * k), f, u, {0.44 * k, 0.35 * k, 0.37 * k}, tone, dark, 0, fine);
        blob((hips + front) * 0.5 - u * (0.02 * k), f, u, {0.62 * k, (0.36 + 0.03 * sit) * k, 0.38 * k}, tone, dark, 0, fine);
        blob(front, f, u, {0.36 * k, 0.32 * k, 0.40 * k}, tone, dark, 0, fine);
        blob(front - f * (0.08 * k) + u * (0.20 * k), f, u, {0.30 * k, 0.19 * k, 0.26 * k}, tone * 1.25, tone);  // the hump
        }

        // Head: carried low when it walks, up when it sits.
        const double nod = 0.05 * std::sin(turn * 2) * (1 - sit) * std::min(1.0, b.speed);
        Vec3 head = front + (f * 0.62 + up * (0.10 + nod + 0.06 * g.run)) * k;
        head = mix(head, front + (way * 0.26 + up * 0.42) * k, sit);
        head = mix(head, on(front + way * (0.55 * k), 0.19 * k), low * (1 - over));
        head = mix(head, front + (f * 0.55 - up * 0.02) * k, over);
        head = mix(head, on(front + way * (0.42 * k), (0.13 + 0.03 * std::sin(b.clock * 7)) * k), b.nose);
        const double yaw = b.yaw + b.look * (1 - b.nose) * (1 - 0.6 * low), dip = -0.12 - 0.85 * b.nose + 0.1 * sit;
        const Vec3 d{std::cos(yaw) * std::cos(dip), std::sin(yaw) * std::cos(dip), std::sin(dip)}, hr0{-std::sin(yaw), std::cos(yaw), 0};
        const double tip = roll * 0.8;
        const Vec3 hu0 = cross(d, hr0), hr = hr0 * std::cos(tip) + hu0 * std::sin(tip), hu = hu0 * std::cos(tip) - hr0 * std::sin(tip);
        now[Skin::Head] = {head, head + d * (0.36 * k), hr};
        for (int i = 0; i < 2; ++i) now[Skin::Ear + i] = {head, head + hu * (0.2 * k), hr};
        if (!dressed) {
        lump(front + f * (0.12 * k) + u * (0.05 * k), head - d * (0.05 * k), 0.12, 0.21, 0.23, tone);
        blob(head, d, hu, {0.20 * k, 0.165 * k, 0.165 * k}, tone, tone, 0, fine);
        blob(head + d * (0.20 * k) - hu * (0.045 * k), d, hu, {0.15 * k, 0.082 * k, 0.075 * k}, 0.36, 0.30);
        blob(head + d * (0.335 * k) - hu * (0.015 * k), d, hu, {0.028 * k, 0.040 * k, 0.030 * k}, 0.02, 0.02);
        for (double side : {-1.0, 1.0}) blob(head + hr * (side * 0.12 * k) + hu * (0.145 * k) - d * (0.04 * k), hu, d, {0.062 * k, 0.055 * k, 0.03 * k}, tone * 1.2, tone);
        }
        b.muzzle = head + d * (0.36 * k);

        for (int i = 0; i < 4; ++i) {
            const bool fore = i % 2 != 0;
            const double side = i < 2 ? -1 : 1, q = b.step + g.at[i] - std::floor(b.step + g.at[i]);
            const Vec3 joint = (fore ? front : hips) + r * (side * 0.20 * k) - u * (0.10 * k);
            // On its feet: the paw stays where it came down until it is lifted.
            double on_ = 0, lift = 0;
            if (b.speed > 0) {
                const double t = q < g.down ? 0 : (q - g.down) / (1 - g.down);
                on_ = g.stride * g.down * (q < g.down ? 0.5 - q / g.down : t * t * (3 - 2 * t) - 0.5) * std::min(1.0, b.speed / 0.5);
                lift = std::sin(t * pi) * (0.13 + 0.2 * g.run) * std::min(1.0, b.speed / 0.5) * k;
            }
            Vec3 paw = on(b.pos + way * ((fore ? 0.5 : -0.55) * k + on_) + flat * (side * 0.19 * k), 0.05 * k + lift);
            const double wave = 0.13 * std::sin(b.clock * 3.1 + i * 1.7);
            paw = mix(paw, fore ? front + (way * 0.34 - up * 0.42 + flat * (side * 0.17)) * k : on(hips + (way * 0.66 + flat * (side * 0.33)) * k, 0.10 * k), sit);
            paw = mix(paw, on((fore ? front + way * (0.52 * k) : hips + way * (0.18 * k)) + flat * (side * (fore ? 0.17 : 0.40) * k), 0.06 * k), low * (1 - over));
            paw = mix(paw, joint - u * (0.52 * k) + f * (wave * k) + r * (side * 0.12 * k), over);
            // The model's legs are nearly straight when it stands, so its bones are shorter and stretch a little in a stride.
            const double bone = dressed ? std::max(0.335 * k, std::min(0.42 * k, 0.505 * length(paw - joint))) : 0.42 * k;
            const Vec3 knee = kneeOf(joint, paw, bone, f * (fore ? -1.0 : 1.0) + r * (side * 0.5 * (sit + low)));
            if (!dressed) {
            lump(joint, knee, 0.08, fore ? 0.12 : 0.14, fore ? 0.14 : 0.18, dark);
            lump(knee, paw, 0.05, 0.085, 0.095, dark);
            }
            const Vec3 toe = sit > 0.5 && !fore ? way * 0.35 + up * 0.94 : over > 0.5 ? u * -1.0 : way, heel = std::fabs(toe.z) > 0.5 ? way : up;
            const Vec3 across = cross(heel, toe);
            now[Skin::Leg + 3 * i] = {joint, knee, r};
            now[Skin::Leg + 3 * i + 1] = {knee, paw, r};
            now[Skin::Leg + 3 * i + 2] = {paw, paw + toe * (0.2 * k), r};
            if (!dressed) blob(paw + toe * (0.05 * k), toe, cross(toe, across * (1 / length(across))), {0.14 * k, 0.095 * k, 0.065 * k}, dark, dark);
        }
        if (dressed) skin.draw(mesh, now, k, tone);
    }

    void drawThing(const Left& t, const Snow& snow) {
        const Vec3 up{0, 0, 1}, f{std::cos(t.yaw), std::sin(t.yaw), 0}, r{-f.y, f.x, 0};
        const double k = t.size;
        const Vec3 foot = t.pos + up * snow.heightAt(t.pos.x, t.pos.y);
        if (t.kind == Left::Mitten) {
            const Vec3 top = foot + up * 1.05 + r * 0.06;
            limb(foot - up * 0.1, top, 0.016, 0.06);
            limb(foot + up * 0.62, foot + up * 0.80 + r * 0.17, 0.010, 0.06);
            const double sway = 0.12 * std::sin(clock_ * 1.9);
            const Vec3 u = up * std::cos(sway) + f * std::sin(sway);
            blob(top + u * 0.05, r, u, {0.065, 0.04, 0.11}, 0.24, 0.18);
            blob(top + r * 0.075 + u * 0.02, r, u, {0.03, 0.028, 0.055}, 0.24, 0.18);
            blob(top - u * 0.06, r, u, {0.062, 0.045, 0.03}, 0.75, 0.7);  // the cuff
            return;
        }
        blob(foot + up * (0.34 * k), f, up, {0.45 * k, 0.46 * k, 0.40 * k}, 0.9, 0.84, 0, 2);
        blob(foot + up * (0.86 * k) + r * (0.02 * k), f, up, {0.32 * k, 0.33 * k, 0.29 * k}, 0.9, 0.84, 0, 2);
        const Vec3 head = foot + up * (1.28 * k) + r * (0.03 * k);
        blob(head, f, up, {0.21 * k, 0.21 * k, 0.20 * k}, 0.9, 0.84, 0, 2);
        for (double side : {-1.0, 1.0}) {
            blob(head + f * (0.19 * k) + r * (side * 0.075 * k) + up * (0.05 * k), f, up, {0.02 * k, 0.026 * k, 0.026 * k}, 0.02, 0.02);
            const Vec3 arm = foot + up * (0.95 * k) + r * (side * 0.28 * k), hand = arm + (r * (side * 0.50) + up * (side > 0 ? 0.30 : 0.06) + f * 0.08) * k;
            limb(arm, hand, 0.014, 0.05);
            limb(hand - r * (side * 0.10 * k), hand + (up * 0.13 + r * (side * 0.02)) * k, 0.010, 0.05);
            limb(hand - r * (side * 0.06 * k), hand + (f * 0.11 + r * (side * 0.05)) * k, 0.010, 0.05);
        }
        limb(head + f * (0.17 * k) - up * (0.01 * k), head + f * (0.36 * k) - up * (0.03 * k), 0.018, 0.10);  // a twig for a nose
        for (int i = 0; i < 3; ++i) blob(foot + up * ((0.72 + 0.13 * i) * k) + f * ((0.30 + 0.012 * i) * k), f, up, {0.02, 0.028, 0.028}, 0.02, 0.02);
        for (int i = -2; i <= 2; ++i) blob(head + f * (0.185 * k) + r * (i * 0.032 * k) - up * ((0.085 - 0.012 * i * i) * k), f, up, {0.014, 0.014, 0.014}, 0.02, 0.02);
        blob(head + up * (0.17 * k) - f * (0.02 * k), f, up, {0.20 * k, 0.20 * k, 0.09 * k}, 0.12, 0.10);  // a wool hat
        blob(head + up * (0.27 * k) - f * (0.03 * k), f, up, {0.055 * k, 0.055 * k, 0.05 * k}, 0.55, 0.5);
    }

    // Somebody on every third chair or so going up, with a board on. They ride in at the bottom, are taken by their chair,
    // and ride away at the top.
    void drawBank() {
        if (bankAge_ <= 0) return;
        const Vec3 a = unit(cross(bankWay_, std::fabs(bankWay_.x) < 0.8 ? Vec3{1, 0, 0} : Vec3{0, 1, 0})), b = cross(bankWay_, a);
        // Flat round washes of paper, each a little nearer than the last, as clouds are painted. Everything drawn here is
        // folded with the land, so each is put where it has to lie to be seen where it should.
        constexpr int count = 110, round = 16;
        for (int i = 0; i < count; ++i) {
            const double out = 27 * std::sqrt((i + 0.5) / count), turn = 2.399963 * i, luck = chance(i, 1, 97), grown = clamp((bankAge_ - 0.15 - 0.4 * luck) / 0.45, 0, 1);
            if (grown <= 0) continue;
            const double r = (2.6 + 3.2 * chance(i, 2, 97)) * grown * (2 - grown);
            const Vec3 at = bankFrom_ + bankWay_ * (24 - 4 * chance(i, 3, 97) - 0.12 * out) + a * (out * std::cos(turn)) + b * (out * std::sin(turn));
            const auto rim = [&](int k) { const double t = 6.283185307 * k / round; return at + (a * std::cos(t) + b * std::sin(t)) * (r * (1 + 0.05 * std::sin(3 * t + i))); };
            Vec3 mid, edge[round];
            bool fits = course.fold.found(at, mid);
            for (int k = 0; k < round && fits; ++k) { edge[k] = k ? edge[k - 1] : mid; fits = course.fold.lying(rim(k), edge[k]); }
            if (!fits) continue;
            for (int k = 0; k < round; ++k) face(mid, edge[k], edge[(k + 1) % round], cross(edge[(k + 1) % round] - mid, edge[k] - mid), 0.97);
        }
    }

    // The walls of a hole that nobody climbs out of: black from just under the lip, so that the snow at the bottom lies alone in the dark.
    void drawPit(const Charge& c) {
        constexpr int round = 72, deep = 6;
        static const double rings[deep] = {0.60, 0.565, 0.53, 0.49, 0.46, 0.41};
        static const double tones[deep] = {0, 0.10, 0.02, 0.02, 0.02, 0.02};
        Vec3 was[deep], now[deep];
        for (int k = 0; k <= round; ++k) {
            const double turn = 6.283185307 * (k % round) / round, u = std::cos(turn), v = std::sin(turn);
            for (int j = 0; j < deep; ++j) {
                const double d = rings[j] * c.radius * Course::ragged(c, u, v), x = c.x + u * d, y = c.y + v * d * c.across;
                now[j] = {x - u * 0.12, y - v * 0.12, course.bare(x, y) + 0.12};
            }
            for (int j = 1; j < deep && k > 0; ++j) {
                const Vec3 in{-u, -v, 0.3};
                face(was[j - 1], now[j - 1], was[j], in, tones[j]);
                face(now[j - 1], now[j], was[j], in, tones[j]);
            }
            std::copy(now, now + deep, was);
        }
    }

    // Canes crossed over each charge that is still to go off, its cord burning down, and what one that went off threw up.
    void drawBlasts() {
        for (size_t i = 0; i < course.charges().size(); ++i) {
            const Charge& c = course.charges()[i];
            if (away(c.x, c.y, rider_) > 150) continue;
            if (course.blown(i)) {
                if (c.pit > 0) drawPit(c);
                for (const Blasts::Lump& l : blasts->litter(i)) {
                    const int fine = std::min(1, fineness(l.pos, l.radius));
                    if (fine < 0) continue;
                    const double turn = l.look * 0.7;
                    blob(l.pos, {std::cos(turn), std::sin(turn), 0}, {0, 0, 1}, {l.radius, l.radius * 0.8, l.radius * 0.65}, l.black ? 0.12 : 0.93, l.black ? 0.05 : 0.80, l.look, fine);
                }
                continue;
            }
            if (c.hangs) continue;  // nobody put it there
            if (c.lid > 0) {  // the snow over a hollow place: holes come through it from the bottom up, and grow
                const double gone = blasts->burning(i);
                for (int k = 0; k < 150 && gone > 0; ++k) {
                    const double along = chance(k, 1, 91), grown = clamp((gone - 0.72 * (1 - along) - 0.12 * chance(k, 2, 91)) / 0.3, 0, 1), r = (0.25 + 0.95 * chance(k, 3, 91)) * grown;
                    if (r < 0.05) continue;
                    const Vec3 at = Blasts::onLid(course, c, along, chance(k, 4, 91));
                    Vec3 rim[9];
                    for (int j = 0; j < 9; ++j) {
                        const double turn = 6.2832 * j / 9, out = r * (0.65 + 0.6 * chance(k, 10 + j, 91)), x = at.x + 1.25 * out * std::cos(turn), y = at.y + out * std::sin(turn);
                        rim[j] = {x, y, course.bare(x, y) + 0.05};
                    }
                    const Vec3 mid = at + Vec3{0, 0, 0.05};
                    for (int j = 0; j < 9; ++j) face(mid, rim[j], rim[(j + 1) % 9], Vec3{0, 0, 1}, 0.02);
                }
                continue;
            }
            const Vec3 foot = Blasts::footOf(course, i), up{0, 0, 1};
            const double k = c.through > 0 ? 2.4 : 1.3;  // the way to be seen from far off at speed
            for (double side : {-1.0, 1.0}) limb(foot + Vec3{0.12 * side, side * 0.75 * k, -0.1}, foot + Vec3{0.12 * side, -side * 0.75 * k, 1.75 * k}, 0.028 * k, 0.05);
            const Vec3 sticks = foot + up * 0.30;
            for (int n = 0; n < 3; ++n) {
                const Vec3 off{-0.25 + (n == 1 ? -0.07 : 0), (n - 1) * 0.085, 0};
                limb(sticks + off - up * 0.32, sticks + off + up * 0.30, 0.060, 0.22);
            }
            limb(sticks + Vec3{-0.27, -0.16, 0.06}, sticks + Vec3{-0.27, 0.16, 0.06}, 0.085, 0.85);  // the tape
            const double lit = blasts->burning(i);
            const Vec3 tip = blasts->tipOf(course, i), root = sticks + Vec3{-0.25, 0, 0.30};
            limb(root, (root + tip) * 0.5 + up * 0.06, 0.014, 0.06);
            limb((root + tip) * 0.5 + up * 0.06, tip, 0.014, 0.06);
            if (lit > 0) {
                const double r = 0.05 + 0.05 * std::fabs(std::sin(61 * clock_)) + 0.04 * std::fabs(std::sin(97 * clock_));
                blob(tip, {1, 0, 0}, up, {r, r, r}, 1, 1, 7);
                blob(tip + up * (0.25 + 0.05 * std::sin(9 * clock_)), {1, 0, 0}, up, {0.09, 0.09, 0.16}, 0.45, 0.4, 11);  // its smoke
            }
        }
        for (const Blasts::Puff& p : blasts->puffs) if (const double r = p.size(); r > 0.03) blob(p.pos, {1, 0, 0}, {0, 0, 1}, {r, r, r * 0.92}, 0.95, 0.70, p.look, std::max(0, fineness(p.pos, r)));
        for (const Blasts::Block& b : blasts->blocks) {
            const int fine = fineness(b.pos, b.radius);
            if (fine < 0) continue;
            const Vec3 f{std::cos(b.turn), 0.3 * std::sin(b.turn), std::sin(b.turn)}, along = f * (1 / length(f)), u = cross(Vec3{0, 1, 0}, along);
            blob(b.pos, along, u * (1 / length(u)), {b.radius, b.radius * 0.8, b.radius * 0.7}, 0.93, 0.80, b.look, fine);
        }
    }

    // The avalanche: a wall of rolling cloud from side to side (SlideWall.h), with broken trees in it and lumps of snow tumbling ahead of
    // it. Behind a rider who looks down the hill only what may come past them is drawn.
    void drawSlide() {
        const Slide& a = course.slide;
        if (!a.on || a.power < 0.02) return;
        const double from = a.watched ? -1e9 : rider_.x - 12, wide = a.watched ? course.halfWidth + 16 : std::min(course.halfWidth + 16, 60.0);  // further out it is beside the picture
        const double lane = course.trackHalf(std::max(0.0, a.front));
        const auto place = [&](double x, double aside) { const double y = course.trackCentre(std::max(0.0, x)) + aside; return Vec3{x, y, ground(x, y)}; };
        const auto put = [&](const SlideWall::Corner& c) {
            const double up = 1.1 * clamp(0.5 + 1.1 * c.out.z, 0, 1);  // white on top whichever way the sun is, as in billow()
            const Vec3 n = unit(c.out + toSun_ * up);
            mesh.indices.push_back(unsigned(mesh.vertices.size()));
            mesh.vertices.push_back({float(c.at.x), float(c.at.y), float(c.at.z), float(n.x), float(n.y), float(n.z), float(c.tone)});
        };
        const auto send = [&](const SlideWall::Corner& p, const SlideWall::Corner& q, const SlideWall::Corner& r) { put(p); put(q); put(r); };
        wall_.build(a, lane, wide, from, rider_ + Vec3{a.watched ? -5.0 : 0.0, 0, 2}, rider_.y - course.trackCentre(rider_.x), place, send);
        if (const double over = rider_.x - a.front; over < 11 && over > -60 && a.speed > 1) wall_.flood(a, lane, rider_.x, rider_.y - course.trackCentre(rider_.x), place, send);
        // Lumps that it pushes ahead of itself. Each is thrown out of the foot, hops down the hill and is caught up with again.
        for (int i = 0; i < 130; ++i) {
            const double turn = a.rolled * (0.35 + 0.35 * chance(i, 1, 67)) + chance(i, 2, 67), age = turn - std::floor(turn);
            const int again = int(std::floor(turn)) & 255;
            const double aside = wide * (2 * chance(i, again, 68) - 1), ahead = (1.5 + 6 * chance(i, again, 69)) * std::sin(pi * age) * a.power, x = a.edge(aside, lane) + ahead + 0.4;
            if (x < from || a.power < 0.15) continue;
            const double r = (0.14 + 0.75 * std::pow(chance(i, again, 70), 3)) * std::min(1.0, 6 * (1 - age)) * clamp(std::hypot(x - rider_.x, course.trackCentre(x) + aside - rider_.y) / 12 - 0.3, 0.15, 1), hop = std::fabs(std::sin(3 * pi * age)) * 1.7 * (1 - age) * a.power;
            const Vec3 at = place(x, aside) + Vec3{0, 0, 0.5 * r + hop};
            const int fine = std::min(fineness(at, r), r > 0.5 ? 2 : 1);  // they tumble by too fast for more
            if (fine < 0) continue;
            const double roll = 9 * age + i;
            blob(at, {std::cos(roll), 0, -std::sin(roll)}, {std::sin(roll), 0, std::cos(roll)}, {r, r * 0.85, r * 0.8}, 0.96, 0.70, 1 + i % 90, fine);
        }
        for (int i = 0; i < 30; ++i) {  // trunks it has taken along
            const double turn = a.rolled * (0.5 + 0.5 * chance(i, 3, 61)) + chance(i, 1, 61), age = turn - std::floor(turn);
            const int again = int(std::floor(turn)) & 255;
            const double aside = (course.halfWidth + 16) * (2 * chance(i, again, 62) - 1), half = Slide::lane(course.trackHalf(std::max(0.0, a.front)));
            if (std::fabs(aside) < half + 3) continue;
            const double x = a.edge(aside, half) + 3.5 - 4 * age, y = course.trackCentre(std::max(0.0, x)) + aside;
            if (x < from || a.power < 0.4) continue;
            const double spin = 5 * age + 6 * chance(i, again, 63);
            const Vec3 along{0.5 * std::cos(spin), 0.8 * std::sin(3 * chance(i, again, 64)), std::sin(spin)}, at{x, y, ground(x, y) + 1 + 0.6 * SlideWall::tall(a, std::fabs(aside) - half, a.front + a.arms - x, aside, a.rolled) * std::sin(pi * age)};
            const double long_ = (1.4 + 2.2 * chance(i, again, 65)) / length(along);
            limb(at - along * long_, at + along * long_, 0.13 + 0.1 * chance(i, again, 66), 0.07);
        }
    }

    // What it left behind, where somebody lies under it: lumps all over, and the snow that has been dug out round them.
    void drawBurial() {
        const auto& d = course.burial;
        if (!d.on) return;
        const auto lump = [&](double x, double y, double r, int id, double up) {
            const double turn = 6.28 * chance(id, 1, 91), roll = 1.2 * chance(id, 2, 91);
            const Vec3 f{std::cos(turn), std::sin(turn), 0}, u{-f.y * std::sin(roll), f.x * std::sin(roll), std::cos(roll)}, at{x, y, ground(x, y) + up * r};
            const size_t from = mesh.vertices.size();
            blob(at, f, u, {r, r * 0.85, r * 0.75}, 0.93, 0.93, 1 + id % 90, 2);
            dim(from, at);
        };
        for (int i = 0; i < 110; ++i) {
            const double x = d.at.x - 13 + 25 * chance(i, 3, 92), y = d.at.y + 30 * (chance(i, 4, 92) - 0.5), off = std::hypot(x - d.at.x, y - d.at.y);
            if (off > 2.8) lump(x, y, (0.07 + 0.34 * std::pow(chance(i, 5, 92), 3)) * std::min(1.0, off / 6), i, 0.25);
        }
        // The snow itself has no hole in it, so what was dug out lies in a bank around, and inside of that it is dark.
        if (d.open > 0.5) {
            constexpr int sides = 26, steps = 5;
            static constexpr double out[steps] = {0.84, 0.70, 0.56, 0.44, 0}, high[steps] = {-0.04, 0.06, 0.13, 0.03, 0.025}, tone[steps] = {0.93, 0.93, 0.42, 0.24, 0};
            const auto point = [&](int k, int i) {
                const double turn = 2 * pi * (i % sides) / sides, down = 0.5 + 0.5 * std::cos(turn), wild = chance(i % sides, k, 94);
                const double r = out[k] * (0.90 + 0.22 * wild), x = d.at.x + r * std::cos(turn), y = d.at.y + r * std::sin(turn);
                return Vec3{x, y, ground(x, y) + (k == 1 || k == 2 ? high[k] * (0.65 + 0.7 * wild) * (1 - 0.6 * down) : high[k])};
            };
            const size_t first = mesh.vertices.size();
            for (int k = 0; k + 1 < steps; ++k) for (int i = 0; i < sides; ++i) {
                const Vec3 a = point(k, i), b = point(k, i + 1), c = point(k + 1, i), e = point(k + 1, i + 1), up{0, 0, 1};
                face(a, b, c, up, tone[k]);
                if (k + 2 < steps) face(b, e, c, up, tone[k]);
            }
            dim(first, d.at);
        }
        for (int i = 0; i < (d.open > 0.5 ? 75 : 30) && d.open > 0; ++i) {  // round the hole, lowest down the hill, and more of it the further they have got
            const double a = 6.2832 * chance(i, 6, 93), down = 0.5 + 0.5 * std::cos(a), far = chance(i, 7, 93), out = 0.46 + 0.16 * d.open + 0.55 * far * far;
            lump(d.at.x + out * std::cos(a), d.at.y + out * std::sin(a), (0.07 + 0.20 * chance(i, 8, 93) * (1 - far)) * (0.5 + 0.5 * d.open) * (1 - 0.35 * down), 200 + i, d.open > 0.5 ? 0.35 * (1 - far) : -0.1);
        }
    }

    void drawPassengers(double seconds) {
        course.moments.liftSeconds = seconds;
        const Moments::Lifted& loose = course.moments.lifted;
        const auto snow = [this](double x, double y) { return course.snowTop(x, y); };
        int first = 0;
        for (const Lift& l : course.lifts()) {
            const double up = l.upOf(rider_.x, rider_.y), aside = l.asideOf(rider_.x, rider_.y);
            if (std::fabs(aside) < 110 && up > -140 && up < l.length + 140)
                for (int i = 0; i < l.chairs; ++i) {
                    const int people = Lift::strangers(i);
                    if (first + i == emptyChair || std::find(emptyAlso.begin(), emptyAlso.end(), first + i) != emptyAlso.end()) continue;
                    for (int k = 0; k < people; ++k) {
                        const bool plays = loose.chair == first + i && loose.seat == k;
                        if (!plays || !loose.off) drawPassenger(l.stranger(i, l.seatOf(i, k), seconds, snow), i, k, seconds, plays ? loose.wild : 0);
                    }
                }
            first += l.chairs;
        }
    }
    void drawPassenger(const Lift::Stranger& who, int i, int k, double seconds, double wild) {
        if (!who.here || std::hypot(who.board.x - rider_.x, who.board.y - rider_.y) > 100) return;
        const Vec3 f = who.way, r{-f.y, f.x, 0}, up{0, 0, 1};
        const double sits = who.seated, tone = 0.07 + 0.22 * chance(i, k, 79);
        const double swing = sits * 0.22 * std::sin(seconds * (1.5 + 0.7 * chance(i, k, 80)) + i * 2 + k) + wild * 0.75 * std::sin(seconds * 9), look = 0.9 * std::sin(std::floor(seconds / 3.1 + i + k * 0.5) * 1.9);
        // From standing over the board to sitting behind it.
        const Vec3 seat = who.board + f * (-0.50 * sits) + up * (0.84 - 0.38 * sits) + (f * (0.16 * std::sin(seconds * 9 + 1)) + r * (0.13 * std::sin(seconds * 6.1)) + up * (0.13 * std::fabs(std::sin(seconds * 8)))) * wild;  // messing about in the chair
        const bool waves = chance(i, k, 81) < 0.5 && std::hypot(seat.x - rider_.x, seat.y - rider_.y) < 60 && std::fmod(seconds + 9 * chance(i, k, 82), 9.0) < 3.2;  // half of them do, to somebody they see riding below
        blob(seat + up * 0.30, up, f * -1, {0.34, 0.21, 0.15}, tone, tone);
        for (double arm : {-1.0, 1.0}) {
            const Vec3 joint = seat + up * 0.52 + r * (arm * 0.2);
            if ((waves && arm > 0) || wild > 0) {
                const Vec3 elbow = joint + r * (arm * 0.2) + up * 0.14, hand = elbow + up * 0.27 + r * (0.16 * std::sin(seconds * (9 + 5 * wild) + arm));
                limb(joint, elbow, 0.055, tone);
                limb(elbow, hand, 0.05, tone);
            } else {
                const Vec3 elbow = joint - up * 0.24 + r * (arm * 0.05) + f * 0.06;
                limb(joint, elbow, 0.055, tone);
                limb(elbow, elbow + f * 0.25 - r * (arm * 0.1), 0.05, tone);
            }
        }
        blob(seat + up * 0.74, f * std::cos(look) + r * std::sin(look), up, {0.12, 0.11, 0.13}, 0.05, 0.12);
        const Vec3 deck = who.board + f * (0.6 * swing) + up * 0.05;
        const Vec3 along = f * (0.48 + 0.52 * (1 - sits)) + r * (0.88 * sits);  // the board, turned a little so that two fit side by side
        for (double leg : {-1.0, 1.0}) {
            const Vec3 hip = seat + r * (leg * 0.1), foot = deck + along * (leg * 0.24), knee = (hip + foot) * 0.5 + (f * (0.24 * sits + 0.06) + up * (0.22 * sits));
            limb(hip, knee, 0.075, tone * 0.8);
            limb(knee, foot, 0.06, tone * 0.8);
        }
        limb(deck - along * 0.74, deck + along * 0.74, 0.05, 0.05);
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
};

}  // namespace board
