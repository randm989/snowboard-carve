// The mountain around a run, shared by the browser page and Unreal: land, trees, rocks, fences and
// a chairlift. It reads a course and never changes the ride. Axes and units as in Courses.h.
// Shapes are lists of triangles, and placements say where each copy stands.
#pragma once
#include "Courses.h"
#include "ShadeMap.h"
#include "Stones.h"

namespace board {

struct Shape {
    struct Vertex { float x, y, z, nx, ny, nz, tone; };  // tone: 0 is ink, 0.8 is bare paper
    std::vector<Vertex> vertices;
    std::vector<unsigned> indices;  // wound like the hill, so the same order works in Unreal and three.js
};

// A model's bytes: "SHP1", the numbers of corners and indices, 7 floats a corner as in Vertex, and the indices. False, with
// nothing changed, if they are not one.
inline bool readShape(Shape& to, const uint8_t* data, size_t size) {
    uint32_t head[3];
    if (size < sizeof head) return false;
    std::memcpy(head, data, sizeof head);
    static_assert(sizeof(Shape::Vertex) == 28 && sizeof(decltype(Shape::indices)::value_type) == 4);
    if (std::memcmp(data, "SHP1", 4) != 0 || head[1] > 100000 || head[2] > 600000 || size != sizeof head + head[1] * size_t(28) + head[2] * size_t(4)) return false;
    Shape s;
    s.vertices.resize(head[1]);
    s.indices.resize(head[2]);
    std::memcpy(s.vertices.data(), data + sizeof head, head[1] * size_t(28));
    std::memcpy(s.indices.data(), data + sizeof head + head[1] * size_t(28), head[2] * size_t(4));
    for (const auto i : s.indices) if (size_t(i) >= s.vertices.size()) return false;
    to = std::move(s);
    return true;
}

// Turned by yaw about the vertical, from downhill toward the right, then its front end raised by tilt.
struct Placement { double x, y, z, yaw, scale, tilt; };
struct TreePlace { double x, y, z, yaw, scale; int kind; };  // kinds 0 to 2 are tall firs, 3 young, 4 a twisted pine

// The light that suits a course: which of `daylights`. Banks and jumps want an open sky, so that no
// rider meets them in shade, and the carved run a low sun that shows its walls.
inline int lightFor(CourseId id) {
    enum { Morning, Midday, Evening, Snowfall, Across, Night };
    if (const OwnLevel* own = riddenLevel(id); own && own->light >= 0) return own->light;
    switch (id) {
    case CourseId::Park: case CourseId::BigPark: case CourseId::BoarderCross: case CourseId::FallingLeaf: case CourseId::CatTrack: case CourseId::Ricochet: case CourseId::ParkAvenue: case CourseId::ValleyRoad: case CourseId::KennysRun: return Midday;
    case CourseId::LongCarve: case CourseId::MineRoad: case CourseId::Keyhole: case CourseId::Runout: case CourseId::EasyStreet: case CourseId::Groundswell: return Evening;
    case CourseId::Spines: case CourseId::BigParkTwo: return Across;
    case CourseId::Powder: case CourseId::DeepWoods: case CourseId::LostLine: return Snowfall;
    case CourseId::NightTrail: return Night;
    default: return Morning;
    }
}

class Scenery {
public:
    enum Kind { RockLow, RockTall, RockSplit, Tower, Chair, Fence, Marker, ShrubBare, ShrubTuft, OldChair, Hut, Log, Bench, Cairn, Mitten, Fox, Door, Snowman, Skis, Goal, Plane, Rib, Skull, Igloo, Flags, Lookout, Bell, Stump, Hollow, Boat, Piano, Signpost, MapBoard, Clock, StoneMan, BigBoard, Mast, BlankSign, Own, Station = Own + 40, Entrance, Rope, WhiteTree, PlainRock, Seen = PlainRock + 3, KindCount = Seen + Sight::KindCount };  // from OldChair on, as in Thing
    // What lies beside a run. Each side goes from one to the next every couple of hundred metres.
    enum Country { Woods, Cliffs, Valley, Slide, Meadow, Birchwood, CountryCount };

    const double hillSide;                     // the course's own ground is drawn out to here on both sides,
    static constexpr double hillBehind = 25;   // this far behind the start,
    static constexpr double hillBeyond = 120;  // and this far past the finish. The land takes over there.
    const double reach;                        // the land's outer edge, to each side
    static constexpr double farEnd = 270;      // its last row past the finish
    static constexpr double endless = 1300, wideOut = 1360;  // how much further land that folds goes on, past both ends and to each side
    static constexpr double towerHeight = Lift::towerHeight, cableApart = Lift::apart;

    Shape shapes[KindCount];
    std::vector<Placement> placements[KindCount];  // the chairs move, so ask chairAt for those
    std::vector<TreePlace> trees;
    Shape landMesh, cable;  // the second has the lifts' cables, and the rock under land that hangs in the air

    // A model to stand in place of the shape made here, for models that can't be in this repository. Give it before the
    // first Scenery is made. The bytes are as for readShape.
    static bool give(Kind kind, const uint8_t* data, size_t size) { return readShape(given()[kind], data, size); }

    // The same for the burnt trunks, which are trees and not one of the kinds.
    static bool giveBurnt(const uint8_t* data, size_t size) {
        const Shape was = given()[RockLow];  // it is read as a kind and then moved out
        if (!give(RockLow, data, size)) return false;
        givenBurnt() = std::move(given()[RockLow]);
        given()[RockLow] = was;
        return true;
    }

    // A tree of one of the kinds of TreePlace with few corners, for those so far off that no branch shows. As large and as dark as the
    // simplest shape of its model, which has six to fifteen times the triangles. tests/test_scenery.cpp checks the size.
    static constexpr int treeKinds = 5;
    static Shape farTree(int kind) {
        Shape s;
        if (kind == 4) {  // the twisted pine: a bent trunk under flat pads of needles
            bar(s, {0, 0, -0.4}, {0.22, 0, 1.7}, 0.17, 0.12, 0.13, 3);
            bar(s, {0.22, 0, 1.7}, {-0.1, 0, 4.4}, 0.12, 0.05, 0.13, 3);
            const double pads[][5] = {{-0.95, 0.75, 1.75, 0.95, 0.62}, {1.25, -0.6, 2.2, 0.95, 0.62}, {-1.2, -0.45, 3.25, 0.95, 0.6}, {0.35, 0.9, 3.0, 0.8, 0.45}, {0.75, 0.25, 4.05, 0.85, 0.45}, {-0.25, 0.1, 4.75, 0.8, 0.45}};
            for (const auto& p : pads) skirt(s, {p[0], p[1], p[2]}, p[3], p[4], 3, p[0] * 5, 0.13, 0.15);
            return s;
        }
        static constexpr struct { double high, wide; int tiers; } firs[] = {{7.13, 1.78, 4}, {6.16, 1.18, 4}, {5.18, 1.80, 4}, {2.33, 0.74, 3}};
        const auto& f = firs[kind];
        const double low = 0.05 * f.high;
        bar(s, {0, 0, -0.4}, {0, 0, low + 0.2 * f.high}, 0.03 * f.high, 0.02 * f.high, 0.13, 3);
        for (int i = 0; i < f.tiers; ++i) {
            const double u = double(i) / f.tiers, foot = low + (f.high - low) * u * 0.92, step = (f.high - low) / f.tiers;
            skirt(s, {0, 0, std::min(f.high, foot + 1.55 * step)}, f.wide * std::pow(1 - u, 1.0), std::min(f.high, foot + 1.55 * step) - foot, 4, i * 0.8 + kind, 0.25, 0.17);
        }
        return s;
    }

    // A chair with few corners, for those far off.
    static Shape farChair() { return chair(); }

    // Every kind of Sight again for those far off, by the same code as the near ones, but without what is too small to show from there.
    // Empty where that saves little, and then the near one serves for both. So a new kind needs nothing of its own.
    static constexpr double farSight = 130;  // m from the eye, from where on these do
    static std::vector<Shape> farSights() {
        std::vector<Shape> near_(Sight::KindCount), far_(Sight::KindCount);
        sightShapes(near_.data());
        plain() = true;
        sightShapes(far_.data());
        plain() = false;
        for (int k = 0; k < Sight::KindCount; ++k) if (!given()[int(Seen) + k].vertices.empty() || far_[k].indices.size() > 0.7 * near_[k].indices.size()) far_[k] = Shape();
        return far_;
    }

    explicit Scenery(const Course& c) : hillSide(c.halfWidth + 17), reach(hillSide + 260), course(c) {
        const Daylight& day = daylights[lightFor(c.id)];
        for (int side : {0, 1}) shaded_[side] = (side ? 1 : -1) * day.bearing > 0 ? std::tan(day.elevation / 57.3) / std::sin(std::fabs(day.bearing) / 57.3) : 10;
        for (int i = 0; i < 3; ++i) { shapes[RockLow + i] = rock(i); shapes[PlainRock + i] = rock(i, 2); }
        shapes[Tower] = tower();
        shapes[Chair] = shapes[OldChair] = chair();
        shapes[Station] = station();
        shapes[Entrance] = entrance();
        shapes[Rope] = rope();
        shapes[Fence] = fence();
        farBirch(shapes[WhiteTree]);
        shapes[Marker] = marker();
        shapes[ShrubBare] = shrub(9, 0.9, 1);
        shapes[ShrubTuft] = shrub(16, 0.45, 2);
        placeShapes();
        sightShapes(shapes + int(Seen));
        Mountain::eachArea([this](const auto& area) { area.template things<Scenery>(shapes + int(Own) - int(Thing::Own)); });  // so that its own numbers fit
        for (int i = 0; i < KindCount; ++i) if (!given()[i].vertices.empty()) shapes[i] = given()[i];
        if (c.mountain) {  // it has its own ground and forest, and needs only the light and what stands at its places
            for (const Thing& t : c.mountain->things) placements[kindOf(t.kind)].push_back({t.x, t.y, t.z, t.yaw, t.scale, t.tilt});
            buildLifts();
            noting([this] { buildBits(); });
            return;
        }
        buildLand();
        buildLifts();
        buildCrags();
        buildBrinks();
        buildCliffs();
        buildNotches();
        buildCracks();
        buildCavern();
        noting([this] { buildBits(); });
        buildFences();
        putSigns();
        for (const Sight& it : c.sights()) {
            const double y = c.acrossAt(it);
            if (it.kind == Sight::BlackIce && c.iceAt(it.x, y) > 0.1) continue;  // the ice itself is drawn black there, by Glaze in Look/snow.hlsl
            placements[Seen + it.kind].push_back({it.x, y, land(it.x, y) + it.up, it.yaw, it.scale, it.tilt});
        }
        plantRun();
        layRocks();
        for (Placement& goat : placements[Seen + Sight::Goat]) goat.z += climb(goat.x, goat.y, goat.z);
        buildTrees();
        buildRocks();
        buildCountry();
        if (!c.fold.empty()) clothe();
    }

    // Where the rocks, logs and stumps drawn on and beside the run show through the snow, as high up as a board meets them.
    // The open edges (buildBrinks) are left out: they are so steep that the ride has no loose snow there either.
    std::shared_ptr<const Stones> stones() const {
        auto all = std::make_shared<Stones>();
        const auto tri = [&](const Vec3& a, const Vec3& b, const Vec3& c) {
            const double wide = std::max({length(b - a), length(c - b), length(a - c)}), snow = course.height(a.x, a.y);
            if (std::min({a.z, b.z, c.z}) > snow + 0.35 + 1.5 * wide || std::max({a.z, b.z, c.z}) < snow - 1.5 * wide) return;  // far over it, or buried
            const int n = std::min(60, 1 + int(wide / (Stones::cell * 0.8)));
            for (int i = 0; i <= n; ++i) for (int k = 0; i + k <= n; ++k) {
                const Vec3 p = a + (b - a) * (double(i) / n) + (c - a) * (double(k) / n);
                if (all->at(p.x, p.y)) continue;
                const double over = p.z - course.height(p.x, p.y);
                if (over > 0.01 && over < 0.35) all->spots.insert(Stones::key(p.x, p.y));
            }
        };
        const auto shape = [&](const Shape& s, size_t from, size_t to, const Placement& p) {
            const double c = std::cos(p.yaw), d = std::sin(p.yaw);
            const auto at = [&](size_t i) { const auto& v = s.vertices[s.indices[i]]; return Vec3{p.x + p.scale * (v.x * c - v.y * d), p.y + p.scale * (v.x * d + v.y * c), p.z + p.scale * v.z}; };
            for (size_t i = from; i + 2 < to; i += 3) if (s.vertices[s.indices[i]].tone < 0.5) tri(at(i), at(i + 1), at(i + 2));  // the paler ones are snow that lies on it
        };
        for (Kind kind : {RockLow, RockTall, RockSplit})
            for (const Placement& p : placements[kind])  // they lean so little that it is left out
                if (course.mountain || (p.x > -5 && p.x < course.length + 5 && std::fabs(p.y - course.trackCentre(p.x)) < course.trackHalf(p.x) + 3 + p.scale)) shape(shapes[kind], 0, shapes[kind].indices.size(), p);
        for (const auto& [from, to] : hard_) shape(cable, from, to, {0, 0, 0, 0, 1, 0});
        return all;
    }

    double mist(double as) const { return course.fold.mist(as); }  // the air over it, for Look/ink.hlsl

    // The ground everywhere: the hill as ridden, then shoulders to the sides and a drop past the finish.
    double land(double x, double y) const {
        const double inX = std::max(-hillBehind, std::min(course.length + hillBeyond, x));
        const double inY = std::max(-hillSide, std::min(hillSide, y));
        double z = course.hill(inX, inY);
        const double out = std::fabs(y) - hillSide;
        if (out > 0) {
            const int side = y < 0 ? 0 : 1;
            const double away = side ? 1 : -1, e = 0.5;
            // Carry on with whatever slope the hill has at its edge, and flatten it over a few metres.
            const double slope = (course.hill(inX, inY) - course.hill(inX, inY - away * e)) / e;
            z += slope * 14 * (1 - std::exp(-out / 14));
            const Beside here = beside(x, side);
            const double steep = std::min(1.0, std::fabs(slope) * 3);  // a bank is already a shoulder
            double up = rise(here.now, x, out, side);
            if (here.on > 0) up += (rise(here.next, x, out, side) - up) * here.on;
            if (!course.fold.empty()) up = range(x, y, out, up);
            // On the sun's side nothing stands so high that the whole run would lie in its shadow.
            const double most = (out + 14) * shaded_[side];
            if (course.fold.empty() && up > 0.6 * most) up = most - 0.4 * most * std::exp(-(up - 0.6 * most) / (0.4 * most));
            z += (up > 0 ? 1 - 0.6 * steep : 1) * up + 5.0 * smooth(out / 40) * (noise(x / 24, y / 24) - 0.4);
        }
        const double past = x - inX;
        if (!course.fold.empty()) return z - past * 0.19;  // as steep as the run, on and on
        if (x < inX) z += (inX - x) * 0.25;  // up behind the start
        if (past > 0) {
            // Rolls over the edge into the valley, except where a knoll holds out a little longer.
            const double grade = (course.hill(inX - 1, 0) - course.hill(inX + 1, 0)) / 2;
            z -= grade * past + 0.0035 * past * past * (0.6 + 0.8 * noise(y / 60, 41));
        }
        return z;
    }

    // How far round the far ranges are turned, 0 to 1, so that each run looks out on another part of them.
    double turned() const { const double t = 0.381966 * int(course.id); return t - std::floor(t); }
    // How steeply the course goes down as a whole, as height over length. The country far below and the mountain above hang on it.
    double fall() const {
        const double far = course.mountain ? 3000 : course.length, to = course.mountain ? course.mountain->bare(far, 0) : course.hill(far, 0);
        return std::max(0.10, std::min(0.35, -to / far));
    }

    // The country at x on the left (0) or right (1), and how far it has gone over to the next one, 0 to 1.
    struct Beside { Country now, next; double on; };
    Beside beside(double x, int side) const {
        if (!course.fold.empty()) return {Woods, Woods, 0};
        const double at = (std::min(x, course.length + hillBeyond) + (side ? 160 : 60)) / countryLength, i = std::floor(at);
        return {countryOf(int(i), side), countryOf(int(i) + 1, side), smooth((at - i - 0.72) / 0.28)};
    }
    // The country that stands here, as one: the nearer of the two.
    Country countryAt(double x, double y) const { const Beside b = beside(x, y < 0 ? 0 : 1); return b.on < 0.5 ? b.now : b.next; }

    // The same ground as it is drawn: flat triangles, which far from the run are large enough that
    // something standing on the exact land would float or sink.
    double drawnLand(double x, double y) const {
        for (const Grid& g : grids_) {
            if (x < g.x.front() || x > g.x.back() || y < g.y.front() || y > g.y.back()) continue;
            const auto cell = [](const std::vector<double>& v, double at) { return std::min(v.size() - 2, size_t(std::max<std::ptrdiff_t>(0, std::upper_bound(v.begin(), v.end(), at) - v.begin() - 1))); };
            const size_t i = cell(g.x, x), j = cell(g.y, y);
            const double u = (x - g.x[i]) / (g.x[i + 1] - g.x[i]), v = (y - g.y[j]) / (g.y[j + 1] - g.y[j]);
            const double along = land(g.x[i + 1], g.y[j]), across = land(g.x[i], g.y[j + 1]);
            if (u + v <= 1) { const double a = land(g.x[i], g.y[j]); return a + (along - a) * u + (across - a) * v; }
            const double b = land(g.x[i + 1], g.y[j + 1]);
            return b + (across - b) * (1 - u) + (along - b) * (1 - v);
        }
        return land(x, y);
    }

    // Trees, towers and big rocks, for the long shadows in ShadeMap.h.
    static constexpr double treeWide[] = {1.7, 1.3, 2.0, 0.9, 1.9};  // m from the trunk to the widest branch, by kind
    std::vector<Caster> casters() const {
        std::vector<Caster> all;
        static const double tall[] = {9.0, 8.4, 7.4, 3.4, 6.0};
        int seed = 0;
        for (const TreePlace& t : trees) all.push_back({Caster::Tree, t.x, t.y, tall[t.kind] * t.scale, treeWide[t.kind] * t.scale, ++seed});
        for (const Placement& p : placements[Tower]) all.push_back({Caster::Post, p.x, p.y, towerHeight, 0.3, ++seed});
        for (const Placement& p : placements[WhiteTree]) all.push_back({Caster::Post, p.x, p.y, 7.0 * p.scale, 0.16, ++seed});
        for (int k : {int(RockLow), int(RockTall), int(RockSplit), int(PlainRock), PlainRock + 1, PlainRock + 2})
            for (const Placement& p : placements[k])
                if (p.scale > 1.4) all.push_back({Caster::Post, p.x, p.y, (k == RockTall ? 1.7 : 0.9) * p.scale, 1.0 * p.scale, ++seed});
        return all;
    }

    // What touches the snow, for the soft shade all round it.
    std::vector<Foot> feet() const {
        std::vector<Foot> all;
        for (const TreePlace& t : trees) all.push_back({t.x, t.y, 0.75 * treeWide[t.kind] * t.scale});
        for (const Placement& p : placements[Tower]) all.push_back({p.x, p.y, 0.4});
        for (const Placement& p : placements[WhiteTree]) all.push_back({p.x, p.y, 0.3 * p.scale});
        for (int k : {int(RockLow), int(RockTall), int(RockSplit), int(PlainRock), PlainRock + 1, PlainRock + 2})
            for (const Placement& p : placements[k]) {  // the deeper one lies in the snow, the less of it there is to hide the sky
                const double sunk = std::max(0.0, (land(p.x, p.y) - p.z) / p.scale - 0.2), radius = p.scale * (1 - 1.2 * sunk);
                if (radius > 0.35) all.push_back({p.x, p.y, radius});
            }
        return all;
    }

    // The shadows of everything here and of the land itself, out to `side` metres each way. `cell` is how fine they
    // are, in metres. A long course gets wider ones, so that a graphics card can hold the map: 8192 a side is
    // the least they all take.
    ShadeMap shadows(const Daylight& day, double side = 110, double cell = 0.25) const {
        ShadeMap map;
        if (course.mountain) {  // too big for one map: full sun here, and its near trees cast live shadows
            map.columns = map.rows = 2;
            map.light.assign(4, 255);
            map.open.assign(4, 255);
            return map;
        }
        const double x1 = course.length + farEnd;
        map.build(-hillBehind, x1, -side, side, std::max(cell, (x1 + hillBehind) / 8000), day, [this](double x, double y) { return land(x, y); }, casters(), feet());
        if (const Cavern& c = course.cavern(); c.any()) {  // no sun under a roof, but for what falls in at its ends. Not where the lid is, which is snow in the sun at first
            for (int i = 0; i < map.columns; ++i) {
                const double x = map.x0 + i * map.cell, in = smooth((x - c.x0 - 37) / 9) * smooth((c.x1 - x) / 7);
                if (in <= 0) continue;
                const double middle = course.trackCentre(x), half = course.trackHalf(x) + c.wall + 0.5;
                for (int j = std::max(0, int((middle - half - map.y0) / map.cell)); j < map.rows && map.y0 + j * map.cell < middle + half; ++j) {
                    unsigned char& light = map.light[size_t(j) * size_t(map.columns) + size_t(i)];
                    light = static_cast<unsigned char>(light * (1 - in));
                }
            }
        }
        return map;
    }

    int chairCount() const { return chairs_; }

    // Those of every lift, one after another. Each hangs from its cable at the place given.
    Placement chairAt(int i, double seconds) const {
        for (const Lift& l : course.lifts()) {
            if (i < l.chairs) { const Lift::Chair c = l.chairAt(i, seconds); return {c.at.x, c.at.y, c.at.z, c.yaw, 1, c.swing}; }
            i -= l.chairs;
        }
        return {};
    }

    enum { BurntTree = 5, Birch };  // the kinds of Tree that are made here and not modelled
    static Shape madeTree(int kind) {
        if (kind == BurntTree && !givenBurnt().vertices.empty()) return givenBurnt();
        Shape s;
        if (kind == BurntTree) burntTree(s); else birch(s);
        return s;
    }

private:
    static constexpr double pi = 3.14159265358979;
    const Course& course;
    struct Grid { std::vector<double> x, y; };
    std::vector<Grid> grids_;  // the pieces of landMesh, as rows and columns
    int chairs_ = 0;
    // Whether a lift runs, or people get on or off one, within `room` metres of a spot.
    bool byLift(double x, double y, double room) const {
        for (const Lift& l : course.lifts()) {
            const double up = l.upOf(x, y), aside = l.asideOf(x, y);
            if (up > -8 && up < l.length + 8 && std::fabs(aside) < cableApart / 2 + room) return true;
            if (l.open && (std::fabs(up) < 24 || std::fabs(up - l.length) < 14) && aside > -7 && aside < 16) return true;
        }
        return false;
    }

    // ---------- country ----------
    static constexpr double countryLength = 230;  // m of a run that each keeps
    double shaded_[2];  // how steeply the sun comes in over each side, as rise over distance across the run
    // The six in turn, in an order that is different for each run, and the two sides half a round apart, so that they never match.
    Country countryOf(int i, int side) const {
        if (course.treeless()) return i % 2 ? Cliffs : Slide;
        if (course.remote()) return Woods;
        const double from = i * countryLength - (side ? 160 : 60);
        for (const Brink& b : course.brinks()) if (b.cliff() && (b.side > 0) == (side > 0) && b.full < from + countryLength && b.last > from) return Valley;  // nothing stands in the view from an edge
        const int turn = i + 600 + (side ? CountryCount / 2 : 0);
        int order[CountryCount];
        for (int k = 0; k < CountryCount; ++k) order[k] = k;
        for (int k = CountryCount - 1; k > 0; --k) std::swap(order[k], order[int(chance(int(course.id) * 31 + 7, 1200 + k) * (k + 1))]);
        return Country(order[turn % CountryCount]);
    }
    // How far out the foot of a cliff stands, and how high it is.
    static double cliffFoot(double x, int side) { return 13 + 14 * noise(x / 47, side * 4.0 + 33); }
    static double cliffHeight(double x, int side) { return 22 + 34 * noise(x / 60, side * 6.0 + 37); }
    // How far the land stands above the run's edge, `out` metres past it.
    double rise(Country c, double x, double out, int side) const {
        const double broad = noise(x / 130, side * 9.0 + 3);
        switch (c) {
        case Cliffs: return 5 * smooth(out / 25) + cliffHeight(x, side) * smooth((out - cliffFoot(x, side)) / 9) + 14 * smooth((out - 60) / 150);
        case Valley: { const double off = std::max(0.0, out - 5); return -0.62 * off * off / (off + 34) * (0.8 + 0.4 * broad); }  // falls away, and the far mountains stand open
        case Slide: return 96 * std::pow(smooth(out / 270), 0.85) * (0.75 + 0.5 * broad) + 7 * smooth((out - 60) / 60) * std::fabs(noise(x / 19, 71) - 0.5);
        case Meadow: return 2.5 * smooth(out / 50) + 7 * smooth(out / 90) * (noise(x / 80, out / 70 + side * 3) - 0.5) - 16 * smooth((out - 130) / 130);
        case Birchwood: return 15 * smooth(out / 140) * (0.5 + broad);
        default: {  // shoulders with gullies cut through them. The left is the high side.
            const double gully = noise(x / 42 + out / 90, side * 5.0 + 20);
            return (side ? 20 : 36) * smooth(out / 125) * (0.35 + 1.1 * broad) * (1 - 0.5 * (1 - smooth(gully * 2.2)));
        }
        }
    }
    // On land that folds the far mountains are really there and fold with it. up: how high the shoulder beside the run is.
    // Where the land bends they stay low, or they would reach through the middle of the bend.
    double range(double x, double y, double out, double up) const {
        const double broad = noise(x / 310 + 3, y / 260 + 9), sharp = 1 - 2 * std::fabs(noise(x / 150 + 40, y / 130 + 70) - 0.5), rough = noise(x / 46 + 11, y / 46 + 23);
        up += smooth(out / 50) * 16 * (0.6 * rough + 0.4 * noise(x / 17 + 60, y / 17 + 31) - 0.5);
        up += smooth((out - 110) / 420) * (620 * broad * broad * (0.30 + 0.70 * sharp * sharp) + 50 * (rough - 0.5));
        const double most = 0.62 / std::max(0.0012, course.fold.tight(x));
        return up > 0 ? most * (1 - std::exp(-up / most)) : up;
    }
    // How many of the usual firs stand `out` metres past the run's edge.
    double wooded(Country c, double x, double out, int side) const {
        if (x < 120 && c != Cliffs && c != Woods) return 0.8;  // a run starts among trees, some with lights in December
        switch (c) {
        case Cliffs: { const double past = out - cliffFoot(x, side); return past < -5 ? 0.9 : past < 14 ? 0 : 1.2; }
        case Valley: return out < 12 ? 0.45 : 1.1;
        case Slide: return out < 8 ? 0.5 : 0.05;
        case Meadow: return out < 95 ? 0.10 : 0.9;
        case Birchwood: return 0.22;
        default: return 1.45;
        }
    }

