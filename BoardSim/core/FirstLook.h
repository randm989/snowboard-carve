// FirstLook: how a run begins. The camera first stands well off, with the rider small and as much of the run in the picture as it
// can find, and then whips round and in to where the ride is watched from. Standard C++17, no engine dependency.
//
// The ride's own time all but stands still for the wide view and comes up to speed in the turn, so the rider is handed over
// already moving, and nobody loses time or a line to it. GameUi decides when there is one, and hosts get it through
// GameUi::through, pace and reins like the end of a scene. A press cuts the wide view short, it never cuts the picture.
#pragma once
#include "Courses.h"
#include "Scenery.h"
#include "Scenes.h"
#include <vector>

namespace board {

class FirstLook {
public:
    using View = ScenePlayer::View;
    double wideFor = 1.3;    // s of the wide view, in which it only creeps
    double whipFor = 2.3;    // s from there to behind the rider, slow at both ends and fast in the middle
    double drift = 0.10;     // how much of the way is a slow creep that runs under all of it, so that it never stands and never starts
    double hurried = 1.4;    // s for the way in once the player has pressed

    // A run is about to begin. Where it is seen from is found with the first picture of it.
    void arm() { armed_ = true; on_ = false; }
    void stop() { armed_ = on_ = false; }
    bool on() const { return on_ || armed_; }
    bool starting() const { return armed_; }  // and wants to know the way down
    // The player has seen enough: off it goes, at once.
    void press() { if (armed_) stop(); else if (on_ && clock_ < wideFor) { from_ = gone(); clock_ = wideFor; whip_ = hurried; } }
    // Once a frame while the ride has the screen, and not before the painting over it has gone.
    void update(double dt) {
        if (!on_) return;
        clock_ += std::min(dt, 0.05);  // the frame that built a hill was a long one
        if (clock_ >= wideFor + whip_ + reinsLag) on_ = false;
    }
    // How fast the ride's time goes, and how much of the player's hands the rider gets, 0 to 1.
    double pace() const { return armed_ ? still : on_ ? still + (1 - still) * whip((clock_ - wideFor) / whip_) : 1; }
    double reins() const { return armed_ ? 0 : on_ ? ease((clock_ - wideFor - 0.55 * whip_) / (0.45 * whip_ + reinsLag)) : 1; }
    // The picture is still on its way, so nothing placed by the ride's own camera lines up yet.
    bool away() const { return armed_ || (on_ && clock_ < wideFor + whip_); }

    // What the hill is seen through. `game` is the ride's own camera, `rider` where they are drawn, `trees` what stands beside the run.
    View through(const View& game, const Vec3& rider, const Course& course, const std::vector<TreePlace>* trees, const std::vector<Vec3>& run) {
        if (armed_) {
            armed_ = false;
            clock_ = 0; from_ = -1; whip_ = whipFor;
            on_ = plan(game, rider, course, trees, run);
            if (on_) pave(game, rider, course);
        }
        if (!away()) return game;
        return at(along(gone()), game, rider, course);
    }

    // The way down from a spot, a point every 10 m, for the picture to hold as much of as it can.
    static std::vector<Vec3> runFrom(const Course& course, const Vec3& at, int trail, int point) {
        std::vector<Vec3> all;
        if (!course.paths.empty()) {
            for (double d = 10; d < std::min(260.0, course.paths.lengthOf(0)); d += 10) all.push_back(course.paths.pointAt(0, d, 0));
        } else if (course.mountain) {
            if (trail < 0) trail = course.mountain->nearest(at.x, at.y, 40, true).trail;
            if (trail < 0) return all;
            const auto& p = course.mountain->trails[size_t(trail)].points;
            double gone = 0;
            for (size_t i = size_t(std::max(0, point)) + 1; i < p.size() && all.size() < 32; ++i) {
                gone += std::hypot(p[i].x - p[i - 1].x, p[i].y - p[i - 1].y);
                if (gone >= 10) { gone = 0; all.push_back({p[i].x, p[i].y, course.hill(p[i].x, p[i].y)}); }
            }
        } else for (double x = at.x + 10; x < std::min(course.length, at.x + 330); x += 10) {
            const double y = course.trackCentre(x);
            all.push_back({x, y, course.hill(x, y)});
        }
        return all;
    }
    double seen() const { return seen_; }  // of the way down, how much the wide view shows, 0 to 1

private:
    static constexpr double still = 0.06, lens = 48, reinsLag = 0.35;
    struct Tree { double x, y, foot, wide, tall; };
    struct Spot { double x, y; };
    bool armed_ = false, on_ = false;
    static constexpr int pieces = 48;
    double paved_[pieces + 1] = {};
    double whip_ = 1;
    double clock_ = 0, from_ = -1, seen_ = 0;
    double turn_ = 0, wide_ = 0, high_ = 0;  // where it starts, from the rider: the angle from behind them, how far off, how high
    Spot spot_{};                            // and where the rider stands in that picture

