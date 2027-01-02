// The tracks that boards leave, for the whole ride. Snow.h keeps every grain, but only in the 41 m
// around the player. This keeps a thin record of each rider's track instead: it is laid into the
// fine snow whenever that comes over it, and drawn as a ribbon on the hill everywhere else. It takes
// any State, so the player and the other riders leave the same kind of track. Standard C++17.
#pragma once
#include "Groomer.h"
#include "OldTracks.h"
#include "Scenery.h"
#include "Snow.h"
#include <algorithm>
#include <array>
#include <deque>
#include <functional>

namespace board {

class Trails {
public:
    static constexpr double step = 0.45;     // m between marks
    static constexpr double seen = 130;      // m; further off a track is thinner than a pixel
    static constexpr size_t longest = 9000;  // marks a rider's track can have, about 4 km

    static constexpr int guests = 1000000;   // friends are numbered from here, clear of the numbers that Riders gives

    using Mark = TrackMark;

    // One ribbon for all of them, to draw with the material that Life uses. `version` goes up when it changes.
    Shape mesh;
    int version = 0;
    // The same pieces as `mesh.indices`, each as the first corners of its two rows, for a card that wants them all alike:
    // banks have 11 corners to a row, bands 2.
    std::vector<std::array<unsigned, 2>> banks, bands;
    // Does a job for every number below the first argument, if the engine can do many at once.
    std::function<void(size_t, const std::function<void(size_t)>&)> spread;
    OldTracks* old = nullptr;  // lines from earlier rides, to draw as well
    const Groomer* groomer = nullptr;  // the snowcats that wipe tracks out, if there are any

    // With `keep` the friends' tracks stay: they ride on while the player starts again.
    void clear(bool keep = false) {
        lines_.erase(std::remove_if(lines_.begin(), lines_.end(), [keep](const Line& l) { return !keep || l.who < guests; }), lines_.end());
        wait_ = 0; drawnAt_ = {1e9, 0, 0}; empty(); ++version;
    }
    // Their track goes too, once the player is too far off to see it.
    void forget(int who) { if (Line* l = find(who)) l->over = true; }
    // The fine snow was wiped or put back as it was: lay what belongs there again.
    void relay() {
        for (Line& l : lines_) for (Mark& m : l.marks) m.laid = false;
        if (old) old->relay();
    }
    // The ride of `who` is over: its line joins the old ones, where stays(x, y).
    template <class Stays> void retire(int who, const Stays& stays) {
        Line* l = find(who);
        if (!l || !old) return;
        old->add(l->marks, stays);
        l->marks.clear();
        l->broken = true;
    }

    // After every step of a ride. `who` is any number that stays the rider's own.
    // `pressing` says that Snow is already marking the fine snow for this rider. With `lasting` no snowcat wipes it out.
    void note(int who, const State& s, const Tuning& tune, const Ground& g, bool pressing, bool lasting = false) {
        Line* l = find(who);
        if (!l) { lines_.push_back({}); l = &lines_.back(); l->who = who; }
        if (s.airborne || g.surface.loose <= 0) { l->broken = true; return; }
        const double moved = std::hypot(s.pos.x - l->last.x, s.pos.y - l->last.y);
        if (moved < step) return;
        const bool joined = !l->broken && moved < 3 * step;
        l->last = s.pos;
        l->broken = false;
        // Flat, the whole base shows as a light band. On edge it is a thin deep line under that edge.
        // Across its path the board sweeps as wide as it is long.
        const double tilt = std::fabs(s.edge), on = smooth(tilt / 0.35), across = std::sin(s.slipAngle);
        const Vec3 right = cross(s.up, s.heading);
        Mark m;
        m.pos = s.pos + right * ((s.edge > 0 ? 1 : -1) * tune.halfWidth * 0.75 * on * (1 - s.skid));
        m.nx = float(g.normal.x / g.normal.z);
        m.ny = float(g.normal.y / g.normal.z);
        const double base = 0.26 * (1 - on) + 0.11 * on;
        m.wide = float(std::max(base, 1.24 * across * smooth(across / 0.35)));
        m.deep = float((0.03 + 0.07 * on * (1 - s.skid) + 0.015 * s.skid) * std::min(1.5, g.surface.loose * std::min(1.0, g.surface.loose)));  // hard snow takes hardly any
        if (s.sink > 0) {  // in deep snow the whole board leaves a trench
            m.wide = std::max(m.wide, float(0.26 * smooth(s.sink / 0.05)));  // and Snow::groove lets its walls fall in
            m.deep = std::max(m.deep, float(s.sink + 0.15 * std::min(g.surface.depth, 0.5)));
        }
        const double cut = std::min(1.0, m.deep / 0.08);
        m.ink = float(0.17 + 0.06 * smooth((cut - 0.15) / 0.3) + 0.22 * smooth((cut - 0.35) / 0.27) + 0.22 * cut * cut);  // as snow.hlsl paints the same depth up close
        // A trench in deep snow stays a wash, and other people's tracks are quieter than the player's own.
        const double trench = smooth((m.deep - 0.065) / 0.045), quiet = pressing ? 1.0 : 0.8 + 0.2 * trench;
        m.ink = float(m.ink * quiet * (1 - 0.45 * trench));
        if (!pressing) m.deep = float(m.deep * (0.75 + 0.25 * trench));
        if (s.fall != Fall::None) { m.pos = s.pos; m.wide = 0.55f; m.deep = 0.03f; m.ink = 0.2f; }  // a body slid here
        m.pos.z -= s.rut;  // on the hill itself, for the ribbon
        m.joined = joined;
        m.laid = pressing;
        if (groomer) m.born = lasting ? 1e9f : groomer->stamp();
        l->marks.push_back(m);
        if (l->marks.size() > longest) l->marks.pop_front();
    }
    size_t marks(int who) const { for (const Line& l : lines_) if (l.who == who) return l.marks.size(); return 0; }