    // ---------- chance, the same every time ----------
    static double chance(int a, int b) { return sameChance(a, b); }
    static double smooth(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
    static double noise(double x, double y) {  // 0 to 1, smooth, about one hill per unit
        return sameNoise(x, y);
    }

public:
    // ---------- shapes ----------
    // A flat triangle, turned to face the way `out` points.
    static void face(Shape& s, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& out, double tone) { face(s, a, b, c, out, tone, tone, tone); }
    static void face(Shape& s, Vec3 a, Vec3 b, Vec3 c, const Vec3& out, double atA, double atB, double atC) {
        Vec3 n = cross(b - c, a - c);
        if (length(n) < 1e-9) return;
        if (dot(n, out) < 0) { std::swap(b, c); std::swap(atB, atC); n = n * -1; }
        n = n * (1 / length(n));
        for (const auto& [p, tone] : {std::pair{a, atA}, {b, atB}, {c, atC}}) {
            s.indices.push_back(unsigned(s.vertices.size()));
            s.vertices.push_back({float(p.x), float(p.y), float(p.z), float(n.x), float(n.y), float(n.z), float(tone)});
        }
    }
    static void quad(Shape& s, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& out, double tone) {
        face(s, a, b, c, out, tone);
        face(s, a, c, d, out, tone);
    }
    // While this is set, what follows leaves out small pieces and makes round ones with fewer sides. See farSights.
    static bool& plain() { thread_local bool is = false; return is; }
    // A bar from a to b with `sides` flat sides, thinning from r0 to r1.
    static void bar(Shape& s, const Vec3& a, const Vec3& b, double r0, double r1, double tone, int sides = 4) {
        const double thick = std::max(r0, r1);
        const bool thin = plain() && thick < 0.15;
        if (plain()) {
            if (thick < 0.02 || (thick < 0.25 && length(b - a) < 0.35)) return;
            sides = std::min(sides, thin ? 3 : thick < 1 ? 5 : 8);
        }
        const Vec3 along = (b - a) * (1 / length(b - a));
        Vec3 u = cross(along, std::fabs(along.z) > 0.8 ? Vec3{1, 0, 0} : Vec3{0, 0, 1});
        u = u * (1 / length(u));
        const Vec3 v = cross(along, u);
        const auto rim = [&](const Vec3& at, double r, int i) { const double t = (i + 0.5) * 2 * pi / sides; return at + u * (r * std::cos(t)) + v * (r * std::sin(t)); };
        for (int i = 0; i < sides; ++i) {
            const Vec3 p = rim(a, r0, i), q = rim(a, r0, i + 1), P = rim(b, r1, i), Q = rim(b, r1, i + 1);
            quad(s, p, q, Q, P, p + q - a * 2, tone);
            if (!thin) face(s, b, P, Q, along, tone);
        }
    }

    // A weathered block: a lump cut by planes whose edges have worn round, with snow lying on top as a
    // skin of its own, so that its edge is a clean line. half: its size from the middle outward.
    struct Cut { Vec3 n; double off; };  // off is how far out it cuts, 1 being the full size
    static void stone(Shape& s, const Vec3& middle, const Vec3& half, const std::vector<Cut>& cuts, int seed, int around, int rings, double snow) {
        constexpr double worn = 34;  // higher leaves the edges sharper
        const auto unit = [](const Vec3& v) { return v * (1 / std::max(1e-9, length(v))); };
        const auto rough = [&](const Vec3& p) {  // a few slow waves, never the same on two stones
            return std::sin(p.x * 3.1 + seed) * std::sin(p.y * 3.7 + seed * 1.7) + 0.6 * std::sin(p.z * 6.3 + p.x * 2.2 + seed * 0.6) + 0.35 * std::sin(p.x * 8.9 - p.y * 7.7 + seed) * std::sin(p.z * 9.7);
        };
        const auto at = [&](double up, double turn) {
            const Vec3 d{std::sin(up) * std::cos(turn), std::sin(up) * std::sin(turn), std::cos(up)};
            double sum = std::pow(1 / 1.35, worn);
            for (const Cut& c : cuts) sum += std::pow(std::max(0.0, dot(d, c.n)) / c.off, worn);
            const Vec3 p = d * std::pow(sum, -1.0 / worn);
            const Vec3 q = p * (1 + 0.045 * rough(p));
            return middle + Vec3{q.x * half.x, q.y * half.y, q.z * half.z};
        };
        std::vector<Vec3> skin, out;
        for (int i = 0; i <= rings; ++i) for (int j = 0; j < around; ++j) {
            const double up = pi * i / rings, turn = 2 * pi * (j + 0.5 * (i % 2)) / around, e = 0.05;
            const Vec3 p = at(up, turn), a = at(std::min(pi, up + e), turn) - at(std::max(0.0, up - e), turn), c = at(std::max(0.02, std::min(pi - 0.02, up)), turn + e) - at(std::max(0.02, std::min(pi - 0.02, up)), turn - e);
            skin.push_back(p);
            out.push_back(i == 0 ? Vec3{0, 0, 1} : i == rings ? Vec3{0, 0, -1} : unit(cross(a, c)));
        }
        const auto sheet = [&](const std::vector<Vec3>& points, const std::vector<Vec3>& normals, int last, const auto& tone) {
            const unsigned first = unsigned(s.vertices.size());
            for (size_t k = 0; k < size_t((last + 1) * around); ++k) s.vertices.push_back({float(points[k].x), float(points[k].y), float(points[k].z), float(normals[k].x), float(normals[k].y), float(normals[k].z), float(tone(k))});
            const auto put = [&](unsigned a, unsigned b, unsigned c) {
                const Vec3 n = cross(points[b] - points[c], points[a] - points[c]);
                if (length(n) < 1e-9) return;
                if (dot(n, normals[a] + normals[b] + normals[c]) < 0) std::swap(b, c);
                for (unsigned k : {a, b, c}) s.indices.push_back(first + k);
            };
            for (int i = 0; i < last; ++i) for (int j = 0; j < around; ++j) {
                const int k = (j + 1) % around;
                const unsigned a = unsigned(i * around + j), b = unsigned(i * around + k), c = unsigned((i + 1) * around + j), d = unsigned((i + 1) * around + k);
                if (i % 2) { put(a, b, d); put(a, d, c); } else { put(a, b, c); put(b, d, c); }
            }
        };
        sheet(skin, out, rings, [&](size_t k) {  // darker low down and in the hollows, with pale streaks where frost clings
            const double high = (skin[k].z - middle.z) / half.z, r = rough((skin[k] - middle) * 1.7);
            size_t side = 0;  // each broken face has a grey of its own
            for (size_t c = 1; c < cuts.size(); ++c) if (dot(out[k], cuts[c].n) > dot(out[k], cuts[side].n)) side = c;
            return std::max(0.05, std::min(0.55, 0.12 + 0.30 * chance(int(side), seed + 70) + 0.06 * high + 0.09 * r));
        });
        std::vector<Vec3> white = skin, soft = out;
        const int last = rings * 2 / 3;
        for (int i = 0; i <= last; ++i) for (int j = 0; j < around; ++j) {
            const size_t k = size_t(i * around + j);
            const double lies = (out[k].z - 0.50 + 0.10 * rough(skin[k] * 1.3)) / 0.35;  // it slides off anything steep
            white[k] = skin[k] + (lies > 0 ? Vec3{0, 0, 1} : out[k]) * (snow * std::max(-0.5, std::min(1.0, lies)));
            soft[k] = unit(out[k] + Vec3{0, 0, 0.8});
        }
        sheet(white, soft, last, [](size_t) { return 0.84; });
    }
    // About 2 m across at scale 1, and rooted 0.45 m into the ground.
    // plain: how many times fewer corners it has round and up, for those that lie well beside a run.
    static Shape rock(int kind, int plain = 1) {
        Shape s;
        const auto cuts = [&](int seed, int sides, double lean, double tight, double top) {
            std::vector<Cut> all;
            for (int i = 0; i < sides; ++i) {
                const double a = 2 * pi * (i + 0.7 * (chance(i, seed) - 0.5)) / sides, up = lean * (0.3 + 1.1 * chance(i, seed + 1));
                all.push_back({{std::cos(a) * std::cos(up), std::sin(a) * std::cos(up), std::sin(up)}, tight + 0.22 * chance(i, seed + 2)});
            }
            for (int i = 0; i < 3; ++i) {  // the top, in a few slopes
                const double a = 2 * pi * (i / 3.0 + chance(i, seed + 3)), tip = 0.22 + 0.5 * chance(i, seed + 4) * (i > 0);
                all.push_back({{std::cos(a) * std::sin(tip), std::sin(a) * std::sin(tip), std::cos(tip)}, top + 0.10 * i});
            }
            return all;
        };
        if (kind == RockTall) {
            stone(s, {0, 0, 0.75}, {1.12, 0.86, 1.34}, cuts(3, 7, 0.16, 0.76, 0.86), 3, 28 / plain, 17 / plain, 0.17);
        } else if (kind == RockLow) {
            stone(s, {0, 0, 0.25}, {1.02, 0.94, 0.74}, cuts(17, 8, 0.45, 0.78, 0.84), 8, 28 / plain, 17 / plain, 0.17);
        } else {  // frost has split it, and one half has sunk a little
            std::vector<Cut> left = cuts(31, 7, 0.28, 0.78, 0.84), right = cuts(31, 7, 0.28, 0.78, 0.76);
            left.push_back({{0.995, 0.05, -0.08}, 0.55});
            right.push_back({{-0.99, -0.05, -0.13}, 0.52});
            stone(s, {-0.46, 0, 0.42}, {0.66, 0.74, 0.92}, left, 5, 20 / plain, 13 / plain, 0.15);
            stone(s, {0.50, 0.07, 0.35}, {0.68, 0.72, 0.88}, right, 12, 20 / plain, 13 / plain, 0.15);
        }
        return s;
    }

    // A ragged cone hanging from `top`: `tips` points reach out to `wide`, `high` below it, with notches between them.
    static void skirt(Shape& s, const Vec3& top, double wide, double high, int tips, double turn, double tone, double dark) {
        const unsigned first = unsigned(s.vertices.size());
        const auto put = [&](const Vec3& at, const Vec3& out, double t) {
            const Vec3 n = out * (1 / length(out));
            s.vertices.push_back({float(at.x), float(at.y), float(at.z), float(n.x), float(n.y), float(n.z), float(t)});
        };
        put(top, {0, 0, 1}, tone);
        for (int i = 0; i < 2 * tips; ++i) {
            const double a = turn + pi * i / tips, r = i % 2 ? 0.68 * wide : wide;
            const Vec3 out{std::cos(a), std::sin(a), 0};
            put(top + out * r + Vec3{0, 0, i % 2 ? -0.8 * high : -high}, out + Vec3{0, 0, 0.7}, i % 2 ? dark : tone);
        }
        for (int i = 0; i < 2 * tips; ++i) for (const unsigned k : {0u, unsigned(1 + (i + 1) % (2 * tips)), unsigned(1 + i)}) s.indices.push_back(first + k);
    }

    // The line runs along x. The cable passes at towerHeight.
    static Shape tower() {
        Shape s;
        const double h = towerHeight, w = cableApart / 2;
        bar(s, {0, 0, -9}, {0, 0, h - 0.2}, 0.30, 0.19, 0.10, 8);  // deep, for towers raised over a rise
        bar(s, {0, 0, -1}, {0, 0, 0.45}, 0.55, 0.50, 0.30, 8);                       // footing
        bar(s, {0, -w - 0.3, h + 0.12}, {0, w + 0.3, h + 0.12}, 0.13, 0.13, 0.08);
        bar(s, {0, -w * 0.6, h + 0.1}, {0, 0, h - 1.1}, 0.06, 0.08, 0.10);
        bar(s, {0, w * 0.6, h + 0.1}, {0, 0, h - 1.1}, 0.06, 0.08, 0.10);
        for (double side : {-w, w}) {
            bar(s, {-1.1, side, h - 0.06}, {1.1, side, h - 0.06}, 0.06, 0.06, 0.08);
            for (double x : {-0.9, -0.3, 0.3, 0.9}) bar(s, {x, side - 0.05, h - 0.18}, {x, side + 0.05, h - 0.18}, 0.17, 0.17, 0.04, 6);  // sheaves
        }
        for (double z = 1.5; z < h - 1; z += 0.6) bar(s, {-0.34, -0.17, z}, {-0.34, 0.17, z}, 0.022, 0.022, 0.12, 3);  // ladder
        quad(s, {-0.22, -0.3, 2.6}, {-0.22, 0.3, 2.6}, {-0.22, 0.3, 3.3}, {-0.22, -0.3, 3.3}, {-1, 0, 0}, 0.75);     // number plate, seen from uphill
        return s;
    }

    // Hangs from the cable at its origin and faces along x.
    static Shape chair() {
        Shape s;
        bar(s, {0, 0, 0.08}, {-0.12, 0, -1.7}, 0.045, 0.045, 0.06);
        const double w = 0.95;
        for (double y : {-w, w}) {
            bar(s, {-0.12, 0, -1.7}, {-0.18, y, -1.95}, 0.04, 0.04, 0.06);
            bar(s, {-0.18, y, -1.95}, {-0.12, y, -3.0}, 0.035, 0.035, 0.06);
            bar(s, {-0.12, y, -3.0}, {0.42, y, -2.95}, 0.035, 0.035, 0.06);
        }
        const auto slab = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 d, double tone) { const Vec3 n = cross(b - a, c - a); quad(s, a, b, c, d, n, tone); quad(s, a, b, c, d, n * -1, tone); };
        slab({-0.12, -w, -3.0}, {-0.12, w, -3.0}, {0.42, w, -2.95}, {0.42, -w, -2.95}, 0.08);
        for (double z : {-2.95, -2.74, -2.53}) {  // slats, so that whoever sits there shows from behind
            const double x = -0.13 - 0.07 * (z + 2.95) / 0.6;
            slab({x, -w, z}, {x, w, z}, {x - 0.014, w, z + 0.12}, {x - 0.014, -w, z + 0.12}, 0.12);
        }
        return s;
    }

    // Where the cable turns: a big level wheel on a post, with the hut of whoever runs it. Its foot is the snow under the
    // wheel's middle, and the lift goes off along x.
    static Shape station() {
        Shape s;
        const double r = cableApart / 2, z = Lift::low + 0.02;
        bar(s, {0, 0, -1.5}, {0, 0, z + 0.55}, 0.34, 0.26, 0.10, 8);
        bar(s, {0, 0, z - 0.14}, {0, 0, z + 0.14}, 0.42, 0.42, 0.06, 10);
        const int n = 20;
        for (int i = 0; i < n; ++i) {
            const double a = 2 * pi * i / n, b = 2 * pi * (i + 1) / n;
            const Vec3 p{r * std::cos(a), r * std::sin(a), z}, q{r * std::cos(b), r * std::sin(b), z};
            bar(s, p, q, 0.09, 0.09, 0.05, 4);
            if (i % 4 == 0) bar(s, {0, 0, z}, p, 0.055, 0.055, 0.09, 4);
        }
        // A roof over the wheel, open below, with snow on it.
        const auto roof = [&](double x0, double x1, double w, double low, double ridge) {
            for (double side : {-1.0, 1.0}) {
                quad(s, {x0, 0, ridge}, {x1, 0, ridge}, {x1, side * w, low}, {x0, side * w, low}, {0, side * 0.35, 1}, 0.78);
                quad(s, {x0, 0, ridge - 0.12}, {x1, 0, ridge - 0.12}, {x1, side * w, low - 0.12}, {x0, side * w, low - 0.12}, {0, -side * 0.35, -1}, 0.10);
                bar(s, {x0, side * w, low - 0.08}, {x1, side * w, low - 0.08}, 0.07, 0.07, 0.07, 4);
                for (double x : {x0, x1}) bar(s, {x, 0, ridge - 0.08}, {x, side * w, low - 0.08}, 0.06, 0.06, 0.07, 4);
            }
        };
        roof(-2.9, 2.2, 3.4, z + 0.75, z + 1.75);
        bar(s, {0, -3.3, z + 0.62}, {0, 3.3, z + 0.62}, 0.09, 0.09, 0.07, 4);
        // The hut, beyond the wheel.
        const double hx = -7.2, hw = 1.3;
        box(s, {hx - hw, -hw, -1.2}, {hx + hw, hw, 2.2}, 0.24, 0.8);
        for (double side : {-1.0, 1.0}) quad(s, {hx - hw - 0.25, 0, 2.95}, {hx + hw + 0.25, 0, 2.95}, {hx + hw + 0.25, side * (hw + 0.3), 2.15}, {hx - hw - 0.25, side * (hw + 0.3), 2.15}, {0, side * 0.5, 1}, 0.8);
        for (double x : {hx - hw, hx + hw}) face(s, {x, -hw, 2.2}, {x, hw, 2.2}, {x, 0, 2.9}, {x - hx, 0, 0}, 0.24);
        quad(s, {hx + hw + 0.02, -0.85, 1.0}, {hx + hw + 0.02, 0.85, 1.0}, {hx + hw + 0.02, 0.85, 1.85}, {hx + hw + 0.02, -0.85, 1.85}, {1, 0, 0}, 0.62);  // a lit window that looks at the chairs
        bar(s, {hx + hw + 0.04, 0, 1.0}, {hx + hw + 0.04, 0, 1.85}, 0.03, 0.03, 0.08, 4);
        return s;
    }

    // The way in: two posts and a board over them, with a chair painted on it. Seen from behind, x is the way in.
    static Shape entrance() {
        Shape s;
        const double w = 3.1, h = 5.2;  // the camera follows through under the board
        for (double y : {-w, w}) {
            bar(s, {0, y, -1}, {0, y, h}, 0.11, 0.09, 0.07, 6);
            for (double z : {0.9, 1.5}) bar(s, {0, y, z}, {0, y, z + 0.28}, 0.125, 0.125, 0.72, 6);  // bands
        }
        bar(s, {0, -w - 0.2, h - 0.05}, {0, w + 0.2, h - 0.05}, 0.09, 0.09, 0.07, 6);
        for (double y : {-0.75, 0.75}) bar(s, {0, y, h - 0.05}, {0, y, h - 0.25}, 0.025, 0.025, 0.06, 4);
        for (double side : {-1.0, 1.0}) {
            const double x = side * 0.04, z0 = h - 1.55, z1 = h - 0.25, m = 1.05;
            quad(s, {x, -m, z0}, {x, m, z0}, {x, m, z1}, {x, -m, z1}, {side, 0, 0}, 0.76);
            const auto line = [&](double y0, double za, double y1, double zb) { bar(s, {x * 1.4, y0 * side, z0 + za}, {x * 1.4, y1 * side, z0 + zb}, 0.045, 0.045, 0.04, 4); };
            line(-0.75, 1.02, 0.75, 1.16);                                             // a cable that climbs
            line(0, 1.09, 0.10, 0.72); line(0.10, 0.72, 0.26, 0.62); line(0.26, 0.62, 0.22, 0.28);  // and a chair, from the side
            line(0.22, 0.28, -0.24, 0.30); line(-0.24, 0.30, -0.30, 0.08);
        }
        return s;
    }

    // 2.4 m of rope between two thin poles, along x.
    static Shape rope() {
        Shape s;
        bar(s, {-1.2, 0, -0.6}, {-1.2, 0, 1.1}, 0.035, 0.03, 0.06, 4);
        for (double z : {0.55, 1.0}) {
            const Vec3 a{-1.2, 0, z}, m{0, 0, z - 0.09}, b{1.2, 0, z};
            bar(s, a, m, 0.02, 0.02, 0.08, 3); bar(s, m, b, 0.02, 0.02, 0.08, 3);
        }
        return s;
    }

    // 2.4 m of slatted snow fence along x, a little beaten up.
    static Shape fence() {
        Shape s;
        const double half = 1.2;
        bar(s, {-half, 0, -0.5}, {-half + 0.04, 0.02, 1.45}, 0.045, 0.04, 0.06);
        for (double z : {0.35, 1.0}) bar(s, {-half, 0.03, z}, {half, 0.03, z + 0.02}, 0.022, 0.022, 0.10, 3);
        for (int i = 0; i < 9; ++i) {
            const double x = -half + 0.22 + i * 0.245, lean = 0.10 * (chance(i, 71) - 0.5);
            if (i == 6) continue;  // one is missing
            const double z0 = 0.08 + 0.10 * chance(i, 72), z1 = 1.12 + 0.22 * chance(i, 73), w = 0.045;
            const Vec3 a{x - w, 0, z0}, b{x + w, 0, z0}, c{x + w + lean, 0, z1}, d{x - w + lean, 0, z1};
            const double tone = 0.07 + 0.12 * chance(i, 74);
            quad(s, a, b, c, d, {0, 1, 0}, tone);
            quad(s, a, b, c, d, {0, -1, 0}, tone);
        }
        return s;
    }

    static Shape marker() {
        Shape s;
        bar(s, {0, 0, -0.4}, {0, 0, 1.55}, 0.032, 0.028, 0.10, 5);
        bar(s, {0, 0, 1.55}, {0, 0, 1.95}, 0.055, 0.05, 0.03, 5);
        return s;
    }

    static Shape shrub(int stems, double tall, int seed) {
        Shape s;
        for (int i = 0; i < stems; ++i) {
            const double a = i * 2.4 + chance(i, seed), spread = 0.25 + 0.5 * chance(i, seed + 80), h = tall * (0.6 + 0.6 * chance(i, seed + 81));
            const Vec3 root{0.12 * std::cos(a), 0.12 * std::sin(a), -0.15}, tip{h * spread * std::cos(a), h * spread * std::sin(a), h};
            bar(s, root, tip, 0.016, 0.006, 0.06, 3);
            if (seed == 1) {
                const Vec3 fork = root + (tip - root) * 0.55;
                bar(s, fork, fork + Vec3{0.3 * h * std::cos(a + 1.1), 0.3 * h * std::sin(a + 1.1), 0.33 * h}, 0.010, 0.005, 0.06, 3);
            }
        }
        return s;
    }

    // ---------- things at the mountain's places ----------
    static_assert(int(BlankSign) - int(OldChair) == int(Thing::BlankSign) - int(Thing::OldChair));
    static Kind kindOf(Thing::Kind k) {
        if (k >= Thing::OldChair) return Kind(OldChair + (k - Thing::OldChair));
        return k == Thing::Tower ? Tower : Kind(RockLow + (k - Thing::RockLow));
    }
    // A box between two corners, each side a little different so that its edges read.
    static void box(Shape& s, const Vec3& a, const Vec3& b, double tone, double top) {
        if (plain()) {
            double size[] = {std::fabs(b.x - a.x), std::fabs(b.y - a.y), std::fabs(b.z - a.z)};
            std::sort(size, size + 3);
            if (size[2] < 0.5 || (size[1] < 0.31 && size[2] < 4)) return;
        }
        const auto at = [&](int i) { return Vec3{i & 1 ? b.x : a.x, i & 2 ? b.y : a.y, i & 4 ? b.z : a.z}; };
        quad(s, at(4), at(5), at(7), at(6), {0, 0, 1}, top);
        quad(s, at(0), at(2), at(6), at(4), {-1, 0, 0}, tone);
        quad(s, at(1), at(3), at(7), at(5), {1, 0, 0}, tone);
        quad(s, at(0), at(1), at(5), at(4), {0, -1, 0}, tone * 0.8);
        quad(s, at(2), at(3), at(7), at(6), {0, 1, 0}, tone * 0.8);
    }
    // A lump with n sides, r wide and squashed to `tall`.
    static void ball(Shape& s, const Vec3& at, double r, double tall, double tone, int n = 8) {
        if (plain()) {
            if (std::max(r, tall) < 0.25) return;
            n = std::min(n, 5);
        }
        const int rows = plain() ? 3 : 5;
        const auto p = [&](int i, int j) { const double a = i * pi / rows, t = j * 2 * pi / n; return at + Vec3{r * std::sin(a) * std::cos(t), r * std::sin(a) * std::sin(t), tall * std::cos(a)}; };
        for (int i = 0; i < rows; ++i) for (int j = 0; j < n; ++j) quad(s, p(i, j), p(i, j + 1), p(i + 1, j + 1), p(i + 1, j), p(i, j) + p(i + 1, j + 1) - at * 2, tone);
    }
    // The snow lying on something flat, thicker in the middle.
    static void cap(Shape& s, double x0, double x1, double y0, double y1, double z0, double z1, double thick) {
        const int nx = 6, ny = 6;
        const auto p = [&](int i, int j) {
            const double u = double(i) / nx, v = double(j) / ny, edge = std::min(1.0, 5 * std::min(std::min(u, 1 - u), std::min(v, 1 - v)));
            return Vec3{x0 + (x1 - x0) * u, y0 + (y1 - y0) * v, z0 + (z1 - z0) * u - (1 - edge) * thick * 0.55};
        };
        for (int i = 0; i < nx; ++i) for (int j = 0; j < ny; ++j) quad(s, p(i, j), p(i, j + 1), p(i + 1, j + 1), p(i + 1, j), {0, 0, 1}, 0.8);
        for (int i = 0; i < nx; ++i) for (int j : {0, ny}) quad(s, p(i, j), p(i + 1, j), p(i + 1, j) - Vec3{0, 0, thick * 0.45}, p(i, j) - Vec3{0, 0, thick * 0.45}, {0, j ? 1.0 : -1.0, 0}, 0.66);
        for (int j = 0; j < ny; ++j) for (int i : {0, nx}) quad(s, p(i, j), p(i, j + 1), p(i, j + 1) - Vec3{0, 0, thick * 0.45}, p(i, j) - Vec3{0, 0, thick * 0.45}, {i ? 1.0 : -1.0, 0, 0}, 0.66);
    }

