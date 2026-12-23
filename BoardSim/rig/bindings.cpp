// Exposes BoardSim and the test courses to the browser page. Not needed in Unreal.
#include "../core/BoardSim.h"
#include "../core/Courses.h"
#include "../core/GameUi.h"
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
static double out[32];
#define EXPORT(n) extern "C" __attribute__((export_name(#n)))
EXPORT(load) int load(int id, double steepness) {
    course = std::make_unique<Course>(CourseId(id), steepness);
    return int(course->features.size());
}
EXPORT(reset) void reset(double speed) {
    const Ground g = course->sample(0, 0);
    const Vec3 down = onPlane({1, 0, 0}, g.normal);
    sim.reset(g.point, down * (1 / length(down)), speed);
    snow.reset(g.point);
    sound.reset();
    animator.reset();
}
EXPORT(tune) void tune(double balance, double catchGrip, double sidecut) {
    sim.tune.balance = balance; sim.tune.catchGrip = catchGrip; sim.tune.sidecut = sidecut;
}
EXPORT(step) void step(double lean, double left, double right, double twist) {
    const Ground g = course->sample(sim.s.pos.x, sim.s.pos.y);
    sim.step({lean, left, right, twist}, g, 1.0 / 120);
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

// ---------- menus and HUD ----------
static ui::GameUi menu;
static ui::MenuInput menuIn;
static ui::RideView view;
static std::string words;  // text going either way
// Room for text from the page, which then calls uiKey or uiLoad.
EXPORT(uiWords) char* uiWords(int size) { words.assign(size_t(size), ' '); return words.data(); }
EXPORT(uiStart) void uiStart() {
    menu.courses = {{"bunny", "Bunny hill", "An even, gentle slope."},
                    {"park", "Park", "Metal boxes down the left, jumps down the right. Ride boxes flat: an edge finds nothing to hold on metal."},
                    {"trees", "Tree run", "Soft snow, small bumps, a few low rocks, and trees that close in further down."},
                    {"cross", "Boarder cross", "Banked turns with rollers between them. The blue bank past halfway is icy."}};
}
EXPORT(uiLoad) void uiLoad() { menu.load(words); }
EXPORT(uiSave) const char* uiSave() { words = menu.save(); return words.c_str(); }
EXPORT(uiKey) void uiKey() { menuIn.keys.push_back(words); }
EXPORT(uiPad) void uiPad(int on, unsigned pressed, unsigned held, double x, double y) {
    menuIn.hasPad = on != 0; menuIn.pressed = pressed; menuIn.held = held; menuIn.stickX = x; menuIn.stickY = y;
}
EXPORT(uiMouse) void uiMouse(double x, double y, int click) { menuIn.mouseX = x; menuIn.mouseY = y; menuIn.click = click != 0; }
// What the ride is doing, for uiStep and uiDraw.
EXPORT(uiRide) void uiRide(double lean, double left, double right, double twist, double time, double finish) {
    view.state = &sim.s; view.tune = &sim.tune; view.course = course.get();
    view.input = {lean, left, right, twist}; view.time = time; view.finish = finish;
}
EXPORT(uiStep) double* uiStep(double dt) {  // course, lesson, restart, begin, quit, settingsChanged, paused
    const ui::Commands c = menu.update(menuIn, view, dt);
    menuIn.keys.clear(); menuIn.pressed = 0; menuIn.click = false;
    const double v[] = {double(c.course), double(c.lesson), double(c.restart), double(c.begin), double(c.quit), double(c.settingsChanged), double(menu.paused())};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(uiSettings) double* uiSettings() {
    const ui::Settings& s = menu.settings;
    const double v[] = {double(s.goofy), double(s.onTwos), double(s.swapSticks), s.volume, s.triggers, s.rumble, double(s.hud)};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(uiRideKey) const char* uiRideKey(int action) { return menu.settings.keys[action].c_str(); }
static_assert(sizeof(ui::Vertex) == 8 * sizeof(float), "the page reads vertices as eight floats");
static int drawn;
EXPORT(uiDraw) const ui::Vertex* uiDraw(double aspect) {
    const std::vector<ui::Vertex>& list = menu.draw(view, aspect);
    drawn = int(list.size());
    return list.data();
}
EXPORT(uiCount) int uiCount() { return drawn; }
