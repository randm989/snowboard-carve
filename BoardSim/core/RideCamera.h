// RideCamera: where the ride is watched from. Standard C++17, no engine dependency. It reads the
// ride and the course and never changes them; the host only copies `eye`, `target`, `fov` and `roll`.
//
// In open country it sits low and close behind the rider and looks past them down the hill, with the
// board near the bottom of the picture: what is ahead matters more than snow already ridden. Among
// trees it drops low and close, so that they stand up on both sides and rush past, and stands a little to
// the side the rider's chest faces, to see past them. Where the ground hides
// the way ahead it moves back and up instead. `closed` and `raised` say how much of each, from what stands
// and rises ahead at the speed of the ride; no level is named anywhere. It moves in good time, waits before
// it goes back, and goes back slowly, so it never swings between two trees.
#pragma once
#include "Courses.h"
#include <array>
#include <vector>

namespace board {

// One way to frame the ride. Metres along and above the slope, seen from the rider.
struct Shot {
    double back, up;      // where the eye is
    double foot;          // how far below the middle of the picture the board stands: 0 the middle, 1 the bottom edge
    double lead;          // how far it turns from the rider to the way the ride is going, 0 to 1
    double fov;           // from top to bottom of the picture, degrees
    double trail, look;   // s that the eye, and what it looks at, lag behind a turn
    double aside = 0;     // how far it stands to the side that the rider's chest faces, so that they don't cover the way ahead
};

class RideCamera {
public:
    enum Style { DownHill, Shoulder, IntoTurn, Above, Middle, Steady, StyleCount };
    static const char* nameOf(int which) {
        static const char* names[] = {"Down the hill", "Close behind", "Into the turn", "Bird's eye", "Centered on rider", "Classic"};
        return names[which];
    }
    static const char* aboutOf(int which) {
        static const char* about[] = {"Looks past you at the run ahead. Drops in low and tight in the trees.", "Tighter on you and the snow, still looking down the fall line.",
            "Swings into your turns, so you can see where they're going.", "High angle looking down, great for picking a line.", "Low angle out in the open, keeping you centered.", "The original camera. Same view everywhere."};
        return about[which];
    }

    // Each style has a view for open country, one for ground that hides the way ahead and one for among trees.
    struct Views { Shot open, over, woods; };
    int style = DownHill;
    Views shots[Steady] = {
        {{2.70, 1.45, 0.79, 0.55, 64, 0.48, 0.26, 0.60}, {3.7, 2.6, 0.77, 0.50, 62, 0.56, 0.32}, {2.60, 1.40, 0.81, 0.60, 66, 0.40, 0.22, 0.90}},
        {{2.6, 1.55, 0.73, 0.50, 62, 0.55, 0.30}, {3.9, 2.9, 0.77, 0.50, 62, 0.60, 0.35}, {2.30, 1.20, 0.82, 0.60, 68, 0.40, 0.22, 0.80}},
        {{2.75, 1.45, 0.79, 1.00, 65, 0.90, 0.18, 0.60}, {3.7, 2.6, 0.76, 1.00, 63, 0.85, 0.20}, {2.65, 1.40, 0.83, 1.00, 66, 0.60, 0.16, 0.90}},
        {{3.9, 3.90, 0.70, 0.50, 60, 0.60, 0.35}, {4.8, 5.0, 0.70, 0.50, 60, 0.60, 0.35}, {3.1, 2.90, 0.70, 0.55, 64, 0.45, 0.25, 0.40}},
        {{3.6, 1.25, 0.43, 0.49, 60, 0.55, 0.30}, {6.6, 3.7, 0.49, 0.51, 60, 0.60, 0.35}, {2.8, 1.05, 0.43, 0.55, 64, 0.40, 0.22}},
    };
    Shot fallen{4.6, 2.9, 0.20, 0.1, 56, 0.55, 0.30};  // clear of the words along the bottom
    // Speed is felt in how fast the snow streams past the edges of the picture. The faster it goes, the wider the lens
    // and the nearer the eye is to the snow, which also keeps the rider from shrinking in the wider picture.
    double fastFrom = 6, fastBy = 22;  // m/s
    double wider = 14;         // degrees more at full speed
    double nearer = 0.10;      // share of the height and distance given up for it
    double aloft = 0.24;       // where the board may stand at most in a jump: higher in the picture, with all of it and the landing in view
    // Height is felt when the rider leaves the eye behind. In a jump the eye stays down by the snow while they rise in front of the sky,
    // and in a long one it then comes over the top and looks down past them at where they land. How long the flight will be, worked out
    // from the ride, decides how much of either: a hop has nothing of it. Both start to go before the landing and are gone
    // about a second after it, so that nothing jumps.
    double soar = 1;           // how much of all this, 0 to 1
    double hopIs = 0.45, jumpIs = 0.95;  // s in the air: none of the low view up to the first, all of it from the second
    double longIs = 1.15, hugeIs = 1.9;  // s in the air: the same for the view from above
    double lowUp = 0.60, lowBack = 3.3, lowFoot = 0.24;
    double highUp = 3.7, highBack = 4.2, highFoot = 0.30;
    double wideAloft = 5;      // degrees more of a lens
    // At the edge of a tall cliff the eye comes up before the rider gets there, and off it, it looks down past them at how far that is.
    double cliffUp = 5.4, cliffBack = 4.6, cliffFoot = 0.02, cliffSoon = 2.4;  // s before the edge
    // A slow rider falls right down the face, and an eye that far behind them would still be over the top of the cliff, with its edge between them.
    // So the eye comes closer, out over the drop, as far as it takes to see them from the edge to the landing. Least: the share of its distance left.
    double closest = 0.02;
    // The lens from top to bottom, in degrees, for a picture of this shape (width / height). Half a screen is too narrow to
    // see where a turn leads, or so wide that the sides are stretched. Ordinary screens keep what they have.
    static double lens(double degrees, double aspect) {
        const double half = std::tan(degrees * 3.14159265358979 / 360);
        const double narrow = 1.25, wide = 2.4;
        const double k = aspect < narrow ? std::pow(narrow / std::max(0.3, aspect), 0.6) : aspect > wide ? wide / aspect : 1;
        return std::atan(half * k) * 360 / 3.14159265358979;
    }
    bool goofy = false;        // the host says how the player stands: a regular rider's chest faces right, a goofy one's left, and the other way when they ride switch
    double steadyFov = 62;     // the first camera's lens, which was not the same on the page as in Unreal