    void placeShapes() {
        // The hut fits the Solid in MountainPlaces.h: 5.5 by 5.8 m, its roof 2.3 m up in the middle.
        Shape& hut = shapes[Hut];
        for (int i = 0; i < 9; ++i) {  // logs, with their ends crossing at the corners
            const double z = 0.08 + i * 0.235, tone = 0.10 + 0.07 * chance(i, 11);
            for (double y : {-2.4, 2.4}) bar(hut, {-2.6, y, z + 0.1}, {2.55, y, z + 0.1}, 0.13, 0.13, tone, 6);
            for (double x : {-2.3, 2.3}) {
                if (x > 0 && z > 0.05 && z < 1.75) {  // around the door
                    bar(hut, {x, -2.65, z}, {x, 0.35, z}, 0.13, 0.13, tone, 6);
                    bar(hut, {x, 1.25, z}, {x, 2.65, z}, 0.13, 0.13, tone, 6);
                } else {
                    bar(hut, {x, -2.65, z}, {x, 2.65, z}, 0.13, 0.13, tone, 6);
                }
            }
        }
        box(hut, {2.2, 0.38, 0}, {2.28, 1.22, 1.75}, 0.05, 0.05);  // the door, and somebody is in: its window is lit
        box(hut, {2.38, -1.7, 0.85}, {2.46, -0.75, 1.5}, 0.06, 0.7);
        quad(hut, {2.47, -1.62, 0.92}, {2.47, -0.83, 0.92}, {2.47, -0.83, 1.43}, {2.47, -1.62, 1.43}, {1, 0, 0}, 1.0);
        bar(hut, {2.49, -1.22, 0.9}, {2.49, -1.22, 1.45}, 0.02, 0.02, 0.05, 4);
        bar(hut, {2.49, -1.64, 1.17}, {2.49, -0.81, 1.17}, 0.02, 0.02, 0.05, 4);
        box(hut, {-2.7, -2.85, 1.96}, {2.75, 2.85, 2.04}, 0.07, 0.4);
        cap(hut, -2.75, 2.75, -2.9, 2.9, 2.3 + 0.045 * 2.75, 2.3 - 0.045 * 2.75, 0.34);
        box(hut, {-0.86, 1.74, 1.9}, {-0.34, 2.26, 3.2}, 0.16, 0.1);
        cap(hut, -0.92, -0.28, 1.68, 2.32, 3.32, 3.32, 0.14);
        for (int i = 0; i < 7; ++i) for (int k = 0; k < 3 - i % 2; ++k)  // firewood under the eaves
            bar(hut, {-0.9 + i * 0.27, 2.56, 0.14 + k * 0.25 + (i % 2) * 0.12}, {-0.9 + i * 0.27, 2.86, 0.14 + k * 0.25 + (i % 2) * 0.12}, 0.12, 0.12, 0.16 + 0.2 * chance(i, k + 30), 6);
        for (double y : {1.55, 1.72}) bar(hut, {2.72, y, -0.1}, {2.47, y + 0.05, 1.62}, 0.04, 0.03, 0.08, 4);  // skis by the door
        for (int i = 0; i < 6; ++i) bar(hut, {2.72, -2.4 + i * 0.93, 1.98}, {2.72, -2.4 + i * 0.93, 1.98 - 0.14 - 0.3 * chance(i, 5)}, 0.025, 0.004, 0.9, 4);  // icicles

        // 14 m, its top hewn flat, as in the Solid.
        Shape& log = shapes[Log];
        bar(log, {-7.05, 0, -0.42}, {7, 0, -0.38}, 0.42, 0.40, 0.10, 9);
        quad(log, {-7, -0.3, 0.0}, {7, -0.3, 0.0}, {7, 0.3, 0.0}, {-7, 0.3, 0.0}, {0, 0, 1}, 0.62);
        quad(log, {7.02, -0.28, -0.62}, {7.02, 0.28, -0.62}, {7.02, 0.24, -0.1}, {7.02, -0.24, -0.1}, {1, 0, 0}, 0.45);
        for (int i = 0; i < 4; ++i) bar(log, {-4.0 + i * 2.7, i % 2 ? 0.3 : -0.3, -0.4}, {-3.7 + i * 2.7, i % 2 ? 1.0 : -0.95, -0.25 + 0.2 * chance(i, 3)}, 0.07, 0.02, 0.08, 4);

        Shape& bench = shapes[Bench];
        for (double y : {-0.7, 0.7}) bar(bench, {0, y, -0.4}, {0, y, 0.42}, 0.10, 0.10, 0.09, 6);
        box(bench, {-0.2, -0.95, 0.40}, {0.2, 0.95, 0.47}, 0.10, 0.2);
        cap(bench, -0.2, 0.2, -0.95, 0.35, 0.56, 0.56, 0.10);  // somebody brushed one end clear
        bar(bench, {0.02, 0.62, 0.47}, {0.02, 0.62, 0.62}, 0.045, 0.04, 0.25, 7);  // and left a cup

        Shape& cairn = shapes[Cairn];
        for (int i = 0; i < 6; ++i) ball(cairn, {0.05 * chance(i, 1), 0.06 * chance(i, 2) - 0.03, 0.05 + i * 0.22}, 0.44 - i * 0.055, 0.15, 0.12 + 0.12 * chance(i, 6), 7);
        ball(cairn, {0.02, 0, 1.36}, 0.15, 0.06, 0.8, 7);

        // Its colour is the mark the ink pass leaves for the scarf's red only, so this one is just dark, with a pale cuff.
        Shape& mitten = shapes[Mitten];
        bar(mitten, {0, 0, -0.3}, {0.03, 0.02, 0.95}, 0.03, 0.022, 0.12, 5);
        bar(mitten, {0.03, 0.02, 0.88}, {0.03, 0.02, 0.98}, 0.075, 0.075, 0.75, 7);
        bar(mitten, {0.03, 0.02, 0.98}, {0.05, 0.02, 1.13}, 0.075, 0.085, 0.10, 7);
        ball(mitten, {0.055, 0.02, 1.15}, 0.085, 0.09, 0.10, 7);
        bar(mitten, {0.04, 0.08, 1.02}, {0.05, 0.15, 1.12}, 0.032, 0.026, 0.10, 5);

        // Curled up, nose under tail.
        Shape& fox = shapes[Fox];
        for (int i = 0; i < 12; ++i) {
            const double a = i * 0.40, r = 0.20 + 0.012 * i, fat = i < 7 ? 0.13 : 0.13 - 0.012 * (i - 7);
            ball(fox, {r * std::cos(a), r * std::sin(a), 0.09}, fat, 0.12, i > 10 ? 0.8 : 0.24, 7);
        }
        ball(fox, {0.13, -0.17, 0.12}, 0.10, 0.09, 0.26, 7);
        bar(fox, {0.10, -0.12, 0.13}, {0.0, 0.02, 0.10}, 0.06, 0.025, 0.4, 5);
        for (double y : {-0.13, -0.24}) bar(fox, {0.17, y, 0.17}, {0.19, y - 0.01, 0.29}, 0.04, 0.004, 0.06, 4);

        Shape& door = shapes[Door];
        for (double y : {-0.95, 0.95}) bar(door, {0, y, -0.5}, {0, y, 2.25}, 0.09, 0.08, 0.09, 4);
        bar(door, {0, -1.1, 2.25}, {0, 1.1, 2.27}, 0.09, 0.09, 0.09, 4);
        cap(door, -0.12, 0.12, -1.1, 1.1, 2.44, 2.44, 0.12);
        box(door, {0.05, 0.84, 0.0}, {1.62, 0.90, 2.1}, 0.2, 0.7);  // swung open downhill
        for (double z : {0.25, 1.2}) for (double y : {0.83, 0.91}) quad(door, {0.3, y, z}, {1.4, y, z}, {1.4, y, z + 0.7}, {0.3, y, z + 0.7}, {0, y > 0.87 ? 1.0 : -1.0, 0}, 0.34);
        ball(door, {1.5, 0.80, 1.05}, 0.045, 0.045, 0.75, 6);
        cap(door, -0.45, 0.45, -0.6, 0.6, 0.05, 0.05, 0.06);  // the mat, snowed over

        // Faces along x.
        Shape& man = shapes[Snowman];
        ball(man, {0, 0, 0.32}, 0.48, 0.42, 0.78, 10);
        ball(man, {0, 0, 0.92}, 0.33, 0.31, 0.79, 10);
        ball(man, {0.01, 0, 1.36}, 0.22, 0.21, 0.8, 9);
        for (double y : {-0.08, 0.08}) ball(man, {0.19, y, 1.42}, 0.028, 0.028, 0.02, 6);
        bar(man, {0.2, 0, 1.36}, {0.42, 0.01, 1.33}, 0.03, 0.004, 0.2, 5);
        for (double z : {0.85, 1.0}) ball(man, {0.31, 0, z}, 0.03, 0.03, 0.03, 6);
        for (double y : {-1.0, 1.0}) {
            bar(man, {0, 0.28 * y, 1.0}, {0.12, 0.8 * y, 1.18}, 0.018, 0.010, 0.06, 4);
            bar(man, {0.08, 0.63 * y, 1.12}, {0.02, 0.78 * y, 1.3}, 0.010, 0.005, 0.06, 3);
        }

        Shape& skis = shapes[Skis];
        for (double y : {-1.0, 1.0}) {
            bar(skis, {0.03 * y, -0.34 * y, -0.3}, {-0.03 * y, 0.36 * y, 1.62}, 0.05, 0.045, y > 0 ? 0.08 : 0.3, 4);
            bar(skis, {-0.03 * y, 0.36 * y, 1.62}, {0.08, 0.42 * y, 1.78}, 0.045, 0.02, y > 0 ? 0.08 : 0.3, 4);
            bar(skis, {0.35, 0.5 * y, -0.2}, {0.3, 0.56 * y, 1.15}, 0.014, 0.014, 0.06, 4);
        }

        Shape& goal = shapes[Goal];
        for (double y : {-0.9, 0.9}) bar(goal, {0, y, -0.1}, {0, y, 0.95}, 0.035, 0.035, 0.05, 5);
        bar(goal, {0, -0.9, 0.95}, {0, 0.9, 0.95}, 0.035, 0.035, 0.05, 5);
        for (int i = 0; i <= 8; ++i) bar(goal, {0, -0.9 + i * 0.225, 0.95}, {-0.6, -0.9 + i * 0.225, 0}, 0.008, 0.008, 0.25, 3);
        for (int i = 1; i <= 3; ++i) bar(goal, {-0.15 * i, -0.9, 0.95 - 0.237 * i}, {-0.15 * i, 0.9, 0.95 - 0.237 * i}, 0.008, 0.008, 0.25, 3);
        bar(goal, {2.4, 0.8, 0.02}, {3.7, 0.1, 0.03}, 0.022, 0.022, 0.12, 4);  // a stick and a puck, left where the game stopped
        bar(goal, {3.7, 0.1, 0.03}, {3.95, 0.16, 0.03}, 0.03, 0.03, 0.08, 4);
        bar(goal, {4.3, 0.35, 0}, {4.3, 0.35, 0.035}, 0.05, 0.05, 0.02, 8);
        placeFarShapes();
    }
    // What stands or flies beside the runs, see Sight. Looking along x, with its foot at 0.
    static void sightShapes(Shape* all) {
        const auto of = [all](Sight::Kind k) -> Shape& { return all[k]; };
        const auto turn = [](double r, double t, double z) { return Vec3{r * std::cos(t), r * std::sin(t), z}; };

        // A hot-air balloon, in broad stripes.
        Shape& balloon = of(Sight::Balloon);
        const double rings[][2] = {{1.0, 3.6}, {3.2, 6.0}, {6.0, 9.6}, {7.8, 14.0}, {7.6, 17.6}, {5.6, 20.8}, {2.6, 22.6}, {0.01, 23.1}};
        for (int i = 0; i < 7; ++i) for (int k = 0; k < 16; ++k) {
            const double a = k * pi / 8, b = a + pi / 8, r = rings[i][0], z = rings[i][1], R = rings[i + 1][0], Z = rings[i + 1][1];
            quad(balloon, turn(r, a, z), turn(r, b, z), turn(R, b, Z), turn(R, a, Z), turn(1, (a + b) / 2, i < 2 ? -0.5 : i > 4 ? 0.8 : 0), k % 4 < 2 ? 0.10 : i == 3 ? 0.18 : 0.62);
        }
        box(balloon, {-0.7, -0.7, 0}, {0.7, 0.7, 1.2}, 0.14, 0.2);
        for (double x : {-0.65, 0.65}) for (double y : {-0.65, 0.65}) bar(balloon, {x, y, 1.2}, {1.4 * x, 1.4 * y, 3.7}, 0.03, 0.03, 0.05, 3);

        // Somebody under a paraglider.
        Shape& glider = of(Sight::Glider);
        for (int i = 0; i < 10; ++i) {
            const auto at = [&](int k, double x) { const double t = (k - 5) * 0.21; return Vec3{x * std::cos(0.8 * t), 6.6 * std::sin(t), 7.4 * std::cos(t)}; };
            slab(glider, at(i, 1.2), at(i + 1, 1.2), at(i + 1, -1.3), at(i, -1.3), i % 3 == 1 ? 0.5 : 0.10, i % 3 == 1 ? 0.34 : 0.06);
            if (i % 3 == 0) bar(glider, {0, i < 5 ? -0.2 : 0.2, 0.6}, at(i, 0.3), 0.02, 0.02, 0.1, 3);
        }
        bar(glider, {-0.3, 0, -0.2}, {-0.1, 0, 0.6}, 0.24, 0.2, 0.05, 6);
        ball(glider, {-0.05, 0, 0.85}, 0.16, 0.18, 0.12, 6);
        bar(glider, {-0.3, 0, -0.2}, {0.7, 0, -0.35}, 0.16, 0.09, 0.05, 5);

        // A step of rock with a waterfall frozen onto its front, which looks along y.
        Shape& fall = of(Sight::Icefall);
        const auto front = [](int i, int k) { return Vec3{-7.0 + 2.0 * i, 1.6 - 0.35 * k + 0.9 * chance(i, k + 2000), k == 0 ? -1.2 : (0.3 + 1.0 * k) * (1.25 - 0.012 * (i - 3.5) * (i - 3.5) * (i < 4 ? 1.6 : 2.6)) + 0.5 * chance(i, k + 2020)}; };
        for (int i = 0; i < 7; ++i) {
            for (int k = 0; k < 5; ++k) quad(fall, front(i, k), front(i + 1, k), front(i + 1, k + 1), front(i, k + 1), {0, 1, 0.2}, 0.05 + 0.16 * chance(i, k + 2040));
            const Vec3 a = front(i, 5), b = front(i + 1, 5), back{0, -4.5, -0.9};
            quad(fall, a, b, b + back, a + back, {0, 0, 1}, 0.78);
            quad(fall, a + back, b + back, Vec3{b.x, -5.5, -1.5}, Vec3{a.x, -5.5, -1.5}, {0, -1, 0.3}, 0.7);
        }
        for (double end : {0.0, 1.0}) { const int i = end > 0 ? 7 : 0; for (int k = 0; k < 5; ++k) { const Vec3 a = front(i, k), b = front(i, k + 1); quad(fall, a, b, {b.x, -4, b.z - 0.7}, {a.x, -5, -1.5}, {end > 0 ? 1.0 : -1.0, 0, 0.1}, 0.12); } }
        for (int i = 0; i < 17; ++i) {
            const double x = -3.6 + 0.42 * i, top = 5.9 + 0.5 * chance(i, 2060) - 0.05 * (x * x), y = 2.0 + 0.5 * chance(i, 2061), r = 0.20 + 0.20 * chance(i, 2062);
            const bool whole = chance(i, 2063) < 0.6;
            bar(fall, {x, y - 0.5, top}, {x + 0.1, y + (whole ? 0.5 : 0.1), whole ? -0.6 : top * (0.35 + 0.3 * chance(i, 2064))}, r, whole ? 1.5 * r : 0.03, 0.66 + 0.2 * chance(i, 2065), 5);
        }

        // A cabin of a gondola that was taken down, left on its side of the hill with the arm it hung by.
        Shape& cabin = of(Sight::Gondola);
        const auto hull = [](int k, double y, double grow) { const double p[][2] = {{-0.75, 0}, {0.75, 0}, {1.12, 0.75}, {0.98, 1.6}, {0.6, 2.05}, {-0.6, 2.05}, {-0.98, 1.6}, {-1.12, 0.75}}; return Vec3{p[k % 8][0] * grow, y, 1 + (p[k % 8][1] - 1) * grow}; };
        for (int k = 0; k < 8; ++k) {
            const Vec3 a = hull(k, -0.85, 1), b = hull(k + 1, -0.85, 1), c = hull(k + 1, 0.85, 1), d = hull(k, 0.85, 1), out = (a + c) * 0.5 - Vec3{0, 0, 1};
            const bool pane = k == 2 || k == 6;
            quad(cabin, a, b, c, d, out, pane ? 0.03 : k == 4 ? 0.8 : k == 1 || k == 7 ? 0.24 : 0.4);
            for (double s : {-1.0, 1.0}) face(cabin, {0, 0.86 * s, 1}, hull(k, 0.85 * s, 1), hull(k + 1, 0.85 * s, 1), {0, s, 0}, 0.28);
        }
        for (double s : {-1.0, 1.0}) quad(cabin, {-0.8, 0.88 * s, 0.95}, {0.8, 0.88 * s, 0.95}, {0.7, 0.88 * s, 1.65}, {-0.7, 0.88 * s, 1.65}, {0, s, 0}, 0.03);
        bar(cabin, {0, 0, 2.0}, {0, 0.1, 3.5}, 0.07, 0.06, 0.08, 5);
        bar(cabin, {0, 0.1, 3.5}, {0.75, 0.1, 3.75}, 0.09, 0.09, 0.08, 5);
        cap(cabin, -0.6, 0.6, -0.85, 0.85, 2.05, 2.05, 0.22);

        // The head of an old mine: a frame with a wheel over the shaft, a shed behind it, and rails that end in the snow with a cart on them.
        Shape& mine = of(Sight::Mine);
        for (double y : {-1.0, 1.0}) {
            bar(mine, {2.6, 2.2 * y, -1.5}, {0.5, 0.8 * y, 9.4}, 0.20, 0.16, 0.07, 4);
            bar(mine, {-2.6, 2.2 * y, -1.5}, {-0.5, 0.8 * y, 9.4}, 0.20, 0.16, 0.07, 4);
            for (double z : {2.4, 5.4}) { const double w = 2.35 - 0.19 * z, d = 2.05 - 0.13 * z; bar(mine, {w, d * y, z}, {-w, d * y, z}, 0.10, 0.10, 0.09, 4); }
            bar(mine, {2.1, 1.85 * y, 1.2}, {-1.3, 1.35 * y, 5.4}, 0.08, 0.08, 0.09, 4);
        }
        for (double x : {-1.0, 1.0}) for (double z : {2.4, 5.4, 9.3}) { const double w = 2.35 - 0.19 * z, d = 2.05 - 0.13 * z; bar(mine, {x * w, -d, z}, {x * w, d, z}, 0.10, 0.10, 0.09, 4); }
        for (int k = 0; k < 14; ++k) {
            const auto rim = [&](int i) { const double t = i * pi / 7; return Vec3{1.25 * std::cos(t), 0, 10.2 + 1.25 * std::sin(t)}; };
            bar(mine, rim(k), rim(k + 1), 0.10, 0.10, 0.04, 4);
            if (k % 2) bar(mine, {0, 0, 10.2}, rim(k), 0.05, 0.05, 0.04, 3);
        }
        bar(mine, {1.25, 0, 10.2}, {0.2, 0, 0}, 0.03, 0.03, 0.05, 3);
        box(mine, {-8.6, -2.3, -1.4}, {-3.6, 2.3, 2.6}, 0.12, 0.16);
        for (double y : {-1.0, 1.0}) { quad(mine, {-8.9, 2.7 * y, 2.4}, {-3.3, 2.7 * y, 2.4}, {-3.3, 0, 4.3}, {-8.9, 0, 4.3}, {0, y, 1}, 0.80); for (double x : {-8.6, -3.6}) face(mine, {x, -2.3, 2.6}, {x, 2.3, 2.6}, {x, 0, 4.2}, {x < -5 ? -1.0 : 1.0, 0, 0}, 0.14); }
        quad(mine, {-3.55, -0.9, -0.6}, {-3.55, 0.9, -0.6}, {-3.55, 0.9, 1.7}, {-3.55, -0.9, 1.7}, {1, 0, 0}, 0.02);
        for (double y : {-0.45, 0.45}) bar(mine, {-3.5, y, -0.05}, {7.0, y, -1.0}, 0.06, 0.06, 0.05, 4);
        box(mine, {3.6, -0.6, -0.25}, {5.3, 0.6, 0.75}, 0.08, 0.12);
        cap(mine, 3.6, 5.3, -0.6, 0.6, 0.75, 0.75, 0.3);

        // A railway trestle straight across the run, high enough to ride under, with a train that the snow has stopped.
        Shape& bridge = of(Sight::Trestle);
        const double deck = 9.0;
        for (double y : {-53.0, -41.0, -29.0, -17.0, 17.0, 29.0, 41.0, 53.0}) {
            for (double x : {-1.0, 1.0}) { bar(bridge, {2.1 * x, y, -9}, {1.0 * x, y, deck}, 0.22, 0.20, 0.07, 4); bar(bridge, {1.9 * x, y, 0.5}, {-1.25 * x, y, deck - 1.5}, 0.10, 0.10, 0.09, 4); }
            for (double z : {0.5, 4.3, deck - 0.6}) bar(bridge, {-1.75 + 0.06 * z, y, z}, {1.75 - 0.06 * z, y, z}, 0.12, 0.12, 0.08, 4);
        }
        for (double x : {-1.0, 1.0}) {
            bar(bridge, {x, -80, deck}, {x, 80, deck}, 0.28, 0.28, 0.06, 4);
            // The long span has a truss below its deck.
            for (int i = 0; i < 6; ++i) { const double a = -17 + 5.667 * i, b = a + 5.667; bar(bridge, {x, i % 2 ? a : b, deck - 1.7}, {x, i % 2 ? b : a, deck}, 0.12, 0.12, 0.08, 4); }
            bar(bridge, {x, -17, deck - 1.7}, {x, 17, deck - 1.7}, 0.16, 0.16, 0.06, 4);
            bar(bridge, {0.7 * x, -80, deck + 0.45}, {0.7 * x, 80, deck + 0.45}, 0.06, 0.06, 0.03, 4);
        }
        for (double y = -79; y < 80; y += 2.6) box(bridge, {-1.5, y - 0.14, deck + 0.25}, {1.5, y + 0.14, deck + 0.42}, 0.10, 0.75);
        const double rail = deck + 0.5;
        bar(bridge, {0, -13, rail + 1.7}, {0, -5.4, rail + 1.7}, 0.85, 0.85, 0.05, 10);  // the engine
        bar(bridge, {0, -12.0, rail + 2.4}, {0, -12.0, rail + 3.7}, 0.20, 0.30, 0.04, 8);
        ball(bridge, {0, -9.4, rail + 2.6}, 0.36, 0.4, 0.06, 8);
        box(bridge, {-1.15, -5.4, rail + 0.6}, {1.15, -2.8, rail + 3.3}, 0.06, 0.1);
        cap(bridge, -1.3, 1.3, -5.6, -2.6, rail + 3.3, rail + 3.3, 0.35);
        for (double x : {-1.0, 1.0}) {
            quad(bridge, {1.17 * x, -4.9, rail + 1.9}, {1.17 * x, -3.4, rail + 1.9}, {1.17 * x, -3.4, rail + 2.9}, {1.17 * x, -4.9, rail + 2.9}, {x, 0, 0}, 0.55);
            for (double y : {-12.2, -10.4, -8.6, -6.4, -3.6}) for (int k = 0; k < 8; ++k) { const double t = k * pi / 4, u = t + pi / 4, r = 0.55; face(bridge, {0.95 * x, y, rail + r}, {0.95 * x, y + r * std::cos(t), rail + r + r * std::sin(t)}, {0.95 * x, y + r * std::cos(u), rail + r + r * std::sin(u)}, {x, 0, 0}, 0.03); }
        }
        face(bridge, {-1.0, -13, rail + 0.9}, {1.0, -13, rail + 0.9}, {0, -14.3, rail + 0.1}, {0, -1, 0.5}, 0.04);
        for (double y : {-1.8, 6.4, 14.6}) {
            box(bridge, {-1.15, y, rail + 0.55}, {1.15, y + 7.2, rail + 2.9}, y > 10 ? 0.2 : 0.11, 0.2);
            cap(bridge, -1.25, 1.25, y - 0.1, y + 7.3, rail + 2.9, rail + 2.9, 0.4);
            for (double x : {-1.0, 1.0}) for (int k = 0; k < 4 && y < 10; ++k) quad(bridge, {1.17 * x, y + 0.7 + 1.6 * k, rail + 1.6}, {1.17 * x, y + 1.7 + 1.6 * k, rail + 1.6}, {1.17 * x, y + 1.7 + 1.6 * k, rail + 2.5}, {1.17 * x, y + 0.7 + 1.6 * k, rail + 2.5}, {x, 0, 0}, 0.55);
        }

        // An arch of rock to ride through.
        Shape& arch = of(Sight::Arch);
        const auto ring = [](int i, int k) {  // round the opening, then round the rock itself
            const double t = i * pi / 9, a = k * pi / 3 + 0.5, thick = (1.9 + 0.7 * std::fabs(std::cos(t))) * (0.85 + 0.35 * chance(i, k % 6 + 2100)), r = 7.0;
            const Vec3 mid{0.6 * std::sin(2 * t), r * std::cos(t), i == 0 || i == 9 ? -2.0 : 6.6 * std::sin(t)};
            return mid + Vec3{1.25 * thick * std::sin(a), thick * std::cos(a) * std::cos(t), thick * std::cos(a) * std::max(0.35, std::sin(t))};
        };
        for (int i = 0; i < 9; ++i) {
            const double t = (i + 0.5) * pi / 9;
            const Vec3 mid{0.6 * std::sin(2 * t), 7.0 * std::cos(t), 6.6 * std::sin(t)};
            for (int k = 0; k < 6; ++k) {
                const Vec3 a = ring(i, k), b = ring(i + 1, k), c = ring(i + 1, k + 1), d = ring(i, k + 1), out = (a + b + c + d) * 0.25 - mid;
                const double tone = out.z > 0.75 * length(out) ? 0.80 : 0.06 + 0.18 * chance(i, k + 2130);
                face(arch, a, b, c, out, tone);
                face(arch, a, c, d, out, tone > 0.5 ? tone : tone + 0.06);
            }
        }

        // Two birches bowed over the way until they meet, with the snow that bent them still on top.
        Shape& bent = of(Sight::Bent);
        for (double hand : {-1.0, 1.0}) {
            // One is taller and hangs over further. A birch stands straight for a while before it gives way.
            const bool first = hand < 0;
            const auto stem = [&](double t) {
                const double tall = first ? 7.6 : 6.2, over = first ? 2.15 : 1.75;
                Vec3 at{0, 3.1 * hand, -0.5};
                for (int k = 0; k < 20; ++k) { const double u = (k + 0.5) / 20 * t, a = over * std::pow(u, 1.25) - 0.1; at = at + Vec3{0.05 * hand + 0.10 * std::sin(6 * u + hand), -hand * std::sin(a), std::cos(a)} * (tall * t / 20); }
                return at;
            };
            constexpr int parts = 11;
            for (int i = 0; i < parts; ++i) {
                const double t = double(i) / parts, r = 0.15 - 0.11 * t, u = double(i + 1) / parts;
                bar(bent, stem(t), stem(u), r, r - 0.011, i % 3 == 1 ? 0.16 : 0.62, 6);  // pale bark with dark bands
                if (i > 2) slab(bent, stem(t) + Vec3{-0.8 * r - 0.05, 0, r + 0.02}, stem(u) + Vec3{-0.8 * r - 0.05, 0, r + 0.02}, stem(u) + Vec3{0.8 * r + 0.05, 0, r + 0.05}, stem(t) + Vec3{0.8 * r + 0.05, 0, r + 0.05}, 0.92, 0.8);
                if (i > 2) for (int k = 0; k < 5; ++k) {  // twigs that hang down, and some that still stand up
                    const Vec3 on = stem(t + 0.018 * k);
                    const double side = (k - 2) * 0.4 + 0.5 * (chance(i * 3 + k, 2460 + int(hand)) - 0.5), len = 0.5 + 0.8 * chance(i * 5 + k, 2464 + int(hand));
                    bar(bent, on, on + Vec3{side, 0.25 * hand * (chance(i + k, 2468) - 0.5), k % 3 == 1 ? 0.6 * len : -0.9 * len}, 0.028, 0.006, 0.12, 3);
                }
            }
        }

        // A tree older than the run, bare and broken off at the top, that people have hung things on for a very long time. It looks up
        // the hill, so x is away from whoever comes down to it.
        Shape& tree = of(Sight::OldTree);
        {
            const Vec3 bends[] = {{0, 0, -0.6}, {0.05, 0.05, 0.9}, {-0.08, 0.22, 2.4}, {0.10, 0.10, 4.0}, {0.05, -0.22, 5.6}, {0.22, -0.05, 7.0}};
            const double thick[] = {0.66, 0.47, 0.42, 0.36, 0.27, 0.14};
            for (int i = 0; i < 5; ++i) bar(tree, bends[i], bends[i + 1], thick[i], thick[i + 1], 0.13 + 0.05 * (i % 2), 9);
            for (int k = 0; k < 7; ++k) { const double a = k * 0.9 + 0.3; bar(tree, {0.35 * std::cos(a), 0.35 * std::sin(a), 0.45}, {1.05 * std::cos(a), 1.05 * std::sin(a), -0.25}, 0.20, 0.09, 0.10, 5); }  // roots
            const auto limb = [&](const Vec3& from, const Vec3& to, const Vec3& tip, double r, int twigs) {
                bar(tree, from, to, r, 0.7 * r, 0.12, 6); bar(tree, to, tip, 0.7 * r, 0.25 * r, 0.12, 5);
                const Vec3 up{0, 0, 0.75 * r}, side{0.6 * r, 0, 0};
                slab(tree, from + up - side, to + up - side, to + up + side, from + up + side, 0.92, 0.8);  // snow along the top of it
                for (int k = 0; k < twigs; ++k) {
                    const double t = 0.2 + 0.75 * k / std::max(1, twigs - 1), way = k % 2 ? 1 : -1;
                    const Vec3 on = to + (tip - to) * t;
                    bar(tree, on, on + Vec3{0.45 * way, 0.25 * (chance(k, 2600) - 0.5), 0.35 + 0.35 * chance(k, 2601)}, 0.30 * r, 0.012, 0.12, 4);
                }
            };
            limb({0, 0.25, 2.3}, {-0.35, 1.7, 2.75}, {-0.5, 3.0, 2.55}, 0.17, 4);
            limb({0, -0.05, 2.7}, {-0.45, -1.5, 3.05}, {-0.75, -2.9, 3.35}, 0.16, 4);
            limb({0.1, 0.1, 3.9}, {0.5, 1.5, 4.8}, {0.6, 2.4, 5.9}, 0.14, 5);
            limb({0.05, -0.2, 5.0}, {-0.2, -1.4, 5.9}, {-0.1, -2.1, 6.9}, 0.12, 5);
            limb({0.1, 0.0, 3.3}, {1.4, -0.4, 4.0}, {2.4, -0.6, 4.7}, 0.13, 4);
            // Lift tickets on strings and wires, the oldest the darkest, along the two low limbs and nailed round the trunk.
            const auto ticket = [&](const Vec3& on, double drop, double faces, double tone, double tall) {
                const Vec3 at = on - Vec3{0, 0, drop}, wide{0.055 * std::sin(faces), 0.055 * std::cos(faces), 0}, low{0.02 * std::cos(faces), 0, -tall};
                bar(tree, on, at, 0.006, 0.006, 0.1, 3);
                slab(tree, at - wide, at + wide, at + wide + low, at - wide + low, tone, 0.8 * tone);
                slab(tree, at - wide * 0.7 + low * 0.35 + Vec3{-0.004, 0, 0}, at + wide * 0.7 + low * 0.35 + Vec3{-0.004, 0, 0}, at + wide * 0.7 + low * 0.5 + Vec3{-0.004, 0, 0}, at - wide * 0.7 + low * 0.5 + Vec3{-0.004, 0, 0}, 0.12, 0.12);  // print on it
            };
            for (int k = 0; k < 26; ++k) {
                const double t = (k % 13 + 0.5 + 0.5 * (chance(k, 2610) - 0.5)) / 13;
                const Vec3 a = k < 13 ? Vec3{-0.05, 0.45, 2.3} : Vec3{-0.1, -0.35, 2.75}, b = k < 13 ? Vec3{-0.45, 2.7, 2.55} : Vec3{-0.65, -2.6, 3.2};
                Vec3 on = a + (b - a) * t; on.z += (k < 13 ? 0.10 : 0.02) * std::sin(pi * t);
                ticket(on, 0.12 + 0.75 * chance(k, 2611), 0.9 * (chance(k, 2612) - 0.5), 0.30 + 0.55 * chance(k, 2613), 0.13 + 0.05 * chance(k, 2614));
            }
            for (int k = 0; k < 14; ++k) {
                const double a = pi + 1.7 * (chance(k, 2620) - 0.5), z = 1.05 + 1.25 * chance(k, 2621);
                ticket({0.47 * std::cos(a) - 0.04, 0.08 + 0.47 * std::sin(a), z}, 0.02, 0, 0.28 + 0.5 * chance(k, 2622), 0.14);
            }
            // Goggles by their straps.
            for (const Vec3& on : {Vec3{-0.36, 1.35, 2.62}, Vec3{-0.52, -1.45, 3.0}, Vec3{-0.62, 0.62, 2.35}}) {
                const Vec3 at = on - Vec3{0.03, 0, 0.5};
                for (double y : {-1.0, 1.0}) bar(tree, on + Vec3{0, 0.05 * y, 0}, at + Vec3{0, 0.16 * y, 0}, 0.02, 0.02, 0.35, 4);
                box(tree, at - Vec3{0.07, 0.17, 0.13}, at + Vec3{0.05, 0.17, 0.03}, 0.08, 0.3);
                quad(tree, at + Vec3{-0.08, -0.14, -0.10}, at + Vec3{-0.08, 0.14, -0.10}, at + Vec3{-0.08, 0.14, 0.01}, at + Vec3{-0.08, -0.14, 0.01}, {-1, 0, 0}, 0.66);
            }
            // One long wooden ski, tied upright, its tip turned over.
            slab(tree, {-0.62, -0.42, -0.3}, {-0.62, -0.32, -0.3}, {-0.50, -0.36, 1.95}, {-0.50, -0.46, 1.95}, 0.70, 0.5);
            slab(tree, {-0.50, -0.46, 1.95}, {-0.50, -0.36, 1.95}, {-0.60, -0.38, 2.18}, {-0.60, -0.44, 2.18}, 0.70, 0.5);
            bar(tree, {-0.60, -0.45, 0.85}, {-0.56, -0.29, 0.86}, 0.03, 0.03, 0.10, 4);
            bar(tree, {-0.55, -0.50, 1.35}, {-0.10, 0.50, 1.38}, 0.012, 0.012, 0.55, 3);
        }

        // An elk, standing.
        Shape& elk = of(Sight::Elk);
        bar(elk, {-0.95, 0, 1.36}, {0.65, 0, 1.40}, 0.36, 0.38, 0.22, 7);
        bar(elk, {0.55, 0, 1.45}, {1.08, 0, 2.05}, 0.27, 0.15, 0.08, 6);
        bar(elk, {1.0, 0, 2.08}, {1.55, 0, 1.92}, 0.15, 0.07, 0.10, 6);
        ball(elk, {-1.02, 0, 1.42}, 0.24, 0.22, 0.55, 6);
        for (double y : {-1.0, 1.0}) {
            bar(elk, {0.5, 0.2 * y, 1.2}, {0.52 + 0.08 * y, 0.2 * y, -0.25}, 0.11, 0.05, 0.07, 4);
            bar(elk, {-0.8, 0.2 * y, 1.2}, {-0.86 + 0.08 * y, 0.2 * y, -0.25}, 0.14, 0.05, 0.07, 4);
            Vec3 at{1.05, 0.07 * y, 2.2};
            for (const Vec3& to : {Vec3{0.80, 0.42 * y, 2.62}, Vec3{0.35, 0.60 * y, 2.98}, Vec3{-0.05, 0.42 * y, 3.32}}) { bar(elk, at, to, 0.045, 0.035, 0.30, 4); bar(elk, to, to + Vec3{0.32, 0.05 * y, 0.26}, 0.03, 0.01, 0.30, 3); at = to; }
            face(elk, {1.02, 0.12 * y, 2.15}, {0.92, 0.12 * y, 2.2}, {0.86, 0.36 * y, 2.26}, {0, 0, 1}, 0.12);
            face(elk, {1.02, 0.12 * y, 2.15}, {0.92, 0.12 * y, 2.2}, {0.86, 0.36 * y, 2.26}, {0, 0, -1}, 0.12);
        }

        // A wild goat on a rock, looking along x: black in front and white behind, as the goats of the Valais
        // are, so that one half or the other stands out, whether there is snow behind it or trees. The horns are as long as its neck and back.
        // All four feet close together, as they stand where there is hardly room to.
        Shape& goat = of(Sight::Goat);
        bar(goat, {-0.52, 0, 0.72}, {0.02, 0, 0.77}, 0.25, 0.27, 0.80, 7);
        bar(goat, {0.02, 0, 0.77}, {0.36, 0, 0.80}, 0.27, 0.27, 0.17, 7);
        ball(goat, {-0.55, 0, 0.72}, 0.25, 0.25, 0.76, 6);
        ball(goat, {-0.80, 0, 0.90}, 0.07, 0.09, 0.60, 4);
        bar(goat, {0.30, 0, 0.88}, {0.62, 0, 1.28}, 0.20, 0.12, 0.17, 6);
        bar(goat, {0.56, 0, 1.33}, {0.92, 0, 1.20}, 0.11, 0.06, 0.22, 6);
        bar(goat, {0.82, 0, 1.18}, {0.80, 0, 0.98}, 0.045, 0.01, 0.08, 4);  // the beard
        for (double y : {-1.0, 1.0}) {
            bar(goat, {0.26, 0.14 * y, 0.72}, {0.14, 0.10 * y, -0.08}, 0.085, 0.045, 0.10, 4);
            bar(goat, {-0.46, 0.15 * y, 0.70}, {-0.22, 0.11 * y, -0.08}, 0.11, 0.045, 0.70, 4);
            bar(goat, {0.58, 0.10 * y, 1.36}, {0.44, 0.22 * y, 1.33}, 0.04, 0.02, 0.15, 4);
            const Vec3 horn[] = {{0.62, 0.05 * y, 1.40}, {0.58, 0.10 * y, 1.66}, {0.42, 0.17 * y, 1.86}, {0.18, 0.24 * y, 1.90}, {-0.02, 0.28 * y, 1.78}};
            const int by = plain() ? 2 : 1;  // from far off in two pieces, as shorter ones are left out
            for (int k = 0; k < 4; k += by) bar(goat, horn[k], horn[k + by], 0.075 - 0.015 * k, 0.06 - 0.015 * (k + by - 1), 0.05, 5);
        }

        // A mill whose wheel has frozen fast, looking along x over the river.
        // Where the road ends: a plowed lot with cars in two rows and snow thrown up around it. It is made longer below than it is
        // above, as the hill goes on underneath.
        Shape& lot = of(Sight::Lot);
        box(lot, {-12.5, -15, -3.0}, {12.5, 15, 0.12}, 0.55, 0.34);
        box(lot, {-3.2, 15, -3.0}, {3.2, 44, 0.12}, 0.55, 0.34);   // the road out
        for (int i = 0; i < 9; ++i) quad(lot, {-0.12, 16.5 + 3 * i, 0.14}, {0.12, 16.5 + 3 * i, 0.14}, {0.12, 18.0 + 3 * i, 0.14}, {-0.12, 18.0 + 3 * i, 0.14}, {0, 0, 1}, 0.82);
        for (double x : {-12.9, 12.9}) for (int i = 0; i < 10; ++i) ball(lot, {x + 0.5 * chance(i, 2500), -13.5 + 3 * i, 0.1}, 1.9, 0.9 + 0.7 * chance(i, 2501), 0.9, 6);
        for (int i = 0; i < 8; ++i) ball(lot, {-11 + 3.1 * i, -15.4, 0.1}, 1.9, 1.0 + 0.6 * chance(i, 2502), 0.9, 6);
        for (int k = 0; k < 12; ++k) {
            const double x = k % 2 ? 7.6 : -7.6, y = -12.3 + 4.1 * (k / 2) + 0.4 * chance(k, 2503), body = k % 5 == 1 ? 0.12 : k % 3 == 0 ? 0.42 : 0.22;
            const bool van = k % 4 == 2;
            box(lot, {x - 2.2, y - 0.9, 0.45}, {x + 2.2, y + 0.9, 1.1}, body, body);
            box(lot, {x - (van ? 2.0 : 1.3), y - 0.8, 1.1}, {x + (van ? 1.3 : 1.0), y + 0.8, van ? 2.1 : 1.7}, 0.06, 0.94);  // windows all round, and snow on the roof
            for (double a : {-1.4, 1.4}) for (double b : {-0.82, 0.82}) bar(lot, {x + a, y + b - 0.12, 0.42}, {x + a, y + b + 0.12, 0.42}, 0.36, 0.36, 0.03, 8);
        }
        for (double y : {-9.0, 9.0}) { bar(lot, {0, y, 0}, {0, y, 6.4}, 0.11, 0.08, 0.08, 5); for (double x : {-1.6, 1.6}) { bar(lot, {0, y, 6.3}, {x, y, 6.5}, 0.06, 0.06, 0.08, 4); box(lot, {x - 0.4, y - 0.2, 6.4}, {x + 0.4, y + 0.2, 6.6}, 0.1, 0.8); } }

        // A snow gun: a fan in a long wide barrel, up on a mast that stands on a sled. It blows along x, a little upward, and is meant to be
        // seen from the side: pale barrel, dark mouth and dark tail, with snow along its back. What comes out of it is in Life.h.
        Shape& gun = of(Sight::Gun);
        for (double y : {-0.8, 0.8}) { bar(gun, {-1.4, y, 0.1}, {1.3, y, 0.1}, 0.11, 0.11, 0.1, 4); bar(gun, {1.3, y, 0.1}, {1.7, y, 0.4}, 0.11, 0.09, 0.1, 4); }
        for (double x : {-1.0, 0.9}) bar(gun, {x, -0.8, 0.16}, {x, 0.8, 0.16}, 0.09, 0.09, 0.1, 4);
        for (double x : {-1.0, 0.9}) for (double y : {-0.8, 0.8}) bar(gun, {x, y, 0.16}, {0, 0, 2.2}, 0.07, 0.07, 0.10, 4);
        bar(gun, {0, 0, 0.1}, {0, 0, 3.0}, 0.15, 0.13, 0.10, 6);
        box(gun, {-1.0, -0.34, 0.75}, {-0.4, 0.34, 1.65}, 0.5, 0.9);  // what runs it
        for (double y : {-0.68, 0.68}) bar(gun, {0, y, 2.85}, {0, y, 3.55}, 0.07, 0.07, 0.08, 4);  // the fork that it tips in
        bar(gun, {0, -0.68, 2.9}, {0, 0.68, 2.9}, 0.09, 0.09, 0.08, 4);
        const auto along = [](double d) { return Vec3{0.96 * d, 0, 3.55 + 0.28 * d}; };
        bar(gun, along(-1.45), along(-1.15), 0.34, 0.60, 0.08, 10);
        bar(gun, along(-1.15), along(0.85), 0.62, 0.56, 0.72, 10);
        for (double d : {-0.55, 0.25}) bar(gun, along(d), along(d + 0.12), 0.65, 0.64, 0.12, 10);  // hoops round it
        bar(gun, along(0.85), along(1.2), 0.70, 0.74, 0.08, 10);
        bar(gun, along(1.15), along(1.23), 0.52, 0.52, 0.02, 10);  // the mouth
        bar(gun, along(-1.0) + Vec3{0, 0, 0.55}, along(0.8) + Vec3{0, 0, 0.50}, 0.26, 0.24, 0.96, 5);
        for (int k = 0; k < 5; ++k) bar(gun, along(1.0) + Vec3{0, -0.5 + 0.25 * k, -0.62}, along(1.0) + Vec3{0, -0.5 + 0.25 * k, -1.0 - 0.45 * chance(k, 2601)}, 0.05, 0.01, 0.85, 4);  // icicles
        ball(gun, {0.2, 0, -0.1}, 1.6, 0.45, 0.92, 8);  // snow drifted up round the sled

        // A piece of the plank wall that stands on the outside of a bend of an old bobsled track. Nobody has mended it: a plank has gone,
        // one hangs, and one has split. Its `tilt` takes it down with the hill.
        Shape& planks = of(Sight::Boards);
        for (double x : {-2.3, 0.0, 2.3}) {
            bar(planks, {x, 0.16, -1.2}, {x, 0.16, 1.75 + 0.1 * chance(int(x * 10), 2610)}, 0.11, 0.10, 0.14, 4);
            bar(planks, {x, 0.16, 1.1}, {x, 1.35, -0.6}, 0.07, 0.07, 0.12, 4);  // held up from behind
        }
        for (int k = 0; k < 6; ++k) for (int half = 0; half < 2; ++half) {
            if (k == 4 && half == 1) continue;
            const double x0 = half ? 0.02 : -2.5, x1 = half ? (k == 2 ? 1.5 : 2.5) : -0.02, z = -0.35 + 0.33 * k, sag = k == 5 && half == 0 ? 0.45 : 0.0, tone = 0.17 + 0.10 * chance(k * 2 + half, 2620);
            const auto at = [&](double x, double y, double up) { return Vec3{x, y, z + up - sag * (x - x0) / (x1 - x0)}; };
            quad(planks, at(x0, 0, 0), at(x1, 0, 0), at(x1, 0, 0.29), at(x0, 0, 0.29), {0, -1, 0}, tone);
            quad(planks, at(x0, 0.06, 0), at(x1, 0.06, 0), at(x1, 0.06, 0.29), at(x0, 0.06, 0.29), {0, 1, 0}, tone * 0.8);
            quad(planks, at(x0, 0, 0.29), at(x1, 0, 0.29), at(x1, 0.06, 0.29), at(x0, 0.06, 0.29), {0, 0, 1}, k == 5 || (k == 3 && half) ? 0.88 : tone);
            quad(planks, at(x1, 0, 0), at(x1, 0.06, 0), at(x1, 0.06, 0.29), at(x1, 0, 0.29), {1, 0, 0}, tone * 0.7);
        }

        // A sled for two that never got to the bottom: a round nose, open behind, on four runners, with snow lying in it.
        Shape& sled = of(Sight::Sled);
        const auto shell = [](double x, double t) { const double r = x > 0.6 ? std::sqrt(std::max(0.02, 1 - (x - 0.6) * (x - 0.6) / 0.85)) : 1; return Vec3{x, 0.36 * r * std::cos(t), 0.30 + 0.42 * r * std::max(0.0, std::sin(t))}; };
        for (int i = 0; i < 8; ++i) for (int k = 0; k < 8; ++k) {
            const double x0 = -1.3 + 0.35 * i, x1 = x0 + 0.35, a = pi * k / 8, b = pi * (k + 1) / 8;
            if (x1 < 0.3 && k > 1 && k < 6) continue;  // open where they sat
            quad(sled, shell(x0, a), shell(x1, a), shell(x1, b), shell(x0, b), {0, std::cos((a + b) / 2), std::sin((a + b) / 2)}, k == 1 || k == 6 ? 0.55 : 0.22);
        }
        box(sled, {-1.3, -0.34, 0.16}, {1.2, 0.34, 0.32}, 0.18, 0.9);
        for (double y : {-0.33, 0.33}) for (double x : {-0.85, 0.75}) bar(sled, {x - 0.45, y, 0.05}, {x + 0.45, y, 0.05}, 0.035, 0.035, 0.08, 4);
        for (double y : {-0.36, 0.36}) bar(sled, {-1.3, y, 0.32}, {-1.75, y, 0.62}, 0.03, 0.03, 0.08, 4);  // to push it by
        ball(sled, {-0.6, 0, 0.42}, 0.36, 0.5, 0.92, 7);
        ball(sled, {0.7, 0.45, -0.05}, 0.5, 0.4, 0.92, 7);

        // A street lamp: a fluted post with a crook at the top that holds its lantern out along -y. Snow on all that can hold it.
        Shape& lamp = of(Sight::Lamp);
        bar(lamp, {0, 0, -0.6}, {0, 0, 0.55}, 0.21, 0.19, 0.08, 8);
        bar(lamp, {0, 0, 0.55}, {0, 0, 0.72}, 0.19, 0.09, 0.08, 8);
        bar(lamp, {0, 0, 0.72}, {0, 0, 4.5}, 0.08, 0.06, 0.08, 6);
        const int bends = plain() ? 3 : 6;
        const auto crook = [bends](int i) { const double t = pi * i / bends; return Vec3{0, -0.55 + 0.55 * std::cos(t), 4.5 + 0.62 * std::sin(t)}; };
        for (int i = 0; i < bends; ++i) bar(lamp, crook(i), crook(i + 1), 0.05, 0.05, 0.08, 5);
        bar(lamp, {0, -1.1, 4.5}, {0, -1.1, 4.32}, 0.08, 0.30, 0.08, 8);
        bar(lamp, {0, -1.1, 4.32}, {0, -1.1, 3.86}, 0.24, 0.13, 0.97, 8);
        ball(lamp, {0, -1.1, 4.46}, 0.24, 0.14, 0.95, 6);
        ball(lamp, {0, -0.45, 5.14}, 0.26, 0.09, 0.95, 6);
        ball(lamp, {0.1, 0, -0.1}, 0.7, 0.34, 0.92, 7);

        // Traffic lights on a wire right across the run, with nothing to stop for but what comes after them. High enough for anybody.
        Shape& signal = of(Sight::Signal);
        const auto wire = [](double y) { return 7.4 + 1.1 * (y / 14.5) * (y / 14.5); };
        for (double y : {-14.5, 14.5}) { bar(signal, {0, y, -4.0}, {0, y, 9.0}, 0.17, 0.12, 0.10, 6); ball(signal, {0, y, 9.0}, 0.18, 0.14, 0.92, 5); }
        for (int i = 0; i < 10; ++i) { const double a = -14.5 + 2.9 * i, b = a + 2.9; bar(signal, {0, a, wire(a)}, {0, b, wire(b)}, 0.035, 0.035, 0.06, 3); }
        for (double y : {-4.4, 0.0, 4.4}) {
            const double top = wire(y) - 0.12;
            box(signal, {-0.2, y - 0.24, top - 1.35}, {0.2, y + 0.24, top}, 0.10, 0.95);
            for (int k = 0; k < 3; ++k) for (double way : {-1.0, 1.0}) {
                const Vec3 at{0.2 * way, y, top - 0.25 - 0.42 * k};
                bar(signal, at, at + Vec3{0.05 * way, 0, 0}, 0.16, 0.16, k == 0 ? 0.62 : k == 1 ? 0.95 : 0.35, 8);
                slab(signal, at + Vec3{0, -0.18, 0.17}, at + Vec3{0, 0.18, 0.17}, at + Vec3{0.24 * way, 0.18, 0.14}, at + Vec3{0.24 * way, -0.18, 0.14}, 0.06, 0.8);
            }
        }

        // A car that has stood at the kerb all winter: in to its axles, and a hand of snow on every flat part of it.
        Shape& cab = of(Sight::Cab);
        box(cab, {-2.25, -0.9, 0.12}, {2.25, 0.9, 0.82}, 0.42, 0.95);
        for (double y : {-0.91, 0.91}) for (int i = 0; i < 9; ++i) box(cab, {-1.0 + 0.24 * i, y - 0.01, i % 2 ? 0.55 : 0.67}, {-0.76 + 0.24 * i, y + 0.01, i % 2 ? 0.67 : 0.79}, 0.06, 0.06);  // checks down its side
        {
            const Vec3 low[] = {{-1.35, -0.84, 0.82}, {0.95, -0.84, 0.82}, {0.95, 0.84, 0.82}, {-1.35, 0.84, 0.82}}, high[] = {{-0.95, -0.68, 1.42}, {0.4, -0.68, 1.42}, {0.4, 0.68, 1.42}, {-0.95, 0.68, 1.42}}, out[] = {{0, -1, 0.2}, {1, 0, 0.6}, {0, 1, 0.2}, {-1, 0, 0.5}};
            for (int k = 0; k < 4; ++k) quad(cab, low[k], low[(k + 1) % 4], high[(k + 1) % 4], high[k], out[k], 0.07);
        }
        box(cab, {-1.0, -0.72, 1.42}, {0.45, 0.72, 1.62}, 0.95, 0.95);
        box(cab, {-0.45, -0.34, 1.62}, {-0.2, 0.34, 1.86}, 0.75, 0.95);  // the sign on its roof
        for (double x : {-1.4, 1.4}) for (double y : {-0.84, 0.84}) bar(cab, {x, y - 0.1, 0.28}, {x, y + 0.1, 0.28}, 0.35, 0.35, 0.04, 8);
        for (double y : {-0.6, 0.6}) { box(cab, {2.25, y - 0.17, 0.5}, {2.29, y + 0.17, 0.7}, 0.85, 0.85); box(cab, {-2.29, y - 0.17, 0.5}, {-2.25, y + 0.17, 0.7}, 0.2, 0.2); }
        for (int k = 0; k < 6; ++k) ball(cab, {-2.3 + 0.92 * k, k % 2 ? 1.0 : -1.0, -0.08}, 0.75, 0.36 + 0.2 * chance(k, 2700), 0.92, 6);

        // A row house with nobody in it, its front along x and looking along -y. It stands on a deep footing, so that a row of them can
        // step down the hill.
        Shape& house = of(Sight::House);
        box(house, {-3.95, 0, -4.5}, {3.95, 9, 9.6}, 0.34, 0.92);
        box(house, {-4.0, -0.35, 9.0}, {4.0, 0.3, 9.7}, 0.22, 0.95);  // the cornice, and teeth under it
        for (int i = 0; i < 10; ++i) box(house, {-3.7 + 0.8 * i, -0.28, 8.7}, {-3.5 + 0.8 * i, 0, 9.0}, 0.2, 0.2);
        for (double z : {3.3, 6.2}) box(house, {-3.98, -0.1, z}, {3.98, 0.05, z + 0.16}, 0.5, 0.95);
        for (int floor = 0; floor < 3; ++floor) for (int i = 0; i < 3; ++i) {
            if (floor == 0 && i == 2) continue;  // the door
            const double x = -2.5 + 2.5 * i, z = 1.3 + 2.75 * floor;
            const bool boarded = (floor * 3 + i) % 4 == 1;
            box(house, {x - 0.62, -0.05, z}, {x + 0.62, 0.02, z + 1.65}, boarded ? 0.24 : 0.05, 0.05);
            if (boarded) for (int k = 0; k < 4; ++k) box(house, {x - 0.7, -0.10, z + 0.08 + 0.4 * k}, {x + 0.7, -0.05, z + 0.38 + 0.4 * k}, 0.55, 0.8);
            else { box(house, {x - 0.03, -0.09, z}, {x + 0.03, -0.05, z + 1.65}, 0.75, 0.75); box(house, {x - 0.62, -0.09, z + 0.8}, {x + 0.62, -0.05, z + 0.86}, 0.75, 0.75); }
            box(house, {x - 0.8, -0.24, z - 0.16}, {x + 0.8, 0, z}, 0.5, 0.97);
            box(house, {x - 0.8, -0.18, z + 1.65}, {x + 0.8, 0, z + 1.9}, 0.5, 0.97);
        }
        box(house, {1.9, -0.06, 1.0}, {3.1, 0.02, 3.0}, 0.06, 0.06);  // the door, and steps up to it
        box(house, {1.7, -0.5, 3.0}, {3.3, 0, 3.2}, 0.3, 0.97);
        for (int k = 0; k < 4; ++k) box(house, {1.7, -0.35 * (k + 1), -4.5}, {3.3, -0.35 * k, 1.0 - 0.25 * k}, 0.42, 0.95);
        for (double x : {1.75, 3.25}) { bar(house, {x, -1.4, 0.1}, {x, -1.4, 1.15}, 0.035, 0.035, 0.05, 4); bar(house, {x, -1.4, 1.15}, {x, -0.05, 1.95}, 0.035, 0.035, 0.05, 4); }
        box(house, {-3.0, 7.7, 9.5}, {-1.9, 8.7, 12.2}, 0.28, 0.95);  // a chimney, at the back, where whoever rides over the roof has room beside it

        // A small wooden house with deep snow on its roof, seen from its garden: that side is along x and looks along -y. Light in the windows, a porch and a stack of wood.
        Shape& cottage = of(Sight::Cottage);
        box(cottage, {-3.6, 0, -3.0}, {3.6, 5.6, 2.9}, 0.26, 0.9);
        for (int k = 0; k < 6; ++k) bar(cottage, {-3.62, -0.03, 0.25 + 0.45 * k}, {3.62, -0.03, 0.25 + 0.45 * k}, 0.03, 0.03, 0.10, 3);  // the boards of its wall
        for (double end : {-1.0, 1.0}) face(cottage, {3.6 * end, 0, 2.9}, {3.6 * end, 5.6, 2.9}, {3.6 * end, 2.8, 5.3}, {end, 0, 0}, 0.22);
        for (double hand : {-1.0, 1.0}) {  // each half of the roof: a thick white lid with a dark edge under it
            const auto at = [&](double x, double t, double up) { return Vec3{x, 2.8 + hand * 3.5 * t, 5.35 - 3.0 * t + up}; };
            quad(cottage, at(-4.1, 0, 0.45), at(4.1, 0, 0.45), at(4.1, 1, 0.40), at(-4.1, 1, 0.40), {0, 0.6 * hand, 0.8}, 0.97);
            quad(cottage, at(-4.1, 1, 0.08), at(4.1, 1, 0.08), at(4.1, 1, 0.40), at(-4.1, 1, 0.40), {0, hand, 0}, 0.82);
            quad(cottage, at(-4.1, 1, -0.10), at(4.1, 1, -0.10), at(4.1, 1, 0.08), at(-4.1, 1, 0.08), {0, hand, 0}, 0.08);
            for (double end : {-1.0, 1.0}) {
                quad(cottage, at(4.1 * end, 0, 0.08), at(4.1 * end, 1, 0.08), at(4.1 * end, 1, 0.40), at(4.1 * end, 0, 0.45), {end, 0, 0}, 0.82);
                quad(cottage, at(4.1 * end, 0, -0.12), at(4.1 * end, 1, -0.12), at(4.1 * end, 1, 0.08), at(4.1 * end, 0, 0.08), {end, 0, 0}, 0.08);
            }
        }
        box(cottage, {1.6, 2.0, 3.8}, {2.4, 2.8, 6.7}, 0.30, 0.97);
        box(cottage, {-0.5, -0.06, 0.1}, {0.5, 0.02, 2.15}, 0.07, 0.07);  // the back door
        for (double x : {-2.2, 2.2}) {
            box(cottage, {x - 0.72, -0.07, 0.85}, {x + 0.72, 0.02, 2.05}, 0.08, 0.9);
            box(cottage, {x - 0.6, -0.10, 0.97}, {x + 0.6, -0.05, 1.93}, 0.88, 0.88);
            bar(cottage, {x, -0.12, 0.97}, {x, -0.12, 1.93}, 0.035, 0.035, 0.08, 3);
            bar(cottage, {x - 0.6, -0.12, 1.45}, {x + 0.6, -0.12, 1.45}, 0.035, 0.035, 0.08, 3);
        }
        box(cottage, {-1.6, -1.7, -1.5}, {1.6, 0, 0.1}, 0.16, 0.95);
        for (double x : {-1.5, 1.5}) bar(cottage, {x, -1.6, 0.1}, {x, -1.6, 2.5}, 0.06, 0.06, 0.08, 4);
        box(cottage, {-1.8, -1.9, 2.4}, {1.8, 0, 2.55}, 0.10, 0.97);
        box(cottage, {-3.5, -0.75, -1.0}, {-2.9, -0.05, 0.8}, 0.30, 0.95);

        // Somebody's snowman, half as tall again as a rider, with a dark hat and a scarf.
        Shape& snowy = of(Sight::Snowman);
        ball(snowy, {0, 0, 0.55}, 0.85, 0.8, 0.90, 10);
        ball(snowy, {0, 0, 1.6}, 0.58, 0.55, 0.92, 9);
        ball(snowy, {0, 0, 2.4}, 0.40, 0.40, 0.94, 8);
        bar(snowy, {0, 0, 2.68}, {0, 0, 2.75}, 0.52, 0.52, 0.06, 10);
        bar(snowy, {0, 0, 2.75}, {0, 0, 3.2}, 0.32, 0.34, 0.06, 9);
        bar(snowy, {0, 0, 2.03}, {0, 0, 2.17}, 0.42, 0.38, 0.18, 9);
        for (double hand : {-1.0, 1.0}) { bar(snowy, {0.5 * hand, 0, 1.7}, {1.35 * hand, -0.1, 2.25}, 0.05, 0.03, 0.10, 4); bar(snowy, {1.05 * hand, -0.06, 2.05}, {1.2 * hand, -0.1, 2.5}, 0.03, 0.02, 0.10, 3); }
        for (double hand : {-1.0, 1.0}) ball(snowy, {0.15 * hand, -0.36, 2.5}, 0.055, 0.055, 0.03, 5);
        bar(snowy, {0, -0.36, 2.38}, {0, -0.72, 2.34}, 0.06, 0.01, 0.30, 4);
        for (double z : {1.4, 1.65, 1.9}) ball(snowy, {0, -0.55, z}, 0.06, 0.06, 0.04, 5);

        // For a day with a contest. A feather flag: a pole that bends over at the top, and dark cloth with a pale bar on it.
        Shape& feather = of(Sight::Feather);
        {
            const auto pole = [](double t) { return Vec3{0.9 * t * t * t, 0, 4.6 * t - 0.35 * t * t * t}; };
            for (int k = 0; k < 6; ++k) {
                const double t = k / 6.0, u = (k + 1) / 6.0;
                bar(feather, pole(t) - Vec3{0, 0, k ? 0 : 0.5}, pole(u), 0.05, 0.04, 0.10, 4);
                if (k < 1) continue;
                const double w0 = 0.35 + 0.65 * std::sin(pi * (0.15 + 0.7 * t)), w1 = 0.35 + 0.65 * std::sin(pi * (0.15 + 0.7 * u));
                const Vec3 a = pole(t), b = pole(u), c = b + Vec3{w1, 0.05, -0.1}, d = a + Vec3{w0, 0.05, -0.1};
                for (double side : {-1.0, 1.0}) quad(feather, a, b, c, d, {0, side, 0}, k == 3 ? 0.90 : 0.13);
            }
        }
        // The judges' tower: scaffold, a deck with a rail, three heads behind it, and a roof with snow on it. It looks along -y.
        Shape& judges = of(Sight::Judges);
        for (double x : {-2.0, 2.0}) for (double y : {0.0, 2.4}) bar(judges, {x, y, -1.5}, {x, y, 6.2}, 0.07, 0.07, 0.10, 4);
        for (double y : {0.0, 2.4}) { bar(judges, {-2, y, -0.2}, {2, y, 3.3}, 0.04, 0.04, 0.14, 3); bar(judges, {2, y, -0.2}, {-2, y, 3.3}, 0.04, 0.04, 0.14, 3); }
        for (double x : {-2.0, 2.0}) bar(judges, {x, 0, -0.2}, {x, 2.4, 3.3}, 0.04, 0.04, 0.14, 3);
        box(judges, {-2.3, -0.3, 3.4}, {2.3, 2.7, 3.6}, 0.30, 0.90);
        box(judges, {-2.3, -0.32, 3.6}, {2.3, -0.24, 4.5}, 0.16, 0.92);  // a banner along its front, with a pale stripe
        box(judges, {-1.9, -0.36, 3.95}, {1.9, -0.30, 4.2}, 0.90, 0.90);
        box(judges, {-2.6, -0.6, 6.2}, {2.6, 3.0, 6.45}, 0.18, 0.97);
        for (double x : {-1.2, 0.1, 1.25}) { ball(judges, {x, 0.7, 4.55}, 0.32, 0.45, 0.20 + 0.1 * std::fabs(x), 6); ball(judges, {x, 0.68, 5.2}, 0.17, 0.2, 0.45, 6); }

        // People behind a low fence with cloth on it, 8 m of them, looking along -y. No two stand or are dressed alike, and some have their arms up.
        Shape& crowd = of(Sight::Crowd);
        box(crowd, {-4.0, -0.45, -0.5}, {4.0, -0.39, 0.95}, 0.20, 0.88);
        for (int k = 0; k < 4; ++k) box(crowd, {-3.7 + 2.0 * k, -0.48, 0.25}, {-2.3 + 2.0 * k, -0.44, 0.65}, 0.88, 0.88);
        for (int k = 0; k < 11; ++k) {
            const double x = -3.8 + 0.76 * k + 0.3 * (chance(k, 2700) - 0.5), y = 0.1 + 1.5 * chance(k, 2701) * (k % 2), tall = 1.62 + 0.25 * chance(k, 2702), tone = 0.08 + 0.38 * chance(k, 2703);
            bar(crowd, {x, y, -0.4}, {x, y, 0.85}, 0.17, 0.19, 0.10, 5);
            bar(crowd, {x, y, 0.8}, {x, y, tall - 0.28}, 0.26, 0.21, tone, 6);
            ball(crowd, {x, y, tall - 0.08}, 0.14, 0.17, 0.72, 6);
            bar(crowd, {x, y, tall - 0.04}, {x, y, tall + 0.16}, 0.16, 0.10, 0.08 + 0.5 * chance(k, 2704), 6);
            const bool up = k % 3 == 1;
            for (double hand : {-1.0, 1.0}) bar(crowd, {x + 0.22 * hand, y, tall - 0.36}, up ? Vec3{x + 0.42 * hand, y - 0.05, tall + 0.35} : Vec3{x + 0.30 * hand, y - 0.12, 0.85}, 0.07, 0.05, tone, 4);
        }
        // An arch full of air to start under, dark with pale bands. 15 m from foot to foot.
        Shape& gate = of(Sight::StartArch);
        for (int k = 0; k < 14; ++k) {
            const auto at = [](int i) { const double t = pi * i / 14; return Vec3{0, -7.5 * std::cos(t) * (1 + 0.10 * std::sin(t)), 5.6 * std::pow(std::sin(t), 0.6)}; };
            bar(gate, at(k) - Vec3{0, 0, k == 0 ? 0.6 : 0}, at(k + 1) - Vec3{0, 0, k == 13 ? 0.6 : 0}, 0.62, 0.62, k % 4 == 1 || k % 4 == 2 ? 0.88 : 0.13, 8);
        }

        // Where the wind has swept a creek: clear ice, black from the water under it, with white cracks. It lies on the ice and `tilt` takes it down with the hill.
        Shape& clear = of(Sight::BlackIce);
        const auto shore = [](int i, double k) { const double t = i * 2 * pi / 12, r = k * (1 + 0.16 * std::sin(3 * t + 1) + 0.09 * std::sin(5 * t)); return Vec3{1.75 * r * std::cos(t), 1.0 * r * std::sin(t), 0.02}; };
        for (int i = 0; i < 12; ++i) {
            face(clear, {0, 0, 0.02}, shore(i, 1), shore(i + 1, 1), {0, 0, 1}, 0.05);
            quad(clear, shore(i, 1), shore(i + 1, 1), shore(i + 1, 1.12) - Vec3{0, 0, 0.03}, shore(i, 1.12) - Vec3{0, 0, 0.03}, {0, 0, 1}, 0.42);
        }
        const double cracks[][4] = {{-1.5, 0.1, -0.3, -0.35}, {-0.3, -0.35, 0.5, 0.05}, {0.5, 0.05, 1.5, -0.1}, {-0.3, -0.35, 0.1, -0.85}, {0.5, 0.05, 0.3, 0.8}, {-0.9, -0.1, -0.7, 0.7}};
        for (const auto& k : cracks) {
            const Vec3 a{k[0], k[1], 0.035}, b{k[2], k[3], 0.035}, w = Vec3{-(b.y - a.y), b.x - a.x, 0} * (0.022 / std::hypot(b.x - a.x, b.y - a.y));
            quad(clear, a - w, b - w * 0.4, b + w * 0.4, a + w, {0, 0, 1}, 0.8);
        }

        // A channel buoy, as it floats: a drum, a cage on it, and a lamp. Its foot is under the snow.
        Shape& buoy = of(Sight::Buoy);
        bar(buoy, {0, 0, -0.5}, {0, 0, 0.75}, 0.85, 0.95, 0.10, 10);
        bar(buoy, {0, 0, 0.75}, {0, 0, 0.95}, 0.95, 0.45, 0.82, 10);  // snow on its deck
        for (int k = 0; k < 4; ++k) { const double t = k * pi / 2 + pi / 4; bar(buoy, turn(0.72, t, 0.8), turn(0.26, t, 2.7), 0.06, 0.05, 0.08, 4); bar(buoy, turn(0.5, t, 1.75), turn(0.5, t + pi / 2, 1.75), 0.04, 0.04, 0.08, 3); }
        for (int k = 0; k < 4; k += 2) { const double t = k * pi / 4; slab(buoy, turn(0.55, t, 1.35), turn(0.55, t + pi, 1.35), turn(0.40, t + pi, 2.25), turn(0.40, t, 2.25), 0.16, 0.16); }
        bar(buoy, {0, 0, 2.6}, {0, 0, 2.8}, 0.34, 0.34, 0.08, 8);
        ball(buoy, {0, 0, 3.0}, 0.20, 0.26, 0.55, 6);

        // A lighthouse on a hump of rock: a white tower with two dark bands, a gallery, and the lamp room.
        Shape& light = of(Sight::Lighthouse);
        for (int k = 0; k < 7; ++k) { const double t = k * 2 * pi / 7; ball(light, turn(2.5, t, -0.4), 1.5 + 0.7 * chance(k, 2600), 1.3 + 0.9 * chance(k, 2601), 0.10 + 0.08 * chance(k, 2602), 6); }
        const double bands[][2] = {{0, 0.72}, {4.2, 0.10}, {7.2, 0.72}, {10.2, 0.10}, {13.2, 0.72}, {15.6, 0}};
        const auto thick = [](double z) { return 2.35 - 0.062 * z; };
        for (int k = 0; k < 5; ++k) bar(light, {0, 0, bands[k][0] - (k ? 0 : 0.8)}, {0, 0, bands[k + 1][0]}, thick(bands[k][0]), thick(bands[k + 1][0]), bands[k][1], 14);
        bar(light, {0, 0, 15.6}, {0, 0, 15.9}, 2.1, 2.1, 0.10, 14);
        for (int k = 0; k < 10; ++k) { const double t = k * pi / 5; bar(light, turn(2.0, t, 15.9), turn(2.0, t, 16.9), 0.05, 0.05, 0.08, 3); bar(light, turn(2.0, t, 16.9), turn(2.0, t + pi / 5, 16.9), 0.05, 0.05, 0.08, 3); }
        bar(light, {0, 0, 15.9}, {0, 0, 18.0}, 0.55, 0.55, 0.92, 8);
        for (int k = 0; k < 8; ++k) { const double t = k * pi / 4; bar(light, turn(1.15, t, 15.9), turn(1.15, t, 18.1), 0.07, 0.07, 0.06, 4); }
        bar(light, {0, 0, 18.0}, {0, 0, 19.6}, 1.5, 0.08, 0.10, 12);
        ball(light, {0, 0, 19.7}, 0.2, 0.25, 0.08, 6);
        for (double z : {3.0, 8.6, 12.0}) quad(light, {-thick(z) - 0.04, -0.3, z - 0.5}, {-thick(z) - 0.04, 0.3, z - 0.5}, {-thick(z) - 0.02, 0.3, z + 0.5}, {-thick(z) - 0.02, -0.3, z + 0.5}, {-1, 0, 0}, 0.04);

        Shape& mill = of(Sight::Wheel);
        box(mill, {-6.0, -2.6, -1.8}, {-0.9, 2.6, 3.0}, 0.12, 0.2);
        for (double x : {-1.0, 1.0}) quad(mill, {-3.45 + 3.0 * x, -3.0, 2.8}, {-3.45 + 3.0 * x, 3.0, 2.8}, {-3.45, 3.0, 5.0}, {-3.45, -3.0, 5.0}, {x, 0, 1}, 0.80);
        for (double y : {-2.6, 2.6}) face(mill, {-6.0, y, 3.0}, {-0.9, y, 3.0}, {-3.45, y, 4.85}, {0, y, 0}, 0.14);
        for (double y : {-1.4, 1.4}) quad(mill, {-0.87, y - 0.4, 1.3}, {-0.87, y + 0.4, 1.3}, {-0.87, y + 0.4, 2.2}, {-0.87, y - 0.4, 2.2}, {1, 0, 0}, 0.5);
        for (double x : {0.15, 1.35}) for (int k = 0; k < 12; ++k) {
            const auto rim = [&](int i) { const double t = i * pi / 6; return Vec3{x, 2.5 * std::cos(t), 1.4 + 2.5 * std::sin(t)}; };
            bar(mill, rim(k), rim(k + 1), 0.10, 0.10, 0.06, 4);
            if (k % 2) bar(mill, {x, 0, 1.4}, rim(k), 0.08, 0.08, 0.06, 4);
        }
        bar(mill, {-0.9, 0, 1.4}, {1.6, 0, 1.4}, 0.16, 0.16, 0.05, 6);
        for (int k = 0; k < 12; ++k) {
            const double t = k * pi / 6;
            slab(mill, {0.1, 2.1 * std::cos(t), 1.4 + 2.1 * std::sin(t)}, {1.4, 2.1 * std::cos(t), 1.4 + 2.1 * std::sin(t)}, {1.4, 2.7 * std::cos(t), 1.4 + 2.7 * std::sin(t)}, {0.1, 2.7 * std::cos(t), 1.4 + 2.7 * std::sin(t)}, 0.10, 0.10);
            const Vec3 hang{0.2 + 1.1 * chance(k, 2200), 2.55 * std::cos(t), 1.4 + 2.55 * std::sin(t)};
            bar(mill, hang, hang - Vec3{0, 0, 0.6 + 1.1 * chance(k, 2201)}, 0.11, 0.015, 0.76, 4);
        }
    }
    static Shape* given() { static Shape all[KindCount]; return all; }
    static Shape& givenBurnt() { static Shape one; return one; }
    // A flat piece seen from both sides.
    static void slab(Shape& s, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, double tone, double other) {
        if (plain() && std::max(length(c - a), length(d - b)) < 0.5) return;
        const Vec3 n = cross(c - a, d - b);  // from corner to corner, so that a point where two of them meet has one too
        quad(s, a, b, c, d, n, tone);
        quad(s, a, b, c, d, n * -1, other);
    }
    // Trees that lost everything but the trunk and a few stubs, with snow stuck to one side.
    static void burntTree(Shape& s) {
        const Vec3 p[] = {{0, 0, -0.4}, {0.10, 0.02, 2.3}, {0.30, 0.10, 4.7}, {0.42, 0.02, 6.6}};  // leaning a little
        const double r[] = {0.24, 0.18, 0.13, 0.08};
        for (int i = 0; i < 3; ++i) {
            bar(s, p[i], p[i + 1], r[i], r[i + 1], 0.02, 6);
            const Vec3 side{-0.8, 0.6, 0};  // what the last storm left on it
            bar(s, p[i] + side * (r[i] * 0.55), p[i] + (p[i + 1] - p[i]) * (0.94 - 0.2 * i) + side * (r[i + 1] * 0.6), r[i] * 0.55, r[i + 1] * 0.4, 0.74, 4);
        }
        face(s, p[3] + Vec3{0.08, 0, -0.1}, p[3] + Vec3{-0.05, 0.07, -0.1}, p[3] + Vec3{0.05, 0.02, 0.85}, {0, 1, 0}, 0.02);  // where the top broke off
        face(s, p[3] + Vec3{0.08, 0, -0.1}, p[3] + Vec3{-0.05, -0.07, -0.1}, p[3] + Vec3{0.05, 0.02, 0.85}, {0, -1, 0}, 0.02);
        face(s, p[3] + Vec3{-0.05, 0.07, -0.1}, p[3] + Vec3{-0.05, -0.07, -0.1}, p[3] + Vec3{0.05, 0.02, 0.85}, {-1, 0, 0}, 0.02);
        const double high[] = {1.7, 2.6, 3.2, 4.1, 4.5, 5.4, 6.0}, long_[] = {0.35, 1.0, 0.5, 0.95, 0.4, 0.7, 0.3};
        for (int i = 0; i < 7; ++i) {
            const double t = high[i] / 6.6, a = i * 2.4 + 0.4, l = long_[i];
            const Vec3 from{0.42 * t * t + 0.03, 0.05, high[i]}, to = from + Vec3{l * std::cos(a), l * std::sin(a), -0.12 + 0.25 * t};
            bar(s, from, to, 0.05, 0.014, 0.03, 3);
        }
    }
    // Bare for the winter: a pale trunk with torn dark marks, and thin dark twigs reaching up.
    static void birch(Shape& s) {
        const Vec3 p[] = {{0, 0, -0.4}, {0.06, -0.03, 1.4}, {0.02, 0.06, 3.0}, {0.12, 0.0, 4.8}, {0.1, 0.1, 7.6}};
        const double r[] = {0.15, 0.125, 0.10, 0.07, 0.015};
        for (int i = 0; i < 4; ++i) bar(s, p[i], p[i + 1], r[i], r[i + 1], i == 3 ? 0.12 : 0.66, 7);
        for (int i = 0; i < 15; ++i) {  // short, of every length, and never all the way round
            const double z = 0.15 + 0.3 * i + 0.16 * chance(i, 41), turn = 6.2832 * chance(i, 42), half = 0.35 + 0.75 * chance(i, 43), thick = 0.025 + 0.05 * chance(i, 44);
            int k = 0;
            while (k < 2 && z > p[k + 1].z) ++k;
            const double t = (z - p[k].z) / (p[k + 1].z - p[k].z), wide = (r[k] + (r[k + 1] - r[k]) * t) * 1.04;
            const Vec3 mid = p[k] + (p[k + 1] - p[k]) * t;
            for (int n = 0; n < 2; ++n) {
                const double a = turn + half * (n - 1), b = turn + half * n, A = n ? thick : 0.2 * thick, B = n ? 0.2 * thick : thick;
                const Vec3 u{wide * std::cos(a), wide * std::sin(a), 0}, v{wide * std::cos(b), wide * std::sin(b), 0};
                quad(s, mid + u - Vec3{0, 0, A}, mid + v - Vec3{0, 0, B}, mid + v + Vec3{0, 0, B}, mid + u + Vec3{0, 0, A}, u + v, 0.02);
            }
        }
        for (int i = 0; i < 11; ++i) {
            const double z = 2.4 + 0.4 * i, a = i * 2.4, l = 1.5 - 0.09 * i;
            const Vec3 from{0.07, 0.03, z}, mid{0.07 + 0.55 * l * std::cos(a), 0.03 + 0.55 * l * std::sin(a), z + 0.75 * l};
            bar(s, from, mid, 0.035, 0.02, 0.10, 3);
            for (double turn : {-0.55, 0.5}) bar(s, mid, mid + Vec3{0.4 * l * std::cos(a + turn), 0.4 * l * std::sin(a + turn), 0.5 * l}, 0.018, 0.005, 0.08, 3);
        }
    }

