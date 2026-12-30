// Christmas lights on the trees in December, shared by the browser page and Unreal. It only picks trees
// and says where the bulbs hang. Look/bulbs.hlsl draws them, and nothing here changes the ride.
#pragma once
#include "BulbSpots.h"
#include "Scenery.h"
#include <iterator>

namespace board {

class TreeLights {
public:
    // ---------- what to turn for more or fewer ----------
    static constexpr int endTrees = 10;       // on each side of a run at its start and at its finish,
    static constexpr double endLong = 130;    // m of the run in which they are picked
    static constexpr int groupTrees = 4;      // in each group along the way,
    static constexpr double groupLong = 44;   // m
    static constexpr double groupEvery = 120; // m from one group to the next. The two sides take turns, so one is nearly always in sight
    static constexpr double clear = 14;       // m from the middle of a run that has no groomed edge. A tree nearer than that is there to be dodged, not looked at
    static constexpr double deep = 80;        // m from there into the woods. The trees nearest the run come first, and past this none
    static constexpr int liftTrees = 6;       // beside the lift at each end
    static constexpr double woodsShare = 0;   // of all other trees: 1 lights every one

    static constexpr int kinds = 5;  // of tree that have branches to hang them on
    // The tracks of a course that glow (Trace::glows), whatever month it is: a ribbon of light along each, drawn with the same paint. It is spread to
    // both sides as the eye sees it, which for a track down the hill is across it. One list for each stretch without a gap in the land.
    static constexpr double ribbonNumber = 1000;  // as BulbColour in Look/bulbs.hlsl knows it
    static std::vector<std::vector<Vec3>> ribbons(const Course& course) {
        std::vector<std::vector<Vec3>> all;
        for (const Trace& t : course.traces()) if (t.glows) {
            bool open = false;
            for (double x = t.x0 + 5; x < t.x1; x += 0.7) {
                const double y = course.trackCentre(x) + t.off(x);
                if (std::any_of(course.notches().begin(), course.notches().end(), [&](const Notch& n) { return x > n.x - 0.3 && x < n.to(y) + 0.8; })) { open = false; continue; }
                if (!open) all.emplace_back();
                open = true;
                all.back().push_back({x, y, course.height(x, y) + 0.05});
            }
        }
        return all;
    }

    static bool season(int month) { return month == 12; }

    // The trees with lights on, where they stand. Always the same ones.
    static std::vector<TreePlace> hang(const Course& course, const Scenery& around) {
        std::vector<TreePlace> lit;
        if (course.remote()) return lit;
        if (course.mountain) { onMountain(*course.mountain, lit); return single(lit); }
        const auto folds = [&](const TreePlace& t) { for (const Snap& one : course.snaps()) if (std::hypot(one.x - t.x, one.y - t.y) < 0.1) return true; return false; };
        for (const TreePlace& t : around.trees) if (chosen(t.x, t.y)) lit.push_back(t);
        const auto pick = [&](double middle, double span, int most, const auto& out) {
            Picked found;
            for (const TreePlace& t : around.trees) add(found, t, t.x - middle, out(t), span);
            take(found, most, lit);
        };
        for (int side : {-1, 1}) {
            const auto out = [&](const TreePlace& t) { return side * (t.y - course.trackCentre(t.x)) - clear; };
            groups(course.length, side, [&](double middle, double span, int most) { pick(middle, span, most, out); });
        }
        for (const Lift& l : course.lifts())
            for (double end : {0.0, course.length}) pick(end, endLong, liftTrees, [&l](const TreePlace& t) { return std::fabs(l.asideOf(t.x, t.y)); });
        lit.erase(std::remove_if(lit.begin(), lit.end(), folds), lit.end());  // their strings wouldn't bend with them
        return single(lit);
    }