    // In simulation axes and metres. Roll leans the camera to the right, degrees.
    Vec3 eye, target;
    double fov = 62, roll = 0;
    Vec3 overhead{0, 0, 1};          // of the picture, before the roll. It leaves the vertical only on a course with paths or folds
    // Some trees can't be looked round: one that hides the rider from close to the eye in thick woods,
    // or one that a fallen rider lies under. The host draws the trees at these spots thinner, by 0 to 1.
    // The same tree keeps its place in the list while it is thinned.
    struct Thinned { double x = 0, y = 0, share = 0, needless = 0; };  // needless: how long it has hidden nothing
    static constexpr int thinMost = 4;
    std::array<Thinned, thinMost> thinned{};
    void unthin(double keep = 0) { for (Thinned& t : thinned) t.share *= keep; }
    double thinAt(double x, double y) const {
        for (const Thinned& t : thinned) if (t.share > 0 && std::hypot(x - t.x, y - t.y) < 0.1) return t.share;
        return 0;
    }
    double closed = 0;         // how much of the view among trees it has now, 0 to 1
    double raised = 0;         // and of the one over what hides the way ahead, of what the trees leave
    double crowd = 0, hidden = 0;  // why: trees close on both sides of the way ahead, and ground ahead that only the tight view sees
    double exposed = 0;            // and a deadly drop close by

    // The rider has been put somewhere. `facing` is the way to look until the ride has a direction.
    void restart(const State& s, const Vec3& facing, const Course& course) {
        trunks_.clear();
        int count = 0;
        if (!course.mountain)
            for (const Feature& f : course.features) if (f.kind == Feature::Trunk) { const TrunkLook as = lookOfTrunk(++count, f); trunks_.push_back(drawn((f.x0 + f.x1) / 2, (f.y0 + f.y1) / 2, as.size, as.kind)); }
        std::sort(trunks_.begin(), trunks_.end(), [](const Trunk& a, const Trunk& b) { return a.x < b.x; });
        const double flat = std::max(1e-6, std::hypot(facing.x, facing.y));
        yaw_ = look_ = {std::atan2(facing.y, facing.x), 0};
        slope_ = {facing.z / flat, 0};
        steady_ = facing * (1 / std::max(1e-6, length(facing)));
        from_ = s.pos;
        rode_ = s.vel;
        height_ = {s.pos.z, s.vel.z};
        fall_ = s.vel.z;
        aside_ = {};
        asideX_ = asideY_ = {};
        swing_ = {};
        swingTo_ = roll_ = down_ = fallTime_ = 0;
        unthin();
        speed_ = length(s.vel);
        style_ = style;
        judge(s, course, 1e9);
        for (Need* n : {&woods_, &over_way_}) { n->held = n->wanted; n->at = {n->held, 0}; n->since = 0; }
        aloft_ = low_ = high_ = edge_ = {};
        out_ = {1, 0};
        outTo_ = 1;
        over_edge_ = false;
        flight_ = 0;
        chest_ = {faces(s), 0};
        swingTo_ = swingFor(s.pos, course, 0);
        swing_ = {swingTo_, 0};
        lift_ = {liftFor(s.pos, course), 0};
        blend_ = 1;
        overhead = {0, 0, 1};
        along_ = steady_;
        over_ = s.up;
        if (!course.paths.empty()) { frameOnPath(s, s.pos, course); return; }
        frame(s, s.pos, course);
        if (!course.fold.empty()) overhead = course.fold.up(s.pos.x, s.pos.y);
        wild_ = tangled(s, s.pos, course) ? 1 : 0;
        lately_ = 0;
        near_ = 1;
        if (!course.models.empty()) amongModels(s, s.pos, course, 0);
    }

    // Once a picture. `pos` is the board as drawn, which may lie between two steps of the ride, and
    // `body` how far a fallen rider lies from it.
    void update(const State& s, const Vec3& board, const Vec3& body, const Course& course, double dt) {
        const Vec3 pos = board - s.swung;  // in a flip the board goes round the rider, and the view stays with the rider
        if (style != style_) { wasEye_ = eye - pos; wasTarget_ = target - pos; wasFov_ = fov; wasRoll_ = roll; blend_ = 0; style_ = style; }
        // A rider who starts to get up is put where the body lies. The body has not moved, so neither does the view.
        if (s.rising) { asideX_.at -= pos.x - from_.x; asideY_.at -= pos.y - from_.y; }
        if (dt > 0) {
            judge(s, course, dt);
            flight_ = s.fall == Fall::None && s.airborne ? s.airTime + leftInAir(s, course) : 0;
            outTo_ = (cliff_ > 0 || out_.at < 0.98 || underCliff(s, course)) && style != Steady ? outFor(s, pos, course) : 1;
            const int steps = std::max(1, int(std::ceil(dt * 120 - 1e-6)));  // small steps, so every frame rate sees the same
            const Vec3 start = from_;
            swingTo_ = swingFor(pos + aside_, course, s.fall == Fall::None ? 0.35 : 0);
            // A trunk stops the rider dead. The view runs on a little way and comes back.
            const Vec3 lost = rode_ - s.vel;
            if (s.fall != Fall::None && length(lost) > 1.5) { asideX_.speed += lost.x; asideY_.speed += lost.y; }
            for (int i = 1; i <= steps; ++i) move(s, start + (pos - start) * (double(i) / steps), body, dt / steps);
            // Up over a rock or a roof in good time, and down again slowly.
            const double need = std::max(liftFor(pos, course), liftFor(pos, course, s.vel * 0.45));
            lift_.to(need, need > lift_.at ? 0.3 : 1.2, dt);
        }
        from_ = pos;
        rode_ = s.vel;
        if (!course.paths.empty()) { followPath(s, course, dt); frameOnPath(s, pos, course); return; }
        frame(s, pos, course);
        thinOut(s, pos, body, course, dt);
        if (!course.fold.empty()) overhead = course.fold.up(pos.x, pos.y);  // the sky stays level, and the hill leans in it
        if (!course.models.empty()) amongModels(s, pos, course, dt);
    }

    // Once a picture instead of `update`, while the rider falls out of the picture (Lost.h): the eye stays at the edge and looks a little way after them.
    void letGo(const Vec3& pos, double dt) {
        const Vec3 after = pos - eye;
        const double far = std::max(1.0, std::hypot(after.x, after.y)), least = -0.75 * far;  // no further down than this
        const Vec3 to = eye + Vec3{after.x, after.y, std::max(after.z, least)} * (8 / far);
        target = target + (to - target) * (1 - std::exp(-dt / 0.35));
        from_ = pos;
    }