    // The same with a quarter of the corners, for the woods beside a run, which stand well away from the rider.
    // Its twigs are thick enough to be a pixel wide there: thinner ones cost more to draw than they show.
    static void farBirch(Shape& s) {
        bar(s, {0, 0, -0.4}, {0.05, 0.03, 3.0}, 0.20, 0.14, 0.66, 4);
        bar(s, {0.05, 0.03, 3.0}, {0.1, 0.1, 7.6}, 0.14, 0.03, 0.30, 4);
        for (int i = 0; i < 5; ++i) {
            const double z = 0.4 + 0.55 * i + 0.2 * chance(i, 41), turn = 6.2832 * chance(i, 42), thick = 0.04 + 0.04 * chance(i, 44), wide = 0.215 - 0.02 * z;
            const Vec3 mid{0.015 * z, 0.01 * z, z}, u{wide * std::cos(turn), wide * std::sin(turn), 0}, v{wide * std::cos(turn + 1), wide * std::sin(turn + 1), 0};
            quad(s, mid + u - Vec3{0, 0, thick}, mid + v - Vec3{0, 0, thick}, mid + v + Vec3{0, 0, thick}, mid + u + Vec3{0, 0, thick}, u + v, 0.02);
        }
        for (int i = 0; i < 8; ++i) {
            const double z = 2.5 + 0.52 * i, a = i * 2.4, l = 1.5 - 0.11 * i;
            const Vec3 from{0.07, 0.03, z}, to{0.07 + 0.85 * l * std::cos(a), 0.03 + 0.85 * l * std::sin(a), z + 1.15 * l};
            bar(s, from, to, 0.06, 0.018, 0.10, 3);
        }
    }