    static const BulbSpot* spots(int kind) { static const BulbSpot* const all[] = {onTree0, onTree1, onTree2, onTree3, onTree4}; return all[kind]; }
    static int count(int kind) {
        static constexpr size_t all[] = {std::size(onTree0), std::size(onTree1), std::size(onTree2), std::size(onTree3), std::size(onTree4)};
        return int(all[kind]);
    }

private:
    using Picked = std::vector<std::pair<double, TreePlace>>;  // how far from the best place, and the tree

    static bool chosen(double x, double y) { return woodsShare > 0 && sameChance(int(std::floor(x * 10)), int(std::floor(y * 10)) + 77) < woodsShare; }

    static void add(Picked& found, const TreePlace& t, double along, double out, double span) {
        if (t.kind < kinds && out > 0 && out < deep && std::fabs(along) <= span / 2) found.push_back({out + 0.3 * std::fabs(along), t});
    }
    static void take(Picked& found, int most, std::vector<TreePlace>& lit) {
        std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first < b.first : before(a.second, b.second); });
        for (int i = 0; i < std::min(most, int(found.size())); ++i) lit.push_back(found[size_t(i)].second);
    }
    // Calls pick(middle, span, most) for each stretch of one side of a run that has lights.
    template <class F> static void groups(double length, int side, const F& pick) {
        const double first = std::min(endLong, length / 2);
        pick(first / 2, first, endTrees);
        pick(length - first / 2, first, endTrees);
        for (double at = endLong + groupEvery * (side > 0 ? 0.9 : 0.4); at < length - endLong - groupLong / 2; at += groupEvery) pick(at, groupLong, groupTrees);
    }

    static void onMountain(const Mountain& m, std::vector<TreePlace>& lit) {
        const auto placed = [&](const Tree& t) { return TreePlace{t.x, t.y, m.hill(t.x, t.y), t.turn * 6.283185307179586, t.size, t.kind}; };
        if (woodsShare > 0) {
            const int x1 = Mountain::treeSquare(Mountain::length), y1 = Mountain::treeSquare(Mountain::halfWidth);
            for (int i = 0; i <= x1; ++i) for (int j = -y1 - 1; j <= y1; ++j)
                for (const Tree& t : m.treesIn(i, j)) if (t.kind < kinds && chosen(t.x, t.y)) lit.push_back(placed(t));
        }
        for (const Trail& trail : m.trails) {
            if (!trail.groomed || trail.points.size() < 2) continue;
            const auto& p = trail.points;  // about a metre apart
            const int last = int(p.size()) - 1;
            for (int side : {-1, 1}) groups(last, side, [&](double middle, double span, int most) {
                const int i = int(middle);
                const Trail::Point &at = p[size_t(i)], &a = p[size_t(std::max(0, i - 8))], &b = p[size_t(std::min(last, i + 8))];
                const double l = std::max(1e-6, std::hypot(b.x - a.x, b.y - a.y)), dx = (b.x - a.x) / l, dy = (b.y - a.y) / l;
                const double half = Mountain::groomedHalf(at.x), wide = std::hypot(half + deep, span / 2);
                Picked found;
                for (int u = Mountain::treeSquare(at.x - wide); u <= Mountain::treeSquare(at.x + wide); ++u)
                    for (int v = Mountain::treeSquare(at.y - wide); v <= Mountain::treeSquare(at.y + wide); ++v)
                        for (const Tree& t : m.treesIn(u, v)) {
                            const double x = t.x - at.x, y = t.y - at.y;
                            if (t.kind < kinds) add(found, placed(t), x * dx + y * dy, side * (y * dx - x * dy) - half, span);
                        }
                take(found, most, lit);
            });
        }
    }

    static bool before(const TreePlace& a, const TreePlace& b) { return a.x != b.x ? a.x < b.x : a.y < b.y; }
    // Where runs meet, a tree can be picked twice.
    static std::vector<TreePlace> single(std::vector<TreePlace>& lit) {
        std::sort(lit.begin(), lit.end(), before);
        lit.erase(std::unique(lit.begin(), lit.end(), [](const TreePlace& a, const TreePlace& b) { return a.x == b.x && a.y == b.y; }), lit.end());
        return lit;
    }
};

}  // namespace board
