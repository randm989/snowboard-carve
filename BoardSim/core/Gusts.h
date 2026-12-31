// Gusts: wind that crosses the hill in patches of its own, shared by the browser page and Unreal. A gust
// gathers over open snow, lifts loose powder into a glittering haze and carries it along the ground. Every
// tree it meets takes some of its strength, so it dies at the edge of a wood, and hardly starts inside one:
// nothing here knows what a groomed run is. Where no trees stand for a long way round, as in a bowl above the woods,
// many cross at once, wider and further off. They bend round the shape of the ground, and where it drops away the
// snow they carry sails out over the edge. They never push the rider. Units and axes as in Courses.h.
// Standard C++17.
#pragma once
#include "Snow.h"
#include <algorithm>
#include <array>

namespace board {

struct GustTuning {
    double every = 22;       // s between places where one tries to start, on a run between woods
    int most = 2;            // at once
    double everyWide = 3.2;  // and the same two where the land is wide open
    int mostWide = 6;
    double past = 7;         // s of rest, about, before the next one that sweeps right past the rider in wide open land
    double bends = 1.5;      // how readily one turns round a hump or along a gully, 1/s for each unit of slope
    double gather = 0.45;    // strength won over open snow, 1/s
    double tree = 0.65;      // share of its strength that a full-grown tree takes from the wind that meets it
    double wood = 0.5;       // and that it loses among trees, 1/s
    double slow = 4.5, fast = 7.5;  // m/s, and as much more at full strength
};

class Gusts {
public:
    static constexpr int lanes = 9;     // a gust is a row of these, side by side, so a tree shelters what is behind it
    static constexpr int mostHaze = 720;
    static constexpr int shakes = 8;    // trees that sway at a time
    GustTuning tune;

    struct Gust {
        Vec3 at, way;                   // the middle of its front, and where it blows
        double half = 7, life = 8, peak = 1, age = 0, big = 1;  // big: how much larger all of it is than one between woods
        std::array<double, lanes> power{};
        double strongest() const { return *std::max_element(power.begin(), power.end()); }
        double mean() const { double v = 0; for (double p : power) v += p; return v / lanes; }
        double kept = 0, look = 0;      // the share of it that the trees round here keep off, and s until it is worked out again
        double bend = 0;                // how fast it turns, rad/s
        bool aimed = false;             // it makes for where the rider will be, until it is there
        double swirl = 0;               // s until it draws the next one
        double born = 0, run = 0;       // how strong it has been at most, and how far it has come, m
        std::array<double, lanes> due{};
    };
    std::vector<Gust> gusts;
    // Powder in the air, for whoever paints Snow::grains. Its volume is below 0: that is what tells it from
    // clumps, and as big a number as it is wide, in metres. Its age goes from 0 to 1.
    std::vector<Grain> haze;
    // Trees it has hit: where they stand, and how far they are pushed, m for each square metre of height: a point
    // h above the foot moves by lean * h * h.
    struct Shaken { double x = 0, y = 0, leanX = 0, leanY = 0; };
    std::array<Shaken, shakes> shaken{};
    // Black ink that the wind draws in the air inside a gust: a line that runs along it and curls up, there for about
    // ten drawings. Everything about it holds still between drawings, twelve a second, whatever the frame rate.
    struct Swirl { Vec3 at, vel; double born = 0, life = 1, big = 1, high = 0.5, size = 1, turns = 1.3, run = 3, side = 1; uint32_t seed = 0; };
    static constexpr int mostSwirls = 16;
    std::vector<Swirl> swirls;
    double drawing() const { return std::floor(clock_ * 12) / 12; }  // when the drawing that shows now was made, s
    int started = 0;                    // for tests: how many ever grew to something