    static double ease(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
    static double whip(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * t * (t * (6 * t - 15) + 10); }
    static Vec3 unit(const Vec3& v) { return v * (1 / std::max(1e-9, length(v))); }
    // How much of the turn is behind it, 0 to 1, as it is felt: by how fast the picture goes past, not by metres.
    double gone() const {
        const double k = whip((clock_ - wideFor) / whip_);
        return from_ >= 0 ? from_ + (1 - from_) * k : drift * whip(clock_ / (wideFor + whip_)) + (1 - drift) * k;
    }
    // The way in is far longer in metres at its start and turns the most near its end. So it is measured once, in how much
    // each piece of it moves the picture, and `along` finds the place on it for a share of that. The speed is then all gone()'s.
    void pave(const View& game, const Vec3& rider, const Course& course) {
        View was = at(0, game, rider, course);
        paved_[0] = 0;
        for (int i = 1; i <= pieces; ++i) {
            const View v = at(double(i) / pieces, game, rider, course);
            const double turned = length(unit(v.target - v.eye) - unit(was.target - was.eye)), went = length(v.eye - was.eye) / std::max(2.0, length(v.eye - rider));
            paved_[i] = paved_[i - 1] + std::hypot(turned, went) + 0.2 / pieces;
            was = v;
        }
        const double all = paved_[pieces];
        for (double& p : paved_) p /= all;
    }
    double along(double share) const {
        if (share >= 1) return 1;
        int i = 0;
        while (i < pieces - 1 && paved_[i + 1] < share) ++i;
        // Through the corners smoothly, or each would be a small jolt.
        const auto slope = [&](int n) { const int a = std::max(0, n - 1), b = std::min(int(pieces), n + 1); return double(b - a) / pieces / (paved_[b] - paved_[a]); };
        const double w = paved_[i + 1] - paved_[i], t = (share - paved_[i]) / w, u = t * t * (3 - 2 * t);
        return (i + u) / pieces + w * t * (1 - t) * ((1 - t) * slope(i) - t * slope(i + 1));
    }
    // The picture from a place on the way in, 0 the wide view and 1 the ride's own.
    View at(double k, const View& game, const Vec3& rider, const Course& course) const {
        View v = game;
        v.eye = eyeAt(k, game, rider, course);
        v.fov = lens + (game.fov - lens) * k;
        // The rider goes evenly from where they stand in the wide picture to where they stand in the ride's, and never out of it.
        const Vec3 chest = rider + Vec3{0, 0, 1}, b = unit(game.target - game.eye);
        const Spot end = spotOf(game.eye, b, chest);
        const Vec3 a = lookFor(v.eye, chest, {spot_.x + (end.x - spot_.x) * k, spot_.y + (end.y - spot_.y) * k});
        v.target = v.eye + unit(a + (b - a) * std::pow(k, 8)) * (8 + 12 * (1 - k));
        v.roll = game.roll * k;
        return v;
    }
    Vec3 eyeAt(double k, const View& game, const Vec3& rider, const Course& course) const {
        const Vec3 end = game.eye - rider;
        const double wide = std::max(0.5, std::hypot(end.x, end.y)), behind = std::atan2(end.y, end.x), a = behind + turn_ * (1 - k);
        const double r = wide_ * std::pow(wide / wide_, k);  // evenly, as the rider grows in the picture
        Vec3 eye = rider + Vec3{std::cos(a) * r, std::sin(a) * r, high_ + (end.z - high_) * k};
        // Over the snow, and up to that height without a corner in the way there.
        if (course.paths.empty() && k < 1) { const double soft = 1 - k, over = eye.z - course.hill(eye.x, eye.y) - 0.9 * soft; eye.z += 0.5 * (std::sqrt(over * over + soft * soft) - over) * std::min(1.0, 4 * soft); }
        return eye;
    }
    // Where a point is in a picture, to the right and up, as a share of how far ahead it is.
    static Spot spotOf(const Vec3& eye, const Vec3& f, const Vec3& p) {
        const Vec3 r = unit(cross({0, 0, 1}, f)), d = p - eye;
        const double z = std::max(0.1, dot(d, f));
        return {dot(d, r) / z, dot(d, cross(f, r)) / z};
    }
    // Which way to look, upright, to have a point there.
    static Vec3 lookFor(const Vec3& eye, const Vec3& p, const Spot& at) {
        const Vec3 d = p - eye;
        const double z = length(d) / std::sqrt(1 + at.x * at.x + at.y * at.y);
        const double tilt = std::asin(std::max(-1.0, std::min(1.0, d.z / z / std::sqrt(1 + at.y * at.y)))) - std::atan(at.y);
        const double yaw = std::atan2(d.y, d.x) - std::atan2(at.x, std::cos(tilt) - at.y * std::sin(tilt));
        return {std::cos(yaw) * std::cos(tilt), std::sin(yaw) * std::cos(tilt), std::sin(tilt)};
    }
    static bool passes(const Vec3& from, const Vec3& to, const Course& course, const std::vector<Tree>& trees, double over) {
        const Vec3 way = to - from;
        if (course.paths.empty()) for (int i = 1; i < 14; ++i) { const Vec3 p = from + way * (i / 14.0); if (course.hill(p.x, p.y) > p.z + over) return false; }
        const double per = 1 / std::max(1e-6, way.x * way.x + way.y * way.y);
        for (const Tree& t : trees) {
            const double u = std::max(0.0, std::min(1.0, ((t.x - from.x) * way.x + (t.y - from.y) * way.y) * per));
            const double dx = from.x + way.x * u - t.x, dy = from.y + way.y * u - t.y, most = t.wide + 0.6;
            if (dx * dx + dy * dy > most * most * 1.0001 && from.z + way.z * u > t.foot) continue;  // nearly all of them, in thick woods
            const Vec3 p = from + way * u;
            const double up = (p.z - t.foot) / t.tall;
            if (up < 1 && std::hypot(p.x - t.x, p.y - t.y) < t.wide * (1 - std::max(0.0, up)) + (u < 0.01 ? 0.6 : 0)) return false;
        }
        return true;
    }
    bool plan(const View& game, const Vec3& rider, const Course& course, const std::vector<TreePlace>* beside, const std::vector<Vec3>& run) {
        if (run.size() < 4) return false;
        std::vector<Tree> trees;
        const auto add = [&](double x, double y, double size) { if (std::hypot(x - rider.x, y - rider.y) < 60) trees.push_back({x, y, course.hill(x, y), 1.8 * size, 8 * size}); };
        if (course.mountain) {
            for (int i = Mountain::treeSquare(rider.x - 60); i <= Mountain::treeSquare(rider.x + 60); ++i) for (int j = Mountain::treeSquare(rider.y - 60); j <= Mountain::treeSquare(rider.y + 60); ++j)
                for (const auto& t : course.mountain->treesIn(i, j)) add(t.x, t.y, t.size * (t.kind == 3 ? 0.45 : 1));
        } else {
            int n = 0;
            for (const Feature& f : course.features) if (f.kind == Feature::Trunk) add((f.x0 + f.x1) / 2, (f.y0 + f.y1) / 2, lookOfTrunk(++n, f).size);
        }
        if (beside) for (const TreePlace& t : *beside) add(t.x, t.y, t.scale);

        const double tall = std::tan(lens / 114.59156), across = tall * 16 / 9;
        double best = -1e9;
        for (const double turn : {0.4, 0.65, 0.9, 1.15, 1.4, 1.75}) for (const double side : {-1.0, 1.0}) for (const double wide : {12.0, 16.0, 20.0, 25.0}) for (const double high : {4.0, 7.0, 10.0, 14.0}) {
            turn_ = turn * side; wide_ = wide; high_ = high;
            const Vec3 eye = eyeAt(0, game, rider, course), chest = rider + Vec3{0, 0, 1};
            if (!passes(eye, chest, course, trees, 0)) continue;
            bool room = true;  // for the whole way in
            for (double k = 0.1; k < 0.95 && room; k += 0.1) room = passes(eyeAt(k, game, rider, course), chest, course, trees, 0);
            if (!room) continue;
            std::vector<char> clear(run.size());
            for (size_t i = 0; i < run.size(); i += 2) clear[i] = passes(eye, run[i] + Vec3{0, 0, 0.5}, course, trees, 0.3);
            // It looks somewhere between the rider and the way down, so that both are in the picture.
            for (const size_t far : {size_t(1), size_t(3), size_t(6), size_t(10), size_t(16)}) for (const double part : {0.35, 0.6, 1.0}) {
                if (far >= run.size()) continue;
                const Vec3 aim = eye + (unit(chest - eye) * (1 - part) + unit(run[far] - eye) * part) * 30;
                const Vec3 f = unit(aim - eye), r = unit(cross({0, 0, 1}, f)), u = cross(f, r);
                const auto at = [&](const Vec3& p, double& x, double& y) { const Vec3 d = p - eye; const double z = dot(d, f); if (z < 0.5) return false; x = dot(d, r) / z / across; y = dot(d, u) / z / tall; return true; };
                double x = 0, y = 0;
                if (!at(chest, x, y) || std::fabs(x) > 0.68 || y < -0.68 || y > 0.35) continue;
                double shows = 0;
                for (size_t i = 0; i < run.size(); i += 2) { double a = 0, b = 0; shows += clear[i] && at(run[i], a, b) && std::fabs(a) < 0.92 && b > -0.92 && b < 0.8; }
                shows /= double((run.size() + 1) / 2);
                // Off to the side enough to have a way to whip round, near enough to know who it is, and some sky over it all.
                const double sky = f.z > -0.3 ? 0 : 1.5 * (-0.3 - f.z);
                const double worth = shows - 0.15 * std::fabs(turn - 1.15) - 0.02 * std::fabs(wide - 16) - sky - 0.1 * std::max(0.0, 0.2 - std::fabs(x));
                if (shows > 0.12 && worth > best) { best = worth; best_ = {turn_, wide_, high_, shows}; bestSpot_ = spotOf(eye, f, chest); }
            }
        }
        if (best < -1e8) return false;
        turn_ = best_.turn; wide_ = best_.wide; high_ = best_.high; seen_ = best_.shows; spot_ = bestSpot_;
        return true;
    }
    struct Best { double turn, wide, high, shows; } best_{};
    Spot bestSpot_{};
};

}  // namespace board