    // What stands in the country beyond the ridges.
    void placeFarShapes() {
        // A post with arrow boards that point to both sides, along y.
        Shape& sign = shapes[Signpost];
        box(sign, {-0.13, -0.13, -0.3}, {0.13, 0.13, 2.1}, 0.2, 0.8);
        for (int i = 0; i < 3; ++i) {
            const double side = i % 2 ? -1 : 1, z = 1.75 - 0.36 * i, x = -0.17;
            slab(sign, {x, -0.25 * side, z}, {x, 0.65 * side, z}, {x, 0.65 * side, z + 0.26}, {x, -0.25 * side, z + 0.26}, 0.2, 0.2);
            slab(sign, {x, 0.65 * side, z}, {x, 0.88 * side, z + 0.13}, {x, 0.88 * side, z + 0.13}, {x, 0.65 * side, z + 0.26}, 0.2, 0.2);
            bar(sign, {x, -0.25 * side, z + 0.27}, {x, 0.65 * side, z + 0.27}, 0.03, 0.03, 0.8, 4);
        }

        // What people meet at where groomed runs part or join. Each is to be told from the others at 100 m. Their fronts face up the hill, along -x.
        Shape& board_ = shapes[MapBoard];  // the big map of the hill, under a roof with snow on it
        for (double y : {-1.9, 1.9}) bar(board_, {0, y, -0.8}, {0, y, 3.9}, 0.13, 0.12, 0.10, 6);
        box(board_, {-0.09, -2.1, 1.0}, {0.09, 2.1, 3.4}, 0.82, 0.8);
        for (double z : {1.0, 3.4}) bar(board_, {-0.08, -2.15, z}, {-0.08, 2.15, z}, 0.07, 0.07, 0.10, 4);
        slab(board_, {-0.11, -1.8, 1.35}, {-0.11, -0.2, 1.35}, {-0.11, -0.8, 3.0}, {-0.11, -0.8, 3.0}, 0.30, 0.30);  // two mountains and the runs down them
        slab(board_, {-0.12, -0.9, 1.35}, {-0.12, 1.8, 1.35}, {-0.12, 0.6, 3.2}, {-0.12, 0.6, 3.2}, 0.42, 0.42);
        for (int i = 0; i < 3; ++i) for (int k = 0; k < 4; ++k) {
            const double a = 0.6 + (i - 1) * 0.11 * k, b = 0.6 + (i - 1) * 0.11 * (k + 1), wave = 0.09 * (k % 2 ? 1 : -1);
            bar(board_, {-0.15, a + wave, 3.0 - 0.38 * k}, {-0.15, b - wave, 2.62 - 0.38 * k}, 0.035, 0.035, 0.9, 4);
        }
        cap(board_, -0.55, 0.55, -2.6, 2.6, 3.95, 3.95, 0.35);

        Shape& blank = shapes[BlankSign];  // a wide board on two posts with nothing on it: the words float over it
        for (double y : {-0.95, 0.95}) bar(blank, {0, y, -0.8}, {0, y, 2.35}, 0.08, 0.075, 0.10, 6);
        box(blank, {-0.09, -1.3, 1.15}, {0.03, 1.3, 2.25}, 0.62, 0.8);
        for (double z : {1.15, 2.25}) bar(blank, {-0.08, -1.34, z}, {-0.08, 1.34, z}, 0.045, 0.045, 0.10, 4);
        for (double y : {-1.32, 1.32}) bar(blank, {-0.08, y, 1.12}, {-0.08, y, 2.28}, 0.045, 0.045, 0.10, 4);

        Shape& clock = shapes[Clock];  // on a tall post, with a face to each side
        bar(clock, {0, 0, -0.8}, {0, 0, 5.0}, 0.17, 0.12, 0.08, 8);
        bar(clock, {0, 0, 0.0}, {0, 0, 0.7}, 0.34, 0.24, 0.08, 8);
        box(clock, {-0.72, -0.85, 4.9}, {0.72, 0.85, 6.6}, 0.10, 0.3);
        for (double side : {-1.0, 1.0}) {
            disc(clock, {0.735 * side, 0, 5.75}, {side, 0, 0}, 0.68, 0.93);
            for (int h = 0; h < 12; ++h) { const double t = h * pi / 6; bar(clock, {0.76 * side, 0.52 * std::sin(t), 5.75 + 0.52 * std::cos(t)}, {0.76 * side, 0.62 * std::sin(t), 5.75 + 0.62 * std::cos(t)}, 0.025, 0.025, 0.06, 4); }
            bar(clock, {0.77 * side, 0, 5.75}, {0.77 * side, -0.27 * side, 5.98}, 0.045, 0.035, 0.05, 4);  // ten past ten
            bar(clock, {0.77 * side, 0, 5.75}, {0.77 * side, 0.42 * side, 6.02}, 0.035, 0.025, 0.05, 4);
        }
        cap(clock, -0.95, 0.95, -1.05, 1.05, 6.62, 6.62, 0.4);

        Shape& man = shapes[StoneMan];  // stacked stones with two arms, twice as tall as a rider
        for (double y : {-0.62, 0.62}) box(man, {-0.32, y - 0.27, -0.6}, {0.30, y + 0.27, 1.45}, 0.20 + 0.05 * y, 0.5);
        box(man, {-0.38, -1.05, 1.45}, {0.36, 1.02, 1.85}, 0.26, 0.6);
        box(man, {-0.34, -0.72, 1.85}, {0.33, 0.70, 2.6}, 0.17, 0.5);
        box(man, {-0.36, -1.75, 2.6}, {0.35, 1.85, 2.98}, 0.24, 0.85);
        box(man, {-0.30, -0.42, 2.98}, {0.30, 0.45, 3.65}, 0.16, 0.85);
        cap(man, -0.33, 0.33, -0.46, 0.49, 3.66, 3.66, 0.16);

        Shape& tall = shapes[BigBoard];  // a snowboard of planks, seven metres of it, stood on its tail
        for (int i = 0; i < 14; ++i) {
            const auto half = [](double t) { const double e = std::fabs(2 * t - 1); return 0.62 + 0.20 * e * e - 0.80 * std::pow(std::max(0.0, (e - 0.80) / 0.20), 2.0); };
            const double t0 = i / 14.0, t1 = (i + 1) / 14.0, z0 = -0.5 + 7.6 * t0, z1 = -0.5 + 7.6 * t1, w0 = half(t0), w1 = half(t1), x0 = i > 11 ? 0.10 * (i - 11) : 0, x1 = i > 10 ? 0.10 * (i - 10) : 0;
            slab(tall, {-x0 - 0.05, -w0, z0}, {-x0 - 0.05, w0, z0}, {-x1 - 0.05, w1, z1}, {-x1 - 0.05, -w1, z1}, i == 4 || i == 9 ? 0.85 : i % 2 ? 0.17 : 0.22, 0.14);
        }
        for (double z : {2.5, 4.5}) bar(tall, {-0.10, -0.55, z}, {-0.34, 0.45, z + 0.1}, 0.13, 0.13, 0.07, 6);  // its bindings
        for (double y : {-0.5, 0.5}) bar(tall, {1.7, y, -0.6}, {0.0, 0.6 * y, 3.7}, 0.09, 0.08, 0.09, 5);

        Shape& mast = shapes[Mast];  // nine metres, with a long pennant
        bar(mast, {0, 0, -0.8}, {0, 0, 9}, 0.11, 0.06, 0.08, 7);
        ball(mast, {0, 0, 9.1}, 0.14, 0.14, 0.7, 7);
        for (int i = 0; i < 6; ++i) {
            const auto at = [](double t, double up) { return Vec3{0.18 * std::sin(6 * t), 0.06 + 3.2 * t, 8.75 - 0.35 * t * t - (1 - up) * 1.15 * (1 - t) - 0.55 * t}; };
            const double a = i / 6.0, b = (i + 1) / 6.0;
            slab(mast, at(a, 0), at(b, 0), at(b, 1), at(a, 1), i % 2 ? 0.12 : 0.75, i % 2 ? 0.12 : 0.75);
        }
        for (double a : {0.4, 2.5, 4.6}) bar(mast, {0.05 * std::cos(a), 0.05 * std::sin(a), 6.2}, {2.0 * std::cos(a), 2.0 * std::sin(a), -0.2}, 0.014, 0.014, 0.10, 3);

        // A bush plane, its nose along x. Every part is thin enough to read as metal.
        Shape& plane = shapes[Plane];
        bar(plane, {-0.6, 0, 0}, {1.9, 0, -0.05}, 0.72, 0.62, 0.24, 8);
        bar(plane, {-5.2, 0, 0.42}, {-0.6, 0, 0}, 0.16, 0.72, 0.30, 8);
        bar(plane, {1.9, 0, -0.05}, {2.6, 0, -0.1}, 0.62, 0.30, 0.10, 8);
        bar(plane, {2.6, 0, -0.1}, {2.9, 0, -0.12}, 0.12, 0.05, 0.05, 6);
        slab(plane, {2.72, -0.1, -1.05}, {2.72, 0.12, -1.05}, {2.74, 0.1, 0.0}, {2.74, -0.08, 0.0}, 0.06, 0.06);
        slab(plane, {2.74, -0.08, -0.2}, {2.74, 0.1, -0.2}, {2.55, 0.35, 0.80}, {2.55, 0.15, 0.82}, 0.06, 0.06);  // bent when it stopped
        box(plane, {-0.4, -5.1, 0.70}, {1.05, 5.1, 0.84}, 0.16, 0.34);
        cap(plane, -0.38, 1.0, -4.9, 1.6, 0.95, 0.95, 0.14);
        for (double y : {-1.0, 1.0}) {
            bar(plane, {0.3, 0.6 * y, -0.35}, {0.3, 2.9 * y, 0.72}, 0.05, 0.05, 0.10, 4);
            slab(plane, {0.5, 0.60 * y, 0.05}, {1.2, 0.56 * y, 0.05}, {1.05, 0.54 * y, 0.52}, {0.4, 0.56 * y, 0.55}, 0.03, 0.03);
            slab(plane, {-0.75, 0.63 * y, 0.08}, {0.25, 0.68 * y, 0.05}, {0.2, 0.60 * y, 0.52}, {-0.6, 0.56 * y, 0.52}, 0.03, 0.03);
        }
        slab(plane, {-5.2, 0, 0.4}, {-4.1, 0, 0.5}, {-4.75, 0, 1.85}, {-5.35, 0, 1.9}, 0.12, 0.12);
        box(plane, {-5.25, -1.7, 0.48}, {-4.5, 1.7, 0.55}, 0.14, 0.5);

        // A pair of ribs that nearly meet overhead, and the skull that goes with them, looking along x.
        Shape& rib = shapes[Rib];
        for (double y : {-1.0, 1.0}) {
            Vec3 last{0, 2.35 * y, -0.5};
            for (int i = 1; i <= 7; ++i) {
                const double t = i / 7.0, a = -0.25 + 1.72 * t;
                const Vec3 now{-0.28 * t * t, 2.62 * std::cos(a) * y + 0.12 * y, 0.35 + 2.75 * std::sin(a)};
                bar(rib, last, now, 0.17 - 0.013 * (i - 1), 0.17 - 0.013 * i, 0.62 + 0.03 * i, 6);
                last = now;
            }
        }
        ball(rib, {-0.28, 0, 3.12}, 0.26, 0.20, 0.7, 7);
        Shape& skull = shapes[Skull];
        ball(skull, {0, 0, 0.55}, 0.95, 0.80, 0.70, 10);
        bar(skull, {0.3, 0, 0.55}, {3.6, 0, 0.12}, 0.72, 0.20, 0.72, 8);
        for (double y : {-1.0, 1.0}) {
            ball(skull, {0.42, 0.66 * y, 0.62}, 0.24, 0.20, 0.03, 8);
            bar(skull, {0.1, 0.8 * y, 0.05}, {3.2, 0.62 * y, -0.12}, 0.17, 0.09, 0.66, 5);
        }

        // Courses of cut snow, the way in facing along x.
        Shape& igloo = shapes[Igloo];
        const double big = 1.75;
        for (int i = 0; i < 6; ++i) for (int j = 0; j < 14; ++j) {
            const double a = i * 0.262, b = a + 0.25, t = (j + 0.5 * (i % 2)) * 2 * pi / 14, w = 2 * pi / 14 - 0.035 / std::max(0.2, std::cos(a));
            const auto at = [&](double up, double turn) { return Vec3{big * std::cos(up) * std::cos(turn), big * std::cos(up) * std::sin(turn), big * std::sin(up)}; };
            quad(igloo, at(a, t), at(a, t + w), at(b, t + w), at(b, t), at((a + b) / 2, t + w / 2), 0.70 + 0.12 * chance(i, j + 40));
        }
        ball(igloo, {0, 0, 0}, big * 0.985, big * 0.985, 0.42, 16);  // the joints between the blocks
        for (int i = 0; i < 5; ++i) {
            const double a = i * pi / 5, b = a + pi / 5 - 0.04;
            const auto at = [&](double x, double t, double r) { return Vec3{x, r * std::cos(t), r * std::sin(t)}; };
            quad(igloo, at(1.3, a, 0.72), at(2.5, a, 0.72), at(2.5, b, 0.72), at(1.3, b, 0.72), at(0, (a + b) / 2, 1), 0.74);
            quad(igloo, at(2.5, a, 0.72), at(2.5, b, 0.72), at(2.5, b, 0.5), at(2.5, a, 0.5), {1, 0, 0}, 0.66);
            face(igloo, {2.42, 0, 0}, at(2.42, a, 0.52), at(2.42, b + 0.04, 0.52), {1, 0, 0}, 0.03);
        }

        // Two poles across the hill, with small flags on a slack line between them.
        Shape& flags = shapes[Flags];
        for (double y : {-6.0, 6.0}) bar(flags, {0, y, -0.8}, {0.1, y, 4.2}, 0.07, 0.05, 0.08, 5);
        Vec3 last{0.1, -6, 4.1};
        for (int i = 1; i <= 24; ++i) {
            const double t = i / 24.0;
            const Vec3 now{0.1, -6 + 12 * t, 4.1 - 5.2 * t * (1 - t)};
            bar(flags, last, now, 0.012, 0.012, 0.10, 3);
            const Vec3 blown{0.16 + 0.12 * chance(i, 51), 0.05 * (chance(i, 52) - 0.5), -0.36};
            if (i % 9 != 5) slab(flags, last + (now - last) * 0.12, last + (now - last) * 0.88, last + (now - last) * 0.88 + blown, last + (now - last) * 0.12 + blown, 0.06 + 0.24 * (i % 4), 0.06 + 0.24 * (i % 4));
            last = now;
        }

        // A watchman's cabin on four long legs.
        Shape& post = shapes[Lookout];
        for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) bar(post, {2.2 * x, 2.2 * y, -1.5}, {1.35 * x, 1.35 * y, 9}, 0.17, 0.13, 0.09, 6);
        for (int i = 0; i < 3; ++i) {
            const double z0 = 0.6 + i * 2.8, z1 = z0 + 2.6, w0 = 2.03 - i * 0.227, w1 = w0 - 0.21;
            for (double side : {-1.0, 1.0}) {
                bar(post, {-w0, side * w0, z0}, {w1, side * w1, z1}, 0.05, 0.05, 0.10, 4);
                bar(post, {side * w0, w0, z0}, {side * w1, -w1, z1}, 0.05, 0.05, 0.10, 4);
                bar(post, {-w1, side * w1, z1}, {w1, side * w1, z1}, 0.05, 0.05, 0.10, 4);
                bar(post, {side * w1, -w1, z1}, {side * w1, w1, z1}, 0.05, 0.05, 0.10, 4);
            }
        }
        box(post, {-2.3, -2.3, 9.0}, {2.3, 2.3, 9.14}, 0.09, 0.6);
        box(post, {-1.6, -1.6, 9.14}, {1.6, 1.6, 10.1}, 0.16, 0.2);
        box(post, {-1.5, -1.5, 10.1}, {1.5, 1.5, 10.9}, 0.9, 0.2);  // a lamp is lit
        for (double x : {-1.55, -0.5, 0.5, 1.55}) for (double y : {-1.55, 1.55}) { bar(post, {x, y, 10.1}, {x, y, 10.95}, 0.05, 0.05, 0.07, 4); bar(post, {y, x, 10.1}, {y, x, 10.95}, 0.05, 0.05, 0.07, 4); }
        for (double x : {-1.0, 1.0}) {
            for (double y : {-1.0, 1.0}) bar(post, {2.2 * x, 2.2 * y, 9.1}, {2.2 * x, 2.2 * y, 10.0}, 0.03, 0.03, 0.09, 4);
            bar(post, {2.2 * x, -2.2, 10.0}, {2.2 * x, 2.2, 10.0}, 0.03, 0.03, 0.09, 4);
            bar(post, {-2.2, 2.2 * x, 10.0}, {2.2, 2.2 * x, 10.0}, 0.03, 0.03, 0.09, 4);
        }
        const Vec3 peak{0, 0, 12.4};
        for (int i = 0; i < 4; ++i) {
            const double a = i * pi / 2 + pi / 4, b = a + pi / 2, r = 3.1;
            const Vec3 p{r * std::cos(a), r * std::sin(a), 10.9}, q{r * std::cos(b), r * std::sin(b), 10.9};
            face(post, p, q, peak, p + q, 0.8);
            face(post, p, q, {0, 0, 10.9}, {0, 0, -1}, 0.08);
        }