    void clear() { gusts.clear(); haze.clear(); floats_.clear(); swirls.clear(); shaken = {}; swings_ = {}; wait_ = random(0.15, 0.8); look_ = wide_ = 0; fresh_ = true; }
    void now() { wait_ = 0; sure_ = true; }
    double wide() const { return wide_; }  // how open the land round the way ahead is: 0 between woods, 1 where no tree stands

    // Once a frame. speed: the rider's, along way. shelter(x, y) is the share of the wind that trees round a spot keep off, 0 to 1.
    // trees(x, y, within, use) calls use(t) for each tree, with its x, y, tall and wide. hit(t, power, way)
    // is told of each one that a gust reaches.
    template <class Shelter, class Trees, class Hit>
    void update(const Course& course, const Vec3& rider, const Vec3& way, double speed, double dt, Shelter shelter, Trees trees, Hit hit) {
        clock_ += dt;
        rider_ = rider;
        ride_ = ride_ + (way * speed - ride_) * (1 - std::exp(-dt / 1.2));  // where the turns lead on the whole
        rest_ -= dt;
        lookRound(course, way, dt, shelter);
        if ((wait_ -= dt / (tune.every + (tune.everyWide - tune.every) * wide_)) <= 0) {
            wait_ = random(0.6, 1.4);
            const int past = wide_ > 0.5 && rest_ <= 0 && tune.mostWide > 0;  // there is always room for one that sweeps past
            if (sure_ || int(gusts.size()) < past + tune.most + int((tune.mostWide - tune.most) * wide_ + 0.5)) start(course, way, speed, shelter);
        }
        for (size_t i = 0; i < gusts.size();) {
            blow(gusts[i], course, dt, shelter, trees, hit);
            const Gust& g = gusts[i];
            const double dx = g.at.x - rider.x, dy = g.at.y - rider.y;  // one that the rider has left behind makes room for the next
            if (g.strongest() > 0.05 && std::hypot(dx, dy) < 280 && dx * way.x + dy * way.y > -45 - 2 * g.half) { ++i; continue; }
            gusts[i] = gusts.back();
            gusts.pop_back();
        }
        for (Gust& g : gusts) swirl(g, way, dt);
        for (size_t i = 0; i < swirls.size();) if (drawing() - swirls[i].born < swirls[i].life) ++i; else { swirls[i] = swirls.back(); swirls.pop_back(); }
        drift(course, dt);
        sway(dt);
    }

    // The wind of the gusts at a spot, m/s.
    Vec3 wind(double x, double y) const {
        Vec3 all;
        for (const Gust& g : gusts) {
            const double dx = x - g.at.x, dy = y - g.at.y, behind = -(dx * g.way.x + dy * g.way.y), across = (dy * g.way.x - dx * g.way.y) / g.half;
            if (behind < -1.5 || behind > length_ || std::fabs(across) > 1.1) continue;
            const double at = clamp((across + 1) / 2 * (lanes - 1), 0, lanes - 1);
            const int i = std::min(lanes - 2, int(at));
            const double power = g.power[size_t(i)] + (g.power[size_t(i + 1)] - g.power[size_t(i)]) * (at - i);
            const double envelope = ease((behind + 1.5) / 2.5) * (1 - ease((behind - 0.4 * length_) / (0.6 * length_))) * (1 - ease((std::fabs(across) - 0.75) / 0.35));
            all = all + g.way * (power * envelope * (tune.slow + tune.fast * power));
        }
        return all;
    }

private:
    static constexpr double length_ = 13;  // m, from its front to where the air is still again
    // Beside each haze grain: height over the snow, how fast it rises, its flight, the ground under it, how fast that climbs, and when to look again.
    struct Float { double high, up, spin; Vec3 vel; double ground, climb = 0, look = 0; };
    struct Swing { double x = 0, y = 0, power = 0, since = 1e9, reach = 0; Vec3 way; };
    std::vector<Float> floats_;
    std::array<Swing, shakes> swings_{};
    double wait_ = 0.3, clock_ = 0, wide_ = 0, wideAt_ = 0, look_ = 0;
    Vec3 rider_, ride_;  // where the rider is, and how they move
    double rest_ = 1;
    bool sure_ = false, fresh_ = true;
    uint32_t seed_ = 71, nextId_ = 0;

