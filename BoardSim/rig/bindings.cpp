// Exposes BoardSim and the test courses to the browser page. Not needed in Unreal.
#include "../core/BoardSim.h"
#include "../core/Coach.h"
#include "../core/Courses.h"
#include "../core/Lessons.h"
#include "../core/Life.h"
#include "../core/Daylight.h"
#include "../core/RiderSnow.h"
#include "../core/SavedSpot.h"
#include "../core/Scenery.h"
#include "../core/SoundFeel.h"
#include "../core/Tracks.h"
#include <memory>
using namespace board;
static BoardSim sim;
static Snow snow;
static SoundFeel sound;
static double hits[3];  // the loudest of each since the page last asked
static rider::Animator animator;
static double bonesOut[rider::BoneCount * 7];
static std::unique_ptr<Course> course;
static Lessons lessons;
static Tracks tracks;
static Coach coach;
static SavedSpots spots;
static ShadeMap shade;    // the long shadows for `day`
static Daylight day = daylights[0];
static double clock_ = 0;  // s of riding
static Input hands;       // last asked for
static WholeRide wholeRide() { return {sim.s, snow, lessons, animator, clock_}; }
static std::unique_ptr<Scenery> scenery;
static std::unique_ptr<Life> life;
static double out[32];
#define EXPORT(n) extern "C" __attribute__((export_name(#n)))
EXPORT(load) int load(int id, double steepness) {
    course = std::make_unique<Course>(CourseId(id), steepness);
    life.reset();
    scenery = std::make_unique<Scenery>(*course);
    life = std::make_unique<Life>(*course, *scenery);
    life->setLight(day, &shade);
    return int(course->features.size());
}
static void place(double x, double y, const Vec3& heading, double speed) {
    const Ground g = course->sample(x, y);
    const Vec3 along = onPlane(heading, g.normal);
    sim.reset(g.point, along * (1 / length(along)), speed);
    snow.reset(g.point);
    sound.reset();
    coach.reset();
    animator.reset();
    life->reset(sim.s);
    spots.clear();
    clock_ = 0;
}
EXPORT(reset) void reset(double speed) { place(0, course->startY, {1, 0, 0}, speed); }
EXPORT(tune) void tune(double balance, double catchGrip, double sidecut) {
    sim.tune.balance = balance; sim.tune.catchGrip = catchGrip; sim.tune.sidecut = sidecut;
}
EXPORT(step) void step(double lean, double left, double right, double twist) {
    const Ground g = course->sample(sim.s.pos.x, sim.s.pos.y);
    hands = spots.ease({lean, left, right, twist}, 1.0 / 120);
    sim.step(hands, g, 1.0 / 120);
    if (course->mountain) tracks.note(sim.s);
    lessons.update(sim.s, 1.0 / 120);
    coach.record(sim.s, hands, 1.0 / 120);
    snow.step(sim.s, sim.tune, g, *course, 1.0 / 120);
    if (sim.s.fall == Fall::None) clock_ += 1.0 / 120;
    spots.update(wholeRide(), hands, g, *course, 1.0 / 120);
    sound.update(sim.s, g.surface, 1.0 / 120);
    const double now[] = {sound.caught, sound.landed, sound.fell};
    for (int i = 0; i < 3; ++i) hits[i] = std::max(hits[i], now[i]);
}
EXPORT(sounds) double* sounds() {  // a level for each loop, then pitch, caught, landed, fell
    double* p = std::copy(std::begin(sound.level), std::end(sound.level), out);
    *p++ = sound.pitch;
    std::copy(std::begin(hits), std::end(hits), p);
    std::fill(std::begin(hits), std::end(hits), 0.0);
    return out;
}
EXPORT(snowCells) const Snow::Cell* snowCells() { return snow.cells.data(); }
EXPORT(snowDirtyFrom) int snowDirtyFrom() { return snow.dirtyFrom; }
EXPORT(snowDirtyTo) int snowDirtyTo() { return snow.dirtyTo; }
EXPORT(snowClean) void snowClean() { snow.clearDirty(); }
EXPORT(snowSink) double snowSink() { return snow.sink; }
EXPORT(grainCount) int grainCount() { return int(snow.grains.size()); }
EXPORT(grains) float* grains() {  // x, y, z, volume in litres, age, id, velocity
    static float list[Snow::maxGrains * 9];
    float* p = list;
    for (const Grain& g : snow.grains) for (double v : {g.pos.x, g.pos.y, g.pos.z, g.volume * 1000, g.age, double(g.id % 4095), g.vel.x, g.vel.y, g.vel.z}) *p++ = float(v);
    return list;
}
EXPORT(lightFor) int suits(int id) { return lightFor(CourseId(id)); }
EXPORT(daylightCount) int lightCount() { return daylightCount; }
EXPORT(daylight) double* daylight(int i) {  // toward the sun, then sun share, facing, sky, mist, wash, snowfall
    const Daylight& d = daylights[i];
    const Vec3 to = d.toSun();
    const double v[] = {to.x, to.y, to.z, d.sun, d.facing(), d.sky(), d.mist, d.wash, d.snowfall};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(height) double height(double x, double y) { return course->height(x, y); }
EXPORT(hill) double hill(double x, double y) { return course->hill(x, y); }
EXPORT(ice) double ice(double x, double y) { return course->iceAt(x, y); }
EXPORT(centre) double centre(double x) { return course->trackCentre(x); }
EXPORT(half) double half(double x) { return course->trackHalf(x); }
EXPORT(poleCount) int poleCount() { return int(course->poles.size()); }
EXPORT(pole) double* pole(int i) {
    const Pole& p = course->poles[size_t(i)];
    out[0] = p.x; out[1] = p.y; out[2] = p.kind;
    return out;
}
EXPORT(levelCount) int countLevels() { return levelCount; }
EXPORT(levelId) int levelId(int i) { return int(levels[i].id); }  // levels are in play order
EXPORT(levelText) const char* levelText(int i, int which) {
    const Level& l = levels[i];
    return which == 0 ? l.key : which == 1 ? l.name : which == 2 ? l.teaches : l.note;
}
EXPORT(sectionCount) int sectionCount() { return int(course->sections.size()); }
EXPORT(sectionAt) double sectionAt(int i) { return course->sections[size_t(i)].x; }
EXPORT(sectionText) const char* sectionText(int i, int which) {
    const Section& s = course->sections[size_t(i)];
    return which == 0 ? s.name : s.hint;
}
EXPORT(courseLength) double courseLength() { return course->length; }
EXPORT(featureCount) int featureCount() { return int(course->features.size()); }
EXPORT(feature) double* feature(int i) {
    const Feature& f = course->features[size_t(i)];
    const double v[] = {double(f.kind), f.x0, f.x1, f.y0, f.y1, f.height};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
// The mountain. Shapes 0 up are Scenery::Kind, then the land and the cable.
static const Shape& shapeOf(int i) { return i < Scenery::KindCount ? scenery->shapes[i] : i == Scenery::KindCount ? scenery->landMesh : scenery->cable; }
EXPORT(shapeKinds) int shapeKinds() { return Scenery::KindCount; }
EXPORT(shapeVertices) const float* shapeVertices(int i) { return &shapeOf(i).vertices[0].x; }  // seven a vertex: position, normal, tone
EXPORT(shapeVertexCount) int shapeVertexCount(int i) { return int(shapeOf(i).vertices.size()); }
EXPORT(shapeIndices) const unsigned* shapeIndices(int i) { return shapeOf(i).indices.data(); }
EXPORT(shapeIndexCount) int shapeIndexCount(int i) { return int(shapeOf(i).indices.size()); }
EXPORT(placementCount) int placementCount(int i) { return int(scenery->placements[i].size()); }
EXPORT(placementList) const double* placementList(int i) { return reinterpret_cast<const double*>(scenery->placements[i].data()); }  // x, y, z, yaw, scale, tilt
EXPORT(treeCount) int treeCount() { return int(scenery->trees.size()); }
EXPORT(tree) const double* tree(int i) {
    const TreePlace& t = scenery->trees[size_t(i)];
    const double v[] = {t.x, t.y, t.z, t.yaw, t.scale, double(t.kind)};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(chairCount) int chairCount() { return scenery->chairCount(); }
EXPORT(chairs) const double* chairs(double seconds) {
    static std::vector<Placement> list;
    list.clear();
    for (int i = 0; i < scenery->chairCount(); ++i) list.push_back(scenery->chairAt(i, seconds));
    return reinterpret_cast<const double*>(list.data());
}
EXPORT(state) double* state() {
    const State& s = sim.s;
    const Ground g = course->sample(s.pos.x, s.pos.y);
    const double v[] = {s.pos.x, s.pos.y, s.pos.z, s.heading.x, s.heading.y, s.heading.z, s.up.x, s.up.y, s.up.z,
                        s.edge, s.lean, length(s.vel), s.balancedLean, s.strain, s.slip, double(s.travel), double(s.fall),
                        double(s.catching), sim.tune.maxLean, double(s.airborne), s.airTime, s.load / sim.tune.gravity,
                        g.surface.hold, s.slipAngle, s.skid, s.pile};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(rider) void setRider(int goofy, double posesPerSecond) {
    animator.goofy = goofy != 0;
    animator.posesPerSecond = posesPerSecond;
}
EXPORT(boneCount) int boneCount() { return rider::BoneCount; }
// Where each bone starts, three numbers a bone.
EXPORT(restBones) const double* restBones() {
    for (int i = 0; i < rider::BoneCount; ++i) {
        const Vec3& r = rider::bones[i].rest;
        const double v[] = {r.x, r.y, r.z};
        std::copy(std::begin(v), std::end(v), bonesOut + i * 3);
    }
    return bonesOut;
}
// Where each bone is now: position, then turn from rest, seven numbers a bone.
EXPORT(pose) const double* pose(double lean, double left, double right, double twist, double dt) {
    animator.update(sim.s, {lean, left, right, twist}, sim.tune, dt);
    rider::tumble(animator, sim.s, *course, snow, dt);
    for (int i = 0; i < rider::BoneCount; ++i) {
        const rider::BonePose& b = animator.pose[size_t(i)];
        const double v[] = {b.pos.x, b.pos.y, b.pos.z, b.turn.x, b.turn.y, b.turn.z, b.turn.w};
        std::copy(std::begin(v), std::end(v), bonesOut + i * 7);
    }
    return bonesOut;
}
// ---------- the open mountain ----------
static std::vector<uint8_t> given;
static std::vector<float> many;
EXPORT(mountainId) int mountainId() { return int(CourseId::Mountain); }
EXPORT(room) uint8_t* room(int size) { given.assign(size_t(size), 0); return given.data(); }  // for the page to put a file in
EXPORT(mountainLoad) int mountainLoad(const uint8_t* data, int size) {
    const bool good = theMountain().load(data, size_t(size));
    given = {};
    return good;
}
EXPORT(trailCount) int trailCount() { return int(theMountain().trails.size()); }
EXPORT(trail) double* trail(int i) {  // groomed, riders, points, letters in the name
    const Trail& t = theMountain().trails[size_t(i)];
    out[0] = t.groomed; out[1] = t.riders; out[2] = double(t.points.size()); out[3] = double(t.name.size());
    return out;
}
EXPORT(trailName) const char* trailName(int i) { return theMountain().trails[size_t(i)].name.c_str(); }
EXPORT(trailPoints) const double* trailPoints(int i) { return &theMountain().trails[size_t(i)].points[0].x; }  // x, y
EXPORT(nearTrail) int nearTrail(double x, double y, double within) { return theMountain().nearest(x, y, within).trail; }
// Puts the rider on a trail, already moving along it.
EXPORT(startOn) void startOn(int i, int point, double speed) {
    const auto& p = theMountain().trails[size_t(i)].points;
    const size_t a = std::min(size_t(std::max(0, point)), p.size() - 7);
    place(p[a].x, p[a].y, {p[a + 6].x - p[a].x, p[a + 6].y - p[a].y, 0}, speed);
}
// The player's own marks. Pressing the last ride gives the number of 8 m tiles that changed, at tracksTouched.
static std::vector<double> touched;
static int drawAgain() {
    touched.clear();
    for (int64_t key : tracks.touched) { touched.push_back(double(int(key >> 32)) * Wear::tileSize); touched.push_back(double(int32_t(key & 0xffffffff)) * Wear::tileSize); }
    tracks.touched.clear();
    return int(touched.size() / 2);
}
EXPORT(tracksPress) int tracksPress() { tracks.press(theMountain()); return drawAgain(); }
EXPORT(tracksClear) int tracksClear() { tracks.clear(theMountain()); return drawAgain(); }
EXPORT(tracksTouched) const double* tracksTouched() { return touched.data(); }  // x, y of each
EXPORT(tracksSave) int tracksSave() { given = tracks.save(theMountain()); return int(given.size()); }  // bytes, at tracksSaved
EXPORT(tracksSaved) const uint8_t* tracksSaved() { return given.data(); }
EXPORT(tracksLoad) int tracksLoad(const uint8_t* data, int size) { return tracks.load(theMountain(), data, size_t(size)); }
// Height and how worn the snow is, two numbers a spot, along y first. With wide steps a narrow
// trail would slip between the spots, so there the most worn snow nearby counts.
EXPORT(ground) const float* ground(double x0, double y0, double step, int nx, int ny) {
    const Mountain& m = theMountain();
    many.resize(size_t(nx) * size_t(ny) * 2);
    float* p = many.data();
    const int look = step > 0.9 && step < 5 ? int(step / 1.2) + 1 : 0;
    for (int i = 0; i < nx; ++i) {
        for (int j = 0; j < ny; ++j) {
            const double x = x0 + i * step, y = y0 + j * step;
            const Wear::Mark w = m.wear.at(x, y);
            double worn = w.packed;
            for (int k = -look; k <= look; ++k) if (k) worn = std::max(worn, m.wear.at(x, y + k * step / 2 / look).packed);
            *p++ = float(m.bare(x, y) + w.height);
            *p++ = float(std::min(1.0, std::max(worn, 0.35 * m.groomed(x, y))));
        }
    }
    return many.data();
}
EXPORT(groomed) double groomed(double x, double y) { return theMountain().groomed(x, y); }
// Trees between two distances from a spot: x, y, height of the ground, size, turn, kind.
EXPORT(trees) int trees(double x, double y, double from, double to) {
    const Mountain& m = theMountain();
    many.clear();
    for (int tx = Mountain::treeSquare(x - to); tx <= Mountain::treeSquare(x + to); ++tx)
        for (int ty = Mountain::treeSquare(y - to); ty <= Mountain::treeSquare(y + to); ++ty)
            for (const Tree& t : m.treesIn(tx, ty)) {
                const double d = std::hypot(double(t.x) - x, double(t.y) - y);
                if (d < from || d >= to) continue;
                for (float v : {t.x, t.y, float(m.hill(double(t.x), double(t.y))), t.size, t.turn, float(t.kind)}) many.push_back(v);
            }
    return int(many.size() / 6);
}
EXPORT(treeList) const float* treeList() { return many.data(); }

// Lessons. Texts are UTF-8 ending in 0, good until the next call.
static void placeForLesson(bool build) {
    const LessonStart at = lessons.start();
    if (build) load(int(at.course), at.steepness);
    place(at.x, at.y, at.heading, at.speed);
}
// Saved spots.
EXPORT(spotSave) int spotSave() { return spots.save(wholeRide(), hands); }
EXPORT(spotBack) int spotBack() {  // 0 if there is none
    if (!spots.goBack(wholeRide())) return 0;
    sound.reset();
    coach.reset();
    return 1;
}
EXPORT(spotLine) const char* spotLine() { static std::string line; line = spots.line(); return line.c_str(); }
EXPORT(spotView) double* spotView() {  // how strongly to show the line, whether there is a spot, whether the player chose it, where, the ride's clock
    const Vec3 at = spots.place();
    const double v[] = {spots.strength(), double(spots.any()), double(spots.chosen()), at.x, at.y, clock_};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(lessonSetup) void lessonSetup(int goofy, int device) { lessons.goofy = goofy != 0; lessons.device = Device(device); coach.goofy = goofy != 0; coach.device = Device(device); }
// After a fall: what would have saved it, or nothing.
EXPORT(coachLine) const char* coachLine() { return coach.advise(*course, sim.tune).line.c_str(); }
EXPORT(coachGlimpses) int coachGlimpses() { return int(coach.glimpses()); }
EXPORT(coachGlimpse) double* coachGlimpse(int i) {
    const Glimpse g = coach.glimpse(size_t(i));
    const double v[] = {g.before, g.lean, g.matched, g.saved};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(lessonChoose) void lessonChoose(int i) { lessons.choose(i); placeForLesson(true); }
EXPORT(lessonNext) void lessonNext() { lessons.next(); placeForLesson(true); }
EXPORT(lessonRetry) void lessonRetry() { lessons.retry(); placeForLesson(false); }
EXPORT(lessonLeave) void lessonLeave() { lessons.leave(); }
EXPORT(lessonCount) int lessonCount() { return Lessons::Count; }
EXPORT(lessonTitle) const char* lessonTitle(int i) { return Lessons::titleOf(i); }
EXPORT(lessonTeaches) const char* lessonTeaches(int i) { return Lessons::teaches(i); }
EXPORT(lessonBest) int lessonBest(int i) { return lessons.best[i]; }
EXPORT(lessonSetBest) void lessonSetBest(int i, int stars) { lessons.best[i] = stars; }
EXPORT(lessonText) const char* lessonText(int which) {
    const LessonView& v = lessons.view();
    const char* const texts[] = {v.title, v.say, v.fix, v.result, v.tip, v.brief};
    return texts[which];
}
EXPORT(lessonView) double* lessonView() {
    const LessonView& w = lessons.view();
    const LessonStart at = lessons.start();
    const double v[] = {double(lessons.current()), w.progress, double(w.step), double(w.steps), double(w.active), double(w.passed),
                        double(w.failed), double(w.good), double(w.stars), double(w.fault), w.edgeFrom, w.edgeTo, double(at.course), at.steepness};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(lessonMarkCount) int lessonMarkCount() { return lessons.markCount(); }
EXPORT(lessonMark) double* lessonMark(int i) {
    const LessonMark m = lessons.mark(i);
    const double v[] = {double(m.kind), m.x, m.y, m.length, m.width};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
// The long shadows for a time of day, a byte a cell. shadeSize gives columns, rows, corner x and y, and cell size.
EXPORT(onRider) double onRider() { return day.onRider(shade.at(sim.s.pos.x, sim.s.pos.y)); }
EXPORT(shade) const unsigned char* shadeOf(int light) { day = daylights[light]; shade = scenery->shadows(daylights[light]); life->setLight(day, &shade); return shade.light.data(); }
// Birds, falling snow and the rest of core/Life.h. Call once a frame, after pose().
EXPORT(lifeUpdate) void lifeUpdate(double dt, double liftSeconds) {
    life->breathe(animator, sim.s);
    life->update(sim.s, snow, dt);
    life->draw(snow, liftSeconds);
}
EXPORT(lifeVertices) const float* lifeVertices() { return &life->mesh.vertices[0].x; }  // seven a vertex, three in a row a triangle
EXPORT(lifeVertexCount) int lifeVertexCount() { return int(life->mesh.vertices.size()); }
EXPORT(lifeSounds) const double* lifeSounds() { std::copy(std::begin(life->heard), std::end(life->heard), out); life->hush(); return out; }
EXPORT(lifeHare) void lifeHare() { life->hareNow(); }
EXPORT(lifeSpot) const double* lifeSpot(int what) {  // for tests: a flock, or -1 the hare, -2 a falling lump, -3 the nearest print; then how many are flying, falling, prints, hares
    const Vec3 p = what == -1 ? life->harePlace() : what == -2 ? life->lumpPlace() : what == -3 ? life->printPlace() : life->birdPlace(what);
    const double v[] = {p.x, p.y, p.z, double(life->flying()), double(life->falling()), double(life->printCount()), double(life->hareAbout())};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(shadeSize) double* shadeSize() {
    const double v[] = {double(shade.columns), double(shade.rows), shade.x0, shade.y0, shade.cell};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