    // The share of the rider that trees hide, 0 to 1. For tests too. The thinned trees do not count.
    double covered(const Vec3& pos, const Course& course) const {
        bool behind[bodySpots] = {};
        nearby(course, std::min(eye.x, pos.x) - 5, std::max(eye.x, pos.x) + 5, std::min(eye.y, pos.y) - 5, std::max(eye.y, pos.y) + 5, [&](const Trunk& t) {
            if (thinAt(t.x, t.y) < 0.6) hides(t, eye, pos, 1, course, behind);
        });
        return double(std::count(behind, behind + bodySpots, true)) / bodySpots;
    }

    // How much of a line from the eye to a spot is inside trees, in metres of overlap. For tests too.
    // The thinned trees do not count.
    double blocked(const Vec3& from, const Vec3& to, const Course& course) const {
        double worst = 0;
        nearby(course, std::min(from.x, to.x) - 3, std::max(from.x, to.x) + 3, std::min(from.y, to.y) - 3, std::max(from.y, to.y) + 3, [&](const Trunk& t) { if (thinAt(t.x, t.y) < 0.8) worst = std::max(worst, inside(t, from, to, course)); });
        return worst;
    }

private:
    struct Trunk { double x, y, size; bool pine = false; };
    static Trunk drawn(double x, double y, double size, int kind) { return {x, y, size * (kind == 3 ? 0.45 : 1), kind == 4}; }  // a young fir is a small one
    // A value that eases to where it is wanted without a jolt or an overshoot.
    struct Spring {
        double at = 0, speed = 0;
        void to(double want, double lag, double dt) {  // exact for any dt; lag is how far behind a steady change it runs
            const double w = 2 / lag, x = at - want, k = std::exp(-w * dt), a = speed + w * x;
            at = want + (x + a * dt) * k;
            speed = (speed - w * a * dt) * k;
        }
    };
    static constexpr double treeWide = 1.75, treeTall = 7.5;  // the skirt of an ordinary tree, a cone

    std::vector<Trunk> trunks_;  // of an ordinary course, down the hill
    Spring yaw_, look_, slope_, height_, swing_, lift_, asideX_, asideY_;
    Vec3 steady_{1, 0, 0}, from_, rode_, aside_, wasEye_, wasTarget_;
    double wasFov_ = 62, wasRoll_ = 0, blend_ = 1;
    double fall_ = 0, swingTo_ = 0, roll_ = 0, down_ = 0, fallTime_ = 0, speed_ = 0;
    // One of the two reasons to leave the open view: how much it is wanted now, and soon.
    struct Need {
        double wanted = 0, coming = 0, held = 0, since = 0;
        Spring at;
        // There when it is needed. Back only once it has not been for `wait` seconds, and will not be again soon.
        void follow(double dt, double wait, bool under) {
            // Trees again, and the wait runs back to its start within half a second. A glimpse of them in one picture must not start it all
            // over, or which pictures a frame rate shows would decide when the view opens. (What `hidden` says is smooth already.)
            if (wait < 6) since = std::max(0.0, std::min(wait + 0.25, since + (1 - (1 + 2 * wait) * ease((coming - held) / 0.2 + 1)) * dt));
            else since = coming > held - 0.1 ? 0 : since + dt;
            if (wanted > held) held = std::min(wanted, held + 2.5 * dt);  // over a moment, or one picture would decide how far it goes
            else if (since > wait) held = std::min(held, std::max(coming, held - (wait < 6 ? 0.4 : 0.15) * dt));  // what is coming keeps it there, and never brings it back early
            if (under) held = std::max(0.0, held - 1.5 * dt);  // under the hill there is no room to stand back
            at.to(held, under ? 0.6 : held > at.at ? 1.4 : wait < 6 ? 1.5 : 2.6, dt);
        }
    } woods_, over_way_;
    int style_ = DownHill;