        // A bell between two posts, with a rope that hangs within reach.
        Shape& bell = shapes[Bell];
        for (double y : {-1.25, 1.25}) { bar(bell, {0, y, -0.8}, {0, y, 3.1}, 0.15, 0.13, 0.09, 6); bar(bell, {0, y * 0.98, 2.2}, {0, y * 0.45, 3.1}, 0.07, 0.07, 0.09, 4); }
        bar(bell, {0, -1.7, 3.2}, {0, 1.7, 3.2}, 0.15, 0.15, 0.09, 6);
        cap(bell, -0.2, 0.2, -1.75, 1.75, 3.48, 3.48, 0.2);
        const double turned[][2] = {{0.12, 3.0}, {0.30, 2.9}, {0.37, 2.6}, {0.41, 2.3}, {0.55, 2.02}, {0.62, 1.95}};
        for (int i = 0; i < 5; ++i) for (int j = 0; j < 12; ++j) {
            const auto at = [&](int k, int n) { const double t = n * 2 * pi / 12; return Vec3{turned[k][0] * std::cos(t), turned[k][0] * std::sin(t), turned[k][1]}; };
            slab(bell, at(i, j), at(i, j + 1), at(i + 1, j + 1), at(i + 1, j), i == 2 ? 0.34 : 0.2, 0.04);
        }
        bar(bell, {0, 0, 2.6}, {0.06, 0, 1.86}, 0.03, 0.08, 0.05, 6);
        bar(bell, {0.06, 0, 1.86}, {0.14, 0.05, 0.75}, 0.018, 0.018, 0.4, 4);

        // What is left of the greatest of them, 5 m across, its top worn level.
        Shape& stump = shapes[Stump];
        const int sides = 18;
        for (int i = 0; i < sides; ++i) {
            const auto rim = [&](int k, double r, double z) { const double t = k * 2 * pi / sides, w = r * (1 + 0.05 * std::sin(k * 2.1) + 0.03 * std::sin(k * 5.3)); return Vec3{w * std::cos(t), w * std::sin(t), z}; };
            const int j = (i + 1) % sides;
            const Vec3 out = rim(i, 1, 0) + rim(j, 1, 0);
            quad(stump, rim(i, 3.3, -0.8), rim(j, 3.3, -0.8), rim(j, 2.6, 0.5), rim(i, 2.6, 0.5), out, 0.07 + 0.08 * chance(i, 61));
            quad(stump, rim(i, 2.6, 0.5), rim(j, 2.6, 0.5), rim(j, 2.45, 1.4), rim(i, 2.45, 1.4), out, 0.09 + 0.08 * chance(i, 62));
            for (int k = 0; k < 5; ++k) quad(stump, rim(i, 2.45 - 0.49 * k, 1.4), rim(j, 2.45 - 0.49 * k, 1.4), rim(j, 1.96 - 0.49 * k, 1.4), rim(i, 1.96 - 0.49 * k, 1.4), {0, 0, 1}, k % 2 ? 0.62 : 0.74);
        }

        // A fallen giant, rotted out from end to end. It lies along x, and there is room to ride through.
        Shape& hollow = shapes[Hollow];
        for (int i = 0; i < 16; ++i) {
            const double a = -0.55 + i * (pi + 1.1) / 16, b = a + (pi + 1.1) / 16, mid = (a + b) / 2;
            const auto at = [&](double x, double t, double r) { return Vec3{x, r * std::cos(t), 0.9 + r * std::sin(t)}; };
            const double x0 = -7.5 - 0.7 * chance(i, 65), x1 = 7.5 + 0.9 * chance(i, 66);
            quad(hollow, at(x0, a, 2.75), at(x1, a, 2.6), at(x1, b, 2.6), at(x0, b, 2.75), {0, std::cos(mid), std::sin(mid)}, mid > 1.0 && mid < 2.1 ? 0.8 : 0.08 + 0.09 * chance(i, 67));
            quad(hollow, at(x0, a, 2.25), at(x1, a, 2.15), at(x1, b, 2.15), at(x0, b, 2.25), {0, -std::cos(mid), -std::sin(mid)}, 0.05 + 0.04 * chance(i, 68));
            quad(hollow, at(x0, a, 2.75), at(x0, b, 2.75), at(x0, b, 2.25), at(x0, a, 2.25), {-1, 0, 0}, 0.45);
            quad(hollow, at(x1, a, 2.6), at(x1, b, 2.6), at(x1, b, 2.15), at(x1, a, 2.15), {1, 0, 0}, 0.45);
        }
        for (int i = 0; i < 5; ++i) bar(hollow, {-5.0 + 2.6 * i, (i % 2 ? 1.6 : -1.6), 2.9}, {-4.4 + 2.6 * i, (i % 2 ? 3.4 : -3.2), 4.0 + 0.6 * chance(i, 69)}, 0.16, 0.03, 0.08, 5);

        // A rowing boat, held where the water froze.
        Shape& boat = shapes[Boat];
        const auto side = [](double x) { return 0.72 * std::sqrt(std::max(0.0, 1 - std::pow(std::fabs(x) / 2.1, 2.4))); };
        for (int i = 0; i < 10; ++i) for (double y : {-1.0, 1.0}) {
            const double x0 = -2.0 + 0.4 * i, x1 = x0 + 0.4, s0 = 0.55 + 0.05 * x0 * x0, s1 = 0.55 + 0.05 * x1 * x1;
            slab(boat, {x0, side(x0) * y, s0}, {x1, side(x1) * y, s1}, {x1, 0.62 * side(x1) * y, -0.1}, {x0, 0.62 * side(x0) * y, -0.1}, 0.13, 0.2);
            quad(boat, {x0, 0.8 * side(x0) * y, 0.27}, {x1, 0.8 * side(x1) * y, 0.27}, {x1, 0, 0.32}, {x0, 0, 0.32}, {0, 0, 1}, 0.8);  // snowed half full
            bar(boat, {x0, side(x0) * y, s0}, {x1, side(x1) * y, s1}, 0.035, 0.035, 0.07, 4);
        }
        for (double x : {-0.8, 0.5}) box(boat, {x - 0.13, -0.68, 0.44}, {x + 0.13, 0.68, 0.49}, 0.12, 0.35);
        bar(boat, {-0.3, 0.5, 0.52}, {1.3, 1.9, 0.12}, 0.025, 0.025, 0.12, 4);
        bar(boat, {1.3, 1.9, 0.12}, {1.75, 2.28, 0.04}, 0.07, 0.06, 0.12, 4);

        // An upright piano, the keys facing along x, and a stool.
        Shape& piano = shapes[Piano];
        box(piano, {-0.35, -0.78, -0.1}, {0.02, 0.78, 1.28}, 0.05, 0.1);
        box(piano, {0.02, -0.78, 0.62}, {0.34, 0.78, 0.74}, 0.05, 0.05);
        box(piano, {0.05, -0.68, 0.74}, {0.33, 0.68, 0.755}, 0.8, 0.88);
        for (int i = 0; i < 26; ++i) if (i % 7 != 2 && i % 7 != 6) box(piano, {0.05, -0.655 + i * 0.05, 0.755}, {0.21, -0.63 + i * 0.05, 0.775}, 0.02, 0.02);
        for (double y : {-0.7, 0.7}) bar(piano, {0.28, y, -0.1}, {0.28, y, 0.62}, 0.045, 0.045, 0.06, 5);
        cap(piano, -0.38, 0.05, -0.82, 0.82, 1.42, 1.42, 0.16);
        slab(piano, {0.03, -0.28, 0.92}, {0.03, 0.22, 0.92}, {-0.0, 0.22, 1.24}, {-0.0, -0.28, 1.24}, 0.85, 0.85);  // the music still on it
        bar(piano, {0.95, 0.05, -0.2}, {0.95, 0.05, 0.42}, 0.05, 0.05, 0.08, 5);
        bar(piano, {0.95, 0.05, 0.42}, {0.95, 0.05, 0.48}, 0.2, 0.2, 0.08, 9);
        ball(piano, {0.95, 0.05, 0.48}, 0.18, 0.09, 0.8, 9);
    }

    // ---------- land ----------
    // Coarse steps far from the run, finer beside it. A lip tucked under the hill's edge hides the join.
    void buildLand() {
        const double x1 = course.length + hillBeyond, step = std::max(7.0, std::min(15.0, (course.length + 170) / 110));
        std::vector<double> xs{-hillBehind - 60, -hillBehind - 30}, sides;
        const int n = int(std::ceil((x1 + hillBehind) / step));
        for (int i = 0; i <= n; ++i) xs.push_back(-hillBehind + (x1 + hillBehind) * i / n);
        for (double past = 10; past <= farEnd - hillBeyond + 0.1; past += 14) xs.push_back(x1 + past);
        for (double out : {0.0, 3.0, 7.0, 12.0, 18.0, 25.0, 33.0, 42.0, 52.0, 63.0, 75.0, 88.0, 102.0, 117.0, 133.0, 160.0, 190.0, 225.0, 260.0}) sides.push_back(hillSide + out);

        const auto grid = [&](const std::vector<double>& gx, const std::vector<double>& gy, int lipX, int lipY) {
            const unsigned first = unsigned(landMesh.vertices.size()), row = unsigned(gy.size());
            grids_.push_back({gx, gy});
            for (size_t i = 0; i < gx.size(); ++i)
                for (size_t j = 0; j < gy.size(); ++j) {
                    const bool lip = int(i) == lipX || int(j) == lipY;
                    addLand(gx[i], gy[j], lip ? 0.6 : 0);
                    if (i && j) {
                        const unsigned a = first + unsigned(i - 1) * row + unsigned(j - 1);
                        for (unsigned k : {a, a + 1, a + row, a + 1, a + row + 1, a + row}) landMesh.indices.push_back(k);
                    }
                }
        };
        std::vector<double> left(sides.rbegin(), sides.rend()), right{hillSide - 0.5}, middle;
        for (double& y : left) y = -y;
        left.push_back(-hillSide + 0.5);
        right.insert(right.end(), sides.begin(), sides.end());
        if (!course.fold.empty()) {  // it can be seen from above and on end, so it goes on until it is lost in the distance
            for (double out = 310; out <= wideOut; out += 50) { left.insert(left.begin(), -hillSide - out); right.push_back(hillSide + out); }
            std::vector<double> back;
            for (double x = -endless; x < xs.front() - 10; x += 40) back.push_back(x);
            xs.insert(xs.begin(), back.begin(), back.end());
            for (double past = farEnd - hillBeyond + 40; past <= endless; past += 40) xs.push_back(x1 + past);
        }
        grid(xs, left, -1, int(left.size()) - 1);
        grid(xs, right, -1, 0);
        for (int j = 0; j <= 12; ++j) middle.push_back(-hillSide + j * hillSide / 6);
        std::vector<double> after{x1 - 0.5}, before;
        for (double x : xs) if (x > x1 - 1e-6) after.push_back(x); else if (x < -hillBehind + 1e-6) before.push_back(x);
        before.push_back(-hillBehind + 0.5);
        grid(after, middle, 0, -1);
        grid(before, middle, int(before.size()) - 1, -1);
    }
    void addLand(double x, double y, double lower) {
        const double e = 1.5;
        const Vec3 up{(land(x - e, y) - land(x + e, y)) / (2 * e), (land(x, y - e) - land(x, y + e)) / (2 * e), 1};
        const double k = 1 / length(up);
        landMesh.vertices.push_back({float(x), float(y), float(land(x, y) - lower), float(up.x * k), float(up.y * k), float(k), 0.8f});
    }

    // ---------- lifts ----------
    void buildLifts() {
        for (const Lift& l : course.lifts()) {
            chairs_ += l.chairs;
            const double yaw = std::atan2(l.uy, l.ux), across = l.rx * -l.uy + l.ry * l.ux > 0 ? 1 : -1;
            for (const Lift::Tower& t : l.towers) placements[Tower].push_back({t.x, t.y, t.cable - towerHeight, yaw, 1, 0});
            for (double side : {-0.5, 0.5}) {
                const int pieces = int(l.length / 7);
                for (int i = 0; i < pieces; ++i) {
                    const double a = l.length * i / pieces, b = l.length * (i + 1) / pieces, y = side * cableApart;
                    bar(cable, {l.xAt(a, y), l.yAt(a, y), l.cableAt(a)}, {l.xAt(b, y), l.yAt(b, y), l.cableAt(b)}, 0.035, 0.035, 0.05, 3);
                }
            }
            // The wheels, each on its post. The front of the shape looks along the lift.
            const auto stand = [&](Kind kind, double up, double aside, double z, double turned) { placements[kind].push_back({l.xAt(up, aside), l.yAt(up, aside), z, turned, 1, 0}); };
            stand(Station, 0, 0, l.cableAt(0) - Lift::low, yaw);
            stand(Station, l.length, 0, l.cableAt(l.length) - Lift::low, yaw + pi);
            if (!l.open) continue;
            const auto snow = [&](double up, double aside) { return course.mountain ? course.hill(l.xAt(up, aside), l.yAt(up, aside)) : land(l.xAt(up, aside), l.yAt(up, aside)); };
            const double lane = cableApart / 2;
            stand(Entrance, 21, lane, snow(21, lane), yaw + pi);
            // Ropes lead in from both sides of the gate and close the far side.
            const auto fenceIn = [&](double u0, double a0, double u1, double a1) {
                const int n = std::max(1, int(std::hypot(u1 - u0, a1 - a0) / 2.4 + 0.5));
                for (int i = 0; i < n; ++i) {
                    const double t = (i + 0.5) / n, u = u0 + (u1 - u0) * t, a = a0 + (a1 - a0) * t;
                    const double run = std::hypot(u1 - u0, a1 - a0), du = (u1 - u0) / run, da = (a1 - a0) / run;
                    const double tilt = std::atan((snow(u + du * 1.2, a + da * 1.2) - snow(u - du * 1.2, a - da * 1.2)) / 2.4);
                    placements[Rope].push_back({l.xAt(u, a), l.yAt(u, a), snow(u, a), yaw + across * std::atan2(da, du), 1, tilt});
                }
            };
            fenceIn(20.5, lane + 3.3, 9, lane + 2.6);
            fenceIn(20.5, lane - 3.0, 14, 0);
            fenceIn(20.5, lane + 3.6, 27, lane + 8.5);
        }
    }

    // ---------- what stands where ----------
    void place(Kind kind, double x, double y, double yaw, double scale, double tilt, double sink = 0) {
        placements[kind].push_back({x, y, drawnLand(x, y) - sink, yaw, scale, tilt});
    }

    // Broken lengths of fence just outside the run, and a marker pole at its edge every so often.
    void buildFences() {
        if (course.remote()) return;
        for (int side : {-1, 1}) {
            for (double x = 6 + 20 * chance(side + 4, 90); x < course.length; ) {
                const int id = int(x), panels = 5 + int(8 * chance(id, 91));
                for (int i = 0; i < panels && x < course.length; ++i, x += 2.4) {
                    const double y = side * (course.halfWidth + 1.4 + 1.1 * noise(x / 17, side + 60));
                    if (byLift(x, y, 1.5)) continue;
                    const double slope = (land(x + 1.2, y) - land(x - 1.2, y)) / 2.4;
                    place(Fence, x, y, 0.06 * (chance(int(x * 3), 92) - 0.5), 1, std::atan(slope));
                }
                x += 20 + 50 * chance(id, 93);
            }
            for (double x = 12; x < course.length; x += 24) place(Marker, x, side * course.halfWidth, 0, 1, 0.08 * (chance(int(x), 94 + side) - 0.5));
        }
    }

    // The longest course gets more beside it, or it would be bare.
    double longer() const { return std::max(1.0, course.length / 2500); }

    // A post where another way parts from the line, in the wedge between the two.
    void putSigns() {
        for (const Way& w : course.ways()) {
            if (!w.sign || w.carved) continue;  // the resort puts none up for a line that riders made
            const double x = course.parts(w) + 4, side = w.line(x) < course.trackCentre(x) ? -1 : 1;
            place(Signpost, x, course.trackCentre(x) + side * (course.trackHalf(x) + 1.2), 0, 1, 0, 0.05);
        }
    }


    // A tree for every trunk the course has the rider steer round.
    void plantRun() {
        int i = 0;
        for (const Feature& f : course.features) {
            if (f.kind != Feature::Trunk) continue;
            const double x = (f.x0 + f.x1) / 2, y = (f.y0 + f.y1) / 2;
            const TrunkLook look = lookOfTrunk(++i, f);
            trees.push_back({x, y, land(x, y) - 0.05, 2 * pi * chance(i, 951), look.size, look.kind});
        }
    }

    // How far over `z` the top of the highest rock at a spot is, or 0 where there is none.
    double climb(double x, double y, double z) const {
        double top = 0;
        for (Kind kind : {RockLow, RockTall, RockSplit})
            for (const Placement& p : placements[kind]) {
                if (std::hypot(x - p.x, y - p.y) > 2 * p.scale) continue;
                // The spot as the rock's own shape has it. Rocks lean so little that it is left out.
                const double c = std::cos(p.yaw), s = std::sin(p.yaw), u = ((x - p.x) * c + (y - p.y) * s) / p.scale, v = ((y - p.y) * c - (x - p.x) * s) / p.scale;
                const Shape& rock = shapes[kind];
                for (size_t i = 0; i + 2 < rock.indices.size(); i += 3) {
                    const auto &q0 = rock.vertices[rock.indices[i]], &q1 = rock.vertices[rock.indices[i + 1]], &q2 = rock.vertices[rock.indices[i + 2]];
                    const double whole = double(q1.x - q0.x) * (q2.y - q0.y) - double(q2.x - q0.x) * (q1.y - q0.y);
                    if (std::fabs(whole) < 1e-9) continue;
                    const double a = ((u - q0.x) * (q2.y - q0.y) - (q2.x - q0.x) * (v - q0.y)) / whole, b = ((q1.x - q0.x) * (v - q0.y) - (u - q0.x) * (q1.y - q0.y)) / whole;
                    if (a >= 0 && b >= 0 && a + b <= 1) top = std::max(top, p.z + p.scale * (q0.z + a * (q1.z - q0.z) + b * (q2.z - q0.z)) - z);
                }
            }
        return top;
    }

    // The boulders on the run, and the rock faces of its ledges.
    void layRocks() {
        int i = 0;
        for (const Feature& f : course.features) {
            if (f.kind != Feature::Boulder || !f.drawn) continue;
            const double x = (f.x0 + f.x1) / 2, y = (f.y0 + f.y1) / 2, size = (f.x1 - f.x0) / 2;
            ++i;
            place(chance(i, 960) < 0.6 ? RockLow : RockSplit, x, y, 2 * pi * chance(i, 961), size * 1.05, 0.2 * (chance(i, 962) - 0.5), 0.1 * size);
        }
        for (const Ledge& e : course.ledges()) if (!e.crag && e.spill <= 0)
            for (double y = e.y0 + 1; y < e.y1 - 1; ) {
                const double tall = e.tall(y), k = chance(++i, 963);
                const Kind kind = k < 0.4 ? RockSplit : k < 0.75 ? RockTall : RockLow;
                const double top = kind == RockTall ? 1.95 : kind == RockSplit ? 1.2 : 0.9, size = std::max(0.35, tall / top * (0.95 + 0.12 * chance(i, 964)));
                // Its back lies in the snow behind the lip, so only the face shows.
                const double x = e.lip(y) + e.face() - 0.55 * size, foot = land(e.lip(y) + e.face() + 0.3, y);
                if (tall > 0.35) placements[kind].push_back({x, y, foot - 0.05, 2 * pi * chance(i, 965), size, 0});
                y += std::max(0.5, 1.1 * size);
            }
        // Under the brow of a tall pillow the snow has a gap, where the boulder shows. It says from far off that there is a drop.
        for (const Pillow& p : course.pillows()) for (double v = -0.75 * p.half; p.high > 1.55 && v < 0.8 * p.half; v += 1.3) {
            if (chance(++i, 966) < 0.3) continue;
            const double size = 0.24 * p.high * (0.8 + 0.5 * chance(i, 967)), x = p.brow(v) + 0.72 * p.face(), y = p.y + v + 0.5 * chance(i, 968);
            placements[chance(i, 969) < 0.5 ? RockSplit : RockLow].push_back({x, y, land(x + 0.3, y) - 0.25 * size, 2 * pi * chance(i, 970), size, 0});
        }
    }

    // Tries a spot in every cell of a grid. Clumps come from a slow noise, and the woods thicken away from the run.
    void buildTrees() {
        if (course.treeless()) return;
        const double from = -30, to = course.length + 215, across = 160;
        const double cell = std::max(6.5, std::sqrt((to - from) * across * 2 / (2000 * longer())));
        for (int side : {-1, 1})
            for (double x = from; x < to; x += cell)
                for (double out = 0; out < across; out += cell) {
                    const int a = int((x - from) / cell) + (side + 1) * 700, b = int(out / cell);
                    const double tx = x + cell * chance(a, b + 100), off = course.halfWidth + 3.5 + out + cell * chance(a, b + 200), ty = side * off;
                    if (byLift(tx, ty, 3)) continue;
                    if (off > hillSide + (course.fold.empty() ? 154 : 48)) continue;  // on land that folds clothe() goes on from there
                    const double clump = 0.72 * noise(tx / 38 + 7, ty / 30) + 0.28 * noise(tx / 13, ty / 13 + 60), deep = smooth(out / 70);
                    if (chance(a, b + 300) > (course.remote() ? 0.8 : 0) && chance(a, b + 300) > wooded(countryAt(tx, ty), tx, off - hillSide, ty > 0) * (0.25 + 0.6 * deep) * smooth((clump - 0.50 + 0.07 * deep + (course.fold.empty() ? 0 : 0.12)) * 7)) continue;
                    const double luck = chance(a, b + 400), young = 0.55 - 0.5 * smooth(out / 25);
                    const int kind = luck > 0.965 ? 4 : luck < young ? 3 : int(3 * chance(a, b + 500));
                    trees.push_back({tx, ty, drawnLand(tx, ty) - 0.1, 2 * pi * chance(a, b + 600), 0.8 + 0.5 * chance(a, b + 700) + 0.25 * deep, kind});
                }
        if (!course.fold.empty()) return;  // its slopes hang over the rider, and clothe() covers them
        // More between those as far as the woods beside a run are thick (see Thicket), but only as many as that country has.
        Thicket stand;
        for (const TreePlace& t : trees) stand.add(t.x, t.y);
        for (int side : {-1, 1})
            for (int i = 0; from + i * Thicket::step < course.length + 60; ++i)
                for (int j = 0; j * Thicket::step < Thicket::none; ++j) {
                    const int a = i * 2 + (side > 0), b = j + 5000;
                    const double x = from + Thicket::step * (i + chance(a, b)), off = course.halfWidth + 2.5 + Thicket::step * (j + chance(a, b + 1000)), y = side * off;
                    const double back = course.offRuns(x, y), near = Thicket::near(back), some = near * Thicket::share * Thicket::clump(x, y), luck = chance(a, b + 2000);
                    if (luck >= some || byLift(x, y, 3) || luck >= some * std::min(1.0, wooded(countryAt(x, y), x, off - hillSide, side > 0)) || !stand.room(x, y)) continue;
                    stand.add(x, y);
                    const double pick = chance(a, b + 3000);
                    trees.push_back({x, y, drawnLand(x, y) - 0.1, 2 * pi * chance(a, b + 4000), (0.8 + 0.5 * chance(a, b + 5000)) * Thicket::taller(back), pick > 0.975 ? 4 : pick < 0.2 ? 3 : int(3 * chance(a, b + 6000))});
                }
    }

