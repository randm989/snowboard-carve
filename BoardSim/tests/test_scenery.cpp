// Checks the mountain around each course. See ../README.md for how to run it.
#include "../core/Scenery.h"
#include <cstdio>
#include <cstring>
using namespace board;

static int failures = 0;
static void check(bool ok, int course, const char* what) {
    if (!ok) { std::printf("FAIL course %d: %s\n", course, what); ++failures; }
}

// The plain trees that stand far off: few triangles, and as large as the models they take turns with.
static void farTrees() {
    const double high[] = {7.13, 6.16, 5.18, 2.33, 5.21}, wide[] = {1.88, 1.27, 1.84, 0.84, 2.14};  // of the models
    for (int kind = 0; kind < Scenery::treeKinds; ++kind) {
        const Shape s = Scenery::farTree(kind);
        double top = 0, reach = 0;
        for (const auto& v : s.vertices) { top = std::max(top, double(v.z)); reach = std::max(reach, std::hypot(double(v.x), double(v.y))); }
        check(s.indices.size() <= 60 * 3, -kind, "a far tree has too many triangles");
        check(std::fabs(top - high[kind]) < 0.1 * high[kind] && std::fabs(reach - wide[kind]) < 0.2 * wide[kind], -kind, "a far tree is not as large as its model");
    }
}

// What stands beside the runs, from far away: fewer triangles, and as large as from close by.
static void farSights() {
    const Scenery s{Course(CourseId(0))};
    const std::vector<Shape> all = Scenery::farSights();
    const auto size = [](const Shape& of, int axis, double side) { double most = -1e9; for (const auto& v : of.vertices) most = std::max(most, side * (axis == 0 ? v.x : axis == 1 ? v.y : v.z)); return most; };
    for (int k = 0; k < Sight::KindCount; ++k) {
        const Shape& near_ = s.shapes[Scenery::Seen + k];
        const size_t few = all[k].indices.size() / 3;
        std::printf("sight %d: %d triangles, far off %d\n", k, int(near_.indices.size() / 3), int(few));
        check(few ? few <= 0.7 * (near_.indices.size() / 3) : near_.indices.size() / 3 < 700, -k, "something beside the runs has too many triangles from far off");
        for (int axis = 0; few && axis < 3; ++axis) for (double side : {-1.0, 1.0})
            check(std::fabs(size(all[k], axis, side) - size(near_, axis, side)) < 0.35 + 0.06 * std::fabs(size(near_, axis, side)), -k, "something beside the runs changes its size from far off");
    }
    const Scenery again{Course(CourseId(0))};
    for (int k = 0; k < Scenery::KindCount; ++k) check(s.shapes[k].indices.size() == again.shapes[k].indices.size(), -k, "the far shapes left their mark on the near ones");
}

// Whether the rock at x, y is one of a boulder in the snow, which has its own test.
static bool ofBit(const Course& c, double x, double y) {
    for (const Bit& b : c.bits()) if ((b.kind == Bit::Rock || b.kind == Bit::Ledge) && std::hypot(b.x - x, b.y - y) < b.half + 3) return true;
    return false;
}

// Every flat part of a sign is there from both sides, so what faces the rider makes up for what faces away.
static void signs() {
    const Scenery s{Course(CourseId(0))};
    for (int k : {int(Scenery::OutLeft), int(Scenery::OutRight), int(Scenery::Signpost)}) {
        const Shape& sign = s.shapes[k];
        double faces = 0;
        for (size_t i = 0; i + 2 < sign.indices.size(); i += 3) {
            const auto &a = sign.vertices[sign.indices[i]], &b = sign.vertices[sign.indices[i + 1]], &c = sign.vertices[sign.indices[i + 2]];
            faces += 0.5 * (double(b.y - a.y) * (c.z - a.z) - double(b.z - a.z) * (c.y - a.y));
        }
        check(!sign.indices.empty() && std::fabs(faces) < 0.02, -k, "part of a sign can only be seen from one side");
    }
}