    static double ease(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
    static double mix(double a, double b, double t) { return a + (b - a) * t; }
    static double wrap(double a) { return std::remainder(a, 6.283185307179586); }

    template <class F> void nearby(const Course& course, double x0, double x1, double y0, double y1, F use) const {
        if (const Mountain* m = course.mountain) {
            for (int i = Mountain::treeSquare(x0); i <= Mountain::treeSquare(x1); ++i)
                for (int j = Mountain::treeSquare(y0); j <= Mountain::treeSquare(y1); ++j)
                    for (const Tree& t : m->treesIn(i, j)) use(drawn(t.x, t.y, t.size, t.kind));
            return;
        }
        for (auto t = std::lower_bound(trunks_.begin(), trunks_.end(), x0, [](const Trunk& a, double x) { return a.x < x; }); t != trunks_.end() && t->x < x1; ++t)
            if (t->y > y0 && t->y < y1) use(*t);
    }

    // Ground the camera may not go into: the snow and what stands on it, but not the trees and posts.
    static double ground(const Course& c, double x, double y) {
        if (c.mountain) { const double h = c.mountain->hill(x, y); const Solid* s = c.mountain->solidAt(x, y); return s ? std::max(h, s->at(x, y)) : h; }
        const int f = c.featureAt(x, y);
        if (f < 0) return c.hill(x, y);
        const Feature& on = c.features[size_t(f)];
        const bool post = on.kind == Feature::Boulder && !on.drawn && on.x1 - on.x0 < 1;  // a lift tower: as thin as a tree, so it hides nothing either
        return on.kind == Feature::Trunk || on.kind == Feature::Fallen || post ? c.hill(x, y) : c.height(x, y);
    }

    // ---------- open or tight ----------
    void judge(const State& s, const Course& course, double dt) {
        if (s.fall != Fall::None) return;
        // Under the hill, nothing that stands on it matters.
        under_ = course.spatial() && course.bare(s.pos.x, s.pos.y) > s.pos.z + 2;
        if (under_) { crowd = hidden = exposed = woods_.wanted = woods_.coming = over_way_.wanted = over_way_.coming = 0; return; }
        const double v = std::hypot(s.vel.x, s.vel.y), reach = std::max(14.0, std::min(28.0 * ridePace, v * 2));
        const double c = std::cos(yaw_.at), n = std::sin(yaw_.at), wide = 6;
        double now[2] = {}, later[2] = {};  // to the left and to the right, and in twice the distance
        const double twice = reach * 2;
        nearby(course, s.pos.x - twice, s.pos.x + twice, s.pos.y - twice, s.pos.y + twice, [&](const Trunk& t) {
            const double dx = t.x - s.pos.x, dy = t.y - s.pos.y, a = dx * c + dy * n, off = dy * c - dx * n, b = std::fabs(off);
            const int hand = off > 0;
            if (a > -5 && a < reach && b < wide) now[hand] += (1 - b / wide) * std::min(1.0, (a + 5) / 5) * (1 - ease((a / reach - 0.5) * 2));
            if (a > 0 && a < twice && b < wide) later[hand] += (1 - b / wide) * (1 - ease((a / twice - 0.5) * 2));
        });
        crowd = 2 * std::min(now[0], now[1]);  // the edge of a wood is not among trees
        // Walk down the way ahead, and see which of it each view could look at over what stands before it.
        const Views& views = shots[style < Steady ? style : Middle];
        const double z = s.pos.z, slope = slope_.at;
        double lowest[2] = {-1e9, -1e9}, seen[2] = {0, 0}, all = 0;
        const double step = std::max(1.0, v * 0.2);
        // The small things on a run don't count: seeing over each of them would have the view go up and down all the way.
        for (int i = 1; i <= 15; ++i) {
            const double d = i * step, px = s.pos.x + c * d, py = s.pos.y + n * d, g = ground(course, px, py) - course.bitAt(px, py) - course.mogulAt(px, py) - z, weight = i * 0.2 < 2.2 ? 1 : 0.5;
            all += weight;
            for (int k = 0; k < 2; ++k) {
                const Shot& shot = k ? views.over : views.open;
                const double angle = (g - (shot.up - shot.back * slope)) / (d + shot.back);
                if (angle > lowest[k] - 0.004) seen[k] += weight;
                lowest[k] = std::max(lowest[k], angle);
            }
        }
        // It has to stay hidden for a moment. A lip or a mogul that shows for one frame would lift the view for many seconds, and how far would
        // depend on the frame rate.
        hidden += (std::max(0.0, seen[1] - seen[0]) / all - hidden) * (1 - std::exp(-dt / 0.06));
        // Beside a drop that nobody comes back from, the edge and the run along it must stay in sight.
        cliff_ = 0;
        if (s.fall == Fall::None) for (const Ledge& e : course.ledges()) if (e.crag && e.height > 5) {
            const double to = e.lip(s.pos.y) - s.pos.x, there = ease(e.tall(s.pos.y) / 3 - 0.4);
            if (to > 0 && s.vel.x > 2) cliff_ = std::max(cliff_, 0.6 * there * ease(1.3 * (1 - to / (s.vel.x * cliffSoon))));
            else if (to <= 0 && s.airborne && s.pos.x < e.x + 60) cliff_ = std::max(cliff_, over_edge_ ? 1.0 : there);
            over_edge_ = to <= 0 && s.airborne && s.pos.x < e.x + 60 && cliff_ > 0.3;
        }
        exposed = 0;
        for (const Brink& b : course.brinks()) if (b.lost) exposed = std::max(exposed, b.share(s.pos.x) * ease((24 - std::fabs(b.side * (s.pos.y - course.trackCentre(s.pos.x)) - course.trackHalf(s.pos.x) - b.off)) / 6));
        over_way_.wanted = over_way_.coming = std::max(ease((hidden - 0.2) / 0.45), exposed);
        woods_.wanted = ease((crowd - 0.6) / 2.0);
        woods_.coming = std::max(woods_.wanted, ease((2 * std::min(later[0], later[1]) - 0.6) / 2.0));
    }

    // ---------- moving ----------
    void move(const State& s, const Vec3& pos, const Vec3& body, double dt) {
        const bool up = s.fall == Fall::None;
        const double v = length(s.vel), flat = std::hypot(s.vel.x, s.vel.y);
        blend_ = std::min(1.0, blend_ + dt / 0.9);

        woods_.follow(dt, 5, under_);  // out in the open again it opens up soon, but not in the clearing round a jump
        over_way_.follow(dt, 8, under_);

        // Bumps are over before it stirs.
        const double jumps = up && s.airborne ? ease(s.airTime / 0.18) : 0;
        chest_.to(faces(s), 0.7, dt);
        aloft_.to(jumps, jumps > aloft_.at ? 0.22 : 0.6, dt);

        const double part = flight_ > 0 ? s.airTime / flight_ : 1, down = 1 - ease((part - 0.45) / 0.6);
        const double over = ease((flight_ - longIs) / (hugeIs - longIs)) * ease((part - 0.32) / 0.3) * down;
        const double under = style == Above ? 0 : ease((flight_ - hopIs) / (jumpIs - hopIs)) * down * (1 - over);
        low_.to(soar * under, under > low_.at ? 0.32 : 0.90, dt);
        high_.to(soar * over, over > high_.at ? 0.50 : 0.55, dt);
        const double edge = soar * cliff_ * (s.airborne ? down : 1);
        edge_.to(edge, edge > edge_.at ? 0.45 : 0.75, dt);
        out_.to(outTo_, outTo_ < out_.at ? 0.22 : 0.8, dt);

        const Shot shot = now();
        if (up && flat > 0.5) {
            // Where the ride is going, not where the board points. Slowly at a crawl, when that means little.
            const double going = std::atan2(s.vel.y, s.vel.x), slack = 1 / std::max(0.15, std::min(1.0, (flat - 0.5) / 2));
            yaw_.to(yaw_.at + wrap(going - yaw_.at), shot.trail * slack, dt);
            look_.to(look_.at + wrap(going - look_.at), shot.look * slack, dt);
            slope_.to(std::max(-0.6, std::min(0.5, s.vel.z / flat)), 1.0 * slack, dt);
        } else { yaw_.speed = look_.speed = slope_.speed = 0; }
        if (up && v > 1) steady_ = unit(steady_ + (s.vel * (1 / v) - steady_) * (1 - std::exp(-dt / 0.45 * ease((v - 1) / 2))));  // gently, when they set off
        speed_ += (v - speed_) * (1 - std::exp(-dt / 0.8));

        // The eye rides over chop that the rider's legs take. It knows how fast the hill drops, so a steady slope leaves no lag.
        fall_ += (s.vel.z - fall_) * (1 - std::exp(-dt / 0.4));
        const double w = 7;
        height_.speed += (w * w * (pos.z - height_.at) + 2 * w * (fall_ - height_.speed)) * dt;
        height_.at += height_.speed * dt;
        height_.at = std::max(pos.z - 0.5, std::min(pos.z + 0.5, height_.at));

        // A body thrown clear of the board stays in the middle of the picture.
        asideX_.to(up ? 0 : body.x, 0.3, dt);
        asideY_.to(up ? 0 : body.y, 0.3, dt);
        aside_ = {asideX_.at, asideY_.at, 0};
        down_ += ((up ? 0 : 1) - down_) * (1 - std::exp(-dt / 0.5));
        fallTime_ = up ? 0 : fallTime_ + dt;
        swing_.to(swingTo_, up ? 0.5 : 0.7, dt);
        const double bank = style == IntoTurn && up ? std::max(-1.0, std::min(1.0, s.sideForce * s.travel)) * 3 : 0;
        roll_ += (bank - roll_) * (1 - std::exp(-dt / 0.45));
    }
    static Vec3 unit(const Vec3& v) { return v * (1 / std::max(1e-9, length(v))); }

    // ---------- where the snow need not be under the rider ----------
    // One view does for every style. It turns with the snow the rider stands on, so that a wall or the top of a loop
    // looks as it feels: the snow stays at the bottom of the picture and the world goes round.
    Vec3 along_{1, 0, 0}, over_{0, 0, 1};
    void followPath(const State& s, const Course& course, double dt) {
        const bool standing = s.fall == Fall::None && !s.airborne;
        const double v = length(s.vel), turned = 1 - std::exp(-dt / 0.16);
        if (v > 1 && s.fall == Fall::None) {
            Vec3 way = s.vel * (1 / v);
            if (s.airborne) {  // a rider who drops looks at where they will land, not at their feet
                const Vec3 n = course.beneath(s.pos).normal;
                const double flat = std::hypot(way.x, way.y), falls = n.z > 0.5 && flat > 0.1 ? -(n.x * way.x + n.y * way.y) / (n.z * flat) : -1;
                if (flat > 0.1) way = unit({way.x, way.y, std::max(way.z, flat * (std::min(0.0, falls) - 0.12))});
            }
            along_ = unit(along_ + (way - along_) * turned);
        }
        // In the air and after a fall it comes back upright, slowly enough to follow.
        const Vec3 want = standing ? s.up : Vec3{0, 0, 1};
        over_ = over_ + (want - over_) * (1 - std::exp(-dt / (standing ? 0.14 : 0.6)));
        const Vec3 square = over_ - along_ * dot(over_, along_);
        over_ = length(square) > 0.05 ? unit(square) : unit(cross(cross(along_, s.up), along_));
    }
    void frameOnPath(const State& s, const Vec3& pos, const Course& course) {
        const Shot shot = now();
        const Vec3 middle = pos + aside_, head = middle + over_ * 1.1;
        Vec3 at = middle - along_ * shot.back + over_ * shot.up;
        // Nothing may come between: not the roof of a tunnel, nor the far side of a loop.
        const auto open = [&](const Vec3& p) {
            const Paths::Spot spot = course.paths.nearest(p);
            if (spot.path >= 0) {  // inside a tunnel the hill overhead is not in the way
                const Path& on = course.paths.at(size_t(spot.path));
                if (on.left(spot.along) > 150 && on.right(spot.along) > 150 && spot.high <= on.radius(spot.along)) return spot.high > 0.35;
            }
            const bool dug = !course.paths.empty() && course.dug(p.x, p.y);
            const bool over = p.z > course.bare(p.x, p.y) + 0.35 || course.undug(p);
            return spot.path < 0 ? over : (dug || over) && spot.high > 0.35;
        };
        double clear = 1;
        for (int i = 1; i <= 12; ++i) if (!open(head + (at - head) * (i / 12.0))) { clear = std::max(0.25, (i - 1) / 12.0); break; }
        if (!course.models.empty()) clear = std::min(clear, free(head, at, course));
        near_ += (clear - near_) * (clear < near_ ? 0.5 : 0.06);
        at = head + (at - head) * near_;
        eye = at;
        fov = shot.fov;
        overhead = over_;
        roll = 0;
        const Vec3 away = middle - eye;
        const double tilt = std::atan2(-dot(away, over_), std::max(0.1, dot(away, along_))) - std::atan((s.fall == Fall::None ? shot.foot : 0.2) * std::tan(fov / 2 / 57.29578));
        target = eye + (along_ * std::cos(tilt) - over_ * std::sin(tilt)) * 8;
        unthin();
        tell();
    }
    // ---------- round pieces from 3D models ----------
    double wild_ = 0, lately_ = 1e9;  // how much of the view above it has now, and how long nothing has asked for it
    // How much of the way from the rider's head to the eye has no model in it, less a little, as the lens is wide.
    static double free(const Vec3& head, const Vec3& at, const Course& course) {
        const double all = course.models.clear(head, at + (at - head) * (0.3 / std::max(0.3, length(at - head))));
        return all >= 1 ? 1 : std::max(0.2, all - 0.35 / std::max(0.5, length(at - head)));
    }
    // Whether the snow stands on end under the rider, or something is overhead, now or in a moment. On a ramp the usual view is the better one.
    static bool tangled(const State& s, const Vec3& pos, const Course& course) {
        if (!course.models.about(pos, 30)) return false;
        if (!s.airborne && s.fall == Fall::None && s.up.z < 0.72 && course.under(pos).apart) return true;
        for (double t : {0.0, 0.3, 0.6}) {
            const Vec3 at = pos + s.vel * t + Vec3{0, 0, 1};
            if (course.undug(at) || course.models.clear(at, at + Vec3{0, 0, 14}) < 1) return true;
        }
        return false;
    }
    void amongModels(const State& s, const Vec3& pos, const Course& course, double dt) {
        followPath(s, course, dt);
        lately_ = tangled(s, pos, course) ? 0 : lately_ + dt;
        const double want = lately_ < 0.5 ? 1 : 0, by = dt / (want > wild_ ? 0.45 : 0.9);
        wild_ += std::max(-by, std::min(by, want - wild_));
        const double part = ease(wild_);
        if (part > 0) {
            const Vec3 wasAt = eye, wasTo = unit(target - eye), wasOver = overhead;
            const double lens = fov, leant = roll;
            const auto thinner = thinned;
            frameOnPath(s, pos, course);
            if (part < 1) {
                const Vec3 to = unit(target - eye);
                eye = wasAt * (1 - part) + eye * part;
                target = eye + unit(wasTo * (1 - part) + to * part) * 8;
                overhead = unit(wasOver * (1 - part) + overhead * part);
                fov = mix(lens, fov, part);
                roll = leant * (1 - part);
                thinned = thinner;
                unthin(1 - part);
            }
        }
        if (part < 1 && course.models.about(pos, 25)) {  // nothing between them in the usual view either
            const Vec3 head = pos + aside_ + Vec3{0, 0, 1.1}, way = target - eye;
            const double clear = free(head, eye, course);
            beside_ += (clear - beside_) * (clear < beside_ ? 0.5 : 0.06);
            eye = head + (eye - head) * beside_;
            target = eye + way;
        } else beside_ = 1;
    }
    double beside_ = 1;
    void tell() { closed = woods_.at.at; raised = over_way_.at.at; }
    bool under_ = false;
    Spring low_, high_;  // how much of the two views of a jump it has now
    Spring edge_;        // and of the one off a tall cliff
    Spring out_{1, 0};   // the share of its distance that the eye keeps when it goes out over a drop
    double outTo_ = 1;
    double cliff_ = 0;   // how much of that it should have
    bool over_edge_ = false;
    double flight_ = 0;  // s from the lip to the landing, 0 on the snow
    // How long until the rider comes down, if nothing changes.
    static double leftInAir(const State& s, const Course& course) {
        const double falls = 9.81 * ridePace * ridePace;
        for (double t = 0.05; t < 4; t += 0.05) {
            const Vec3 p = s.pos + s.vel * t - Vec3{0, 0, falls * t * t / 2};
            if (const double under = course.height(p.x, p.y) - p.z; under > 0) return std::max(0.0, t - under / std::max(1.0, falls * t - s.vel.z));
        }
        return 4;
    }
    Spring aloft_;     // 0 on the snow to 1 well into a jump
    Spring chest_;     // the side the rider's chest faces: 1 right, -1 left
    double faces(const State& s) const { return (goofy ? -1 : 1) * s.travel; }
    double near_ = 1;  // how much of the way to where the eye would like to be is clear

    Shot now() const {
        const Views& views = shots[style < Steady ? style : Middle];
        const double t = woods_.at.at, up = over_way_.at.at, d = ease(down_), fast = ease((speed_ - fastFrom) / (fastBy - fastFrom)) * (1 - d), close = 1 - nearer * fast;
        const auto of = [&](double Shot::*m) { return mix(mix(mix(views.open.*m, views.over.*m, up), views.woods.*m, t), fallen.*m, d); };
        const double foot = of(&Shot::foot);
        Shot is{of(&Shot::back) * close, of(&Shot::up) * close, mix(foot, std::min(foot, aloft), aloft_.at), of(&Shot::lead), of(&Shot::fov) + wider * fast, of(&Shot::trail), of(&Shot::look), of(&Shot::aside)};
        const double low = low_.at, high = high_.at;
        is.back = mix(mix(is.back, lowBack, low), highBack, high);
        is.up = mix(mix(is.up, std::min(is.up, lowUp), low), std::max(is.up, highUp), high);
        is.foot = mix(mix(is.foot, std::min(is.foot, lowFoot), low), highFoot, high);
        const double edge = edge_.at;
        is.back = mix(is.back, cliffBack, edge);
        is.up = mix(is.up, std::max(is.up, cliffUp), edge);
        is.foot = mix(is.foot, std::min(is.foot, cliffFoot), edge);
        is.fov += wideAloft * std::max({low, high, edge});
        is.back *= out_.at;
        return is;
    }

    // Behind a spot, turned `swing` round it.
    Vec3 eyeAt(const Vec3& spot, const Shot& shot, double swing) const {
        const double a = yaw_.at + swing;
        // Swung aside, it is no longer straight up the hill.
        const Vec3 by = beside(shot, swing);
        return {spot.x - std::cos(a) * shot.back + by.x, spot.y - std::sin(a) * shot.back + by.y, spot.z - slope_.at * std::cos(swing) * shot.back * (1 - 0.7 * low_.at) + shot.up};  // up the hill it would be too high to see them rise
    }
    // Eye and target both move by this, so the picture still looks the same way.
    Vec3 beside(const Shot& shot, double swing) const {
        const double a = yaw_.at + swing, d = shot.aside * chest_.at;
        return {-std::sin(a) * d, std::cos(a) * d, 0};
    }

    // ---------- keeping the rider in sight ----------
    static double inside(const Trunk& t, const Vec3& from, const Vec3& to, const Course& course) {
        const double foot = course.hill(t.x, t.y);
        double worst = 0;
        for (int i = 0; i <= 8; ++i) {  // not the last part, where the rider is brushing past
            const Vec3 p = from + (to - from) * (i * 0.105);
            const double up = (p.z - foot) / t.size;
            if (up < -1 || up > treeTall) continue;
            const double r = treeWide * t.size * (1 - std::max(0.0, up) / treeTall) + (i == 0 ? 0.35 : 0);
            worst = std::max(worst, r - std::hypot(p.x - t.x, p.y - t.y));
        }
        return worst;
    }
    static constexpr int bodySpots = 5;
    // Marks the parts of a rider, from the boots up, that a tree hides from the eye. `tall` is 1 standing.
    static void hides(const Trunk& t, const Vec3& from, const Vec3& pos, double tall, const Course& course, bool* behind) {
        const double foot = course.hill(t.x, t.y), dx = pos.x - from.x, dy = pos.y - from.y, flat = std::max(1e-6, dx * dx + dy * dy);
        const double widest = (t.pine ? 2.0 : treeWide) * t.size, along = std::max(0.0, std::min(1.0, ((t.x - from.x) * dx + (t.y - from.y) * dy) / flat));
        if (std::hypot(from.x + dx * along - t.x, from.y + dy * along - t.y) > widest) return;
        for (int k = 0; k < bodySpots; ++k) {
            const Vec3 to = pos + Vec3{0, 0, (0.15 + 0.35 * k) * tall};
            for (int i = 0; i < 24 && !behind[k]; ++i) {
                const Vec3 p = from + (to - from) * (i / 24.0);
                const double up = (p.z - foot) / t.size;
                if (up < 0 || up > treeTall) continue;
                // A twisted pine is bare below and carries its branches in a crown.
                const double r = t.pine ? 2.0 * (1 - std::fabs(up - 3) / 2.5) : treeWide * (1 - up / treeTall);
                behind[k] = std::hypot(p.x - t.x, p.y - t.y) < r * t.size;
            }
        }
    }
    // Picks the trees to draw thinner. In thick woods several stand in the way at once, and one of them left whole would hide the rider.
    void thinOut(const State& s, const Vec3& pos, const Vec3& body, const Course& course, double dt) {
        const bool up = s.fall == Fall::None;
        const Vec3 at = up ? pos : pos + body, soon = up ? s.vel * 0.3 : Vec3{};
        const double x0 = std::min(eye.x, at.x), x1 = std::max(eye.x, at.x), y0 = std::min(eye.y, at.y), y1 = std::max(eye.y, at.y);
        struct InWay { double x, y, score; };
        std::vector<InWay> all;
        bool any[bodySpots] = {}, then[bodySpots] = {};
        nearby(course, x0 + std::min(0.0, soon.x) - 5, x1 + std::max(0.0, soon.x) + 5, y0 + std::min(0.0, soon.y) - 5, y1 + std::max(0.0, soon.y) + 5, [&](const Trunk& t) {
            bool now[bodySpots] = {}, next[bodySpots] = {};
            hides(t, eye, at, up ? 1 : 0.4, course, now);
            if (up) hides(t, eye + soon, at + soon, 1, course, next);
            for (int k = 0; k < bodySpots; ++k) { any[k] = any[k] || now[k]; then[k] = then[k] || next[k]; }
            double score = std::max(double(std::count(now, now + bodySpots, true)), 0.8 * double(std::count(next, next + bodySpots, true)));
            if (!up && over(t, at) > 0.3) score = 10 + over(t, at);  // nothing else will show them
            if (score > 0) all.push_back({t.x, t.y, score});
        });
        std::sort(all.begin(), all.end(), [](const InWay& a, const InWay& b) { return a.score > b.score; });
        // One that hides a boot alone may stay, unless it and others hide most of the rider between them.
        const double enough = std::max(std::count(any, any + bodySpots, true), std::count(then, then + bodySpots, true)) > 2 ? 0.7 : 1.5;
        const auto same = [](const Thinned& a, const InWay& b) { return std::hypot(a.x - b.x, a.y - b.y) < 0.1; };
        bool waits = false;
        for (const InWay& t : all) {
            if (t.score <= enough) break;
            Thinned* spare = nullptr;
            bool has = false;
            for (Thinned& one : thinned) { has = has || (one.share > 0 && same(one, t)); if (!spare && one.share <= 0) spare = &one; }
            if (has) continue;
            if (spare) *spare = {t.x, t.y, 1e-3, 0}; else waits = true;
        }
        for (Thinned& one : thinned) {
            if (one.share <= 0) continue;
            const auto own = std::find_if(all.begin(), all.end(), [&](const InWay& t) { return same(one, t); });
            one.needless = own != all.end() && own->score > enough ? 0 : one.needless + dt;
            const bool hold = one.needless < (waits ? 1e-9 : 0.4);
            one.share += ((hold ? 1 : 0) - one.share) * (1 - std::exp(-dt / (hold ? 0.12 : waits ? 0.08 : 0.3)));
            if (!hold && one.share < 0.02) one.share = 0;
        }
    }
    // How far under a tree's branches a spot is, seen from above.
    static double over(const Trunk& t, const Vec3& p) { return treeWide * t.size - std::hypot(p.x - t.x, p.y - t.y); }
    // How far round the rider the eye should stand so that no tree is in the way, now and a moment on.
    double swingFor(const Vec3& pos, const Course& course, double soon) const {
        const Shot shot = now();
        const bool lying = soon == 0 && down_ > 0;
        const double most = lying ? 1.9 : 0.75, step = lying ? 0.19 : 0.125;
        const Vec3 later = pos + Vec3{std::cos(yaw_.at), std::sin(yaw_.at), slope_.at} * (speed_ * soon);
        std::vector<Trunk> close;
        nearby(course, std::min(pos.x, later.x) - 10, std::max(pos.x, later.x) + 10, std::min(pos.y, later.y) - 10, std::max(pos.y, later.y) + 10, [&](const Trunk& t) { if (!lying || over(t, pos) < 0.3) close.push_back(t); });  // the one over a fallen rider is thinned instead
        if (close.empty()) return 0;
        double best = 1e18, swing = 0;
        const int n = int(most / step + 0.5);
        for (int i = -n; i <= n; ++i) {
            const double a = i * step;
            double cost = 0.55 * std::fabs(a) + 0.5 * std::fabs(a - swingTo_);
            for (int k = 0; k < (soon > 0 ? 2 : 1); ++k) {
                const Vec3 spot = k ? later : pos;
                Vec3 from = eyeAt(spot, shot, a);
                from.z += lift_.at;
                double worst = 0;
                for (const Trunk& t : close) worst = std::max(worst, inside(t, from, spot + Vec3{0, 0, 0.7}, course) * (1 - 0.7 * thinAt(t.x, t.y)));
                cost += (k ? 0.7 : 1) * 2.2 * std::min(1.2, worst);
            }
            if (cost < best) { best = cost; swing = a; }
        }
        return swing;
    }
    // Whether a spot is in the snow, or in the rock of a tall cliff or the roll that hangs over its edge.
    static bool buried(const Course& course, const Vec3& p, bool land = true) {
        if (land && ground(course, p.x, p.y) > p.z) return true;
        int nth = 0;
        for (const Ledge& e : course.ledges()) {
            ++nth;
            if (!e.crag || p.y < e.y0 || p.y > e.y1 || p.x < e.x - 8 || p.x > e.x + 12) continue;
            const double lip = e.lip(p.y), top = course.hill(lip - 0.35, p.y), tall = e.tall(p.y);
            if (p.x > lip && p.z < top && tall > 0.25) {
                const double foot = course.hill(lip + e.face() + 0.7, p.y) - 0.5, t = std::max(0.0, (p.z - foot) / std::max(0.1, top - foot));
                if (p.x < lip + 0.1 + 0.4 * e.face() * (1 - t) + std::min(1.0, tall / 3) * (cliffReach(e, nth, p.y, t) + cliffBlocks * (1 - 0.6 * t))) return true;
            }
            const double size = rollSize(e, nth, p.y), u = (p.x - lip) / std::max(0.05, size);
            if (u < -0.2 || u > 1.5) continue;
            const double v = (p.z - top + e.wedge(-0.35, p.y)) / std::max(0.05, size);
            double over = 0, under = 0;
            for (int k = 2; k + 1 < rollRound; ++k) {
                const double a = rollShape[k][0], b = rollShape[k + 1][0];
                if (u < std::min(a, b) || u > std::max(a, b)) continue;
                (k < 6 ? over : under) = rollShape[k][1] + (rollShape[k + 1][1] - rollShape[k][1]) * (u - a) / (b - a);
            }
            if (v < over + 0.1 && v > under) return true;
        }
        return false;
    }
    // Whether a rider is below the edge of a tall cliff, or beside the end of one, where its corner can hide them as they slide past.
    static bool underCliff(const State& s, const Course& course) {
        for (const Ledge& e : course.ledges()) {
            if (!e.crag || e.height <= 5 || s.pos.y < e.y0 - 6 || s.pos.y > e.y1 + 6) continue;
            const double past = s.pos.x - e.lip(s.pos.y);
            if (past > -1 && past < 16) return true;
        }
        return false;
    }
    // How far back the eye may stand, as a share of where it would like to be, for a clear line to a rider in the air, now and a moment on.
    double outFor(const State& s, const Vec3& pos, const Course& course) const {
        Shot shot = now();
        const double falls = 9.81 * ridePace * ridePace, whole = shot.back / std::max(1e-3, out_.at);
        double out = 1;
        const bool flies = s.airborne && s.fall == Fall::None;  // on the snow only the rock counts: the ground is for `liftFor`
        for (double t : {0.0, 0.15, 0.3, 0.45, 0.6}) {
            Vec3 at = pos + s.vel * t - Vec3{0, 0, flies ? falls * t * t / 2 : 0};
            at.z = flies ? std::max(at.z, ground(course, at.x, at.y)) : ground(course, at.x, at.y);
            const auto clear = [&](double share) {
                shot.back = whole * share;
                const Vec3 from = eyeAt(at, shot, swing_.at) + Vec3{0, 0, lift_.at};
                if (buried(course, from - Vec3{0, 0, 0.5}, flies)) return false;  // or it would be pushed up to the top of the cliff
                for (const Vec3& by : {Vec3{0, -0.9, 0}, Vec3{0, 0.9, 0}, Vec3{-1.0, 0, 0}}) if (buried(course, from + by, false)) return false;  // or rock fills half the picture
                for (double up : {0.3, 1.5}) for (int i = 1; i < 14; ++i) if (buried(course, at + Vec3{0, 0, up} + (from - at - Vec3{0, 0, up}) * (i / 14.0), flies)) return false;
                return true;
            };
            if (clear(out)) continue;
            double low = closest, high = out;
            for (int i = 0; i < 6; ++i) { const double mid = (low + high) / 2; (clear(mid) ? low : high) = mid; }
            out = low;
        }
        return out;
    }
    // How much higher the eye must be to clear the snow and see the board over it, `on` from here.
    double liftFor(const Vec3& pos, const Course& course, const Vec3& on = {}) const {
        Vec3 spot{pos.x + aside_.x + on.x, pos.y + aside_.y + on.y, height_.at + on.z};
        if (on.z < 0) spot.z = std::max(spot.z, std::min(height_.at, course.hill(spot.x, spot.y)));  // a drop ends at the snow
        const Vec3 from = eyeAt(spot, now(), swing_.at);
        double need = ground(course, from.x, from.y) + 0.9 - from.z;
        for (double f : {0.25, 0.5, 0.75}) {  // from the board to the eye
            const Vec3 p = spot + (from - spot) * f;
            need = std::max(need, (ground(course, p.x, p.y) + 0.15 - p.z - 0.2 * (1 - f)) / f);
        }
        return std::max(0.0, std::min(3.5, need));
    }

    void frame(const State& s, const Vec3& pos, const Course& course) {
        const double shake = s.fall == Fall::CaughtEdge ? 0.22 * std::exp(-fallTime_ * 7) * std::sin(fallTime_ * 60) : 0;
        if (style == Steady) {
            const Vec3 middle = pos + aside_;
            eye = middle - steady_ * 4.6 + Vec3{0, 0, 2.2};
            eye.z = std::max(eye.z, course.hill(eye.x, eye.y) + 0.9);
            target = middle + steady_ + Vec3{0, 0, 0.1};
            fov = steadyFov;
            roll = 0;
        } else {
            const Shot shot = now();
            const Vec3 middle{pos.x + aside_.x, pos.y + aside_.y, height_.at};
            eye = eyeAt(middle, shot, swing_.at);
            eye.z += lift_.at;
            eye.z = std::max(eye.z, ground(course, eye.x, eye.y) + 0.5);
            fov = shot.fov + course.fold.view(pos.x);
            // Tilted so that the board stands where the shot wants it, however high the eye had to go.
            const Vec3 away = middle + beside(shot, swing_.at) - eye;
            const double lens = std::tan(fov / 2 / 57.29578);
            const double tilt = std::atan2(-away.z, std::hypot(away.x, away.y)) - std::atan(shot.foot * lens);
            const double to = std::atan2(away.y, away.x), turn = std::max(-0.36, std::min(0.36, wrap(look_.at - to) * shot.lead));
            target = eye + Vec3{std::cos(to + turn) * std::cos(tilt), std::sin(to + turn) * std::cos(tilt), -std::sin(tilt)} * 8;
            roll = roll_;
        }
        if (blend_ < 1) {  // on the way from the last style
            const double t = ease(blend_);
            eye = pos + wasEye_ + (eye - pos - wasEye_) * t;
            target = pos + wasTarget_ + (target - pos - wasTarget_) * t;
            fov = mix(wasFov_, fov, t);
            roll = mix(wasRoll_, roll, t);
            eye.z = std::max(eye.z, ground(course, eye.x, eye.y) + 0.5);
        }
        duck(pos, course);
        eye.z += shake;
        tell();
    }
    // Through a short tunnel (Bits.h) the eye follows low and in the middle, or its roof would come between.
    void duck(const Vec3& pos, const Course& course) {
        if (const Cavern& c = course.cavern(); c.any() && eye.x > c.x0 && eye.x < c.x1 + 12 && course.sunk(pos.x, pos.y) > 1 && !course.onRoof(pos)) {  // the same in a cavern, which has more room
            const double in = ease((eye.x - c.mouth() + 14) / 12) * (1 - ease((eye.x - c.x1) / 10)), half = course.trackHalf(eye.x) - 0.6, middle = course.trackCentre(eye.x), floor = course.bare(eye.x, eye.y);
            const Vec3 to{eye.x, std::max(middle - half, std::min(middle + half, eye.y)), std::max(floor + 0.9, std::min(eye.z, course.bare(eye.x, middle) + c.deep - c.thick - 1.9))}, by = (to - eye) * in;
            eye = eye + by;
            target = target + Vec3{by.x, by.y, 0.6 * by.z};
        }
        for (const Bit& b : course.bits()) {
            if (b.kind != Bit::Tunnel || std::fabs(pos.x - b.x) > 40) continue;
            double a, off, back, aside;
            b.place(pos.x, pos.y, a, off);
            b.place(eye.x, eye.y, back, aside);
            if (std::fabs(off) > b.half + 1 || course.onRoof(pos)) continue;
            const double in = ease((a - Bit::mouth + 5) / 5) * (1 - ease((back - 0.5) / 4));
            if (in <= 0) continue;
            const double z = std::min(eye.z, std::max(pos.z + 1.25, course.bare(eye.x, eye.y) + 1.3)), keep = std::max(-0.6 * b.half, std::min(0.6 * b.half, aside));
            Vec3 to = eye;
            b.spot(back, keep, to.x, to.y);
            to.z = z;
            const Vec3 by = (to - eye) * in;
            eye = eye + by;
            target = target + Vec3{by.x, by.y, 0.6 * by.z};
        }
    }
};

}  // namespace board