    // The far mountains of land that folds: rock where they are steep, and woods on whatever is not. The woods are thousands
    // of plain dark spikes in one mesh, which costs next to nothing.
    void clothe() {
        const double x0 = -endless, x1 = course.length + hillBeyond + endless;
        for (int side : {-1, 1}) {
            for (int i = 0; x0 + i * 26 < x1; ++i) for (int j = 0; 230 + j * 26 < wideOut; ++j) {
                const auto at = [&](int a, int b) { const double x = x0 + a * 26 + 13 * (chance(a, b + side * 3000 + 9000) - 0.5), y = side * (hillSide + 230 + b * 26 + 13 * (chance(a + 7, b + side * 3000 + 9000) - 0.5)); return Vec3{x, y, drawnLand(x, y)}; };
                const Vec3 a = at(i, j), b = at(i + 1, j), c = at(i, j + 1), d = at(i + 1, j + 1);
                const auto rock = [&](const Vec3& p, const Vec3& q, const Vec3& r) {
                    Vec3 n = cross(q - p, r - p);
                    n = n * (1 / std::max(1e-9, length(n)));
                    if (n.z < 0) n = n * -1.0;
                    if (n.z > 0.80 - 0.25 * noise(p.x / 60, p.y / 60 + 200)) return;
                    const Vec3 off = n * 1.6;
                    face(cable, p + off, q + off, r + off, {0, 0, 1}, 0.10 + 0.22 * noise(p.x / 21, q.y / 17 + 220));
                };
                rock(a, b, c);
                rock(b, d, c);
            }
            for (int i = 0; x0 + i * 10 < x1; ++i) for (int j = 0; j < 90; ++j) {
                const double y0 = 45 + 8.0 * j + 0.075 * j * j, x = x0 + (i + chance(i, j + side * 200 + 8000)) * 10, y = side * (hillSide + y0 + 10 * chance(i, j + side * 200 + 8400));
                if (y0 > wideOut - 20 || chance(i, j + side * 200 + 8800) > smooth((0.65 * noise(x / 90, y / 70 + 240) + 0.35 * noise(x / 27, y / 27 + 260) - 0.45) * 12)) continue;
                const Vec3 foot{x, y, drawnLand(x, y) - 0.5};
                if (std::fabs(drawnLand(x, y + 6) - foot.z) > 6) continue;
                if (y0 > 420 && chance(i, j + side * 200 + 9900) > 0.55) continue;
                const double tall = 7.5 + 5.5 * chance(i, j + side * 200 + 9200), wide = (y0 > 420 ? 0.34 : 0.25) * tall, turned = 6.28 * chance(i, j + side * 200 + 9600);
                const int tiers = y0 < 260 ? 3 : 1;  // those that are ever seen from close by have branches in steps
                for (int t = 0; t < tiers; ++t) {
                    const double low = tall * t * 0.27, high = t + 1 == tiers ? tall : low + 0.52 * tall, out = wide * (1 - 0.27 * t);
                    Vec3 round[3];
                    for (int k = 0; k < 3; ++k) round[k] = foot + Vec3{out * std::cos(turned + t * 1.05 + 2.094 * k), out * std::sin(turned + t * 1.05 + 2.094 * k), low};
                    for (int k = 0; k < 3; ++k) face(cable, round[k], round[(k + 1) % 3], foot + Vec3{0, 0, high}, (round[k] + round[(k + 1) % 3]) * 0.5 - foot, 0.09 + 0.07 * k);
                }
            }
        }
    }

    // The faces of the cliffs: rock in steps with snow on the ledges, broken by gullies. They hide the steep snow behind them.
    void buildCrags() {
        constexpr double wide = 3.6;
        constexpr int rows = 13;
        constexpr double ledge = 0.47;  // snow, as grey as the land about it
        for (int side : {0, 1}) {
            const auto stands = [&](double x) { const Beside b = beside(x, side); return (b.now == Cliffs ? 1 - b.on : 0) + (b.next == Cliffs ? b.on : 0); };
            // How far the rock stands out of the snow: at the ends and beside a gully it dives under, so that no edge shows.
            // Each step ends somewhere else.
            const auto bare = [&](double x, int k) {
                x += 26 * (noise(x / 40, k / 2 * 1.3 + side * 5.0 + 110) - 0.5);
                return smooth(std::min((stands(x) - 0.45) / 0.45, (noise(x / 13, side * 3.0 + 80) - 0.22) / 0.16));
            };
            const auto at = [&](int i, int k) {
                const double x = i * wide + 1.6 * (chance(i, k + 1300) - 0.5), foot = cliffFoot(x, side), away = side ? 1 : -1;
                const double low = drawnLand(x, away * (hillSide + foot - 3)) - 1.5, high = drawnLand(x, away * (hillSide + foot + 11)) + 0.3;
                const int step = k / 2;  // up, then back along a ledge
                const double t = std::min(1.0, (step + (k % 2 ? 0.94 : 0)) / (rows / 2 + 0.0)), rough = noise(x / 11, step * 0.8 + side * 7.0 + 50) - 0.5;
                const double out = foot - 3.5 + 12.5 * step / (rows / 2) + (k % 2 ? 0.5 : 0) + (k == rows - 1 ? 1.5 : 5.5 * rough + 2.6 * (chance(i, k + 1350) - 0.5));
                const double up = low + (high - low) * t + (k && k < rows - 1 ? 9.0 * (noise(x / 12, step * 0.6 + 60.0) - 0.5) + 1.4 * (chance(i, step + 1380) - 0.5) : 0);
                const double under = std::min(up, drawnLand(x, away * (hillSide + out)) - 1.5);
                return Vec3{x, away * (hillSide + out), under + (up - under) * bare(x, k)};
            };
            std::vector<Vec3> last, next(rows);  // a column of corners, and the one after it
            for (int i = int(-hillBehind / wide); i * wide < course.length + hillBeyond; ++i) {
                const double x = i * wide;
                if (std::max(stands(x - 15), stands(x + 15)) <= 0.4) { last.clear(); continue; }
                if (last.empty()) for (int k = 0; k < rows; ++k) last.push_back(at(i, k));
                for (int k = 0; k < rows; ++k) next[size_t(k)] = at(i + 1, k);
                for (int k = 0; k + 1 < rows; ++k) {
                    if (std::max({bare(x, k), bare(x + wide, k), bare(x, k + 1), bare(x + wide, k + 1)}) <= 0) continue;
                    const Vec3 a = last[size_t(k)], b = next[size_t(k)], c = last[size_t(k + 1)], d = next[size_t(k + 1)], out{0, side ? -1.0 : 1.0, 0.6};
                    const double tone = k % 2 ? ledge : 0.05 + 0.20 * noise(x / 9, k * 1.7 + 90) + 0.16 * chance(i, k + 1400);
                    face(cable, a, b, c, out, tone);
                    face(cable, b, d, c, out, k % 2 ? ledge : tone * (0.4 + 0.9 * chance(i, k + 1500)));
                }
                std::swap(last, next);
            }
        }
    }

    // The rock of a tall cliff: big slabs between beds that dip to one side, no two as far out as each other, with cracks across them and snow on their
    // ledges. Most have one flat face and hard edges. About three in ten, in patches, have crumbled into small broken faces with snow blown into them.
    // All of one kind looked like crumpled paper, or like masonry. Every face stays well inside what cliffReach and cliffBlocks allow, or it hides the
    // rider (test_kenny seen).
    void buildRock(const Ledge& e, int salt) {
        constexpr double dip = -0.55, deep = 3;
        const double cosine = std::cos(dip), sine = std::sin(dip), yMid = (e.y0 + e.y1) / 2, longest = (e.y1 - e.y0) / 2 + 6;
        const auto within = [&](double y) { return std::max(e.y0 + 0.05, std::min(e.y1 - 0.05, y)); };
        const auto low = [&](double y) { return course.hill(e.lip(within(y)) + e.face() + 0.7, y) - 0.5; };
        const auto high = [&](double y) { return std::max(course.hill(e.lip(within(y)) - 0.3, y) - 0.15, low(y) + 0.1); };
        // How far out the rock stands at most, and where it would be without its blocks.
        const auto wall = [&](double y, double z, double more) {
            const double from = low(y), t = std::max(0.0, std::min(1.0, (z - from) / std::max(0.5, high(y) - from)));
            return e.lip(within(y)) + 0.1 + 0.4 * e.face() * (1 - t) + std::min(1.0, e.tall(within(y)) / 3) * (cliffReach(e, salt, y, t) + more * cliffBlocks * (1 - 0.6 * t));
        };
        const double zMid = low(yMid);
        const auto mix = [](double a, double b, double t) { return a + (b - a) * t; };
        int row = 0;
        for (double b = -longest * std::fabs(sine) - 9, next; b < longest * std::fabs(sine) + 24; b = next, ++row) {
            const double r = chance(row, 3000 + salt), thick = mix(0.5, 2.1, r * r), ledge = 0.5 * chance(row, 3010 + salt);
            next = b + thick;
            double s = -longest * 1.3 - 3 * chance(row, 3020 + salt);
            for (int n = 0; s < longest * 1.3; ++n) {
                const int id = 1000 * row + n + 50000 * salt;
                const auto L = [&](int k) { return chance(id, 3100 + k); };
                const double wide = mix(0.8, 4.2, std::pow(L(1), 1.5)), from = s, v0 = b;
                s += wide;
                const auto place = [&](double u, double v) {  // across and up, for a share of the block's width and thickness
                    const double along = from + 0.015 + (wide - 0.03) * u + 0.9 * (L(5) - 0.5) * (v - 0.5), up = v0 + 0.01 + (thick - 0.02) * v;
                    return std::pair{yMid + along * cosine - up * sine, zMid + along * sine + up * cosine};
                };
                const auto [my, mz] = place(0.5, 0.5);
                if (my <= e.y0 || my >= e.y1 || e.tall(my) < 0.35 || mz < low(my) - 1.6 || mz > high(my) - 0.2) continue;
                // One flat face, turned a little to either side and up or down.
                const double w0 = wall(my, mz, 0), acrossBy = 0.5 * (wall(my + 1, mz, 0) - wall(my - 1, mz, 0)) + 0.5 * (L(3) - 0.5), upBy = 0.5 * (wall(my, mz + 1, 0) - wall(my, mz - 1, 0)) - 0.45 * (L(4) - 0.35);
                double stands = (ledge + 0.9 * L(2)) * cliffBlocks * std::min(1.0, e.tall(my) / 4);
                const auto flat = [&](double u, double v) { const auto [y, z0] = place(u, v); const double z = std::min(z0, high(y)); return Vec3{w0 + stands + acrossBy * (y - my) + upBy * (z - mz), y, z}; };
                double over = 0;
                for (int k = 0; k < 35; ++k) { const Vec3 p = flat(k % 7 / 6.0, k / 7 / 4.0); over = std::max(over, p.x + 0.03 - wall(p.y, p.z, 0.65)); }
                stands -= over;
                const Vec3 out{1, 0, 0}, mid = flat(0.5, 0.5);
                const double bare = 0.11 + 0.25 * L(6) * L(6) + 0.07 * L(9);
                // Patches of it have crumbled, and lone slabs among the others.
                const bool crumbled = 0.75 * noise(my / 3.4, mz / 2.6 + 410 + 9 * salt) + 0.25 * L(20) > 0.60;
                // Its outline, with a corner or two knocked off.
                std::vector<std::pair<double, double>> ring;
                for (int k = 0; k < 4; ++k) {
                    const double u = k == 1 || k == 2, v = k >= 2, cut = !crumbled && L(11 + k) < 0.45 ? 0.12 + 0.3 * L(15 + k) : 0;
                    if (cut == 0) { ring.push_back({u, v}); continue; }
                    const std::pair<double, double> side{u, v + (v > 0 ? -1 : 1) * std::min(0.6, 1.3 * cut)}, level{u + (u > 0 ? -1 : 1) * cut, v};
                    ring.push_back(u == v ? side : level); ring.push_back(u == v ? level : side);
                    Vec3 corner = flat(u, v);
                    corner.x -= 0.25 + 0.5 * cut;
                    face(cable, flat(side.first, side.second), flat(level.first, level.second), corner, {1, 0, v > 0 ? 0.5 : -0.5}, 0.85 * bare);
                }
                const auto stain = [&](const Vec3& p) { return bare * (0.60 + 0.80 * noise(p.y / 0.9 + 70, p.z / 0.8 + 90)); };
                const int count = int(ring.size());
                for (int k = 0; k < count; ++k) {  // what one sees of its sides
                    const Vec3 p = flat(ring[size_t(k)].first, ring[size_t(k)].second), q = flat(ring[size_t((k + 1) % count)].first, ring[size_t((k + 1) % count)].second), in{deep, 0, 0};
                    quad(cable, p, q, q - in, p - in, {0, (p.y + q.y) / 2 - mid.y, (p.z + q.z) / 2 - mid.z}, 0.8 * bare);
                    if (!crumbled) face(cable, p, q, mid, out, stain(p), stain(q), stain(mid));
                }
                if (crumbled) {
                    const int us = std::max(2, int(wide / 0.38)), vs = std::max(2, int(thick / 0.36));
                    const auto rough = [&](int i, int k) {
                        const bool rim = i == 0 || k == 0 || i == us || k == vs;
                        const auto luck = [&](int c) { return chance(id + 7 * i, 3200 + 40 * c + k) - 0.5; };
                        Vec3 p = flat((i + (rim ? 0 : 0.6 * luck(0))) / us, (k + (rim ? 0 : 0.6 * luck(1))) / vs);
                        p.x -= rim ? 0.05 : 0.22 + 0.44 * luck(2);
                        return p;
                    };
                    const auto white = [&](int i, int k) {  // where snow has blown in: on what lies back, thinning out at its rim
                        const Vec3 p = rough(i, k);
                        Vec3 facing = cross(rough(std::min(us, i + 1), k) - rough(std::max(0, i - 1), k), rough(i, std::min(vs, k + 1)) - rough(i, std::max(0, k - 1)));
                        facing = facing * ((facing.x < 0 ? -1 : 1) / std::max(1e-9, length(facing)));
                        return smooth((facing.z + 0.05) / 0.3) * smooth((noise(p.y / 1.1, p.z / 0.7 + 340 + salt) - 0.55) / 0.10);
                    };
                    for (int i = 0; i < us; ++i) for (int k = 0; k < vs; ++k) {
                        const auto side = [&](int i0, int k0, int i1, int k1, int i2, int k2, int c) {
                            const double tone = bare * (0.55 + 0.9 * chance(id + 7 * i, 3400 + 2 * k + c));
                            const auto shade = [&](int a, int d) { return mix(tone, 0.95, white(a, d)); };
                            face(cable, rough(i0, k0), rough(i1, k1), rough(i2, k2), {1, 0, 0.3}, shade(i0, k0), shade(i1, k1), shade(i2, k2));
                        };
                        if (chance(id + 7 * i, 3300 + k) < 0.5) side(i, k, i + 1, k, i, k + 1, 0), side(i + 1, k, i + 1, k + 1, i, k + 1, 1);
                        else side(i, k, i + 1, k, i + 1, k + 1, 0), side(i, k, i + 1, k + 1, i, k + 1, 1);
                    }
                }
                // Cracks are thin black pieces just in front of it: one along most of its lower edge, and some across, which end in the middle of the stone.
                const auto crack = [&](double u0, double a0, double u1, double a1, double broad, int c) {
                    constexpr int pieces = 4;
                    const auto point = [&](int k, double edge) {
                        const double t = double(k) / pieces, bend = k == 0 || k == pieces ? 0 : 0.16 * (chance(id, 3500 + 9 * c + k) - 0.5), w = broad * (1 - 0.8 * t) * edge;
                        const double du = (u1 - u0) * wide, dv = (a1 - a0) * thick, far_ = std::max(0.01, std::hypot(du, dv));
                        Vec3 p = flat(std::max(0.0, std::min(1.0, u0 + (u1 - u0) * t - (bend + w) * dv / far_ / wide)), std::max(0.0, std::min(1.0, a0 + (a1 - a0) * t + (bend + w) * du / far_ / thick)));
                        p.x += 0.02;
                        return p;
                    };
                    for (int k = 0; k < pieces; ++k) quad(cable, point(k, -0.5), point(k + 1, -0.5), point(k + 1, 0.5), point(k, 0.5), out, 0.015);
                };
                if (!crumbled) {
                    if (L(30) < 0.7) crack(0, 0.02, 0.6 + 0.4 * L(31), 0.02, 0.09, 0);
                    if (L(32) < 0.6) crack(1, 1, 0.99, 0.1, 0.07, 1);
                    for (int c = 0, most = int(0.8 + 0.85 * wide + 0.9 * L(33)); c < most; ++c) {
                        const auto M = [&](int k) { return chance(id, 3600 + 10 * c + k); };
                        if (M(0) < 0.55) { const double u = (c + 0.2 + 0.6 * M(1)) / most, v = M(2) < 0.5; crack(u, v, u + 0.5 * (M(3) - 0.3) * thick / wide, v > 0 ? 1 - 0.35 - 0.65 * M(4) : 0.35 + 0.65 * M(4), 0.035 + 0.04 * M(5), 2 + c); }
                        else { const double v = 0.15 + 0.7 * M(1), left = M(2) < 0.5; crack(left > 0 ? 0 : 1, v, left > 0 ? 0.25 + 0.6 * M(3) : 0.75 - 0.6 * M(3), v + 0.14 * (M(4) - 0.5), 0.03 + 0.04 * M(5), 2 + c); }
                    }
                }
                // Snow on the ledge that its top makes, more of them toward the end that runs out in the slope. Its rim is hard, as on real rock.
                if (L(7) + 0.9 * (noise(my / 3.1, mz / 2.2 + 540) - 0.5) + 0.25 * smooth((my - e.y1 + 9) / 9) < 0.47 || mz + thick / 2 > high(my) - 0.3) continue;
                const Vec3 p = flat(0.02, 1), q = flat(0.98, 1);
                const int parts = std::max(1, int(std::hypot(p.y - q.y, p.z - q.z) / 0.45 + 0.5));
                const auto lies = [&](int k, int across) {
                    const double end = smooth(3.0 * std::min(k, parts - k) / parts), d = (0.5 + L(8)) * (0.35 + 0.9 * chance(id + k, 3700)) * (0.35 + 0.65 * end), heap = 0.05 + 0.2 * d;
                    const Vec3 at = p + (q - p) * (double(k) / parts);
                    const double back[] = {0.02 + 0.12 * chance(id + k, 3710), 0.06, 0.5 * d, 1.5 * d + 0.3}, up[] = {-0.03, heap, heap + 0.24 * d, heap + 0.85 * d};
                    return Vec3{at.x - back[across], at.y, at.z + up[across]};
                };
                for (int k = 0; k < parts; ++k) for (int c = 0; c < 3; ++c) quad(cable, lies(k, c), lies(k + 1, c), lies(k + 1, c + 1), lies(k, c + 1), {0.3, 0, 1}, c ? 0.97 : 0.9);
            }
        }
    }

    // A tall cliff across a run (Ledge::crag): the rock, and along the edge a round roll of snow that the wind has built out into the air. The
    // roll hangs past where the hill drops, so that it hides the ground's own edge. Riders fly over it, and nobody can stand on it.
    void buildCliffs() {
        int salt = 0;
        for (const Ledge& e : course.ledges()) {
            ++salt;
            if (!e.crag) continue;
            buildRock(e, salt);
            const int columns = int((e.y1 - e.y0) / 0.28);
            const auto across = [&](int i) { return e.y0 + (e.y1 - e.y0) * i / columns; };
            if (e.kick > 0) {  // the little kicker: dug snow is whiter than what the wind has packed, and darker where the shovel cut it. Clods of it lie about
                constexpr double step = 0.16;
                const auto heap = [&](int i, int k) { const double y = e.kickAt + (i - 11) * step, past = std::min(-0.01, (k - 16) * step); return Vec3{e.lip(y) + past, y, course.hill(e.lip(y) + past, y) + 0.015}; };
                const auto shade = [&](int i, int k) { const double y = e.kickAt + (i - 11) * step, past = std::min(-0.01, (k - 16) * step), beyond = std::fabs(y - e.kickAt - 0.12 * std::sin(1.7 * past)) - Ledge::kickHalf; return (beyond > 0 ? 0.62 : 0.93) + 0.12 * (chance(40 * i + k, 2450 + salt) - 0.5); };
                for (int i = 0; i < 22; ++i) for (int k = 0; k < 16; ++k) {
                    const double y = e.kickAt + (i - 10.5) * step, past = (k - 15.5) * step;
                    if (e.wedge(past, y) < 0.02) continue;
                    face(cable, heap(i, k), heap(i + 1, k), heap(i, k + 1), {0, 0, 1}, shade(i, k), shade(i + 1, k), shade(i, k + 1));
                    face(cable, heap(i + 1, k), heap(i + 1, k + 1), heap(i, k + 1), {0, 0, 1}, shade(i + 1, k), shade(i + 1, k + 1), shade(i, k + 1));
                }
                for (int i = 0; i < 22; ++i) {  // its front, cut off straight
                    const auto low = [&](int j) { Vec3 p = heap(j, 16); p.z -= std::max(0.0, e.wedge(0, p.y)) + 0.05; p.x += 0.03; return p; };
                    if (e.wedge(0, e.kickAt + (i - 10.5) * step) < 0.02) continue;
                    face(cable, heap(i, 16), heap(i + 1, 16), low(i), {1, 0, 0}, 0.55, 0.62, 0.5); face(cable, heap(i + 1, 16), low(i + 1), low(i), {1, 0, 0}, 0.62, 0.5, 0.5);
                }
                for (int i = 0; i < 11; ++i) {
                    const double y = e.kickAt + (i % 2 ? 1 : -1) * (1.75 + 1.3 * chance(i, 2460 + salt)), x = e.lip(y) - 0.3 - 2.9 * chance(i, 2461 + salt), r = 0.07 + 0.09 * chance(i, 2462 + salt);
                    const Vec3 mid{x, y, course.hill(x, y)};
                    const auto ring = [&](int j, double wide, double up) { const double t = 2 * pi * (j % 6) / 6 + i, out = wide * r * (0.75 + 0.5 * chance(6 * i + j % 6, 2463 + salt)); return mid + Vec3{out * std::cos(t), out * std::sin(t), up * r * (0.8 + 0.4 * chance(6 * i + j % 6, 2465 + salt))}; };
                    for (int j = 0; j < 6; ++j) {
                        const Vec3 a = ring(j, 1.1, -0.3), b = ring(j + 1, 1.1, -0.3), c = ring(j, 0.75, 0.75), d = ring(j + 1, 0.75, 0.75), out = (a + b) * 0.5 - mid;
                        const double dark = 0.5 + 0.3 * chance(6 * i + j, 2464);
                        face(cable, a, b, c, out, dark, dark, 0.8); face(cable, b, d, c, out, dark, 0.8, 0.8); face(cable, c, d, mid + Vec3{0, 0, 0.95 * r}, {0, 0, 1}, 0.93);
                    }
                }
            }
            // The roll: back over the snow it grew from, far out over the edge, round, and in under itself. Thick, and never as thick for long.
            constexpr int round = rollRound;
            const auto roll = [&](int i, int k) {
                const double y = across(i), size = rollSize(e, salt, y);
                const double x = e.lip(y) + rollShape[k][0] * (k < 2 ? 1 : size), from = std::min(x, e.lip(y) - 0.35);
                return Vec3{x, y, course.hill(from, y) - e.wedge(from - e.lip(y), y) + rollShape[k][1] * size};  // a kicker stands on it
            };
            for (int i = 0; i < columns; ++i) for (int k = 0; k + 1 < round; ++k) {
                if (std::min(e.tall(across(i)), e.tall(across(i + 1))) < 0.6) continue;
                const Vec3 a = roll(i, k), b = roll(i + 1, k), c = roll(i, k + 1), d = roll(i + 1, k + 1);
                quad(cable, a, b, d, c, k < 4 ? Vec3{0.2, 0, 1} : k < 8 ? Vec3{1, 0, 0.1} : Vec3{0.2, 0, -1}, k < 6 ? 0.97 : k < 8 ? 0.9 : 0.78);
            }
        }
    }

    // Keeps which part of `cable` was made by it, for `stones`.
    template <class Make> void noting(const Make& make) { const size_t from = cable.indices.size(); make(); hard_.push_back({from, cable.indices.size()}); }
    std::vector<std::pair<size_t, size_t>> hard_;

    // The open edges beside a run: a face of rock over the steep snow, which it follows closely enough to ride and fall on.
    void buildBrinks() {
        for (const Brink& b : course.brinks()) {
            if (!b.cliff()) continue;
            const double wide = b.deep > 40 ? 3.4 : 2.2;
            const int rows = b.deep > 40 ? 13 : 7;
            const double close = b.deep > 40 ? 1.7 : 1;  // rows closer together at the top of a wide face, where the ground rolls over, or the snow would show between them in slivers
            const auto at = [&](int i, int k) {
                const double x = b.x0 + i * wide + 0.9 * (chance(i, k + 1700) - 0.5), t = std::pow(k / (rows - 1.0), close);
                const double out = b.off + 0.3 + (b.face + 0.4) * t + (k && k < rows - 1 ? 0.7 * (chance(i, k + 1720) - 0.5) : 0.8 * (noise(x / 6, k + 130.0) - 0.5));
                const double y = course.trackCentre(x) + b.side * (course.trackHalf(x) + out);
                const double bare = smooth(std::min((b.share(x) - 0.12) / 0.2, (noise(x / 15, b.side * 3.0 + 140 + 0.35 * k) - 0.2) / 0.15));
                // The coarse grid that the snow is drawn with stands in teeth along a wall this high. The rock lies over them, from the last flat snow on.
                if (b.lost && k < rows - 1) return Vec3{x, y - (k ? 0 : b.side * 0.5), k ? course.hill(x, y - b.side * 1.1) + 0.1 + 0.5 * noise(x / 4, k * 0.9 + 150) * std::min(1.0, k / 4.0) : course.hill(x, y - b.side * 0.5) - 0.04};
                return Vec3{x, y, course.hill(x, y) - 0.7 + (k == 0 || k == rows - 1 ? 0.25 : 1.0 + 0.9 * noise(x / 4, k * 0.9 + 150)) * bare};
            };
            for (int i = 0; b.x0 + (i + 1) * wide < b.x1; ++i)
                for (int k = 0; k + 1 < rows; ++k) {
                    const Vec3 p = at(i, k), q = at(i + 1, k), r = at(i, k + 1), s = at(i + 1, k + 1), out{0, double(b.side), 0.6};
                    if (b.share(p.x) < 0.1) continue;
                    const double tone = 0.05 + 0.20 * noise(p.x / 7, k * 1.7 + 160) + 0.14 * chance(i, k + 1740);
                    face(cable, p, q, r, out, tone);
                    face(cable, q, s, r, out, tone * (0.4 + 0.9 * chance(i, k + 1760)));
                }
        }
    }

    // The end of a sawn trunk.
    static void disc(Shape& s, const Vec3& mid, const Vec3& out, double r, double tone) {
        const Vec3 way = out * (1 / length(out)), u = [&] { const Vec3 c = cross(way, std::fabs(way.z) > 0.8 ? Vec3{1, 0, 0} : Vec3{0, 0, 1}); return c * (1 / length(c)); }(), v = cross(way, u);
        const auto rim = [&](int i) { const double t = i * 2 * pi / 11; return mid + u * (r * std::cos(t)) + v * (r * std::sin(t)); };
        for (int i = 0; i < 11; ++i) face(s, mid, rim(i), rim(i + 1), way, tone);
    }