    // The track of `who` starts and ends in a shallow point over so many marks, not in a square edge.
    void taper(int who, int over) {
        Line* l = find(who);
        if (!l) return;
        const int n = int(l->marks.size());
        for (int i = 0; i < n; ++i) {
            const double k = smooth(double(std::min(i, n - 1 - i)) / over);
            Mark& m = l->marks[size_t(i)];
            m.wide *= float(0.3 + 0.7 * k); m.deep *= float(k); m.ink *= float(0.02 + 0.98 * k);
        }
    }

    // Once a frame. `day` and `shade` give the light the ribbon lies in; shade may be null. A scene may look at the hill
    // from far away from the player: with `eye`, tracks are drawn as fine as they need to be from there.
    void update(const Vec3& player, Snow& snow, const Daylight& day, const ShadeMap* shade, double dt, const Vec3* eye = nullptr) {
        if ((wait_ -= dt) > 0) return;
        wait_ = 0.1;
        for (Line& l : lines_)
            for (size_t i = 0; i < l.marks.size(); ++i) {
                Mark& m = l.marks[i];
                if (groomed(m, player) && i + 1 < l.marks.size()) l.marks[i + 1].joined = false;
                if (!snow.reaches(m.pos.x, m.pos.y, 0.3)) { m.laid = false; continue; }
                if (m.laid) continue;
                m.laid = true;
                if (m.joined && i > 0) snow.groove(l.marks[i - 1].pos, m.pos, m.wide, m.deep, std::min(1.0, m.ink * 2.8));
            }
        if (old) for (size_t r = 0; r < old->rides.size(); ++r) {
            std::vector<Mark>& marks = old->rides[r];
            const double left = old->left(r);
            for (size_t i = 0; i < marks.size(); ++i) {
                Mark& m = marks[i];
                if (i % block == 0 && distant(m, player)) { i += block - 1; continue; }
                if (groomed(m, player) && i + 1 < marks.size()) marks[i + 1].joined = false;
                if (!snow.reaches(m.pos.x, m.pos.y, 0.3)) { m.laid = false; continue; }
                if (m.laid) continue;
                m.laid = true;
                if (m.joined && i > 0) snow.groove(marks[i - 1].pos, m.pos, m.wide, m.deep * (0.2 + 0.35 * left), std::min(1.0, m.ink * left * 2.8));  // its edges have fallen in
            }
        }
        since_ += 0.1;
        // Often enough that the end of the ribbon stays under the edge of the fine snow, however fast the ride.
        const Vec3 from = eye && std::hypot(eye->x - player.x, eye->y - player.y) > 20 ? *eye : player;
        const double gone = std::hypot(from.x - drawnAt_.x, from.y - drawnAt_.y);
        if (gone < 1.5 && (since_ < 0.4 || gone < 0.01)) return;
        since_ = 0;
        drawnAt_ = from;
        ribbon(from, snow, day, shade);
    }

private:
    struct Line { int who = 0; std::deque<Mark> marks; Vec3 last{1e9, 0, 0}; bool broken = true, over = false; };
    std::vector<Line> lines_;
    double wait_ = 0, since_ = 0;
    Vec3 drawnAt_{1e9, 0, 0}, centre_;