    double random() { seed_ = seed_ * 1664525u + 1013904223u; return double(seed_ >> 8) / 16777216.0; }
    double random(double lo, double hi) { return lo + (hi - lo) * random(); }
    static double clamp(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
    static double ease(double t) { t = clamp(t, 0, 1); return t * t * (3 - 2 * t); }

    template <class Shelter> void lookRound(const Course& course, const Vec3& way, double dt, Shelter shelter) {
        if ((look_ -= dt) <= 0) {
            look_ = 0.6;
            double kept = 0;
            int n = 0;
            for (double on : {-10.0, 25.0, 60.0, 100.0}) for (double off : {-75.0, -40.0, 0.0, 40.0, 75.0}) {
                const double x = rider_.x + way.x * on - way.y * off, y = rider_.y + way.y * on + way.x * off;
                if (x < 0 || x > course.length) continue;
                kept += shelter(x, y);
                ++n;
            }
            wideAt_ = n ? ease((0.11 - kept / n) / 0.09) : 0;
            if (fresh_) wide_ = wideAt_;
            fresh_ = false;
        }
        wide_ += (wideAt_ - wide_) * (1 - std::exp(-dt / 1.5));
    }

    // Somewhere round the way ahead, wood or not. What stands there decides what comes of it.
    template <class Shelter> void start(const Course& course, const Vec3& way, double speed, Shelter shelter) {
        Gust g;
        // Down and across the hill, as the drifts of SnowShapes.h lie, with a turn of its own; on some hills from the other side.
        const double turn = (int(course.id) % 2 ? 1 : -1) * (std::atan2(0.835, 0.55) + random(-0.8, 0.4));
        g.way = {std::cos(turn), std::sin(turn), 0};
        g.big = 1 + wide_ * random(0.2, 1.0);
        g.half = random(5.5, 9) * g.big;
        g.life = random(9, 15) + 6 * wide_;
        g.peak = random(0.6, 1);
        g.aimed = random() < 0.3 + 0.7 * wide_ && rest_ <= 0;
        for (const Gust& o : gusts) g.aimed = g.aimed && !o.aimed;
        if (g.aimed) { g.peak = std::max(g.peak, 0.85); rest_ = tune.past * random(0.6, 1.4); }
        // It should cross the way in front of the rider, or now and then right over them, so it starts where that will be once it has grown.
        const double from = random(8, 38), grown = 2.5 + from / 9;
        const Vec3 meet = rider_ + (g.aimed ? ride_ * (1 / std::max(3.0, length(ride_))) : way) * (speed * grown + (g.aimed ? 4 : random(18, 55 + 60 * wide_))) + Vec3{-way.y, way.x, 0} * (g.aimed ? 0 : random(-14, 14) * (1 + 3.5 * wide_));
        // Wind gathers where nothing is in its way, so of a few spots it takes the most open one.
        double least = 2;
        for (int i = 0; i < 4; ++i) {
            const Vec3 at = meet - g.way * from + Vec3{random(-9, 9), random(-9, 9), 0};
            const double kept = shelter(at.x, at.y);
            if (kept < least) { least = kept; g.at = at; }
        }
        if (g.at.x < 0 || g.at.x > course.length) return;
        for (double& p : g.power) p = 0.2 * random(0.6, 1) * (1 - 0.9 * least);
        if (sure_) { sure_ = false; g.life = std::max(g.life, 15.0); g.peak = 1; }
        gusts.push_back(g);
    }

    template <class Shelter, class Trees, class Hit> void blow(Gust& g, const Course& course, double dt, Shelter shelter, Trees trees, Hit hit) {
        g.age += dt;
        const double going = tune.slow + tune.fast * g.mean(), step = going * dt;
        // Trees between where its front was and where it is now. Each takes strength from its own lane and those beside it.
        const Vec3 side{-g.way.y, g.way.x, 0};
        const double wide = 2 * g.half / (lanes - 1);
        trees(g.at.x + g.way.x * step / 2, g.at.y + g.way.y * step / 2, g.half + step + 1, [&](const auto& t) {
            const double dx = t.x - g.at.x, dy = t.y - g.at.y, on = dx * g.way.x + dy * g.way.y, across = dx * side.x + dy * side.y;
            if (on < 0 || on >= step || std::fabs(across) > g.half + t.wide) return;
            const double at = clamp((across + g.half) / wide, 0, lanes - 1), power = g.power[size_t(at + 0.5)];
            const double big = std::min(1.0, t.tall / 7), reach = std::max(0.8, t.wide) / wide;
            for (int i = 0; i < lanes; ++i) {
                const double off = std::max(0.0, std::fabs(i - at) - reach);
                g.power[size_t(i)] *= 1 - tune.tree * big * std::exp(-off * off);
            }
            if (power < 0.12) return;
            shake(t.x, t.y, t.tall, power, g.way);
            burst(t, power, g.way, course);
            hit(t, power, g.way);
        });
        g.at = g.at + g.way * step;
        g.run += step;
        // Open snow feeds it, up to a point, and then it blows itself out.
        if ((g.look -= dt) <= 0) {
            g.look = 0.3;
            g.kept = shelter(g.at.x, g.at.y);
            // Round a hump, and along a gully: toward the side where the ground right here falls away more than it does all round.
            const auto across = [&](double off) { return (course.hill(g.at.x + side.x * off, g.at.y + side.y * off) - course.hill(g.at.x - side.x * off, g.at.y - side.y * off)) / (2 * off); };
            g.bend = clamp(-tune.bends * (across(g.half) - across(60)), -0.5, 0.5) + 0.12 * std::sin(0.7 * g.age + g.half * 9);
        }
        double bend = g.bend;
        if (g.aimed) {
            // It is slower than the rider and can't chase them. So it stays ahead and slants over, to be on their line just as they come by.
            const double pace = std::max(3.0, length(ride_)), ux = ride_.x / pace, uy = ride_.y / pace;
            const double dx = g.at.x - rider_.x, dy = g.at.y - rider_.y, ahead = dx * ux + dy * uy, off = dy * ux - dx * uy;
            double over = 0.5;  // the share of its way that goes across theirs
            for (int i = 0; i < 4; ++i) over = clamp(std::fabs(off) * std::max(1.0, pace - going * std::sqrt(1 - over * over)) / (std::max(1.0, ahead) * going), 0, 0.98);
            const double on = std::sqrt(1 - over * over), to = off > 0 ? -over : over, wx = ux * on - uy * to, wy = uy * on + ux * to;
            bend = clamp(3 * std::atan2(g.way.x * wy - g.way.y * wx, g.way.x * wx + g.way.y * wy), -0.8, 0.8);
            if (ahead < 2 || g.age > 14) g.aimed = false;
        }
        g.way = {g.way.x * std::cos(bend * dt) - g.way.y * std::sin(bend * dt), g.way.x * std::sin(bend * dt) + g.way.y * std::cos(bend * dt), 0};
        const std::array<double, lanes> was = g.power;
        for (int i = 0; i < lanes; ++i) {
            const double l = was[size_t(std::max(0, i - 1))], r = was[size_t(std::min(lanes - 1, i + 1))], here = was[size_t(i)];
            const double edge = std::fabs(i - (lanes - 1) / 2.0) / ((lanes - 1) / 2.0), most = g.peak * (1 - 0.55 * edge * edge);
            double p = here + 0.6 * dt * ((l + r) / 2 - here);
            if (g.age > g.life || here < 0.04) p -= 0.38 * dt;  // what a tree has stopped does not start again
            else p += (tune.gather * (1 - g.kept) * (1 - p / most) - tune.wood * g.kept * p) * dt;
            g.power[size_t(i)] = std::max(0.0, p);
        }
        if (g.born < 0.4 && g.strongest() >= 0.4) ++started;
        g.born = std::max(g.born, g.strongest());
        // Loose snow comes up where it blows hardest, just behind the front.
        for (int i = 0; i < lanes; ++i) {
            const double p = g.power[size_t(i)];
            g.due[size_t(i)] += dt * 24 * std::max(0.0, p - 0.12) * p * wide / 1.7 / std::pow(g.big, 1.6);  // larger ones have larger marks, not more of them
            while (g.due[size_t(i)] >= 1) {
                g.due[size_t(i)] -= 1;
                const double across = (i - (lanes - 1) / 2.0 + random(-0.6, 0.6)) * wide, back = length_ * 0.55 * random() * random();
                const Vec3 at = g.at + side * across - g.way * back;
                if (course.surfaceAt(at.x, at.y).loose < 0.2) continue;  // ice and rock have nothing to give
                const double veer = random(-0.45, 0.45);  // or all of its marks would lie alike
                puff(at, (g.way * std::cos(veer) + side * std::sin(veer)) * (going * random(0.65, 1.0)), 0.05 + 0.35 * random(), random(0.4, 1.7) * p * g.big, random(1.7, 3.4) * g.big * (1 + 0.3 * wide_), random(1.8, 3.2), course);
                if (std::hypot(at.x - rider_.x, at.y - rider_.y) < 70) glint(at + Vec3{random(-1.2, 1.2), random(-1.2, 1.2), 0}, g.way * (going * random(0.6, 1.0)), random(0.1, 1.0), random(0.4, 1.7) * p, course);
            }
        }
    }

    void swirl(Gust& g, const Vec3& way, double dt) {
        if ((g.swirl -= dt) > 0) return;
        const int lane = 1 + int(random() * (lanes - 2));
        const double p = g.power[size_t(lane)];
        g.swirl = random(0.12, 0.42);
        if (p < 0.35 || int(swirls.size()) >= mostSwirls) return;
        const Vec3 side{-g.way.y, g.way.x, 0};
        Swirl s;
        s.at = g.at + side * ((lane - (lanes - 1) / 2.0) * 2 * g.half / (lanes - 1)) - g.way * random(0, 7);
        s.vel = g.way * ((tune.slow + tune.fast * p) * 0.8);
        s.born = drawing();
        s.life = random(8, 13) / 12;
        s.high = random(0.2, 1.1);
        s.big = g.big;
        s.size = random(0.45, 1.0) * (0.6 + 0.5 * p) * g.big;
        s.turns = random() < 0.25 ? 0.4 : random(0.8, 1.45);  // some only lift at the end
        s.run = random(2.8, 5.5) * g.big;
        s.side = way.x * g.way.y - way.y * g.way.x >= 0 ? 1 : -1;  // to the rider's right, or left
        s.seed = seed_;
        swirls.push_back(s);
    }

    void add(const Vec3& at, const Vec3& vel, double high, double up, double wide, double life, bool shines, const Course& course) {
        if (haze.size() >= size_t(mostHaze)) return;
        Grain h;
        const double ground = course.hill(at.x, at.y);
        h.pos = {at.x, at.y, ground + high};
        h.vel = h.thrown = vel * -1;  // painted from its front backwards, so that it trails
        h.volume = -wide;
        h.id = nextId_ = (nextId_ + (shines == (nextId_ % 2 == 1) ? 2 : 1)) % 4094;  // odd ones are the glints
        haze.push_back(h);
        floats_.push_back({high, up, 1 / life, vel, ground});
    }
    void puff(const Vec3& at, const Vec3& vel, double high, double up, double wide, double life, const Course& course) { add(at, vel, high, up, wide, life, false, course); }
    void glint(const Vec3& at, const Vec3& vel, double high, double up, const Course& course) { add(at, vel, high, up, random(0.05, 0.11), random(0.9, 2.2), true, course); }

    // Where a tree stops it, the haze is thrown up against the branches.
    template <class Tree> void burst(const Tree& t, double power, const Vec3& way, const Course& course) {
        for (int i = 0; i < int(2 + 5 * power); ++i) {
            const double up = random(0.05, 0.7), out = t.wide * (1 - up);
            const Vec3 at{t.x - way.x * out * 0.7 + random(-out, out) * 0.6, t.y - way.y * out * 0.7 + random(-out, out) * 0.6, 0};
            puff(at, way * random(1, 3.5) + Vec3{random(-0.8, 0.8), random(-0.8, 0.8), 0}, t.tall * up, random(-0.3, 0.9), random(0.8, 1.6), random(1.2, 2.4), course);
            glint(at, way * random(1, 4), t.tall * up, random(-0.6, 0.4), course);
        }
    }

    void drift(const Course& course, double dt) {
        const double slower = std::exp(-0.55 * dt), settling = std::exp(-0.7 * dt);
        for (size_t i = 0; i < haze.size();) {
            Grain& h = haze[i];
            Float& f = floats_[i];
            h.age += f.spin * dt;
            if (h.age >= 1) {
                h = haze.back(); f = floats_.back();
                haze.pop_back(); floats_.pop_back();
                continue;
            }
            f.vel = f.vel * slower;
            h.vel = h.thrown = f.vel * -1;
            f.up = f.up * settling - 0.12 * dt;
            f.high = std::max(0.03, f.high + f.up * dt);
            // Snow stays up where the ground falls away under it, and only slowly sinks back to it.
            if ((f.look -= dt) <= 0) {  // asking for the ground is what costs, so only about nine times a second, a little ahead
                f.look = std::max(dt, 0.09 + 0.005 * (h.id % 8));
                f.climb = (course.hill(h.pos.x + f.vel.x * f.look, h.pos.y + f.vel.y * f.look) - f.ground) / f.look;
            }
            const double was = f.ground, now = f.ground += f.climb * dt;
            h.pos = h.pos + f.vel * dt;
            f.high += std::max(0.0, was - now - 0.6 * std::hypot(f.vel.x, f.vel.y) * dt) * 0.85 - std::max(0.0, f.high - 2.5) * 0.3 * dt;
            h.pos.z = now + f.high;
            ++i;
        }
    }

    void shake(double x, double y, double tall, double power, const Vec3& way) {
        Swing* s = &swings_[0];
        for (Swing& o : swings_) {
            if (o.x == x && o.y == y) { s = &o; break; }
            if (left(o) < left(*s)) s = &o;
        }
        *s = {x, y, power, 0, 0.25 * power / std::max(2.0, tall), way};
    }
    static double left(const Swing& s) { return s.power * std::exp(-0.9 * s.since); }
    void sway(double dt) {
        for (int i = 0; i < shakes; ++i) {
            Swing& s = swings_[size_t(i)];
            s.since += dt;
            const double t = s.since, k = t > 7 ? 0 : (1 - std::exp(-6 * t)) * std::exp(-0.75 * t) * (1 - t / 7), own = std::fmod(s.x * 7.3 + s.y * 3.1, 6.28);
            const double along = s.reach * k * (0.45 + 0.75 * std::cos(5.2 * t) + 0.22 * std::sin(17 * t + own)), across = s.reach * k * 0.35 * std::sin(6.7 * t + own);
            shaken[size_t(i)] = {s.x, s.y, s.way.x * along - s.way.y * across, s.way.y * along + s.way.x * across};
        }
    }
};

}  // namespace board