    // What shows of the small things along a run that isn't snow: rock, bark, and the roof of a tunnel.
    void buildBits() {
        int n = 0;
        for (const Bit& b : course.bits()) {
            ++n;
            const auto at = [&](double a, double off) { Vec3 p; b.spot(a, off, p.x, p.y); p.z = course.hill(p.x, p.y); return p; };
            // Bare rock along a face that starts at `from`: pieces lie in the drift, so only the face shows, and a shoulder at each side.
            const auto face_ = [&](double from, int salt) {
                int i = salt;
                for (double off = -b.half - 0.5; off < b.half + 0.6; ++i) {
                    const double lip = from + b.edge(off), tall = std::max(0.25, at(lip - 0.03, off).z - at(lip + b.face() + 0.1, off).z - 0.05), k = chance(n * 40 + i, 2200);
                    const Kind kind = k < 0.6 ? RockSplit : RockLow;
                    const double size = std::max(0.3, tall / (kind == RockSplit ? 1.2 : 0.9) * (0.96 + 0.1 * chance(n * 40 + i, 2201)));
                    const Vec3 foot = at(lip + b.face() + 0.15, off), p = at(lip + b.face() - 0.55 * size, off);
                    placements[kind].push_back({p.x, p.y, foot.z - 0.05, 2 * pi * chance(n * 40 + i, 2202), size, 0});
                    off += std::max(0.45, 1.05 * size);
                }
            };
            // The bare front of a log that lies across at `from`, from one side to the other. Its top is where the snow's is. Torn roots at its thick end and stubs of branches at the other, unless it was sawn.
            const auto across = [&](double from, double o0, double o1, double r, double end0, double end1, bool sawn, int salt) {
                Vec3 p, q;
                b.spot(from + 0.1, o0, p.x, p.y); b.spot(from + 0.1, o1, q.x, q.y);
                const double in0 = o0 + end0 * (o0 < o1 ? 1 : -1), in1 = o1 - end1 * (o0 < o1 ? 1 : -1);  // where the drift is as high as the log
                const Vec3 u = at(from - 0.05, in0), v = at(from - 0.05, in1);
                const double rises = (v.z - u.z) / std::fabs(in1 - in0);
                p.z = u.z - r + 0.05 - rises * end0; q.z = v.z - r + 0.05 + rises * end1;
                bar(cable, p, q, sawn ? r : 1.12 * r, sawn ? 0.97 * r : 0.8 * r, 0.10, 8);
                const Vec3 way = (q - p) * (1 / length(q - p));
                if (sawn) { for (const auto& [mid, out] : {std::pair{p, way * -1}, {q, way}}) disc(cable, mid + out * 0.01, out, 0.96 * r, 0.42); return; }
                for (int k = 0; k < 9; ++k) {
                    const double t = 2 * pi * (k + 0.6 * chance(salt * 10 + k, 2211)) / 9, out = r * (1.9 + 1.4 * chance(salt * 10 + k, 2212));
                    const Vec3 side = cross(way, {0, 0, 1}) * std::cos(t) + Vec3{0, 0, 1} * std::sin(t);
                    bar(cable, p + way * 0.25, p + side * out - way * 0.15, 0.4 * r, 0.05, 0.07 + 0.05 * chance(salt * 10 + k, 2213), 4);
                }
                for (int k = 0; k < 4; ++k) {
                    const Vec3 root = q - way * (0.15 + 0.35 * k), side = cross(way, {0, 0, 1}) * (k % 2 ? 1.0 : -1.0) + Vec3{0, 0, 0.5 + chance(salt * 10 + k, 2214)};
                    bar(cable, root, root + side * (0.35 + 0.4 * chance(salt * 10 + k, 2215)) + way * 0.2, 0.05, 0.015, 0.09, 4);
                }
            };
            if (b.kind == Bit::Rock) {
                // The drift is thin on its top, and bare in places. That, and the rock beside it (Course::show), is what shows from above.
                for (int k = 0; k < 6; ++k) {
                    const double a = -0.3 - 1.5 * chance(n * 10 + k, 2230), off = b.half * (-0.9 + 0.36 * k + 0.3 * (chance(n * 10 + k, 2231) - 0.5)), r = 0.18 + 0.3 * chance(n * 10 + k, 2232);
                    const auto rim = [&](int j) { const double t = j % 11 * 2 * pi / 11, out = r * (0.75 + 0.5 * chance(n * 110 + k * 11 + j % 11, 2233)); return at(std::min(-0.02, a + 0.8 * out * std::cos(t)), off + 1.4 * out * std::sin(t)) + Vec3{0, 0, 0.035}; };
                    const Vec3 mid = at(a, off) + Vec3{0, 0, 0.09};
                    for (int j = 0; j < 11; ++j) face(cable, mid, rim(j), rim(j + 1), {0, 0, 1}, 0.07 + 0.14 * chance(n * 110 + k * 11 + j, 2234));
                }
                face_(0, 0);
            } else if (b.kind == Bit::Ledge) {
                face_(0, 0);
                if (b.form == 1) face_(Bit::stair, 20);
            } else if (b.kind == Bit::Log) {
                const double r = 0.17 + 0.22 * b.high, end = b.half + 0.8, root = chance(n, 2210) < 0.5 ? -1 : 1;
                switch (b.form) {
                case Bit::Leaning:  // its thick end is up on its own root
                    across(0, b.hand * end, -b.hand * end, r, 0.9, 0.9, false, n);
                    break;
                case Bit::Stack: {  // three trunks from the forest road, cut to length
                    const double w = 0.27 * b.high + 0.02;
                    across(0, -b.half - 0.3, b.half + 0.3, w, 0.5, 0.5, true, n);
                    for (double front : {-0.05, 0.05 + 1.7 * w}) {
                        Vec3 p, q;
                        b.spot(front, -b.half - 0.45, p.x, p.y); b.spot(front, b.half + 0.2, q.x, q.y);
                        const Vec3 u = at(-0.05, -b.half + 0.2), v = at(-0.05, b.half - 0.2);
                        const double down = 2.65 * w, rises = (v.z - u.z) / (2 * b.half - 0.4);
                        p.z = u.z - down - 0.65 * rises; q.z = v.z - down + 0.4 * rises;
                        bar(cable, p, q, w, 0.97 * w, 0.08, 8);
                        const Vec3 way = (q - p) * (1 / length(q - p));
                        disc(cable, p - way * 0.01, way * -1, 0.95 * w, 0.4); disc(cable, q + way * 0.01, way, 0.95 * w, 0.4);
                    }
                    break;
                }
                case Bit::Sawn: across(0, -b.half - 0.1, b.half + 0.1, 0.5 * b.high + 0.06, 0.2, 0.2, true, n); break;
                case Bit::Pair:
                    across(0, -end * root, end * root, r, 0.9, 0.9, false, n);
                    across(Bit::apart, end * root, -end * root, 0.9 * r, 0.9, 0.9, false, n + 500);
                    break;
                case Bit::Snapped:  // a rider's width of snow between the halves
                    across(0, -end, -0.75, r, 0.9, 0.55, false, n);
                    across(0, end, 0.75, r, 0.9, 0.55, false, n + 500);
                    break;
                default: across(0, -end * root, end * root, r, 0.9, 0.9, false, n);
                }
            } else if (b.kind == Bit::Beam) {
                // Its top is where the board rides, and level from side to side.
                const auto top = [&](double a, double off) { Vec3 p = at(std::max(0.2, a), 0); const Vec3 on = p; b.spot(a, off, p.x, p.y); p.z = on.z + b.stands(a) + (a < 0.2 ? (on.z - at(1.2, 0).z) * (0.2 - a) : 0); return p; };
                const double from = -0.35, to = b.length() + 0.1;
                const Vec3 side = [&] { Vec3 p, q; b.spot(0, 0, p.x, p.y); b.spot(0, 1, q.x, q.y); p.z = q.z = 0; return q - p; }(), up{0, 0, 1};
                if (b.form == Bit::Planks) {  // a footbridge that lost its railings: planks across two beams
                    for (double out : {-0.55, 0.55}) bar(cable, top(from, out * b.half) - up * 0.16, top(to, out * b.half) - up * 0.16, 0.09, 0.09, 0.07, 4);
                    for (double a = from; a < to - 0.1; a += 0.26) {
                        const double l = b.half + 0.08 * chance(n * 90 + int(a * 4), 2225), r = b.half + 0.08 * chance(n * 90 + int(a * 4), 2226), tone = 0.2 + 0.16 * chance(n * 90 + int(a * 4), 2227), z = 0.004;
                        const Vec3 p = top(a, -l) + up * z, q = top(a, r) + up * z, u = top(a + 0.23, r) + up * z, v = top(a + 0.23, -l) + up * z, thick = up * 0.07;
                        quad(cable, p, q, u, v, up, tone);
                        quad(cable, v, u, u - thick, v - thick, u - q, 0.6 * tone);
                        quad(cable, p, v, v - thick, p - thick, side * -1, 0.6 * tone);
                        quad(cable, q, u, u - thick, q - thick, side, 0.6 * tone);
                    }
                    for (double a : {1.5, 0.5 * to, to - 0.4}) for (double out : {-0.55, 0.55}) { const Vec3 p = top(a, out * b.half) - up * 0.2; bar(cable, p, p - up * (b.stands(a) + 0.2), 0.09, 0.09, 0.07, 5); }
                } else {
                    const int trunks = b.form == Bit::Twin ? 2 : 1;
                    const double r = (b.half + 0.05) / trunks;
                    for (int t = 0; t < trunks; ++t) {
                        const double off = trunks == 1 ? 0 : (t ? 0.5 : -0.5) * b.half * 1.04;
                        const int parts = b.form == Bit::Bowed || b.form == Bit::Kinked || b.form == Bit::Rising ? 10 : 1;
                        const auto thin = [&](double k) { return r * (1 - 0.08 * k); };
                        for (int i = 0; i < parts; ++i) {
                            const double k0 = double(i) / parts, k1 = double(i + 1) / parts, a0 = from + (to - from) * k0, a1 = from + (to - from) * k1;
                            const Vec3 p = top(a0, off), q = top(a1, off);
                            bar(cable, p - up * thin(k0), q - up * thin(k1), thin(k0), thin(k1), 0.10, 10);
                            // Boards have worn a pale stripe along its top.
                            quad(cable, p + up * 0.004 - side * (0.45 * r), p + up * 0.004 + side * (0.45 * r), q + up * 0.004 + side * (0.42 * r), q + up * 0.004 - side * (0.42 * r), up, 0.45);
                        }
                        disc(cable, top(to, off) - up * thin(1) + (top(to, off) - top(to - 0.1, off)) * 0.1, top(to, off) - top(to - 0.1, off), 0.95 * thin(1), 0.4);
                        for (int k = 0; k < 5; ++k) {
                            const double a = 0.9 + 1.5 * k, s_ = trunks == 1 ? (k % 2 ? 1.0 : -1.0) : (t ? 1.0 : -1.0);
                            const Vec3 on = top(a, off) - up * r, out = side * s_ + Vec3{0, 0, 0.1 - 0.4 * chance(n * 10 + k + 5 * t, 2220)};
                            bar(cable, on, on + out * (r + 0.25 + 0.35 * chance(n * 10 + k + 5 * t, 2221)), 0.06, 0.015, 0.08, 4);
                        }
                    }
                    if (b.form == Bit::Rising) { const Vec3 p = top(b.length() - 0.9, 0) - up * (1.6 * r); bar(cable, p - side * 0.7, p + side * 0.7, 0.18, 0.18, 0.08, 8); for (double s_ : {-0.45, 0.45}) bar(cable, p + side * s_, p + side * (1.3 * s_) - up * b.stands(b.length() - 0.9), 0.11, 0.13, 0.07, 6); }  // on a trestle
                }
            } else if (b.kind == Bit::Stump) {
                for (int k = 0; k < (b.form == 1 ? 3 : 1); ++k) {
                    const double a = k * Bit::hop;
                    const Vec3 top = at(a - 0.05, 0), foot = at(a + b.face() + 0.1, 0), mid{(top.x + foot.x) / 2, (top.y + foot.y) / 2, top.z + 0.01};
                    const double r = b.half + 0.1;
                    bar(cable, {mid.x, mid.y, foot.z - 0.25}, {mid.x, mid.y, mid.z}, 1.2 * r, r, 0.09, 11);
                    disc(cable, {mid.x, mid.y, mid.z + 0.005}, {0, 0, 1}, 0.97 * r, 0.46);
                    disc(cable, {mid.x, mid.y, mid.z + 0.01}, {0, 0, 1}, 0.55 * r, 0.36);
                    for (int j = 0; j < 5; ++j) {  // roots
                        const double t = 2 * pi * (j + 0.5 * chance(n * 50 + 10 * k + j, 2241)) / 5;
                        bar(cable, {mid.x, mid.y, foot.z + 0.1}, {mid.x + 2 * r * std::cos(t), mid.y + 2 * r * std::sin(t), foot.z - 0.15}, 0.4 * r, 0.06, 0.08, 5);
                    }
                }
            } else if (b.kind == Bit::Tunnel) buildTunnel(b, n);
        }
    }
    // Snow over rock, open at both ends. The hill has the floor, the sides of the cuts that lead to it and the knoll around.
    void buildTunnel(const Bit& b, int n) {
        constexpr int along = 13, round = 10;
        const double w = b.half - 0.08;  // a little inside the snow, which is drawn coarser from afar
        const auto world = [&](double a, double off, double up) { Vec3 p; b.spot(a, off, p.x, p.y); p.z = course.bare(p.x, p.y) - b.at(a, off) + up; return p; };  // up over the hill without it
        const auto inner = [&](int i, int k) {  // the rock overhead, from the snow on the left to that on the right
            const double a = Bit::mouth + (0 - Bit::mouth) * i / along + (i && i < along ? 0 : 0.5 * (chance(n * 20 + k, 2300 + i) - 0.5)), t = pi * k / round, rough = k && k < round ? -0.16 * chance(n * 20 + i, 2320 + k) : 0;
            const double floor = b.floor(a), tall = b.top(a, 0) - 0.4 - floor;
            return world(a, -(w + rough) * std::cos(t), floor - 0.3 * (k == 0 || k == round) + tall * std::pow(std::max(0.0, std::sin(t)), 0.6) - (k && k < round ? 0.22 * chance(n * 20 + i, 2340 + k) : 0));
        };
        const auto outer = [&](int i, int k) {  // and the snow on top of it, a little wider than the way through
            const double a = Bit::mouth + (0 - Bit::mouth) * i / along + (i == 0 ? -0.25 : i == along ? 0.25 : 0), off = -(b.half + 1.5) * std::cos(pi * k / round);
            return world(a, off, b.top(a, off) + 0.05);
        };
        for (int i = 0; i < along; ++i) for (int k = 0; k < round; ++k) {
            const double tone = 0.05 + 0.13 * chance(n * 400 + i * round + k, 2360);
            const Vec3 a = inner(i, k), c = inner(i + 1, k), d = inner(i + 1, k + 1), e = inner(i, k + 1), mid = world(Bit::mouth * (1 - (i + 0.5) / along), 0, 0.8 + b.floor(Bit::mouth * (1 - (i + 0.5) / along)));
            face(cable, a, c, d, mid - a, tone);
            face(cable, a, d, e, mid - a, tone + 0.05);
            quad(cable, outer(i, k), outer(i + 1, k), outer(i + 1, k + 1), outer(i, k + 1), {0, 0, 1}, 0.86);
        }
        for (int i : {0, along}) {
            const Vec3 out = (world(i ? 1 : Bit::mouth - 1, 0, 0) - world(i ? 0 : Bit::mouth, 0, 0)) + Vec3{0, 0, 0.2};
            for (int k = 0; k < round; ++k) {
                const double tone = 0.08 + 0.16 * chance(n * 50 + k, 2380 + i);
                face(cable, inner(i, k), inner(i, k + 1), outer(i, k + 1), out, tone);
                face(cable, inner(i, k), outer(i, k + 1), outer(i, k), out, tone * 1.4);
            }
            for (int k = 1; k < round; ++k) for (int j = 0; j < 2; ++j) if (chance(n * 50 + k, 2400 + 2 * i + j) < 0.6) {  // icicles
                const Vec3 from = inner(i, k) + (inner(i, k + 1) - inner(i, k)) * (0.5 * j);
                bar(cable, from + Vec3{0, 0, 0.05}, from - Vec3{0, 0, 0.18 + 0.4 * chance(n * 50 + k, 2420 + i + j)}, 0.05, 0.005, 0.72, 5);
            }
        }
    }

    // The roof of a cavern (Layout.h): rock below and the hill's own snow on top. The hill has its floor and its sides, which get a lining of
    // rock here. Built while its way in is still shut, so everything is measured from the cavern and not from the ground.
    void buildCavern() {
        const Cavern& c = course.cavern();
        if (!c.any()) return;
        constexpr int round = 14;
        const double from = c.mouth() + 0.05, to = c.x1 - 0.05;
        const int along = int((to - from) / 2.2);
        const auto wide = [&](double x) { return course.trackHalf(x) + c.wall + 1.2; };
        const auto top = [&](double x, double y) { const double in = std::max(from, std::min(to, x)); return course.bare(in, y) + course.roofOver(in, y); };
        const auto over = [&](int i, int k, bool snow) {
            const double t = 2.0 * k / round - 1, edge = i == 0 ? -0.5 - 1.2 * chance(k, 2501) + 1.5 * t * t : i == along ? 0.8 * chance(k, 2502) - 1.2 * t * t : snow ? 0 : 0.9 * (chance(i * 20 + k, 2503) - 0.5);
            const double x = from + (to - from) * i / along + edge, y = course.trackCentre(x) + t * wide(x);
            if (snow) return Vec3{x, y, top(x, y) - (x < c.x0 + 38 ? 0.06 : -0.03)};  // under the lid until that has gone
            const double hang = (k && k < round) ? 1.1 * chance(i * 20 + k, 2504) * chance(i * 20 + k, 2505) + 0.7 * noise(x / 9, y / 5 + 300) : 0;
            return Vec3{x, y, top(x, y) - c.thick * (i == 0 || i == along ? 0.75 : 1) - 1.5 * std::pow(std::fabs(t), 3) - hang};
        };
        const auto floor = [&](double x, double off) { return top(x, course.trackCentre(x) + off) - c.at(x, std::fabs(off) - course.trackHalf(x), off > 0 ? 1 : -1); };
        for (int i = 0; i < along; ++i) for (int k = 0; k < round; ++k) {
            const double tone = 0.05 + 0.10 * chance(i * round + k, 2510) + 0.05 * noise(i / 3.0, k / 2.0 + 310);
            const Vec3 a = over(i, k, false), b = over(i + 1, k, false), d = over(i + 1, k + 1, false), e = over(i, k + 1, false);
            face(cable, a, b, d, {0, 0, -1}, tone);
            face(cable, a, d, e, {0, 0, -1}, tone * 1.3);
            quad(cable, over(i, k, true), over(i + 1, k, true), over(i + 1, k + 1, true), over(i, k + 1, true), {0, 0, 1}, 0.82);
        }
        for (int i : {0, along}) for (int k = 0; k < round; ++k) {  // where it has broken off: snow over rock
            const Vec3 out{i ? 1.0 : -1.0, 0, 0.1}, a = over(i, k, false), b = over(i, k + 1, false), d = over(i, k, true), e = over(i, k + 1, true), m = a + (d - a) * (0.45 + 0.2 * chance(k, 2511 + i)), n = b + (e - b) * (0.45 + 0.2 * chance(k + 1, 2511 + i));
            const double tone = 0.07 + 0.14 * chance(k, 2512 + i);
            face(cable, a, b, n, out, tone);
            face(cable, a, n, m, out, tone * 1.4);
            quad(cable, m, n, e, d, out, 0.80);
        }
        for (int i = 0; i <= along; i += i == 0 || i == along - 1 ? 1 : 2) for (int k = 2; k < round - 1; ++k) {  // icicles, most at both ends
            const bool end = i == 0 || i == along;
            for (int j = 0; j < (end ? 3 : 1); ++j) if (chance(i * 60 + k * 3 + j, 2515) < (end ? 0.75 : 0.22)) {
                const Vec3 at = over(i, k, false) + (over(i, k + 1, false) - over(i, k, false)) * (j / 3.0);
                bar(cable, at + Vec3{0, 0, 0.08}, at - Vec3{0, 0, 0.25 + (end ? 0.9 : 0.5) * chance(i * 60 + k * 3 + j, 2516)}, 0.07, 0.005, 0.70, 5);
            }
        }
        // The sides. They start a little up the wall, where nobody rides, and lean in with it.
        constexpr int rows = 4;
        for (int hand : {-1, 1}) {
            const auto side = [&](int i, int k) {
                const double x = from - 14 + (to - from + 44) * i / (along + 26), t = 0.34 + 0.62 * k / rows, rough = 0.5 * (chance(i * 9 + k, 2520 + hand) - 0.3);
                const double out = course.trackHalf(x) + c.wall * t - rough * (k ? 1 : 0), y = course.trackCentre(x) + hand * out;
                return Vec3{x, y, floor(x, hand * out) + (k ? 0.25 + 0.4 * chance(i * 9 + k, 2530 + hand) : -0.15)};
            };
            for (int i = 0; i < along + 26; ++i) for (int k = 0; k < rows; ++k) {
                const Vec3 a = side(i, k), b = side(i + 1, k), d = side(i + 1, k + 1), e = side(i, k + 1), in{0, -double(hand), 0.35};
                if (c.down(a.x) < 2.2) continue;
                const double tone = 0.05 + 0.13 * chance(i * 9 + k, 2540 + hand);
                face(cable, a, b, d, in, tone);
                face(cable, a, d, e, in, tone * 1.35);
            }
        }
        for (const Feature& f : course.features) {  // what it stands on
            const double x = (f.x0 + f.x1) / 2, y = (f.y0 + f.y1) / 2, r = (f.x1 - f.x0) / 2, off = y - course.trackCentre(x);
            if (f.kind != Feature::Boulder || f.drawn || !c.roofed(x)) continue;
            constexpr int sides = 8, tiers = 6;
            const double low = floor(x, off) - 0.3, high = top(x, y) - 0.9;
            const int n = int(x);
            const auto rim = [&](int i, int k) {
                const double t = double(k) / tiers, turn = 2 * pi * (i % sides) / sides + 0.25 * chance(n + k, 2550), wideAt = r * (0.92 + 0.9 * std::pow(std::fabs(2 * t - 0.9), 2.4)) * (0.85 + 0.3 * chance(n * 10 + (i % sides) + 90 * k, 2551));
                return Vec3{x + wideAt * std::cos(turn), y + wideAt * std::sin(turn), low + (high - low) * t};
            };
            for (int i = 0; i < sides; ++i) for (int k = 0; k < tiers; ++k) {
                const Vec3 a = rim(i, k), b = rim(i + 1, k), d = rim(i + 1, k + 1), e = rim(i, k + 1), out = a + d - Vec3{2 * x, 2 * y, a.z + d.z};
                const double tone = 0.08 + 0.15 * chance(n * 10 + i + 90 * k, 2552);
                face(cable, a, b, d, out, tone);
                face(cable, a, d, e, out, tone * 1.3);
            }
        }
    }

    // The walls of the gaps that cut through a run, of the same rock. They stand a little inside the gap, clear of the coarse grid that the snow is drawn with.
    void buildNotches() {
        for (const Notch& n : course.notches()) for (int far : {0, 1}) {
            constexpr double wide = 1.3;
            constexpr int rows = 6;
            const double half = course.trackHalf(n.x) + 3 + 0.6 * n.past, middle = course.trackCentre(n.x);
            const auto at = [&](int i, int k) {
                const double y = middle - half + i * wide + (k ? 0.5 * (chance(i, k + 1800) - 0.5) : 0), t = k / (rows - 1.0);
                const double edge = far ? n.to(y) : n.from(y), into = far ? -1 : 1, x = edge + into * (0.4 + 0.2 * t + (k ? 0.35 * (chance(i, k + 1820 + 40 * far) - 0.3) : 0));
                const double top = course.hill(edge - into * 0.05, y), low = course.hill((n.from(y) + n.to(y)) / 2, y);
                return Vec3{x, y, top - 0.12 + (low - top) * t};
            };
            for (int i = 0; (i + 1) * wide < 2 * half; ++i) for (int k = 0; k + 1 < rows; ++k) {
                const Vec3 p = at(i, k), q = at(i + 1, k), r = at(i, k + 1), s = at(i + 1, k + 1), out{far ? -1.0 : 1.0, 0, 0.3};
                if (p.z - at(i, rows - 1).z < 1) continue;
                const double tone = 0.05 + 0.18 * noise(p.y / 3, k * 1.7 + 170) + 0.12 * chance(i, k + 1840);
                face(cable, p, q, r, out, tone);
                face(cable, q, s, r, out, tone * (0.5 + 0.8 * chance(i, k + 1860)));
            }
        }
    }

    // The same for the cracks in a face.
    void buildCracks() {
        for (const Crack& c : course.cracks()) for (int far : {0, 1}) {
            constexpr double wide = 1.1;
            constexpr int rows = 6;
            const int many = std::max(2, int(2 * c.half / wide));
            const auto at = [&](int i, int k) {
                const double a = -c.half + 0.2 + (2 * c.half - 0.4) * i / many, t = k / (rows - 1.0), into = (far ? -1 : 1) * std::min(0.4 + 0.2 * t + (k ? 0.35 * (chance(i, k + 1820 + 40 * far) - 0.3) : 0), 0.45 * (c.to(a) - c.from(a)));
                const double edge = far ? c.to(a) : c.from(a), x = edge + into, y = course.layout().line(edge) + c.off + a;
                const double top = course.hill(edge - into * 0.05, y), low = course.hill((c.from(a) + c.to(a)) / 2, y);
                return Vec3{x, y, top - 0.12 + (low - top) * t};
            };
            for (int i = 0; i < many; ++i) for (int k = 0; k + 1 < rows; ++k) {
                const Vec3 p = at(i, k), q = at(i + 1, k), r = at(i, k + 1), s = at(i + 1, k + 1), out{far ? -1.0 : 1.0, 0, 0.3};
                const double tone = 0.05 + 0.18 * noise(p.y / 3, k * 1.7 + 170) + 0.12 * chance(i, k + 1840);
                face(cable, p, q, r, out, tone);
                face(cable, q, s, r, out, tone * (0.5 + 0.8 * chance(i, k + 1860)));
            }
        }
    }

    // What only some country has: birches in their own wood, fallen blocks under a slide, and boulders and a hut on a meadow.
    void buildCountry() {
        if (!course.fold.empty()) return;
        for (int side : {-1, 1}) {
            for (int i = 0; i * 5.5 < course.length + 200; ++i)
                for (int j = 0; j < 17; ++j) {
                    const double x = 5.5 * (i + chance(i, j + 1600)) - 20, off = course.halfWidth + 4 + 5.5 * (j + chance(i, j + 1650)), y = side * off;
                    if (countryAt(x, y) != Birchwood || byLift(x, y, 3)) continue;
                    if (chance(i, j + 1700) > 0.62 * smooth((noise(x / 21, y / 21 + 40) - 0.30) * 5)) continue;
                    place(WhiteTree, x, y, 2 * pi * chance(i, j + 1750), 0.8 + 0.6 * chance(i, j + 1800), 0.09 * (chance(i, j + 1850) - 0.5));
                }
            for (int i = 0; i * countryLength < course.length + 100; ++i) {
                const int s = side > 0;
                const double from = i * countryLength - (s ? 160 : 60);
                const Country c = countryOf(i, s);
                const auto put = [&](Kind kind, int n, double x, double out, double size, double sink) {
                    if (x < -20 || x > course.length + 110 || byLift(x, side * (hillSide + out), 3)) return;
                    place(kind, x, side * (hillSide + out), 2 * pi * chance(i * 40 + n, 1900 + s), size, 0.2 * (chance(i * 40 + n, 1910 + s) - 0.5), std::min(0.33, sink * size));
                };
                const auto luck = [&](int n, int what) { return chance(i * 40 + n, 1920 + what * 2 + s); };
                if (c == Slide) for (int n = 0; n < 16; ++n) put(Kind(PlainRock + n % 3), n, from + countryLength * (0.05 + 0.7 * luck(n, 0)), -6 + 60 * luck(n, 1) * luck(n, 2), 0.6 + 2.0 * luck(n, 3) * luck(n, 4), 0.25);
                if (c == Meadow) {
                    for (int n = 0; n < 5; ++n) put(Kind(PlainRock + n % 3), n, from + countryLength * (0.08 + 0.14 * n + 0.08 * luck(n, 0)), 4 + 70 * luck(n, 1), 2.2 + 2.6 * luck(n, 3), 0.12);
                    const double x = from + countryLength * (0.25 + 0.25 * luck(20, 0)), out = 24 + 22 * luck(20, 1);
                    if (x > 0 && x < course.length) place(Hut, x, side * (hillSide + out), side > 0 ? -pi / 2 - 0.4 : pi / 2 + 0.4, 1.35, 0);
                }
            }
        }
    }

    // Outcrops: a big rock with smaller ones fallen below it. A few lie near the run, most up on the shoulders.
    void buildRocks() {
        const int groups = std::min(int(38 * longer()), int((course.length + 120) / 14));
        for (int g = 0; g < groups; ++g) {
            const int side = chance(g, 800) < 0.55 ? -1 : 1;
            const double near = chance(g, 801), x = (g + chance(g, 802)) * (course.length + 120) / groups;
            const double y = course.halfWidth + (near < 0.4 || !course.fold.empty() ? 5 + 12 * chance(g, 803) : 20 + 85 * chance(g, 803));
            const int count = 2 + int(3 * chance(g, 804));
            for (int i = 0; i < count; ++i) {
                const double size = i ? 0.35 + 0.7 * chance(g, 810 + i) : (near < 0.4 ? 1.0 : 1.6) + 1.3 * chance(g, 805);
                const double rx = x + (i ? 1.2 + 3.5 * chance(g, 820 + i) : 0), ry = side * std::max(course.halfWidth + 3.0, y + (i ? 5 * (chance(g, 830 + i) - 0.5) : 0));
                if (byLift(rx, side * std::fabs(ry), 1.5)) continue;
                place(Kind(RockLow + int(3 * chance(g, 840 + i))), rx, ry, 2 * pi * chance(g, 850 + i), size, 0.25 * (chance(g, 860 + i) - 0.5), 0.1 * size);
            }
        }
        const int shrubs = course.treeless() ? 0 : std::min(int(140 * longer()), int(course.length / 5));
        for (int i = 0; i < shrubs; ++i) {
            const double x = (i + chance(i, 900)) * (course.length + 60) / shrubs, y = course.halfWidth + 1 + 26 * chance(i, 901) * chance(i, 902);
            if (!byLift(x, (chance(i, 904) < 0.5 ? -1 : 1) * y, 1)) place(chance(i, 903) < 0.5 ? ShrubBare : ShrubTuft, x, (chance(i, 904) < 0.5 ? -1 : 1) * y, 2 * pi * chance(i, 905), 0.7 + 0.7 * chance(i, 906), 0);
        }
    }
};

}  // namespace board
