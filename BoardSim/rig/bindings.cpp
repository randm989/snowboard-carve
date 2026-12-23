// Exposes BoardSim and the test courses to the browser page. Not needed in Unreal.
#include "../core/BoardSim.h"
#include "../core/Courses.h"
#include "../core/Lessons.h"
#include "../core/RiderSnow.h"
#include "../core/SoundFeel.h"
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
static double out[32];
#define EXPORT(n) extern "C" __attribute__((export_name(#n)))
EXPORT(load) int load(int id, double steepness) {
    course = std::make_unique<Course>(CourseId(id), steepness);
    return int(course->features.size());
}
static void place(double x, double y, const Vec3& heading, double speed) {
    const Ground g = course->sample(x, y);
    const Vec3 along = onPlane(heading, g.normal);
    sim.reset(g.point, along * (1 / length(along)), speed);
    snow.reset(g.point);
    sound.reset();
    animator.reset();
}
EXPORT(reset) void reset(double speed) { place(0, 0, {1, 0, 0}, speed); }
EXPORT(tune) void tune(double balance, double catchGrip, double sidecut) {
    sim.tune.balance = balance; sim.tune.catchGrip = catchGrip; sim.tune.sidecut = sidecut;
}
EXPORT(step) void step(double lean, double left, double right, double twist) {
    const Ground g = course->sample(sim.s.pos.x, sim.s.pos.y);
    sim.step({lean, left, right, twist}, g, 1.0 / 120);
    lessons.update(sim.s, 1.0 / 120);
    snow.step(sim.s, sim.tune, g, *course, 1.0 / 120);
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
EXPORT(height) double height(double x, double y) { return course->height(x, y); }
EXPORT(hill) double hill(double x, double y) { return course->hill(x, y); }
EXPORT(ice) double ice(double x, double y) { return course->iceAt(x, y); }
EXPORT(centre) double centre(double x) { return course->trackCentre(x); }
EXPORT(courseLength) double courseLength() { return course->length; }
EXPORT(featureCount) int featureCount() { return int(course->features.size()); }
EXPORT(feature) double* feature(int i) {
    const Feature& f = course->features[size_t(i)];
    const double v[] = {double(f.kind), f.x0, f.x1, f.y0, f.y1, f.height};
    std::copy(std::begin(v), std::end(v), out);
    return out;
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

// Lessons. Texts are UTF-8 ending in 0, good until the next call.
static void placeForLesson(bool build) {
    const LessonStart at = lessons.start();
    if (build) course = std::make_unique<Course>(at.course, at.steepness);
    place(at.x, at.y, at.heading, at.speed);
}
EXPORT(lessonSetup) void lessonSetup(int goofy, int device) { lessons.goofy = goofy != 0; lessons.device = Device(device); }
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