int main() {
    farTrees();
    farSights();
    signs();
    {
        const Course groomed{CourseId::Sidewinder}, soft{CourseId::DeepWoods};
        check(groomed.firmAt(250, groomed.trackCentre(250)) == 1 && soft.firmAt(250, soft.trackCentre(250)) == 0, int(CourseId::Sidewinder), "groomed snow is not drawn rough, or powder is");
        const Scenery s(groomed);
        const ShadeMap map = s.shadows(daylights[0]);
        const auto sky = [&](double x, double y) { return map.open[size_t(std::lround((y - map.y0) / map.cell)) * size_t(map.columns) + size_t(std::lround((x - map.x0) / map.cell))]; };
        bool dark = map.open.size() == map.light.size();
        for (const Foot& f : s.feet()) if (f.x > 0 && f.x < groomed.length && std::fabs(f.y) < 90) dark = dark && sky(f.x, f.y) < 40;
        check(dark && std::count(map.open.begin(), map.open.end(), 255) > long(map.open.size() / 2), int(CourseId::Sidewinder), "no shade round what stands on the snow, or too much of it");
    }
    for (const Level& level : levels) {
        const int id = int(level.id);
        const Course course{CourseId(id)};
        const Scenery s(course), again(course);
        if (course.mountain) {  // light and lifts only: it brings its own ground and forest
            size_t things = s.trees.size() + s.landMesh.vertices.size();
            for (int k = 0; k < Scenery::KindCount; ++k) if (k != Scenery::Tower && k != Scenery::Station && k != Scenery::Entrance && k != Scenery::Rope)
                for (const Placement& q : s.placements[k]) things += !ofBit(course, q.x, q.y);
            const ShadeMap map = s.shadows(daylights[0]);
            check(things == 0, id, "more than lifts stands on the open mountain");
            check(map.at(1000, 0) == 1 && map.at(0, 0) == 1 && map.light.size() == size_t(map.columns) * size_t(map.rows), id, "the open mountain is not in full sun");
            continue;
        }
        size_t props = 0, own = 0;
        bool outside = true, onLand = true, same = s.trees.size() == again.trees.size();
        for (int k = 0; k < Scenery::KindCount; ++k) {
            props += s.placements[k].size();
            same = same && s.placements[k].size() == again.placements[k].size() &&
                   !std::memcmp(s.placements[k].data(), again.placements[k].data(), s.placements[k].size() * sizeof(Placement));
            for (const Placement& p : s.placements[k]) {
                if (k == Scenery::OutLeft || k == Scenery::OutRight) {  // in the wedge between a tree run and a way out of it
                    for (const Way& w : course.ways()) if (p.x > w.x0 && p.x < w.x1) outside = outside && std::fabs(p.y - w.line(p.x)) > 2.6;
                    outside = outside && std::fabs(p.y - course.trackCentre(p.x)) > course.trackHalf(p.x);
                    continue;
                }
                if (k == Scenery::Signpost) {  // between the run and the way that it points out
                    outside = outside && course.wayAt(p.x, p.y) < 0 && std::fabs(p.y - course.trackCentre(p.x)) > course.trackHalf(p.x);
                    continue;
                }
                if (k >= Scenery::Seen) {  // these may stand in the open or fly, but only the trestle and the arch over a way down, buoys and goats where there is something to bump into, and traffic lights whose posts stand clear of it
                    const int over = k - Scenery::Seen;
                    if (p.z - s.drawnLand(p.x, p.y) > 3) continue;  // high enough to ride under
                    outside = outside && ((over == Sight::Elk && id == int(CourseId::LongWay) && p.x > 3160 && p.x < 3290) || over == Sight::Trestle || over == Sight::Arch || over == Sight::Bent || over == Sight::OldTree || over == Sight::Balloon || over == Sight::Feather || over == Sight::StartArch || over == Sight::Glider || over == Sight::BlackIce || (over == Sight::Signal && course.trackHalf(p.x) < 12.5) || ((over == Sight::Buoy || over == Sight::Goat) && !course.clear(p.x, p.y, 0.1)) || std::fabs(p.y - course.trackCentre(p.x)) > course.trackHalf(p.x) + 2);
                    continue;
                }
                // The rock of its boulders and cliffs, which leans out of the snow.
                if (k <= Scenery::RockSplit && std::fabs(p.y) < course.halfWidth && (ofBit(course, p.x, p.y) || std::any_of(course.ledges().begin(), course.ledges().end(), [&](const Ledge& e) { return std::fabs(p.x - e.x) < 4 && p.y > e.y0 && p.y < e.y1; }) || std::any_of(course.pillows().begin(), course.pillows().end(), [&](const Pillow& e) { return std::fabs(p.x - e.x) < 4 && std::fabs(p.y - e.y) < e.half + 1; }) || !course.clear(p.x, p.y, 0.1))) { ++own; continue; }
                const bool lift = k == Scenery::Tower || k == Scenery::Station || k == Scenery::Entrance || k == Scenery::Rope;  // at the edge, and past the finish where people get on
                if (lift && !course.lifts().empty() && course.lifts()[0].ty < course.halfWidth && course.lifts()[0].ty > 0 - course.halfWidth) {  // one that goes up over the run: its towers stand beside the line
                    outside = outside && (p.x < 0 || p.x > course.length || std::fabs(p.y - course.trackCentre(p.x)) > 4);
                    onLand = onLand && p.z - s.drawnLand(p.x, p.y) > -0.35;
                    continue;
                }
                outside = outside && std::fabs(p.y) >= (lift ? p.x > course.length + 10 ? course.halfWidth - 13 : course.halfWidth - 3.5 : course.halfWidth + (k == Scenery::Marker ? 0 : 0.8));
                const double off = p.z - s.drawnLand(p.x, p.y);
                onLand = onLand && off > -0.35 && off < (k == Scenery::Tower ? 8 : k == Scenery::Station ? 1.4 : 0.35);  // towers have deep feet
            }
            for (unsigned i : s.shapes[k].indices) check(i < s.shapes[k].vertices.size(), id, "a shape points past its vertices");
        }
        for (const TreePlace& t : s.trees) {
            outside = outside && (std::fabs(t.y) > course.halfWidth + 2 || course.featureAt(t.x, t.y) >= 0);  // or stands where a trunk does
            onLand = onLand && std::fabs(t.z - s.drawnLand(t.x, t.y)) < 0.35;
        }
        check(outside, id, "something stands on the run");
        check(onLand, id, "something floats or is buried");
        check(same, id, "a second build differs");
        // The land is the hill where the hill is drawn, and carries straight on from its edge.
        bool joined = true;
        for (double x = -25; x < course.length + 120; x += 1.7)
            for (double y : {-course.halfWidth, course.halfWidth, -30.0, 5.0}) {
                joined = joined && std::fabs(s.land(x, y) - course.hill(x, y)) < 1e-9;
                joined = joined && std::fabs(s.land(x, y * 1.0002) - s.land(x, y)) < (course.brinks().empty() ? 0.05 : 0.1);  // steeper on the face of a cliff
            }
        check(joined, id, "the land leaves a step at the hill's edge");
        double top = -1e9;
        for (double y = -200; y <= 200; y += 10) top = std::max(top, s.land(course.length + 260, y) - s.land(course.length + 120, y));
        check(top < (course.fold.empty() ? -20 : 0), id, "the land does not drop away past the finish");
        bool hung = (s.chairCount() > 0) != course.remote();  // no lift goes deep into the woods
        for (int i = 0; i < s.chairCount(); ++i)
            for (double t : {0.0, 33.3, 500.0}) {
                const Placement p = s.chairAt(i, t), q = s.chairAt(i, t + 0.01);
                const double moved = std::hypot(q.x - p.x, q.y - p.y);
                hung = hung && p.z - 3.05 > s.land(p.x, p.y) + 0.3 && moved > 0.018 && moved < 0.052;
            }
        check(hung, id, "a chair drags on the snow or jumps");
        const size_t rocks = s.placements[0].size() + s.placements[1].size() + s.placements[2].size() - own;
        if (course.fold.empty() && !course.remote()) {
            bool differ = true;
            for (double x = 0; x < course.length; x += 40) {
                const auto left = s.beside(x, 0), right = s.beside(x, 1);
                if (!course.brinks().empty() && (left.now == Scenery::Valley || right.now == Scenery::Valley || right.next == Scenery::Valley)) continue;  // past an edge it stays open for as long as the edge goes on
                differ = differ && left.now != right.next && left.now != left.next;
            }
            check(differ, id, "the two sides are the same country, or one goes on without a change");
        }
        size_t beside = s.trees.size();  // the course decides how many stand on the run
        for (const Feature& f : course.features) beside -= f.kind == Feature::Trunk;
        const bool folds = !course.fold.empty();  // that land is far larger, and looked at from above
        check((course.treeless() ? beside == 0 : beside > 150) && beside <= (folds ? 1500 : course.remote() ? 3500 : 750 * std::max(1.0, course.length / 2500)) && rocks <= 160 * std::max(1.0, course.length / 2500) && s.landMesh.vertices.size() < (folds ? 23000.0 : 11000 * std::max(1.0, course.length / 3600)), id, "over budget");
        std::printf("course %d: %zu trees, %zu rocks, %zu fence panels, %zu props, %zu casters, land %zu vertices\n", id, s.trees.size(), rocks,
                    s.placements[Scenery::Fence].size(), props, s.casters().size(), s.landMesh.vertices.size());
    }
    if (!failures) std::printf("all scenery checks passed\n");
    return failures != 0;
}
