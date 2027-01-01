// The photographers as people beside the run: they wait with the camera at their chest, bring it up as the player comes, flash, and are glad about a good one.
// Photos.h says when. Standard C++17, no engine dependency.
#pragma once
#include "Photos.h"
#include "Poses.h"
#include "Riders.h"
#include <memory>
#include <vector>

namespace board {

class PhotoCrew {
public:
    void clear() { all_.clear(); }
    void took(const Photo& p) { if (size_t(p.by) < all_.size()) { One& o = *all_[size_t(p.by)]; o.since = 0; o.glad = p.kind != Photo::Passing && p.kind != Photo::Fallen; } }

    // After riders.draw().
    void draw(Riders& riders, const Course& c, const Snow& snow, const Tuning& tune, const State& player, const Vec3& eye, double dt) {
        const auto& who = c.photographers();
        if (all_.size() != who.size()) { all_.clear(); for (size_t i = 0; i < who.size(); ++i) all_.push_back(std::make_unique<One>(int(i))); }
        for (size_t i = 0; i < who.size(); ++i) {
            const Photographer& p = who[i];
            One& o = *all_[i];
            o.since += dt;
            if (std::hypot(p.x - eye.x, p.y - eye.y) > 400) continue;
            const Vec3 chest = player.pos + Vec3{0, 0, 0.9}, over{p.x, p.y, c.hill(p.x, p.y) + 1.4};
            const bool comes = player.pos.x > p.x0 - 25 && player.pos.x < p.x1 && std::fabs(player.pos.y - p.y) < 90;
            Vec3 at = comes || p.shows.empty() ? chest : Vec3{p.shows[0].x, p.shows[0].y, c.hill(p.shows[0].x, p.shows[0].y)};
            const double flat = std::max(0.5, std::hypot(at.x - over.x, at.y - over.y));
            const Vec3 way = Vec3{at.x - over.x, at.y - over.y, 0} * (1 / flat);
            const int does = o.since > 0.5 && o.since < 3 && o.glad ? 2 : comes || o.since <= 0.5 ? 1 : 0;
            // They stay turned as they are until it shows, as people on their feet do.
            if (!o.placed || o.does != does || dot(o.way, way) < 0.97) { o.way = way; o.does = does; o.placed = true; ++o.body.panel.change; }
            State s;
            s.pos = {p.x, p.y, c.hill(p.x, p.y)};
            s.up = {0, 0, 1};
            s.heading = Riders::standing(o.way, false);
            s.load = tune.gravity;
            const double rises = (c.hill(p.x + 0.3 * o.way.x, p.y + 0.3 * o.way.y) - c.hill(p.x - 0.3 * o.way.x, p.y - 0.3 * o.way.y)) / 0.6, lift = std::min(0.24, std::max(-0.24, 0.2 * rises));
            rider::Pose pose;
            if (does == 2) { pose = *rider::poseCalled("cheers"); pose.left = {0.05, 0.25, -0.16}; }  // the other hand keeps hold of it
            else if (does == 1) { pose.left = {0.10, 0.27, 0.21}; pose.right = {-0.10, 0.25, 0.21}; pose.bend = 0.05; pose.toesL = 0.15; pose.toesR = -0.3; }
            else { pose.left = {0.09, 0.25, -0.16}; pose.right = {-0.10, 0.24, -0.15}; pose.bend = 0.04; pose.toesL = 0.15; pose.toesR = -0.3; }
            pose.stepL = {-0.08, 0.2, lift}; pose.stepR = {0.12, -0.2, -lift};
            rider::strike(o.body.panel, pose);
            o.body.panel.on = true;
            o.body.panel.looks = does != 0;
            o.body.panel.look = at;
            o.body.afoot = true;
            o.body.update(s, {}, tune, dt);
            const double deep = std::min(0.3, std::max(0.05, 0.5 * c.surfaceAt(p.x, p.y).depth));
            if (length(s.pos + Vec3{0, 0, Photos::eyes} - eye) < 0.8) continue;  // the picture is being made through their eyes, and their gloves would be all over it
            riders.drawGuest(o.body, o.wears, s, deep, snow, eye);
            const double steep = does == 1 ? (at.z - over.z) / flat : 0;
            const Vec3 f = Vec3{o.way.x, o.way.y, steep} * (1 / std::sqrt(1 + steep * steep)), r = cross({0, 0, 1}, o.way), u = cross(f, r);
            const double high = does == 1 ? 1.47 : 1.12;
            camera(riders.mesh, s.pos + Vec3{0, 0, high - deep} + o.way * (does == 1 ? 0.27 : 0.25) + r * (does == 2 ? 0.05 : 0), f, r, u, o.since < 0.12);
        }
    }

private:
    struct One {
        rider::Animator body;
        rider::Outfit wears;
        Vec3 way{-1, 0, 0};
        double since = 100;      // s since they last pressed the button
        int does = 0;            // waits, aims, is glad
        bool glad = false, placed = false;
        explicit One(int i) {
            wears.hat = i % 2 ? rider::Outfit::Hood : rider::Outfit::Beanie;
            wears.cut = rider::Outfit::Puffy;
            wears.jacket = 0.15; wears.trousers = 0.3; wears.hatTone = 0.1;
            wears.pack = true;
            body.lively = body.scarf = body.limp = false;
        }
    };
    std::vector<std::unique_ptr<One>> all_;

    static void box(Shape& to, const Vec3& at, const Vec3& f, const Vec3& r, const Vec3& u, double x0, double x1, double wide, double tall, double tone) {
        Vec3 p[8];
        for (int i = 0; i < 8; ++i) p[i] = at + f * (i & 1 ? x1 : x0) + r * (i & 2 ? wide : -wide) + u * (i & 4 ? tall : -tall);
        const int faces[6][4] = {{0, 2, 6, 4}, {1, 5, 7, 3}, {0, 4, 5, 1}, {2, 3, 7, 6}, {0, 1, 3, 2}, {4, 6, 7, 5}};
        const Vec3 out[6] = {f * -1, f, r * -1, r, u * -1, u};
        for (int k = 0; k < 6; ++k) for (int i : {0, 2, 1, 0, 3, 2}) {
            const Vec3& v = p[faces[k][i]];
            to.indices.push_back(unsigned(to.vertices.size()));
            to.vertices.push_back({float(v.x), float(v.y), float(v.z), float(out[k].x), float(out[k].y), float(out[k].z), float(tone)});
        }
    }
    static void camera(Shape& to, const Vec3& at, const Vec3& f, const Vec3& r, const Vec3& u, bool flash) {
        box(to, at, f, r, u, -0.05, 0.05, 0.085, 0.06, 0.05);
        box(to, at, f, r, u, 0.05, 0.27, 0.05, 0.05, 0.1);    // a long lens
        box(to, at, f, r, u, 0.27, 0.275, 0.042, 0.042, 0.5);
        box(to, at + u * 0.085, f, r, u, -0.03, 0.045, 0.04, 0.03, flash ? 0.8 : 0.08);
        if (flash) box(to, at + u * 0.10, f, r, u, 0.05, 0.06, 0.17, 0.17, 0.8);
    }
};

}  // namespace board