    // Wipes a mark near the player that the cats have been over. Says whether it has just gone.
    bool groomed(Mark& m, const Vec3& player) const {
        if (!groomer || m.wiped() || !groomer->since(m.born)) return false;
        if (std::hypot(m.pos.x - player.x, m.pos.y - player.y) > seen + 10 || !groomer->gone(m.pos.x, m.pos.y, m.born)) return false;
        m.ink = m.deep = 0;
        m.joined = false;
        return true;
    }
    static constexpr size_t block = 64;  // marks to look at together
    // Whether none of the block that starts here can be seen. Joined marks are at most 3 steps apart.
    static bool distant(const Mark& m, const Vec3& player) { return std::hypot(m.pos.x - player.x, m.pos.y - player.y) > seen + 3 * step * double(block); }
    static double smooth(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
    Line* find(int who) { for (Line& l : lines_) if (l.who == who) return &l; return nullptr; }

    void ribbon(const Vec3& player, const Snow& snow, const Daylight& day, const ShadeMap* shade) {
        empty();
        ++version;
        centre_ = player;
        const Vec3 sun = day.toSun();
        if (old) for (size_t r = 0; r < old->rides.size(); ++r) {  // oldest first, so that newer ones lie over them
            const std::vector<Mark>& marks = old->rides[r];
            const Mark* from = nullptr;
            double run = 0;
            for (size_t i = 0; i < marks.size(); ++i) {
                if (i % block == 0 && distant(marks[i], player)) { i += block - 1; from = nullptr; continue; }
                stretch(marks[i], from, run, snow, old->left(r));
            }
        }
        for (Line& l : lines_) {
            const Mark* from = nullptr;
            double run = 0;
            bool near = false;
            for (size_t i = 0; i < l.marks.size(); ++i) {
                const Mark& m = l.marks[i];
                near = near || std::hypot(m.pos.x - player.x, m.pos.y - player.y) < seen;
                stretch(m, from, run, snow, 1, i + 1 == l.marks.size() || !l.marks[i + 1].joined);
            }
            if (l.over && !near) l.marks.clear();
        }
        lines_.erase(std::remove_if(lines_.begin(), lines_.end(), [](const Line& l) { return l.over && l.marks.empty(); }), lines_.end());
        mesh.vertices.resize(rows_.empty() ? 0 : rows_.back().first + rows_.back().count());
        constexpr size_t some = 64;
        const std::function<void(size_t)> fill = [&](size_t part) {
            for (size_t i = part * some; i < std::min(rows_.size(), (part + 1) * some); ++i) lay(rows_[i], snow, sun, day.sun, shade);
        };
        const size_t parts = (rows_.size() + some - 1) / some;
        if (spread && parts > 2) spread(parts, fill);
        else for (size_t part = 0; part < parts; ++part) fill(part);
    }
    void empty() { mesh.vertices.clear(); mesh.indices.clear(); banks.clear(); bands.clear(); rows_.clear(); }
    // Draws from the mark `from` to this one, when it is far enough along or the `last` before a gap.
    void stretch(const Mark& m, const Mark*& from, double& run, const Snow& snow, double left, bool last = false) {
        const double off = std::hypot(m.pos.x - centre_.x, m.pos.y - centre_.y);
        // The fine snow shows its own track. The ribbon starts just inside its edge, so no gap opens as it moves on.
        if (off > seen || snow.reaches(m.pos.x, m.pos.y, 3)) { from = nullptr; return; }
        if (!from || !m.joined) { from = &m; run = 0; open_ = false; return; }
        run += step;
        if (run < 0.025 * off && !last) return;  // further off, longer pieces
        quad(*from, m, off, left);
        from = &m;
        run = 0;
    }
    // How light snow.hlsl would draw a spot `at` metres to the left of a track's middle, its brush marks evened out. It has
    // stopped looking for shadows inside a dent where the fine snow ends, so there are none here either. 0.8 is bare paper.
    static double inkedAs(const Snow& snow, double wide, double deep, double at, double lumpy, double facing, double lit) {
        const auto high = [&](double off) { return snow.section(wide, deep, off, lumpy); };
        const double here = high(at), down = -here, turned = (high(at + Snow::cell) - high(at - Snow::cell)) / (2 * Snow::cell) * facing;  // above 0 it is turned from the sun
        const double marked = here > 0 ? std::min(1.0, here / 0.005) : std::min(1.0, down / 0.002);
        double value = 0.8 - smooth((down - 0.001) / 0.006) * (0.10 + 0.12 * smooth((down - 0.02) / 0.03) * smooth((0.16 - down) / 0.08));
        value -= 0.50 * std::max(0.0, std::min(1.0, turned * 0.8)) * marked;
        value += 0.26 * marked * smooth((-turned - 0.10) / 0.35);
        value += 0.13 * marked * smooth((here - 0.004) / 0.016) * std::max(0.0, std::min(1.0, 0.6 - turned * 3));
        if (value < 0.8) value += (0.8 - value) * 0.5 * (1 - lit);  // as InShade
        return std::max(0.22, std::min(1.0, value));
    }
    // The corners across a track at one mark.
    struct Row {
        const Mark* m;
        double off, dx, dy, left;
        bool relieved;
        unsigned first;
        unsigned count() const { return relieved ? 11 : 2; }
    };
    std::vector<Row> rows_;
    bool open_ = false;  // the last row is where the next piece begins

    void quad(const Mark& a, const Mark& b, double off, double left) {
        const double dx = b.pos.x - a.pos.x, dy = b.pos.y - a.pos.y, l = std::max(1e-6, std::hypot(dx, dy));
        // Near enough it is drawn as the fine snow would draw it: the outside of the bank, its top, the wall and the floor,
        // and the same again. Far off that would only flicker, so it turns into one band.
        const bool relieved = off < 60 && std::min(a.wide, b.wide) > 0.0022 * off;
        const auto add = [&](const Mark& m) { rows_.push_back({&m, off, dx / l, dy / l, left, relieved, rows_.empty() ? 0 : rows_.back().first + rows_.back().count()}); };
        if (!open_ || rows_.back().relieved != relieved) add(a);
        add(b);
        open_ = true;
        const unsigned to = rows_.back().first, from = rows_[rows_.size() - 2].first, count = rows_.back().count();
        (relieved ? banks : bands).push_back({from, to});
        for (unsigned k = 0; k + 1 < count; ++k)
            for (unsigned i : {from + k, from + k + 1, to + k, from + k + 1, to + k + 1, to + k}) mesh.indices.push_back(i);
    }
    // Works out the corners of one row. Nothing but its own corners changes, so many can be done at once.
    void lay(const Row& row, const Snow& snow, const Vec3& sun, double share, const ShadeMap* shade) {
        const Mark& m = *row.m;
        const double off = row.off, left = row.left, fade = smooth((seen - off) / 40);
        const double lift = 0.012 + 0.0006 * off;  // the ground is drawn coarser flat away, but higher than this and Ink draws an outline round it
        const double level = std::max(1e-6, std::hypot(sun.x, sun.y)), facing = (-row.dy * sun.x + row.dx * sun.y) / level;  // how far the left side of the track is toward the sun, -1 to 1
        const double flat = row.relieved ? smooth((off - 35) / 25) : 1, sunk = left < 1 ? 0.2 + 0.35 * left : 1;  // an old one's edges have fallen in, as where it is laid into the fine snow
        // Never so thin that it breaks up into dots.
        const double thick = std::max(double(m.wide), 0.0022 * off), deep = m.deep * sunk, floor = std::max(0.02, thick / 2 - Snow::cell / 2), rim = floor + snow.wall(deep), bank = Snow::bank(thick);
        const double places[] = {rim + bank, rim + 0.5 * bank, rim + 0.15 * bank, (floor + rim) / 2, floor, 0};
        const Vec3 n{m.nx, m.ny, 1};
        const double tall = length(n), direct = std::max(0.0, dot(n, sun)) / tall / sun.z, lit = shade ? shade->at(m.pos.x, m.pos.y) : 1;
        // As light as the snow it lies on, less its ink. The material adds the sun as if nothing stood in it.
        const double snowy = (1 - share + share * std::min(direct, 1.0) * lit) / (1 - share + share * direct);
        const double thin = std::min(1.0, double(m.wide) / thick);
        for (unsigned i = 0; i < row.count(); ++i) {
            const double at = !row.relieved ? (i ? thick / 2 : -thick / 2) : i < 6 ? -places[i] : places[10 - i], px = -row.dy * at, py = row.dx * at;
            double value = std::fabs(at) <= floor + 1e-6 || !row.relieved ? 1 - m.ink * left * (0.4 + 0.6 * thin) : 1;  // the band
            if (flat < 1) {
                const double lumpy = 0.5 + (snow.lumpAt(m.pos.x + px, m.pos.y + py) - 0.5) * (1 - smooth((off - 25) / 15));
                value += (inkedAs(snow, thick, deep, at, lumpy, facing, lit) / 0.8 - value) * (1 - flat);
            }
            mesh.vertices[row.first + i] = {float(m.pos.x + px), float(m.pos.y + py), float(m.pos.z - m.nx * px - m.ny * py + lift), float(m.nx / tall), float(m.ny / tall), float(1 / tall),
                                            float(0.8 * snowy * (1 + (value - 1) * fade))};
        }
    }
};

}  // namespace board
