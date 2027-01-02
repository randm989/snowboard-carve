// Exposes BoardSim and the test courses to the browser page. Not needed in Unreal.
#include "../core/Ambience.h"
#include "../core/Nearby.h"
#include "../core/Beckon.h"
#include "../core/Cabin.h"
#include "../core/TreeLights.h"
#include "../core/BoardSim.h"
#include "../core/Coach.h"
#include "../core/Courses.h"
#include "../core/DayClock.h"
#include "../core/DualSense.h"
#include "../core/RideClock.h"
#include "../core/Rumble.h"
#include "../core/FeaturePaint.h"
#include "../core/GameUi.h"
#include "../core/Ghosts.h"
#include "../core/Lessons.h"
#include "../core/Lost.h"
#include "../core/Missions.h"
#include "../core/Models.h"
#include "../core/Music.h"
#include "../core/Life.h"
#include "../core/LiftRide.h"
#include "../core/PathRider.h"
#include "../core/PhotoCrew.h"
#include "../core/PhotoSights.h"
#include "../core/Pupil.h"
#include "../core/StandIn.h"
#include "../core/RideCamera.h"
#include "../core/RiderSnow.h"
#include "../core/Caked.h"
#include "../core/Riders.h"
#include "../core/SavedSpot.h"
#include "../core/Scenery.h"
#include "../core/SoundFeel.h"
#include "../core/Tracks.h"
#include "../core/Voices.h"
#include "pretend.h"
#include "../core/LevelFile.h"
#include <memory>
using namespace board;
static BoardSim sim;
static Snow snow;
static SoundFeel sound;
static Music tunes;
static double hits[SoundFeel::HitCount];  // the loudest of each since the page last asked
static rider::Animator animator;
static rider::Caked caked;
static double bonesOut[rider::BoneCount * 7];
static std::unique_ptr<Course> course;
static Lessons lessons;
static Missions errands;
static Tracks tracks;
static Coach coach;
static SavedSpots spots;
static Ghosts ghosts;
static bool ghostsRead = false;  // from an earlier visit, and the menu has not heard of them yet
static Company company;
static std::unique_ptr<PretendFriends> pretend;
static int friendCount = 0, friendWeather = 2, scarfWorn = 0, shareOf = 0;  // shareOf: which half of a pretend split screen
static std::function<Input()> scripted;  // who rides instead of the player, if anybody
static double sinceStart = 0;           // s, for the connection
static RideClock timer;
static double &clock_ = timer.time, &finish = timer.finish;  // s of riding, and when the line was crossed
static bool partway = false;           // the ride began below the top, so it sets no time
static Input hands;       // last asked for
static Helper helper;    // rides what the player has left to it
static StickLean stick;   // which way they lean
static std::string advice;             // what would have saved the last fall
static double slope = 1;               // steepness of a free ride; a lesson has its own
static int built = 0;                  // counts the courses made, so the page knows when to draw another
static Vec3 facing;                    // where the camera starts from
static ui::GameUi menu;
static ui::RideView rideView();
static RideCamera camera;
static LiftRide lift;
static Photos photos;
static PhotoCrew crew;
static RunOut runOut;
static std::optional<Photo> photoDue;
static int photoKeep = -1;  // for the page: one to take now, and one to put where the player finds it
static std::string photoSaid;
static void dropPhotos() {
    for (const Photo& p : photos.album) ui::paintings().erase(p.name());
    photos.clear();
    photoDue.reset();
    photoKeep = -1;
    photoSaid.clear();
}
static Lost lost;                      // over a cliff, and back on the run
static std::vector<std::unique_ptr<rider::Animator>> alsoUp;  // and those in the chairs behind
static rider::Animator besideMe;       // whoever shares the chair
static WholeRide wholeRide() { return {sim.s, snow, lessons, animator, clock_}; }
static std::unique_ptr<Scenery> scenery;
static std::unique_ptr<Life> life;
static std::unique_ptr<Riders> riders;
static std::unique_ptr<Ambience> air;
static ShadeMap shade;  // the long shadows for `day`
static Daylight day = daylights[0];
static Voices voices;
static Blasts blasts;
static double out[64];
static double hours = 12;  // on the mountain, as in core/DayClock.h
#define EXPORT(n) extern "C" __attribute__((export_name(#n)))
// ---------- what ARiderPawn does in Unreal ----------
static void raise(CourseId id, double steepness) {
    static double steep = 0;
    if (course && course->id == id && steep == steepness) return;
    steep = steepness;
    ghosts.over();
    pretend.reset();
    lift.cancel();
    runOut.clear();
    crew.clear();
    course = std::make_unique<Course>(id, steepness);
    life.reset();  // these read the scenery
    riders.reset();
    air.reset();
    scenery = std::make_unique<Scenery>(*course);
    photos.sights = photoSights(*course, *scenery);
    snow.stones = scenery->stones();
    life = std::make_unique<Life>(*course, *scenery);
    life->setLight(day, &shade);
    life->blasts = &blasts;
    riders = std::make_unique<Riders>(*course);
    riders->setLight(day, &shade);
    air = std::make_unique<Ambience>(*course, *scenery);
    air->setLight(day);
    ++built;
}
static void place(double x, double y, const Vec3& heading, double speed) {
    lift.cancel();
    lost.clear();
    const Ground g = course->sample(x, y);
    const Vec3 along = onPlane(heading, g.normal);
    sim.reset(g.point, along * (1 / length(along)), speed);
    facing = onPlane({1, 0, 0}, g.normal);  // downhill, also when starting sideways
    snow.reset(g.point);
}
extern "C" void cameraRestart();
static void resetRide() {
    LessonStart from;
    from.x = 0; from.y = course->startY; from.speed = 2 * ridePace;
    if (lessons.current() >= 0) {
        lessons.goofy = menu.settings.goofy;
        lessons.stick = &stick;
        lessons.retry();
        from = lessons.start();
        raise(from.course, from.steepness);
    }
    if (errands.chosen()) { from = errands.start(); raise(from.course, from.steepness); }
    partway = false;
    if (const auto* d = menu.drop(); d && !errands.chosen() && course->mountain) {  // picked on the map
        Vec3 at;
        theMountain().dropAt(d->trail, d->point, at, from.heading);
        from.x = at.x; from.y = at.y; from.speed = Mountain::dropSpeed;
        partway = true;
    }
    blasts.reset(*course, friendCount > 0 && !(errands.chosen() && errands.mission().omens.any()));  // friends all find the same ground
    place(from.x, from.y, from.heading, from.speed);
    if (partway) facing = sim.s.heading;
    sound.reset();
    coach.reset();
    animator.reset();
    life->reset(sim.s);
    riders->rivals = menu.settings.rivals && !errands.chosen() && !friendCount;
    riders->reset(sim.s, lessons.current() >= 0 || (errands.chosen() && !errands.crowd())); voices.reset();
    if (errands.chosen()) {
        errands.begin(*riders, *course, sim.s);
        facing = sim.s.heading;
        rider::Outfit wears;
        bool theirGoofy = false;
        if (errands.chair() > 0 && errands.partner(wears, theirGoofy)) { lift.board(sim.s, menu.settings.goofy, *course, errands.chair(), wears, theirGoofy); lift.also = errands.along(); alsoUp.clear(); snow.reset(sim.s.pos); besideMe.reset(); facing = sim.s.vel; }
    }
    spots.clear();
    dropPhotos();
    timer.reset();
    hands = {};
    advice.clear();
    scripted = nullptr;
    ghosts.begin(*course, lessons.current() < 0 && !errands.chosen() && slope == 1 && !partway && course->charges().empty());  // a ghost would ride another ground
    company.clear();
    if (friendCount && lessons.current() < 0) {
        pretend = std::make_unique<PretendFriends>(*course, friendCount, weathers[friendWeather]);
        pretend->gather(sim.s);
    }
}
static void chooseCourse(int number) { lessons.leave(); errands.leave(); raise(CourseId(number - 1), slope); resetRide(); }
static void chooseLesson(int i) { errands.leave(); lessons.choose(i); resetRide(); }
static void chooseMission(int i) { lessons.leave(); errands.choose(i); resetRide(); }
static bool planting = false;  // the start of a practice is saved as the ride goes off, when the snow under it is as it will be
// Placing the start of a practice, and riding from it. True when the rider was put there to ride.
static bool practice(int wanted) {
    Practice& p = menu.practice();
    if (wanted == ui::Commands::Pick) { spots.hold(wholeRide()); animator.reset(); }
    if (wanted == ui::Commands::Pick || wanted == ui::Commands::Place) {
        if (p.stand(sim, *course)) { facing = sim.s.heading; cameraRestart(); }
        return false;
    }
    spots.release(wholeRide());
    facing = length(sim.s.vel) > 1 ? onPlane(sim.s.vel, sim.s.up) : onPlane({1, 0, 0}, sim.s.up);
    cameraRestart();
    if (wanted == ui::Commands::Cancel) return false;
    const LessonStart from = p.start(*course);
    blasts.reset(*course);
    place(from.x, from.y, from.heading, from.speed);
    facing = sim.s.heading;
    partway = true;
    sound.reset();
    coach.reset();
    animator.reset();
    life->reset(sim.s);
    riders->reset(sim.s, true); voices.reset();
    spots.clear();
    planting = true;
    timer.reset();
    hands = {};
    advice.clear();
    scripted = nullptr;
    ghosts.begin(*course, false);
    return true;
}
static void returnToSpot() {
    if (errands.chosen() || !spots.goBack(wholeRide())) { resetRide(); return; }
    if (menu.practicing()) blasts.reset(*course);  // the same hill for every try
    lift.cancel();
    lost.clear();
    const Ground g = course->beneath(sim.s.pos);
    const Vec3 along = onPlane(sim.s.vel, g.normal);
    facing = length(along) > 1 ? along : onPlane({1, 0, 0}, g.normal);
    sound.reset();
    life->restored();
    riders->restored(sim.s); voices.reset();
    ghosts.returned(clock_);
    photos.again();
    coach.reset();
    timer.returned(*course, sim.s, clock_);
    hands = {};
    advice.clear();
}
// Onto the run again after a fall over the edge. The clock runs on.
static void putBack() {
    const LessonStart to = errands.gone.on() ? errands.gone.back(*course) : lost.back(*course);
    if (errands.gone.on()) { errands.putBack(); lost.clear(); }
    const Ground g = course->sample(to.x, to.y);
    const Vec3 along = onPlane(to.heading, g.normal);
    sim.reset(g.point, along * (1 / length(along)), to.speed);
    facing = sim.s.heading;
    snow.reset(g.point);
    life->restored();
    riders->restored(sim.s, true);
    animator.reset();
    coach.reset();
    hands = {};
    advice.clear();
    cameraRestart();
}
// For pictures: a course by its number from 1, and a rider somewhere down its line.
EXPORT(lookAt) void lookAt(int number, double x, double speed) {
    chooseCourse(number);
    const double y = course->trackCentre(x);
    place(x, y, {1, (course->trackCentre(x + 1) - y), 0}, speed);
    partway = true;
    facing = sim.s.heading;
    riders->reset(sim.s); voices.reset();
    if (pretend) pretend->gather(sim.s);
}
// The same on a path in the air, `along` metres down it. No good on the back of a loop.
EXPORT(lookOn) void lookOn(int number, int path, double along, double speed) {
    chooseCourse(number);
    if (size_t(path) >= course->paths.count()) return;
    Vec3 at, ahead, right, up;
    course->paths.frameAt(size_t(path), along, at, ahead, right, up);
    lookAt(number, at.x, speed);
    sim.reset(at, ahead, speed);
    sim.s.up = up;
    facing = ahead;
    cameraRestart();
}
EXPORT(standAt) void standAt(double x, double y) { place(x, y, {0, 1, 0}, 0); life->reset(sim.s); riders->reset(sim.s); voices.reset(); }
EXPORT(quietSpot) const double* quietSpot(int i) { return &theMountain().quiet[size_t(i)].x; }  // x, y, z, room
EXPORT(levelKey) const char* levelKey(int i) { return levels[i].key; }
EXPORT(levelNumber) int levelNumber(int i) { return i < levelCount ? int(levels[i].id) + 1 : 0; }
EXPORT(restart) void restart() { resetRide(); }
EXPORT(slope) void setSlope(double times) { slope = times; if (lessons.current() < 0) chooseCourse(int(course->id) + 1); }
EXPORT(top) void top() { resetRide(); }
EXPORT(returned) int returned() { return spots.returns() > 0; }  // the rider stands at a saved spot
EXPORT(courseBuilt) int courseBuilt() { return built; }
EXPORT(courseId) int courseId() { return int(course->id); }
EXPORT(cameraRestart) void cameraRestart() { camera.style = menu.settings.camera; camera.goofy = menu.settings.goofy; camera.restart(sim.s, facing, *course); stick.reset(facing); helper.reset(); }
// Where the land folds, the rows of core/Fold.h for a texture three numbers of four wide, and how the land lies under the
// rider as a quaternion, for the sky. Else 0.
EXPORT(foldRows) const float* foldRows() { return course->fold.still() ? nullptr : course->fold.rows(errands.foldedAt(sim.s).x, errands.foldedAt(sim.s).y); }
EXPORT(foldHalf) double foldHalf() { return course->fold.half(); }
EXPORT(seaFrom) double seaFrom() { return course->fold.seaFrom; }
EXPORT(seaTo) double seaTo() { return course->fold.seaTo; }
EXPORT(seaWash) double seaWash() { return course->fold.seaWash; }
EXPORT(foldCount) int foldCount() { return Folding::count; }
EXPORT(foldLies) const double* foldLies() {
    const Turned q = course->fold.felt(errands.foldedAt(sim.s).x, errands.foldedAt(sim.s).y).lies;
    out[0] = q.v.x; out[1] = q.v.y; out[2] = q.v.z; out[3] = q.w;
    return out;
}
// Once a picture, after pose(). Eye, target, lens in degrees, roll, how tight the
// terrain is, trees and hidden ground ahead, which way is up, then the trees to draw thinner: x, y, how much of each.
EXPORT(cameraAt) const double* cameraAt(double dt) {
    camera.style = menu.settings.camera; camera.goofy = menu.settings.goofy;
    const Vec3 along = sim.s.heading, across = cross(sim.s.up, along), hips = animator.pose[rider::Pelvis].pos;
    if (errands.gone.on()) errands.gone.film(camera, sim.s.pos + along * hips.x + across * hips.y + sim.s.up * hips.z, *course, dt);
    else if (lost.on()) camera.letGo(sim.s.pos, dt);
    else camera.update(sim.s, sim.s.pos, along * hips.x + across * hips.y + sim.s.up * hips.z, *course, dt);
    lift.look(camera, sim.s.pos, *course, dt);
    const ScenePlayer::View seen = menu.through({camera.eye, camera.target, camera.overhead, camera.fov, camera.roll}, rideView());  // a scene has its own
    const Vec3 shake = blasts.shake(), eye = seen.eye + shake, target = seen.target + shake * 1.6;
    double v[14 + 3 * RideCamera::thinMost] = {eye.x, eye.y, eye.z, target.x, target.y, target.z, seen.fov, seen.roll, camera.closed, camera.crowd, camera.hidden, seen.overhead.x, seen.overhead.y, seen.overhead.z};
    for (int i = 0; i < RideCamera::thinMost; ++i) {
        const RideCamera::Thinned& t = camera.thinned[size_t(i)];
        v[14 + 3 * i] = t.x, v[15 + 3 * i] = t.y, v[16 + 3 * i] = menu.telling() ? 0 : t.share;
    }
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
// 0 keyboard, 1 PlayStation, 2 Xbox: whichever was touched last.
EXPORT(device) void setDevice(int which) { lessons.device = Device(which); }
EXPORT(tune) void tune(double balance, double catchGrip, double sidecut) {
    sim.tune.balance = balance; sim.tune.catchGrip = catchGrip; sim.tune.sidecut = sidecut;
}
// For films and tests: a scripted rider in the player's place, down the line they are on or the level, until the next start.
EXPORT(rideItself) void rideItself(double offset) {
    const Mountain::Near n = course->mountain ? course->mountain->nearest(sim.s.pos.x, sim.s.pos.y, 8) : Mountain::Near{};
    if (n.trail >= 0) {
        auto w = std::make_shared<TrailRider>();
        w->start(course->mountain->trails[size_t(n.trail)], n.point);
        w->offset = offset;
        scripted = [w] { return w->ride(sim.s, sim.tune, 1.0 / 120); };
    } else if (!course->paths.empty()) {
        auto p = std::make_shared<PathRider>();
        p->habits.aside = offset;
        scripted = [p] { return p->ride(sim.s, sim.tune, *course, 1.0 / 120); };
        if (!course->charges().empty()) {  // a hill with one tunnel in it
            PilotOptions o;
            o.lane = [offset](double x) { return x < 285 ? offset : 0; };
            auto hill = std::make_shared<Pilot>(*course, skills::expert, 9, o);
            const double in = course->paths.pointAt(0, 0, 0).x - 2, out = course->paths.pointAt(0, course->paths.lengthOf(0), 0).x + 1;
            scripted = [p, hill, in, out] {
                const Input a = (*hill)(sim.s, 1.0 / 120), b = p->ride(sim.s, sim.tune, *course, 1.0 / 120);
                return sim.s.pos.x > in && sim.s.pos.x < out ? b : sim.s.airborne && sim.s.pos.x > out ? Input{} : a;
            };
            p->habits.aside = 0;
        }
    } else {
        PilotOptions o;
        if (offset != 0) o.lane = [offset](double x) { return course->trackCentre(x) + offset; };
        auto p = std::make_shared<Pilot>(*course, skills::expert, 9, o);
        scripted = [p] { return (*p)(sim.s, 1.0 / 120); };
    }
}
// The same from a little above one of the ways beside a run, and down that.
EXPORT(rideWay) void rideWay(int number, int way, double before) {
    if (int(course->id) + 1 != number) chooseCourse(number);
    lookAt(number, course->ways()[size_t(way)].x0 - before, 9);
    const Way& w = course->ways()[size_t(way)];  // of the course that was just made
    const auto on = [&w](double x) { return x > w.x0 && x < w.x1; };
    PilotOptions o;
    o.lane = o.middle = [on, &w](double x) { return on(x) ? w.line(x) : course->trackCentre(x); };
    o.wide = [on, &w](double x) { return on(x) ? w.half(x) : course->trackHalf(x); };
    auto p = std::make_shared<Pilot>(*course, skills::expert, 9, o);
    scripted = [p] { return (*p)(sim.s, 1.0 / 120); };
}
// The rest of a step while the chairlift has the rider.
static bool onLift(const Input& asked) {
    const bool was = lift.on();
    if (pretend) company.seats(lift.friends); else lift.friends.clear();
    if (!lift.step(sim.s, asked, menu.settings.goofy, sim.tune, *course, 1.0 / 120)) return false;
    if (!was) { finish = 0; ghosts.over(); coach.reset(); advice.clear(); scripted = nullptr; besideMe.reset(); }
    hands = lift.hands();
    if (lift.jumped()) { snow.reset(sim.s.pos); life->restored(); riders->restored(sim.s); facing = sim.s.vel; camera.restart(sim.s, facing, *course); }
    if (lift.arrived()) { timer.reset(); partway = true; facing = sim.s.vel; stick.reset(facing); helper.reset(); hands = {}; }
    const Ground g = snow.under(course->beneath(sim.s), sim.s, sim.tune, 1.0 / 120);
    snow.step(sim.s, sim.tune, g, *course, 1.0 / 120);
    riders->step(sim.s, sim.tune, g, snow, 1.0 / 120);
    riders->nudge = 0;
    riders->struck = false;
    sinceStart += 1.0 / 120;
    company.liftClock = lift.clock;
    if (pretend) {
        pretend->step(sim.s, company, sinceStart, 1.0 / 120);
        company.step(sinceStart, 1.0 / 120, *course, *riders, snow);
    }
    sound.update(sim.s, g.surface, 1.0 / 120, snow.jolt);
    for (int i = 0; i < SoundFeel::HitCount; ++i) hits[i] = std::max(hits[i], sound.hit[i]);
    return true;
}
EXPORT(liftTime) double liftTime() { return lift.clock; }  // for everything that draws or hears the chairs
EXPORT(liftState) const double* liftState() {  // for tests: the stage, the chair, whether somebody shares it, the fade
    const double v[] = {double(lift.stage()), double(lift.chair()), double(lift.companion()), lift.fade()};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(liftGate) const double* liftGate(int i, double up, double aside) {  // for films and tests: a spot by a lift, and the way down it. Zeroes when there is none
    std::fill(out, out + 6, 0.0);
    if (size_t(i) >= course->lifts().size()) return out;
    const Lift& l = course->lifts()[size_t(i)];
    const double v[] = {l.xAt(up, aside), l.yAt(up, aside), -l.ux, -l.uy, l.length, double(l.open)};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
// For films and tests: a scripted rider down the level and on into the lift beside its end.
EXPORT(rideToLift) void rideToLift() {
    if (course->mountain || course->lifts().empty()) return;
    const Lift& l = course->lifts()[0];
    PilotOptions o;
    o.lane = [&l](double x) {
        const double t = std::max(0.0, std::min(1.0, (x - course->length + 45) / 65)), way = t * t * (3 - 2 * t);
        const double up = (x - l.bx) / l.ux;  // the lane runs a little askew
        return course->trackCentre(x) * (1 - way) + l.yAt(up, Lift::apart / 2) * way;
    };
    auto p = std::make_shared<Pilot>(*course, skills::expert, 9, o);
    scripted = [p] { return (*p)(sim.s, 1.0 / 120); };
}
EXPORT(rideFrom) void rideFrom(double x, double y, double wx, double wy, double speed) { place(x, y, {wx, wy, 0}, speed); partway = true; facing = sim.s.heading; riders->restored(sim.s); animator.reset(); stick.reset(facing); helper.reset(); }
// The feet's stick as it reads, right and up: how much it twists the board, and presses the front foot.
EXPORT(stickTwist) double stickTwist(double x, double y) { return StickLean::feet(x, y).twist; }
EXPORT(stickFeet) double stickFeet(double x, double y) { return StickLean::feet(x, y).press; }
static bool handLeft = false, handRight = false;  // held out by the player
EXPORT(hands) void setHands(int left, int right) { handLeft = left != 0; handRight = right != 0; }
EXPORT(step) void step(double lean, double left, double right, double twist, double fore, double feet) {
    menu.trials().apply(sim, stick, snow, animator, menu.board());
    if (planting) { planting = false; if (menu.practicing()) spots.plant(wholeRide()); }
    spots.pushes = menu.trials().on[Trials::Push];
    if (lessons.current() < 0 && (!errands.chosen() || lift.on()) && onLift({lean, left, right, twist, fore, false})) {
        if (errands.chosen()) errands.update(sim.s, *riders, *course, 1.0 / 120);
        return;
    }
    errands.school.goofy = menu.settings.goofy; errands.school.device = lessons.device; errands.school.stick = &stick;
    errands.school.level = menu.control(); errands.school.speaking = menu.talking();
    errands.act = menu.act();
    for (int k = 1; k < 3; ++k) errands.taught[k] = menu.taught(k);
    const double slow = errands.slow(), mine = slow / 120;  // a player in the middle of a lesson has slower time than everybody else
    blasts.step(*course, sim.s, snow, 1.0 / 120);
    const Ground g = snow.under(course->beneath(sim.s), sim.s, sim.tune, mine);
    // The stick's up and down has a wide dead zone, the keys none.
    stick.onScreen = menu.settings.screenLean;
    stick.swapped = menu.settings.swapSticks;
    const double reins = menu.reins();
    const Input given{lean * reins, left * reins, right * reins, twist * reins, fore * reins, menu.jumping(), feet * reins, handLeft && reins > 0.5, handRight && reins > 0.5};
    const Input asked = stick.aim(given, sim.s, lessons.device == Device::Keyboard ? 0 : 0.185, 1.0 / 120);
    helper.level = menu.control();
    helper.holds = menu.trials().on[Trials::Holds];
    helper.whips = menu.trials().on[Trials::Whips];
    sim.tune.assist = Helper::assistOf(helper.level);
    const bool out_ = lessons.current() < 0 && !errands.chosen() && !menu.practicing() && runOut.on(*course, sim.s, finish);
    hands = errands.plays() ? errands.play(sim.s, *course, 1.0 / 120) : out_ ? runOut.ride(*course, sim.s, 1.0 / 120) : scripted ? scripted() : helper.help(given, asked, sim.s, g, sim.tune, 1.0 / 120);
    const Input eased = spots.ease(hands, 1.0 / 120);
    const bool up = sim.s.fall == Fall::None;
    errands.prepare(sim.tune, sim.s);
    sim.step(eased, g, *course, mine);
    if (out_) runOut.slow(sim.s, 1.0 / 120);
    photos.sun = photoSun(day);
    life->wild(photos.wild);
    photos.others.clear();
    for (const Other& o : nearby(riders.get(), &company)) photos.others.push_back(o.pos);
    if (lessons.current() < 0 && !errands.chosen()) if (const Photo* p = photos.step(*course, sim.s, sim.tune, 1.0 / 120)) { photoDue = *p; crew.took(*p); }
    if (course->mountain) tracks.note(sim.s);
    lessons.update(sim.s, 1.0 / 120);
    coach.record(sim.s, eased, 1.0 / 120);
    if (up && sim.s.fall != Fall::None) {
        coach.goofy = menu.settings.goofy;
        coach.level = helper.level;
        coach.device = lessons.device;
        coach.stick = &stick;
        advice = coach.advise(*course, sim.tune).line;
    }
    snow.still.of[Stillness::Place] = errands.hush();
    State pressing = sim.s;
    pressing.airborne = pressing.airborne || errands.afoot();  // no board to press a hollow
    snow.step(pressing, sim.tune, g, *course, mine);
    riders->step(sim.s, sim.tune, g, snow, 1.0 / 120);
    sim.s.leanRate += riders->nudge;  // brushed by somebody
    riders->nudge = 0;
    ghosts.on = menu.settings.ghost;
    ghosts.step(sim.s, eased, menu.settings.goofy, 1.0 / 120);
    sinceStart += 1.0 / 120;
    if (pretend) {
        pretend->step(sim.s, company, sinceStart, 1.0 / 120);
        company.step(sinceStart, 1.0 / 120, *course, *riders, snow);
    }
    if (riders->struck) {  // riding into somebody ends the ride for both
        riders->struck = false;
        if (slow > 0.9 && sim.s.fall == Fall::None && !sim.s.walks()) { sim.s.fall = Fall::Collided; sim.s.vel = sim.s.vel * 0.5; }
    }
    errands.update(sim.s, *riders, *course, 1.0 / 120);
    errands.watch(sim.s, *course, 1.0 / 120, menu.practicing());
    timer.step(*course, sim.s, 1.0 / 120, !errands.chosen());
    if (!errands.chosen()) spots.update(wholeRide(), eased, g, *course, 1.0 / 120);
    if (errands.gone.on() ? errands.gone.due() : lost.step(sim.s, *course, 1.0 / 120)) putBack();
    sound.update(sim.s, g.surface, 1.0 / 120, snow.jolt);
    for (int i = 0; i < SoundFeel::HitCount; ++i) hits[i] = std::max(hits[i], sound.hit[i]);
}
EXPORT(sounds) double* sounds() {  // a level for each loop, then the pitch of each of the three kinds, then each hit
    double* p = std::copy(std::begin(sound.level), std::end(sound.level), out);
    *p++ = sound.pitch;
    *p++ = sound.windPitch;
    *p++ = sound.edgePitch;
    std::copy(std::begin(hits), std::end(hits), p);
    std::fill(std::begin(hits), std::end(hits), 0.0);
    return out;
}
// The mountain around the ride: the loudness of each bed, where the lift is, how dull it all is, for each rider
// nearby how loud, pan, pitch and how dull, how many voices, then each: which, loud, pan, pitch.
EXPORT(air) const double* airAround(double liftSeconds, int inMenu, double dt) {
    static double said[3 + Ambience::BedCount + (Ambience::passers + 2) * 4 + 16 * 4];
    air->hear(nearby(riders.get(), &company));
    air->gust = std::min(1.0, length(life->wind()) / 9);
    air->rattle = life->rattled;
    air->hearEngines(engines(riders->groomer.get(), sim.s.pos));
    air->update(sim.s, sound, liftSeconds, inMenu != 0, dt);
    double* p = said;
    for (int i = 0; i < Ambience::BedCount; ++i) *p++ = air->level[i] * Ambience::gain(Ambience::Bed(i));
    *p++ = air->liftPan;
    *p++ = air->cutoff;
    for (const Ambience::Passing& a : air->passing) for (double v : {a.loud * Ambience::passingGain, a.pan, a.pitch, a.cutoff}) *p++ = v;
    for (double v : {air->engines.loud * Ambience::engineGain, air->engines.pan, air->engines.pitch, air->engines.cutoff, air->treads.loud * Ambience::treadGain, air->treads.pan, air->treads.pitch, air->treads.cutoff}) *p++ = v;
    *p++ = double(air->heard.size());
    for (const Ambience::Heard& h : air->heard) for (double v : {double(h.what), h.loud * Ambience::gain(h.what), h.pan, h.pitch}) *p++ = v;
    air->heard.clear();
    return said;
}
// The music: which tune, a number that goes up with each one, and how loud. `wait` while the opening film plays.
EXPORT(music) const double* musicNow(int inMenu, int wait, double dt) {
    static double said[3];
    tunes.update(day, length(sim.s.vel), std::max(sound.level[SoundFeel::Slipping], sound.level[SoundFeel::Biting]), menu.settings.music, inMenu != 0, wait != 0, dt);
    said[0] = tunes.tune; said[1] = tunes.serial; said[2] = tunes.level * Music::gain;
    return said;
}
EXPORT(musicFile) const char* musicFile(int tune) { return Music::piece(tune).file; }
// How the place answers: how loud each room is, how loud, how late and where from each echo, then how much of each loop and each hit goes in.
EXPORT(space) const double* spaceAround() {
    static double said[Space::RoomCount + 6 + SoundFeel::LoopCount + SoundFeel::HitCount];
    double* p = std::copy(std::begin(air->space.room), std::end(air->space.room), said);
    for (const Space::Echo& e : air->space.echo) for (double v : {e.loud, e.delay, e.pan}) *p++ = v;
    for (int i = 0; i < SoundFeel::LoopCount; ++i) *p++ = air->space.send(SoundFeel::Loop(i));
    for (int i = 0; i < SoundFeel::HitCount; ++i) *p++ = Space::send(SoundFeel::Hit(i));
    return said;
}
// What a room answers to one click, for the browser to play everything else through: SpaceEffect::longest seconds for each ear.
EXPORT(clicked) const float* clickedIn(int room, double rate) {
    static std::vector<float> answer;
    answer = SpaceEffect::clicked(Space::Room(room), rate);
    return answer.data();
}
// What the other people are saying: how often everybody was stopped, then for each voice at once a number that goes
// up with every new line, which recording it is, how loud, pan, pitch and how dull.
EXPORT(speech) const double* speech() {
    static double said[1 + Voices::slotCount * 6];
    double* p = said;
    *p++ = voices.stopped;
    for (const Voices::Slot& s : voices.slots) for (double v : {double(s.serial), double(s.line * voicesEach + s.voice), s.loud * Voices::gain, s.pan, s.pitch, s.cutoff}) *p++ = v;
    return said;
}
EXPORT(clipName) const char* clipName(int clip) { static std::string name; name = Voices::clip(clip / voicesEach, clip % voicesEach); return name.c_str(); }
EXPORT(snowCells) const Snow::Cell* snowCells() { return snow.cells.data(); }
EXPORT(snowDirtyFrom) int snowDirtyFrom() { return snow.dirtyFrom; }
EXPORT(snowDirtyTo) int snowDirtyTo() { return snow.dirtyTo; }
EXPORT(snowClean) void snowClean() { snow.clearDirty(); }
EXPORT(snowSink) double snowSink() { return snow.sink; }
EXPORT(grainCount) int grainCount() { return int(snow.grains.size() + life->gusts.haze.size()); }
EXPORT(grains) float* grains() {  // x, y, z, volume in litres, age, id, velocity to paint it along
    static float list[(Snow::maxGrains + Gusts::mostHaze) * 9];
    float* p = list;
    for (const auto* some : {&snow.grains, &life->gusts.haze}) for (const Grain& g : *some) for (double v : {g.pos.x, g.pos.y, g.pos.z, g.volume * 1000, g.age, double(g.id % 4095), g.stroke().x, g.stroke().y, g.stroke().z}) *p++ = float(v);
    return list;
}
EXPORT(lightFor) int suits(int id) { return lightFor(CourseId(id)); }
EXPORT(daylightCount) int lightCount() { return daylightCount; }
static double* tell(const Daylight& d) {  // toward the sun, then sun share, facing, sky, mist, wash, snowfall, night, toward the painted sun
    const Vec3 to = d.toSun(), painted = d.paintedSun();
    const double v[] = {to.x, to.y, to.z, d.sun, d.facing(), d.sky(), course ? course->fold.mist(d.mist) : d.mist, d.wash, d.snowfall, d.night, painted.x, painted.y, painted.z, scenery ? scenery->turned() : 0, scenery ? scenery->fall() : 0.15};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(daylight) double* daylight(int i) { return tell(daylights[i]); }
EXPORT(hoursAt) double hoursNow(double unixSeconds) { return hoursAt(unixSeconds); }
EXPORT(timePasses) int timePasses() { return course->mountain != nullptr; }
// The light at a time of hoursAt, for the open mountain, where no shadows are made ahead.
EXPORT(pass) double* pass(double hours) {
    day = daylightAt(hours);
    life->setLight(day, &shade); riders->setLight(day, &shade); air->setLight(day);
    return tell(day);
}
EXPORT(height) double height(double x, double y) { return course->height(x, y); }
EXPORT(snowTop) double snowTop(double x, double y) { return course->snowTop(x, y); }
// Snow that heaves up in a scene: where, how high, and how far it reaches down the hill and across. And how much of that is at a spot.
EXPORT(swell) const double* swellNow() { const auto& w = course->swell; const double v[] = {w.x, w.y, w.high, w.length, w.width}; std::copy(std::begin(v), std::end(v), out); return out; }
EXPORT(cabinShape) const double* cabinShape(int i) {
    const Shape& s = i == 0 ? cabinRoom() : i == 1 ? cabinOutside() : i == 2 ? gemMesh() : boardsWaiting();
    out[0] = double(s.vertices.size()); out[1] = double(s.indices.size()); out[2] = double(size_t(s.vertices.data())); out[3] = double(size_t(s.indices.data()));
    return out;
}
// Where the cabin and the stone are and how they are: see rig/cabin.js. Then who stands near it, six times feet and height.
EXPORT(cabin) const double* cabinNow() {
    const Cabin& c = course->cabin; const Gem& g = course->gem; const Vec3 top = c.top(), stone = carried(g, animator, sim.s, snow.sink);
    const double v[] = {double(c.there), c.at.x, c.at.y, c.at.z, c.yaw, double(c.inside), c.real, top.x, top.y, top.z, stone.x, stone.y, stone.z, double(g.shown), g.glow, double(c.there && c.inside), turnedBy(g, sim.s), double(c.boards)};
    std::fill(out, out + 42, 0.0);
    std::copy(std::begin(v), std::end(v), out);
    const std::vector<Vec4> near = shadowsBy(g, sim.s.pos, *riders);
    for (size_t i = 0; i < near.size(); ++i) { double* to = out + 18 + 4 * i; to[0] = near[i].x; to[1] = near[i].y; to[2] = near[i].z; to[3] = near[i].w; }
    return out;
}
EXPORT(cabinTry) void cabinTry(int inside, double real, double glow, int shown) { course->cabin.inside = inside; course->cabin.real = real; Gem& g = course->gem; g.at = course->cabin.rests(); g.shown = shown; g.glow = glow; g.turned = 0.3; }  // for pictures
EXPORT(pace_) double paceAt(double x, double y, double z) { return snow.still.flow({x, y, z}, false, true); }  // how fast the snow's time goes there, below 0 where it rises
EXPORT(swellAt) double swellAt(double x, double y) { return course->swell.at(x, y); }
EXPORT(hill) double hill(double x, double y) { return course->hill(x, y); }
EXPORT(wornAt) double wornAt(double x, double y) { return course->wornAt(x, y); }
EXPORT(ice) double ice(double x, double y) { return course->iceAt(x, y); }
EXPORT(grey) double grey(double x, double y) { return course->greyAt(x, y); }
EXPORT(firmAt) double firmAt(double x, double y) { return course->firmAt(x, y); }
EXPORT(firmness) const float* firmness(double x0, double y0, double step, int nx, int ny) {  // the same for many spots at once
    static std::vector<float> firm;
    firm.resize(size_t(nx) * size_t(ny));
    for (int i = 0; i < nx; ++i) for (int j = 0; j < ny; ++j) firm[size_t(i) * size_t(ny) + size_t(j)] = float(course->firmAt(x0 + i * step, y0 + j * step));
    return firm.data();
}
EXPORT(centre) double centre(double x) { return course->trackCentre(x); }
EXPORT(half) double half(double x) { return course->trackHalf(x); }
EXPORT(poleCount) int poleCount() { return int(course->poles.size()); }
EXPORT(pole) double* pole(int i) {
    const Pole& p = course->poles[size_t(i)];
    out[0] = p.x; out[1] = p.y; out[2] = p.kind;
    return out;
}
EXPORT(dyeCount) int dyeCount() { return int(course->dyes.size()); }
EXPORT(dyeShape) const double* shapeOfDye(int i) {  // how many numbers, then they, three to a corner
    static std::vector<double> all;
    all.assign(1, 0);
    const auto hill = [](double x, double y) { return course->hill(x, y); };
    const double side = course->halfWidth + 17, along = course->length + 145;  // the sheet of snow in main.js, in steps of about 0.8 m
    const auto drawn = snowAsDrawn(hill, -25, -side, along / std::ceil(along / 0.8), 2 * side / std::ceil(2 * side / 0.8));
    for (const Vec3& p : course->paths.empty() ? dyeShape(course->dyes[size_t(i)], drawn) : dyeShape(course->dyes[size_t(i)], hill)) { all.push_back(p.x); all.push_back(p.y); all.push_back(p.z); }
    all[0] = double(all.size() - 1);
    return all.data();
}
EXPORT(courseSide) double courseSide() { return course->halfWidth; }
EXPORT(courseLength) double courseLength() { return course->length; }
EXPORT(featureCount) int featureCount() { return int(course->features.size()); }
EXPORT(feature) double* feature(int i) {
    const Feature& f = course->features[size_t(i)];
    const double v[] = {double(f.roof ? Feature::Lead : f.kind), f.x0, f.x1, f.y0, f.y1, f.height};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(rockTone) double toneOfRock(int i, double x, double y) { return rockLook(course->features[size_t(i)], x, y).tone; }
EXPORT(rockRise) double riseOfRock(int i, double x, double y) { return rockLook(course->features[size_t(i)], x, y).rise; }
EXPORT(lipPaint) const double* paintOnLip(int i) {  // three strips: x0, x1, y0, y1
    const auto strips = lipPaint(course->features[size_t(i)]);
    for (size_t k = 0; k < strips.size(); ++k) { out[k * 4] = strips[k].x0; out[k * 4 + 1] = strips[k].x1; out[k * 4 + 2] = strips[k].y0; out[k * 4 + 3] = strips[k].y1; }
    return out;
}
EXPORT(railShape) const double* shapeOfRail(int i) {  // how many numbers, then they, three to a corner
    static std::vector<double> all;
    all.assign(1, 0);
    for (const Vec3& p : railShape(course->features[size_t(i)], [](double x, double y) { return course->metalBase(x, y); }, [](double x, double y) { return course->hill(x, y); })) { all.push_back(p.x); all.push_back(p.y); all.push_back(p.z); }
    all[0] = double(all.size() - 1);
    return all.data();
}
EXPORT(bends) int bends(int i) { return course->features[size_t(i)].bend != nullptr; }
EXPORT(bentDeck) const double* deckOfBent(int i) {  // the same, of the deck of a box that bends
    static std::vector<double> all;
    all.assign(1, 0);
    for (const Vec3& p : bentDeck(course->features[size_t(i)], [](double x, double y) { return course->metalBase(x, y); }, 0.01)) { all.push_back(p.x); all.push_back(p.y); all.push_back(p.z); }
    all[0] = double(all.size() - 1);
    return all.data();
}
EXPORT(boxDeck) const double* deckOfBox(int i) {  // x0, x1, y0, y1, tone
    const PaintStrip d = boxDeck(course->features[size_t(i)]);
    out[0] = d.x0; out[1] = d.x1; out[2] = d.y0; out[3] = d.y1; out[4] = deckTone;
    return out;
}
// The mountain. Shapes 0 up are Scenery::Kind, then the land and the cable, then the trees that are made and not modelled.
static const std::vector<Shape>& madeTrees() { static const std::vector<Shape> made = {Scenery::madeTree(5), Scenery::madeTree(6)}; return made; }
static const Shape& shapeOf(int i) { return i < Scenery::KindCount ? scenery->shapes[i] : i == Scenery::KindCount ? scenery->landMesh : i == Scenery::KindCount + 1 ? scenery->cable : madeTrees()[i - Scenery::KindCount - 2]; }
EXPORT(giveModel) int giveModel(int i, const uint8_t* data, int size) { return Models::give(i, data, size_t(size)); }  // by its place in Models::files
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
    const Ground g = course->beneath(s.pos);
    const double v[] = {s.pos.x, s.pos.y, s.pos.z, s.heading.x, s.heading.y, s.heading.z, s.up.x, s.up.y, s.up.z,
                        s.edge, s.lean, length(s.vel), s.balancedLean, s.strain, s.slip, double(s.travel), double(s.fall),
                        double(s.catching), sim.tune.maxLean, double(s.airborne), s.airTime, s.load / sim.tune.gravity,
                        g.surface.hold, s.slipAngle, s.skid, s.pile, s.pitch, s.trim, s.sink, s.buried, noseWarning(s), g.surface.depth};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
// Snow that is not a hill, from core/Paths.h, and the hill as it is left between it. 0 and up the snow, then the far sides.
static std::vector<const Paths::Sheet*> sheets;
static std::vector<Paths::Sheet> hillSheets, chargeSheets;  // of the second, two for each charge: before and after
EXPORT(pathSheets) int pathSheets() {  // how many of them take the snow's own material. The rest are as many again as there are paths' pieces
    sheets.clear();
    hillSheets.clear();
    chargeSheets.clear();
    if (course->paths.empty() && course->charges().empty()) return 0;
    for (double x = -25; x < course->length + 120; x += 40) hillSheets.push_back(course->hillPiece(x, x + 40, -course->halfWidth - 17, course->halfWidth + 17, 0.8));
    for (const auto& s : hillSheets) sheets.push_back(&s);
    for (size_t i = 0; i < course->charges().size(); ++i) for (bool after : {false, true}) chargeSheets.push_back(course->chargePiece(i, after, -25, -course->halfWidth - 17, 0.8));
    for (const auto& s : chargeSheets) sheets.push_back(&s);
    for (const auto& s : course->paths.snow) sheets.push_back(&s);
    const int snowy = int(sheets.size());
    for (const auto& s : course->paths.under) sheets.push_back(&s);
    return snowy;
}
static int chargeSheet(int i) { const int k = i - int(hillSheets.size()); return k < int(chargeSheets.size()) ? k : -1; }  // below 0 for any other
EXPORT(sheetGate) int sheetGate(int i) { return chargeSheet(i) >= 0 ? -1 : sheets[size_t(i)]->gate; }  // other than 0 if it is not always to be seen
EXPORT(sheetHidden) int sheetHidden(int i) {
    if (const int k = chargeSheet(i); k >= 0) return course->blown(size_t(k / 2)) != (k % 2 == 1);
    return course->paths.passing(sheets[size_t(i)]->gate, sim.s);
}
EXPORT(courseFrosted) double courseFrosted() { return course->frosted(); }
EXPORT(courseHigh) int courseHigh() { return course->treeless() ? 1 : 0; }
EXPORT(pathCount) int pathCount() { return int(course->paths.count()); }
EXPORT(blastsDone) int blastsDone() { return course->blows(); }  // for tests
EXPORT(sheetCount) int sheetCount() { return int(sheets.size()); }
EXPORT(sheetCornerCount) int sheetCornerCount(int i) { return int(sheets[size_t(i)]->corners.size()); }
EXPORT(sheetCorners) const float* sheetCorners(int i) { return &sheets[size_t(i)]->corners[0].x; }
EXPORT(sheetIndexCount) int sheetIndexCount(int i) { return int(sheets[size_t(i)]->indices.size()); }
EXPORT(sheetIndices) const unsigned* sheetIndices(int i) { return sheets[size_t(i)]->indices.data(); }
EXPORT(boneCount) int boneCount() { return rider::BoneCount; }
// Loses the balance on demand, to look at a fall. Side is 1 toward the toes.
EXPORT(showFall) void showFall(int kind, double side) { sim.s.fall = Fall(kind); sim.s.lean = menu.settings.goofy ? -side : side; }
// Pulled up by whoever is near, or by themselves.
static void rise() {
    if (sim.s.fall == Fall::None || sim.s.rising) return;
    sim.s.rising = true;
    sim.s.helped = riders->help(sim.s, animator);
}
// One of the moments between people next, to look at it: Riders::Moment.
EXPORT(moment) void moment(int which) { riders->wish = Riders::Moment(which); }
// Where the one it is about is now: x, y, z, and whether it plays.
EXPORT(momentAt) const double* momentAt() { static double at[4]; at[3] = 0; if (riders->playing() != Riders::Moment::None && !riders->cast_of().empty()) if (const auto* p = riders->person(riders->cast_of()[0])) { at[0] = p->sim.s.pos.x; at[1] = p->sim.s.pos.y; at[2] = p->sim.s.pos.z; at[3] = 1; } return at; }
EXPORT(getUp) void getUp() { rise(); }
EXPORT(cameraStyle) void cameraStyle(int i) { menu.settings.camera = camera.style = i; }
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
EXPORT(pose) const double* pose(double dt) {
    animator.goofy = menu.settings.goofy;
    animator.posesPerSecond = (riders->ones = menu.ones(errands.view())) ? 0 : 12;
    animator.sunk = snow.sink;
    animator.afoot = errands.afoot(); animator.manner = errands.manner(); animator.offer = errands.offer();
    errands.hold(menu.stage(), *riders, animator, sim.s, riders->ones);
    animator.wind = life->wind();
    animator.glances = errands.glances(animator.glance);
    animator.update(sim.s, hands, sim.tune, dt * errands.body(), false, course.get());
    sound.touch(rider::touching(animator, sim.s, *course));
    rider::tumble(animator, sim.s, *course, snow, dt);
    caked.update(animator, sim.s, *course, snow, dt);
    animator.holdBack(sim.s, dt);  // moves the rider for the next pose, so it comes last
    for (int i = 0; i < rider::BoneCount; ++i) {
        const rider::BonePose& b = animator.pose[size_t(i)];
        const double v[] = {b.pos.x, b.pos.y, b.pos.z, b.turn.x, b.turn.y, b.turn.z, b.turn.w};
        std::copy(std::begin(v), std::end(v), bonesOut + i * 7);
    }
    return bonesOut;
}
// Snow stuck to the rider, core/Caked.h: where and how far round, four numbers a patch, and how much is on each.
EXPORT(cakedCount) int cakedCount() { return rider::patchCount; }
EXPORT(cakedWhere) const float* cakedWhere() {
    static float where[rider::patchCount * 4];
    for (int i = 0; i < rider::patchCount; ++i) {
        const rider::Patch& p = rider::patches[i];
        const double v[] = {p.at.x, p.at.y, p.at.z, p.reach};
        std::copy(std::begin(v), std::end(v), where + i * 4);
    }
    return where;
}
EXPORT(deck) int deck() { return sim.s.board; }  // which of Boards.h
EXPORT(stretch) const double* stretch() {  // of each bone: along, across and up, against the model
    static double out[rider::BoneCount * 3];
    for (int i = 0; i < rider::BoneCount; ++i) { const Vec3 v = animator.stretch(i); out[i * 3] = v.x; out[i * 3 + 1] = v.y; out[i * 3 + 2] = v.z; }
    return out;
}
EXPORT(cakedOn) const float* cakedOn() { return caked.on.data(); }
// ---------- the open mountain ----------
static std::vector<uint8_t> given;
static std::vector<float> many;
EXPORT(mountainId) int mountainId() { return int(CourseId::Mountain); }
EXPORT(room) uint8_t* room(int size) { given.assign(size_t(size), 0); return given.data(); }  // for the page to put a file in
EXPORT(mountainLoad) int mountainLoad(const uint8_t* data, int size) {
    const bool good = theMountain().load(data, size_t(size));
    given = {};
    if (course && course->mountain) {  // begun before the mountain was here, so what stands on it is missing
        course = nullptr;
        raise(CourseId::Mountain, slope);
        resetRide();
    }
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
// For films and tests: rides start on this trail until another start is picked.
EXPORT(startOn) void startOn(int i, int point) { menu.dropAt(i, point); resetRide(); }
// The snow under the rider has changed, so they stand on it afresh.
EXPORT(standAgain) void standAgain() { const Vec3 way = facing; place(sim.s.pos.x, sim.s.pos.y, sim.s.heading, length(sim.s.vel)); facing = way; }
// The player's own marks. Pressing the last ride gives the number of 8 m tiles that changed, at tracksTouched.
static std::vector<double> touched;
static int drawAgain() {
    touched.clear();
    for (int64_t key : tracks.touched) { touched.push_back(double(int(key >> 32)) * Wear::tileSize); touched.push_back(double(int32_t(key & 0xffffffff)) * Wear::tileSize); }
    tracks.touched.clear();
    return int(touched.size() / 2);
}
// The look of the last few rides, kept as a file of its own. 0 when nothing is new.
EXPORT(linesSave) int linesSave() {
    riders->keepLine();
    if (!oldTracks().changed) return 0;
    oldTracks().changed = false;
    given = oldTracks().save();
    return int(given.size());
}
EXPORT(linesLoad) int linesLoad(const uint8_t* data, int size) { return oldTracks().load(data, size_t(size)); }
EXPORT(tracksPress) int tracksPress() { tracks.press(theMountain()); return drawAgain(); }
EXPORT(tracksClear) int tracksClear() { oldTracks().clear(); riders->trails.relay(); tracks.clear(theMountain()); return drawAgain(); }
EXPORT(tracksTouched) const double* tracksTouched() { return touched.data(); }  // x, y of each
EXPORT(tracksSave) int tracksSave() { given = tracks.save(theMountain()); return int(given.size()); }  // bytes, at tracksSaved
EXPORT(tracksSaved) const uint8_t* tracksSaved() { return given.data(); }
EXPORT(tracksLoad) int tracksLoad(const uint8_t* data, int size) { return tracks.load(theMountain(), data, size_t(size)); }
// Height and how worn the snow is, two numbers a spot, along y first. With wide steps a narrow
// trail would slip between the spots, so there the most worn snow nearby counts.
// The player's best rides, for the page to keep. Saving gives their bytes, at tracksSaved, or 0 when nothing is new.
EXPORT(ghostsSave) int ghostsSave() { if (!ghosts.changed) return 0; ghosts.changed = false; given = ghosts.save(); return int(given.size()); }
EXPORT(ghostsOver) void ghostsOver() { ghosts.over(); }  // the page is closing
EXPORT(ghostsLoad) int ghostsLoad(const uint8_t* data, int size) { return ghostsRead = ghosts.load(data, size_t(size)); }
EXPORT(ghost) const double* ghostNow() {  // for tests: how strongly it shows, and where
    const Vec3 p = ghosts.state().pos;
    const double v[] = {ghosts.strength(), p.x, p.y, p.z, double(ghosts.bests().size())};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
// Scripted friends through a pretend connection, one of `weathers`. They come at the next start.
EXPORT(friends) void friends(int count, int weather) { friendCount = count; company.alike = count == 1; for (int i = 0, k = 0; i < count; ++i, ++k) { if (k == scarfWorn) ++k; company.dye(i, k % scarf::dyes); } friendWeather = std::max(0, std::min(3, weather)); if (!count) { pretend.reset(); company.clear(); } }
// The dyes of core/Scarves.h, and which of them the player wears.
EXPORT(scarves) const float* scarves() { static float all[scarf::dyes * 3]; for (int i = 0; i < scarf::dyes; ++i) std::copy(scarf::dye[i].worn, scarf::dye[i].worn + 3, all + i * 3); return all; }
EXPORT(split) void split(int which) { shareOf = which; if (which == 2) menu.startSecond(); }
EXPORT(lens) double lens(double degrees, double aspect) { return RideCamera::lens(degrees, aspect); }
EXPORT(wear) void wear(int color) { scarfWorn = color; }
EXPORT(worn) int worn() { return friendCount ? scarfWorn : 0; }
EXPORT(friendAt) const double* friendAt(int i) {  // for tests: where, how late, how strongly
    const auto m = company.members().find(i);
    if (m == company.members().end()) return nullptr;
    const State& s = m->second.ride.state();
    const double v[] = {s.pos.x, s.pos.y, s.pos.z, m->second.ride.delay(), m->second.ride.strength()};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(ground) const float* ground(double x0, double y0, double step, int nx, int ny) {
    const Mountain& m = theMountain();
    many.resize(size_t(nx) * size_t(ny) * 2);
    float* p = many.data();
    const int look = step > 0.9 && step < 5 ? int(step / 1.2) + 1 : 0;
    for (int i = 0; i < nx; ++i) {
        for (int j = 0; j < ny; ++j) {
            const double x = x0 + i * step, y = y0 + j * step;
            const Wear::Mark w = m.wear.at(x, y);
            double worn = m.worn(x, y);
            for (int k = -look; k <= look; ++k) if (k) worn = std::max(worn, m.worn(x, y + k * step / 2 / look));
            *p++ = float(step > 2 ? m.broad(x, y) + w.height : m.hill(x, y));
            *p++ = float(std::min(1.0, std::max(worn, Mountain::groomedWash * m.groomed(x, y))));
        }
    }
    return many.data();
}
// How icy the snow is at the same spots, or 0 when none of it is.
EXPORT(groundIce) const float* groundIce(double x0, double y0, double step, int nx, int ny) {
    static std::vector<float> ice;
    ice.assign(size_t(nx) * size_t(ny), 0);
    bool any = false;
    for (int i = 0; i < nx; ++i) for (int j = 0; j < ny; ++j) if (const double k = theMountain().iceAt(x0 + i * step, y0 + j * step); k > 0) { ice[size_t(i) * size_t(ny) + size_t(j)] = float(k); any = true; }
    return any ? ice.data() : nullptr;
}
EXPORT(placeCount) int placeCount() { return int(theMountain().places.size()); }
EXPORT(place) const double* placeSpot(int i) { return &theMountain().places[size_t(i)].x; }  // x, y, how near finds it
EXPORT(placeName) const char* placeName(int i) { return theMountain().places[size_t(i)].name.c_str(); }
EXPORT(placeTrail) int placeTrail(int i) { return theMountain().places[size_t(i)].trail; }  // -1 when it is no line
EXPORT(visit) int visit(double x, double y) { return theMountain().visit(x, y); }
EXPORT(rememberPlace) void rememberPlace(int i) { theMountain().places[size_t(i)].found = true; }
EXPORT(placeTold) const char* placeTold(int i) { static std::string text; text = theMountain().tell(i); return text.c_str(); }
// Where the same spots as in ground() lie on a groomed run, four numbers each, or 0 when none of them does.
EXPORT(beds) const float* beds(double x0, double y0, double step, int nx, int ny) {
    static std::vector<float> list;
    list.assign(size_t(nx) * size_t(ny) * 4, 0);
    bool any = false;
    float* p = list.data();
    for (int i = 0; i < nx; ++i) for (int j = 0; j < ny; ++j, p += 4) {
        const Groomer::Bed b = groomedRuns().bed(x0 + i * step, y0 + j * step);
        if (b.groomed <= 0) continue;
        any = true;
        p[0] = float(b.across), p[1] = float(b.share), p[2] = float(b.along), p[3] = float(b.groomed);
    }
    return any ? list.data() : nullptr;
}
EXPORT(setHours) void setHours(double h) { hours = h; }
// How far the cats have got, how fresh the rest is, then their lamps. After ridersDraw().
EXPORT(evening) const double* evening(double x, double y, double z) {
    std::fill(std::begin(out), std::end(out), 0.0);
    if (!riders->groomer) return out;
    out[0] = riders->groomer->done(), out[1] = riders->groomer->fresh();
    int n = 2;
    for (const auto& lamp : riders->groomer->lamps({x, y, z})) for (float v : lamp) out[n++] = double(v);
    return out;
}
EXPORT(cats) const double* catAt(int i) {  // for tests: how many are near, then where one is and the way it drives
    std::fill(std::begin(out), std::end(out), 0.0);
    if (!riders->groomer) return out;
    const auto& all = riders->groomer->nearby();
    out[0] = double(all.size());
    if (size_t(i) < all.size()) { const auto& c = all[size_t(i)]; const double v[] = {c.pos.x, c.pos.y, c.pos.z, c.way.x, c.way.y}; std::copy(std::begin(v), std::end(v), out + 1); }
    return out;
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

// Christmas lights: the trees that wear them in this course, laid out like tree(), and the bulbs of each kind of tree.
static std::vector<double> lit;
EXPORT(litTrees) int litTrees(int month) {
    lit.clear();
    if (TreeLights::season(month)) for (const TreePlace& t : TreeLights::hang(*course, *scenery)) for (double v : {t.x, t.y, t.z, t.yaw, t.scale, double(t.kind)}) lit.push_back(v);
    return int(lit.size() / 6);
}
EXPORT(litList) const double* litList() { return lit.data(); }
EXPORT(bulbCount) int bulbCount(int kind) { return kind < TreeLights::kinds ? TreeLights::count(kind) : 0; }
// Tracks that glow: x, y, z and whether it goes on from the one before.
EXPORT(ribbon) int ribbon() {
    lit.clear();
    for (const auto& line : TreeLights::ribbons(*course)) for (const Vec3& p : line) for (double v : {p.x, p.y, p.z, &p == &line[0] ? 0.0 : 1.0}) lit.push_back(v);
    return int(lit.size() / 4);
}
EXPORT(bulbList) const int16_t* bulbList(int kind) { return &TreeLights::spots(kind)->x; }

// ---------- menus and what is drawn over the ride ----------
static ui::MenuInput menuIn;
static bool looking = false;  // back at the fall, for whoever asks
static std::string words;     // text going either way
static std::string found;     // a trail come upon for the first time
static int planFor = 0;  // a plan for another hill: 1 as a guest is asked, 2 as the host waits, 3 when that has taken long
static bool planSaid = false;
static Update newer;  // of the game, to look at
EXPORT(updateStage) void updateStage(int stage) { newer = {Update::Stage(stage), 999, "", 100, 42}; }
EXPORT(friendsPlan) void friendsPlan(int whose, int said) { planFor = whose; planSaid = said != 0; }
static ui::RideView rideView() {
    ui::RideView v;
    v.state = &sim.s; v.tune = &sim.tune; v.course = course.get();
    v.input = hands; v.time = clock_; v.finish = finish;
    v.lesson = &lessons.view(); v.mission = &errands.view(); v.advice = advice; v.landed = coach.advice().kind == Advice::Landing;
    v.note = spots.line(); v.noteStrength = spots.strength(); v.returns = spots.returns() + partway;
    v.found = found;
    v.photos = &photos.album; v.photoSaid = photoSaid;
    v.stick = &stick;
    v.riders = riders.get();
    v.camera = &camera; v.trees = scenery ? &scenery->trees : nullptr;
    v.spot = spots.any();
    v.lifted = lift.on(); v.idle = errands.idle(); v.skip = lift.hint(); v.cover = std::max(lift.fade(), errands.gone.on() ? 0 : lost.fade());
    // Scripted friends stand in for real ones, to try the menu with.
    static ui::FriendsView friends;
    if (friendCount) {
        static const char* names[] = {"Ada", "Ben", "Cleo", "Dov", "Ines", "Jonah", "Kit"};
        friends = {};
        friends.ready = true;
        friends.stage = pretend ? ui::FriendsView::Hosting : ui::FriendsView::Alone;
        for (const auto& m : company.members()) {
            ui::FriendsView::Person p{uint64_t(m.first), names[m.first % 7]};
            p.color = m.second.outfit.scarf;
            p.seen = company.spot(m.first, p.head, p.there);
            friends.here.push_back(p);
        }
        friends.color = scarfWorn;
        friends.half = shareOf; friends.stacked = menu.settings.stacked; friends.homely = shareOf == 1; friends.canSplit = friends.canSwap = true;
        if (shareOf) for (auto& p : friends.here) p.name = shareOf == 1 ? "Player 2" : "Player 1";
        friends.codes = true;
        if (pretend && !shareOf) friends.code = "48213";
        if (shareOf) {}
        else if (pretend) friends.around = {{90, "Eli"}, {91, "Fay", true}}; else friends.asking = {{92, "Gus"}};
        if (planFor) {
            if (planFor == 1) friends.stage = ui::FriendsView::Joined;
            friends.plan = {int(CourseId::TreeRun) + 1, -1, 1 + planSaid, int(friends.here.size()) + 1, planSaid, planFor == 3 ? 20.0 : 5.0};
            friends.asks = planFor > 1;
        }
        v.friends = &friends;
    }
    if (newer.stage) v.update = &newer;
    return v;
}
EXPORT(uiFound) void uiFound() { found = words; }
// Room for text from the page, which then calls uiKey or uiStart.
EXPORT(uiWords) char* uiWords(int size) { words.assign(size_t(size), ' '); return words.data(); }
// Reads what was saved. A course from 1 or a lesson from 0 goes past the title.
EXPORT(uiStart) void uiStart(int number, int lesson) {
    menu.load(words);
    for (int i = 0; i < Lessons::Count; ++i) lessons.best[i] = menu.stars(i);
    menu.canQuit = menu.canTime = false;
    menu.autoLight = 0;
    chooseCourse(standing(CourseId(number - 1)) ? number : menu.course());
    if (lesson >= 0 && lesson < Lessons::Count) chooseLesson(lesson);
    const bool ride = number > 0 || lessons.current() >= 0;
    if (!ride && menu.lesson() >= 0) chooseLesson(menu.lesson());
    if (ride) menu.startRide(int(course->id) + 1, lessons.current());
}
EXPORT(uiMission) void uiMission(int i) { if (i >= 0 && i < Missions::count()) { chooseMission(i); menu.startMission(i); } }  // straight to one, past the title
// The files of data/scenes, before the first ride: the name in words and then the text. Says what is wrong, or nothing.
EXPORT(sceneFile) const char* sceneFile(int nameLength) {
    static std::string said;
    const std::string name = words.substr(0, size_t(nameLength)), text = words.substr(size_t(nameLength));
    if (name == "spoken") { scenes().readSpoken(text); return ""; }
    said = name == "cast" ? scenes().readCast(text) : scenes().read(name, text);
    if (!said.empty()) said = name + ", " + said;
    return said.c_str();
}
// A level of a player's, in the same way.
EXPORT(levelFile) const char* levelFile(int nameLength) {
    static std::string said;
    const OwnLevel& own = *fileLevel(LevelFile::give(words.substr(0, size_t(nameLength)), words.substr(size_t(nameLength))));
    said.clear();
    for (const std::string& w : own.wrong) said += own.key + ", " + w + "\n";
    return said.c_str();
}
EXPORT(uiScene) void uiScene(int when) { errands.stand(Scene::When(when)); if (errands.moves()) resetRide(); menu.startScene(Scene::When(when)); }  // one scene of the mission that stands ready
EXPORT(telling) int telling() { return menu.telling() || menu.placing(); }  // a scene has the screen, or a start is being placed: hold the ride still, but go on drawing
EXPORT(pace) double pace() { return menu.pace(); }        // how fast the ride's time goes, below 1 as a scene hands over
EXPORT(blip) double blip() { return menu.blip(); }        // the pitch of a letter's sound to play now, or 0
// The recording of a scene's words to be heard now, or nothing. When the number changes, whatever plays stops and this one starts.
EXPORT(sceneVoice) int sceneVoice() { return menu.voiceSerial(); }
EXPORT(sceneClip) const char* sceneClip() { static std::string name; name = menu.voiceClip(); return name.c_str(); }
// For films and tests: who is speaking in a scene and what of it is written, or nothing.
EXPORT(sceneWords) const char* sceneWords() { static std::string said; said = menu.scene(); return said.c_str(); }
// For films and tests: how it goes: number, passed, failed, stars, time; then what is said about it. And its own time of day, or below 0.
EXPORT(mission) const double* missionNow() {
    const MissionView& m = errands.view();
    const double v[] = {double(errands.current()), double(m.passed), double(m.failed), double(m.stars), m.time};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(missionWords) const char* missionWords() { static std::string said; said = errands.view().status + " | " + errands.view().warning + " | " + errands.view().result; return said.c_str(); }
// For films and tests: a scripted rider for the one that is on, along its tracks from one line to the next.
EXPORT(rideMission) void rideMission() {
    if (errands.chosen() && errands.mission().school) {
        auto pupil = std::make_shared<Pupil>(Pupil{menu.control(), menu.settings.goofy, std::mt19937(1), 0.02});
        scripted = [pupil] {  // through the same help as a player
            const Input want = pupil->play(sim.s, errands.view().chair ? "" : errands.school.key(), errands.school.way());
            return helper.help(want, want, sim.s, course->beneath(sim.s.pos), sim.tune, 1.0 / 120);
        };
        return;
    }
    if (errands.chosen() && !errands.mission().teaches.empty()) {  // does as it is told on the way
        StandIn::Way way;
        way.level = menu.control(); way.goofy = menu.settings.goofy; way.speed = 9;
        auto one = std::make_shared<StandIn>(*course, way);
        scripted = [one] { return one->ride(sim.s, course->beneath(sim.s.pos), sim.tune, 1.0 / 120, &errands); };
        return;
    }
    if (!course->mountain || !errands.chosen()) { rideItself(0); return; }
    const auto line = [](const char* name) { for (const Trail& t : theMountain().trails) if (t.name == name) return &t; return (const Trail*)nullptr; };
    const Mission& m = errands.mission();
    std::vector<const Trail*> legs{line(m.from.line)};
    for (const auto& t : m.tracks) if (line(t.line) != legs.back()) legs.push_back(line(t.line));
    auto w = std::make_shared<TrailRider>();
    w->start(*legs[0], m.from.at);
    w->boldness = 0.8;
    size_t leg = 0;
    scripted = [w, legs, leg]() mutable {
        if (leg + 1 < legs.size()) { const auto& p = legs[leg + 1]->points[8]; if (std::hypot(p.x - sim.s.pos.x, p.y - sim.s.pos.y) < 12) w->start(*legs[++leg], 4); }
        return w->ride(sim.s, sim.tune, 1.0 / 120);
    };
}
EXPORT(missionClass) const char* missionClass() {  // how the campaign's class goes, for the same
    static std::string said;
    const MissionView& v = errands.view();
    said = std::string(errands.school.key()) + "|" + v.brief + "|" + std::to_string(errands.slow()) + "|" + std::to_string(v.close) + "|" + std::to_string(errands.runs());
    return said.c_str();
}
EXPORT(missionHours) double missionHours() { return errands.chosen() ? errands.hours() : -1; }
EXPORT(uiName) const char* uiName() { return ui::gameName; }
EXPORT(uiSave) const char* uiSave() { words = menu.save(); return words.c_str(); }
EXPORT(uiKey) void uiKey() { menuIn.keys.push_back(words); }
EXPORT(uiHold) void uiHold(int down) { menuIn.holding = down != 0; }  // the key for getting up
EXPORT(uiHoldJump) void uiHoldJump(int down) { menuIn.jumping = down != 0; }
EXPORT(uiKeys) void uiKeys(double x, double y) { menuIn.keysX = x; menuIn.keysY = y; }  // W, A, S and D held, right and down positive
EXPORT(uiPad) void uiPad(int on, unsigned pressed, unsigned held, double x, double y, double trigger) {
    menuIn.trigger = trigger;
    menuIn.hasPad = on != 0; menuIn.xbox = on == 2; menuIn.pressed = pressed; menuIn.held = held; menuIn.stickX = x; menuIn.stickY = y;
}
// The opening film, which the page plays: starting it, how long it has left, and how much of its picture and sound to show.
EXPORT(uiTrial) int uiTrial(int i) { return menu.trials().on[i]; }  // whether this new change is on, by Trials::Which
EXPORT(uiFilm) void uiFilm() { menu.startFilm(); }
EXPORT(uiFilmLeft) void uiFilmLeft(double seconds) { menuIn.filmLeft = seconds; }
EXPORT(uiFilmPicture) double uiFilmPicture() { return menu.film(); }
EXPORT(uiFilmSound) double uiFilmSound() { return menu.filmSound(); }
EXPORT(uiMouse) void uiMouse(double x, double y, int click) { menuIn.mouseX = x; menuIn.mouseY = y; menuIn.click = click != 0; }
// One frame of the menus, and what they ask for. Tells the page: hold the ride still, the rider was
// put somewhere, the marks on the snow changed, the settings changed, quit.
EXPORT(uiStep) double* uiStep(double dt) {
    const bool down = sim.s.fall != Fall::None;
    if (down && !menu.paused() && std::find(menuIn.keys.begin(), menuIn.keys.end(), "V") != menuIn.keys.end()) looking = !looking;
    if (shareOf) {  // the made-up other player goes along with everything, but never holds a button
        menu.duet.on = errands.chosen();
        menu.duet.theirs = menu.duet.mine;
        menu.duet.theirs.holds = false; menu.duet.theirs.talk = 0; menu.duet.theirs.rides = menu.duet.theirs.same = true;
    }
    const ui::Commands c = menu.update(menuIn, rideView(), dt);
    menuIn.keys.clear(); menuIn.pressed = 0; menuIn.click = false;
    if (menu.paused() && !lift.on()) lift.clock += dt;  // the chairs behind the menus keep going, unless somebody sits in one
    if (c.skip) lift.skip();
    ghosts.visit(menu.visiting());
    if (ghostsRead && !menu.visiting()) { ghosts.eachFinished([](const std::string& run) { menu.finishedBefore(run); }); ghostsRead = false; }
    bool placed = true, marked = false;
    if (c.course > 0 && standing(CourseId(c.course - 1))) chooseCourse(c.course);
    else if (c.lesson >= 0) chooseLesson(c.lesson);
    else if (c.mission >= 0) chooseMission(c.mission);
    else if (c.restart || (lessons.current() >= 0 && lessons.goofy != menu.settings.goofy)) resetRide();  // a lesson's edges change sides with the stance
    else if (c.back) returnToSpot();
    else if (errands.moves()) resetRide();
    else if (c.getUp) { rise(); placed = false; }
    else if (c.practice) placed = practice(c.practice);
    else if (c.friends == ui::Commands::GoTo) {
        Vec3 at, way;
        double speed = 0;
        placed = company.find(int(c.who), at, way, speed);
        if (placed) { at = company.beside(*course, at, way, 0); spots.clear(); place(at.x, at.y, way, speed); partway = true; facing = sim.s.heading; riders->reset(sim.s); voices.reset(); animator.reset(); coach.reset(); }
    } else placed = false;
    if (c.friends == ui::Commands::Leave) { pretend.reset(); company.clear(); }
    if (c.friends == ui::Commands::Host || c.friends == ui::Commands::Join) { pretend = std::make_unique<PretendFriends>(*course, friendCount, weathers[friendWeather]); pretend->gather(sim.s); }
    if (c.savePhoto >= 0) photoKeep = c.savePhoto;
    if (c.saveSpot) {
        if (down) looking = !looking;  // there is no balance to save
        else marked = spots.save(wholeRide(), hands);
    }
    const double v[] = {double(menu.paused()), double(placed), double(marked), double(c.settingsChanged), double(c.quit)};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
// The PS5 controller's report for this moment, id first, as Unreal sends it. Slack unless `riding`.
static Rumble motors;
EXPORT(motors) double* motorsNow() { return &motors.heavy; }  // the slow one and the quick one, as of padReport
EXPORT(padReport) uint8_t* padReport(int riding, double dt) {
    static TriggerFeel feel;
    static uint8_t report[dualsense::outputSize];
    static double shake = 0;
    static bool wasUp = true;
    const State& s = sim.s;
    if (!riding) { feel.reset(); motors.reset(); shake = 0; wasUp = s.fall == Fall::None; dualsense::write({}, {}, 0, 0, report); return report; }
    feel.pastLean = menu.trials().on[Trials::Triggers];
    feel.update(s, hands, course->beneath(s).surface, sim.tune, dt);
    const bool up = s.fall == Fall::None;
    motors.update(s, snow.jolt, air->shaking, blasts.thump, dt);
    shake = wasUp && !up ? 0.35 : shake - dt;
    wasUp = up;
    TriggerForce left = feel.left, right = feel.right;
    if (!helper.edges()) left = right = {};  // nothing to press, so nothing to feel
    left.strength *= menu.settings.triggers; right.strength *= menu.settings.triggers;
    const double k = menu.settings.rumble;
    if (shake > 0) dualsense::write(left, right, k, k, report);
    else dualsense::write(left, right, motors.heavy * k, motors.light * k, report);
    return report;
}
EXPORT(uiSettings) double* uiSettings() {  // those the page itself carries out
    const ui::Settings& s = menu.settings;
    const double v[] = {double(s.swapSticks), s.volume, s.rumble};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(lightLevel) int lightLevel() { return menu.lightLevel(); }  // from 0, in core/LightLevel.h
EXPORT(snowSteps) int snowSteps() { return lightLevels[menu.lightLevel()].snowSteps; }  // for the snow's shader
EXPORT(uiRideKey) const char* uiRideKey(int action) { return menu.settings.keys[action].c_str(); }

// The last moments before a fall: the rider's lean against the lean the snow was asking for, in
// ink on the snow, with the coach's advice as dots.
static void drawLookBack(ui::Canvas& c) {
    const size_t n = coach.glimpses();
    if (n < 30 || sim.s.fall == Fall::OverNose) return;  // its story is along the board, not across it
    const double w = 190, tall = 34, x = c.width - w - 34, middle = 478, heels = menu.settings.goofy ? 1 : -1;
    const double long_ = coach.glimpse(0).before;
    std::vector<ui::Point> lean, asked;
    c.sprite(ui::Panel, x - 58, middle - 72, w + 78, 122, ui::fade(ui::paper, 0.94));
    c.line(ui::StrokeThin, {x, middle}, {x + w, middle}, 8, ui::fade(ui::wash, 0.4));
    for (size_t i = 0; i < n; i += 3) {
        const Glimpse g = coach.glimpse(i);
        const auto at = [&](double v) { return ui::Point{x + w * (1 - g.before / long_), middle - std::max(-1.0, std::min(1.0, v * heels / 1.2)) * tall}; };
        lean.push_back(at(g.lean)); asked.push_back(at(g.matched));
        if (!advice.empty() && i % 9 == 0) c.turned(ui::Dot, at(g.saved), 5, 5, 0, ui::wash);
    }
    c.stroke(ui::StrokeFull, asked, 11, ui::fade(ui::rust, 0.85));
    c.stroke(ui::StrokeFull, lean, 11, ui::ink);
    c.text(ui::Body, "your lean", x - 40, middle - 46, 15, ui::ink);
    c.text(ui::Body, "what the snow asked", x + w, middle - 46, 15, ui::rust, ui::Align::Right);
    c.text(ui::Body, "heels", x - 8, middle - 14, 13, ui::wash, ui::Align::Right);
    c.text(ui::Body, "toes", x - 8, middle + 24, 13, ui::wash, ui::Align::Right);
}
static_assert(sizeof(ui::Vertex) == 8 * sizeof(float), "the page reads vertices as eight floats");
static ui::Canvas drawn;
EXPORT(uiDraw) const ui::Vertex* uiDraw(double aspect) {
    drawn.clear(ui::Canvas::height * aspect);
    drawn.list = menu.draw(rideView(), aspect);
    drawn.hung = menu.hung();
    if (looking && !menu.paused() && sim.s.fall != Fall::None) drawLookBack(drawn);
    return drawn.list.data();
}
EXPORT(uiCount) int uiCount() { return int(drawn.list.size()); }
// The page has the painting named in words, this many times as wide as high.
EXPORT(uiPainting) void uiPainting(double shape) { ui::paintings()[words] = shape; }
// Where the paintings come in the list, and their names.
EXPORT(uiHung) int uiHung() { return int(drawn.hung.size()); }
EXPORT(uiHungAt) int uiHungAt(int i) { return int(drawn.hung[size_t(i)].at); }
EXPORT(uiHungName) const char* uiHungName(int i) { return drawn.hung[size_t(i)].name.c_str(); }

// ---------- for the page's own drawing, and tests ----------
EXPORT(spot) double* spot() {  // whether the player chose one, and where
    const Vec3 at = spots.place();
    const double v[] = {double(spots.chosen()), at.x, at.y};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(ride) double* ride() {  // time, finish, then the lesson: number, step, progress, passed, failed, stars
    const LessonView& l = lessons.view();
    const double v[] = {clock_, finish, double(lessons.current()), double(l.step), l.progress, double(l.passed), double(l.failed), double(l.stars)};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(advice) const char* adviceLine() { return advice.c_str(); }
EXPORT(lessonMarkCount) int lessonMarkCount() { return lessons.markCount(); }
EXPORT(lessonMark) double* lessonMark(int i) {
    const LessonMark m = lessons.mark(i);
    const double v[] = {double(m.kind), m.x, m.y, m.length, m.width};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
// The long shadows for a time of day, a byte a cell. shadeSize gives columns, rows, corner x and y, and cell size.
// The unfound place that draws the eye: its middle, size and strength. Call once a frame.
EXPORT(beckon) const double* beckoning(double dt) {
    static Beckon beckon;
    static const std::vector<Place> none;
    beckon.update(course->mountain ? course->mountain->places : none, sim.s.pos, sim.s.vel, dt);
    const double v[] = {beckon.at.x, beckon.at.y, beckon.at.z, beckon.radius, beckon.strength};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(onRider) double onRider() { return day.onRider(shade.at(sim.s.pos.x, sim.s.pos.y)); }
EXPORT(shade) const unsigned char* shadeOf(int light) { day = daylights[light]; shade = scenery->shadows(day, 110, lightLevels[menu.lightLevel()].shadeCell); life->setLight(day, &shade); riders->setLight(day, &shade); air->setLight(day);
    static std::vector<unsigned char> both;  // the sun and the sky, in turns
    both.resize(shade.light.size() * 2);
    for (size_t i = 0; i < shade.light.size(); ++i) { both[2 * i] = shade.light[i]; both[2 * i + 1] = shade.open[i]; }
    return both.data();
}
// Birds, falling snow and the rest of core/Life.h. Call once a frame, after pose().
EXPORT(lifeUpdate) void lifeUpdate(double dt, double liftSeconds) {
    life->breathe(animator, sim.s);
    life->update(sim.s, snow, dt);
    life->emptyChair = lift.companionChair();
    life->emptyAlso.clear();
    for (int k = 0; k < lift.alsoCount(); ++k) life->emptyAlso.push_back(lift.alsoChair(*course, k));
    life->bank(errands.gone.at, errands.gone.falls(), errands.gone.kind == Gone::Sky ? errands.gone.age : 0);
    life->draw(snow, liftSeconds);
}
// The other people and everybody's tracks, from core/Riders.h. Call once a frame, with the camera in its place.
EXPORT(ridersDraw) void ridersDraw(double x, double y, double z, double wx, double wy, double wz, double dt) {
    if (dt > 0) riders->lens = 1;
    riders->hours = hours;
    riders->draw(snow, {x, y, z}, {wx, wy, wz}, dt);
    company.draw(*riders, snow, *course, {x, y, z}, {wx, wy, wz}, dt);
    crew.draw(*riders, *course, snow, sim.tune, sim.s, {x, y, z}, dt);
    if (lift.companion()) {
        Input theirs;
        int seed;
        const State s = lift.companionState(*course, theirs, seed);
        besideMe.lively = false;
        besideMe.goofy = lift.theirGoofy();
        besideMe.update(s, theirs, sim.tune, dt, false, course.get());
        riders->drawGuest(besideMe, lift.theirClothes(), s, 0, snow, {x, y, z});
    }
    alsoUp.resize(size_t(lift.alsoCount()));
    for (int k = 0; k < lift.alsoCount(); ++k) {
        auto& one = alsoUp[size_t(k)];
        if (!one) one = std::make_unique<rider::Animator>();
        Input theirs;
        const State s = lift.alsoState(*course, k, theirs);
        one->lively = false;
        one->goofy = lift.also[size_t(k)].goofy;
        one->posesPerSecond = riders->ones ? 0 : 12;
        one->update(s, theirs, sim.tune, dt, false, course.get());
        riders->drawGuest(*one, lift.also[size_t(k)].wears, s, 0, snow, {x, y, z});
    }
    ghosts.draw(riders->mesh, {x, y, z}, dt);
    if (menu.aloud()) voices.giveWay();
    voices.update(*riders, sim.s, dt);
    riders->events.clear();
}
// A photographer pressed the button: number, eye, target, lens and shape. Or -1. Asked once.
EXPORT(photoToTake) const double* photoToTake() {
    out[0] = photoDue ? photoDue->slot : -1;
    if (photoDue) { const Photo& p = *photoDue; const double v[] = {p.eye.x, p.eye.y, p.eye.z, p.target.x, p.target.y, p.target.z, p.fov, p.shape}; std::copy(std::begin(v), std::end(v), out + 1); }
    if (photoDue) riders->lens = photoDue->closeness();  // until the next frame
    photoDue.reset();
    return out;
}
EXPORT(photoToSave) int photoToSave() { const int i = photoKeep; photoKeep = -1; if (i >= 0) photoSaid = "Saved with your downloads"; return i; }
EXPORT(ridersVertices) const float* ridersVertices() { return &riders->mesh.vertices[0].x; }  // as for life
EXPORT(ridersCast) const float* ridersCast() { return riders->cast.vertices.empty() ? nullptr : &riders->cast.vertices[0].x; }  // only casts shadows
EXPORT(ridersCastCount) int ridersCastCount() { return int(riders->cast.vertices.size()); }
EXPORT(ridersVertexCount) int ridersVertexCount() { return int(riders->mesh.vertices.size()); }
EXPORT(tracksVersion) int tracksVersion() { return riders->trails.version; }  // goes up when the list below changes
EXPORT(tracksList) const float* tracksList() {  // made plain, three corners a triangle
    static std::vector<Shape::Vertex> list;
    const Shape& m = riders->trails.mesh;
    list.clear();
    for (unsigned i : m.indices) list.push_back(m.vertices[i]);
    return list.empty() ? nullptr : &list[0].x;
}
EXPORT(tracksCount) int tracksCount() { return int(riders->trails.mesh.indices.size()); }
EXPORT(riderCount) int riderCount() { return int(riders->people().size()); }
EXPORT(rider) const double* riderAt(int i) {  // for tests: place, what they do, speed, id
    const Riders::Person& p = *riders->people()[size_t(i)];
    const double v[] = {p.sim.s.pos.x, p.sim.s.pos.y, p.sim.s.pos.z, double(p.doing), length(p.sim.s.vel), double(p.id)};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(riderWords) const char* riderWords(int i) { static std::string said; said = riders->people()[size_t(i)]->describe(); return said.c_str(); }
EXPORT(lifeVertices) const float* lifeVertices() { return &life->mesh.vertices[0].x; }  // seven a vertex, three in a row a triangle
EXPORT(lifeVertexCount) int lifeVertexCount() { return int(life->mesh.vertices.size()); }
EXPORT(lifeSounds) const double* lifeSounds() { std::copy(std::begin(life->heard), std::end(life->heard), out); life->hush(); return out; }
EXPORT(lifeHare) void lifeHare() { life->hareNow(); }
EXPORT(lifeRoll) const double* lifeRoll(int now) {  // for tests: starts snowballs, or tells how many roll, how big and where one is, and where the nearest old one lies
    if (now) life->rollNow();
    const Vec3 a = life->rollPlace(), b = life->restPlace();
    const double v[] = {double(life->rolling()), life->rollSize(), a.x, a.y, double(life->rested()), b.x, b.y};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(bent) const double* bent() { return &blasts.snaps.bent[0].x; }  // x, y, angle and height of the hinge for each of 8 trees
EXPORT(shaken) const double* shaken() { return &life->gusts.shaken[0].x; }  // x, y and lean for each of 8 trees
EXPORT(lifeGuest) void lifeGuest(int who) { life->guestNow(Life::Guest(who)); }  // for tests: who is at the next special jump
EXPORT(lifeShuffle) void lifeShuffle(double with) { life->shuffle(uint32_t(with)); }
EXPORT(lifeGust) void lifeGust() { life->gustNow(); }
EXPORT(lifeBearTo) void lifeBearTo(double x, double y) { life->bearTo(x, y); }
EXPORT(lifeBear) void lifeBear(int doing) { life->bearNow(doing); }  // for tests: a Bear::Mode, or -1 for any
EXPORT(lifeSpot) const double* lifeSpot(int what) {  // for tests: a flock, or -1 the hare, -2 a falling lump, -3 the nearest print, -4 a bear, -5 and -6 something left by people; then how many are flying, falling, prints, hares, bears, what it does
    const Vec3 p = what == -1 ? life->harePlace() : what == -2 ? life->lumpPlace() : what == -3 ? life->printPlace() : what == -4 ? life->bearPlace() : what < -4 ? life->thingPlace(-5 - what) : life->birdPlace(what);
    const double v[] = {p.x, p.y, p.z, double(life->flying()), double(life->falling()), double(life->printCount()), double(life->hareAbout()), double(life->bearCount()), double(life->bearDoing())};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
EXPORT(shadeSize) double* shadeSize() {
    const double v[] = {double(shade.columns), double(shade.rows), shade.x0, shade.y0, shade.cell};
    std::copy(std::begin(v), std::end(v), out);
    return out;
}
