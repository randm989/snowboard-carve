// Other people on the hill, shared by the browser page and Unreal. Standard C++17, no engine
// dependency. Each one is a real BoardSim ridden with a player's inputs, so their turns, falls,
// spray and tracks come from the same physics as the player's.
//
// A person is one of the hill's regulars (Regulars.h): a few numbers (Nature) that traits push up or down, clothes and
// a voice, always the same. On top comes a state that changes on the way (energy and heart). How they ride is worked out from both every few seconds, so a tired
// reckless rider and a tired careful one behave differently without either being written down.
//
// They read the player and steer away. They touch the player's ride only through `struck`, which
// says that the player rode into somebody.
#pragma once
#include "Boards.h"
#include "Groomer.h"
#include "Pilot.h"
#include "Regulars.h"
#include "RiderFigure.h"
#include "RiderSnow.h"
#include "TrailRider.h"
#include "TrailMap.h"
#include "Trails.h"
#include <cstdint>
#include <map>
#include <memory>
#include <string>

namespace board {

enum class Mood { Settled, Energized, Tired, Nervous, InTheZone, Count };

inline const char* nameOf(Trait t) {
    static const char* const names[] = {"beginner", "experienced", "reckless", "cautious", "straightliner", "carver", "jumper", "dawdler", "show-off"};
    return names[int(t)];
}
inline const char* nameOf(Mood m) {
    static const char* const names[] = {"settled", "energized", "tired", "nervous", "in the zone"};
    return names[int(m)];
}

struct RidersTuning {
    double ahead = 330, behind = 75;  // m from the player where people are let go
    double far = 150, farther = 270;  // and where new ones begin, out of the way
    double curious = 9;               // m within which a resting rider looks at the player
    double bump = 0.75;               // m between two riders who touch
    double elbows = 1.3;              // and between two who race, who fly over the same jumps with their arms out
    double hard = 4.0 * ridePace;                // m/s between them that knocks somebody over
    double firm = 5.5 * ridePace, firmEasy = 8 * ridePace;  // and the player, who keeps their feet more easily, most of all on the easy runs
    double wobble = 0.5;              // rad/s that a brush tips the player by, at most
    double shove = 0.2;               // and somebody who runs into the player from behind: their fault, so it only gives a start
    double rough = 9 * ridePace;      // m/s squarely into somebody who races the player that knocks both over
    double room = 5;                  // m that people try to leave beside the player's way
    double live = 30;                 // m from the camera within which shadows are cast and not laid flat
    double crowd = 1;                 // times as many people
    double helps = 45;                // m within which somebody comes to help the player up
    double close = 50, closeBehind = 22;  // m within which people ride for real, and at most how many of them.
    int real = 10;                        // The rest glide along their line, which costs next to nothing
};

// Somebody who is here for a reason, as in a mission (Missions.h): they ride as they are told, with the same physics as
// everybody else, and never sit down for a rest, wander off or get let go.
struct Part {
    double skill = 0.8;    // 0 to 1
    double speed = 8;      // m/s in the ride's own time, may change on the way
    double aside = 0;      // m to the right of the middle of the run
    double weave = 2;      // m they swing to each side of that
    int trail = -1;        // on the mountain, the line they ride
    bool waits = false;    // sits where they are put and stays there
    bool stands = false;   // and stands there, for one who waits
    bool eager = false;    // sets off when told to, even in front of somebody who comes down
    bool halt = false;     // stands still for now, once they have slowed down
    const std::vector<float>* behind = nullptr;  // y at each metre of x, for somebody who rides in that track
    double edge = 0;       // m to the right of the middle to pull over to, or 0. Unlike `aside` it is taken up at once
    bool lies = false;     // stays down after a fall, and `eyes` are for whoever is down or stands
    bool above = false;    // rides on land that hangs over the player, and should be seen there
    bool gazes = false;    // looks at `eyes`, whoever comes by
    Vec3 eyes;
    Vec3 faces;            // or stands with their chest that way, at once, for a scene
    bool afoot = false;    // out of their bindings, with no board
    double buried = 0;     // m under the snow, for a scene. From 3 on nobody sees them
    rider::Animator::Grip grip;  // has hold of something, in a scene
    int turned = 0;        // one who stands: 1 turns round to face up the hill, -1 down it
    rider::Animator::Offer offer;  // takes something out of their jacket
    rider::Animator::Still panel;  // holds a pose, in a scene
    int scarf = -1;        // from Scarves.h, or none
    int ones = 0;          // moves on ones: 0 like everybody, 1 yes, 2 no, on twos
    bool helps = false;    // a friend, who comes to help the player up. Not somebody to race or to catch
    // In the middle of a lesson (School.h) their time goes slower than everybody else's, but for the move they are learning.
    double pace = 1;
    enum Learns { Nothing, Edge, Lean, Twist } learns = Nothing;
    Regular self;          // who they are, from Regulars::named
    int board = Boards::AllMountain;  // what they ride
    double upright = 1;    // times as much air in their way, for somebody who doesn't dare to crouch at speed
    Tuning plain;          // the ride as it is on the first board, and the end that it was fitted for, or 0 before
    int leads = 0;
    double rubbed = -1;    // s into the race when they last touched the player
    const Skill* hands = nullptr;  // rides just like this, in a race, and finds their own line
    bool bridges = false;  // and goes over a gap by the bridge, where there is one
    double pizza = -1;     // for one on skis (self.outfit.skis): 0 side by side, 1 a full wedge, or below 0 as they would by themselves
    double tuck = 0;       // and 1 is down in a racer's crouch
};

// The three who race the player down a boarder cross (Level::race), one of each kind. They start beside the player at the
// same speed, ride the same physics, and nothing holds them back or hurries them on, wherever the player is.
struct Rival {
    int id = 0;              // in Riders, while they are on the hill
    const char* name = "";
    int scarf = 0;           // from Scarves.h: never red, which is the player's, nor blue, which is the gem's
    double time = 0;         // on the clock of the race as they crossed the finish, or 0
    double x = 0;            // m down the run
    bool out = false;        // fell into a gap that ends the run
    double held = 0;         // s until they go on above a gap they fell into
    double gap = 0;          // and where that is
    int falls = 0;           // into gaps
};
namespace racers {
// None of them slows down by braking: on a narrow course that only swings them wide, into the net. They differ in how steady
// their hands are and in how low they dare to crouch (Part::upright).
inline constexpr Skill beginner{"beginner", 0.14, 0.013, 5, 0.95, 1.05, 99, 1.1, 2, 0};
inline constexpr Skill medium{"medium", 0.12, 0.010, 5.5, 0.95, 1.1, 99, 1.1, 2, 0};
inline constexpr Skill expert{"expert", 0.10, 0.006, 6, 0.95, 1.15, 99, 1.1, 2, 0};
}  // namespace racers

class Riders {
public:
    enum class Doing { Ride, Fallen, Sit, Stand, Rise, Turn, Help };
    // For voices and sounds: what just happened, and to whom. The host reads and clears them.
    struct Event {
        enum What { Fell, GotUp, Startled, PassedPlayer, PlayerPassed, SatDown, SetOff, WaitsForFriend, FriendArrived, Waved, Jumped, Landed, Bumped, Lends, Thanks, Snaps, Cheered, FellOut, IsOkay, Pizza, Giraffe, TooFast, Earl, Hype, Stuck, Groan, Meh, WhatCount } what;
        int who;
        Vec3 where;
        double away;  // m from the player
    };
    std::vector<Event> events;

    RidersTuning tune;
    // Everybody, made again by each draw(). It should cast no shadow itself: those near the camera get theirs
    // from `cast`, simpler bodies that are never seen, and those further off have a flat one in `mesh`.
    Shape mesh, cast;
    Trails trails;    // everybody's tracks, the player's too
    bool struck = false;  // the player rode into somebody: the host makes it a fall and clears this
    bool spares = false;  // running into somebody only makes the player wobble: a mission in which the others go down in front of them. It sets this at each step
    // The snowcats of the open mountain, which work at dusk. The host sets `hours`, as in Groomer.h, once a frame before draw().
    std::unique_ptr<Groomer> groomer;
    double hours = 12;
    bool rivals = true;   // three people race the player where there is a race. The host sets it before reset(), from GameUi::settings, and to false in a mission
    bool ones = false;    // people move on ones, smoothly, and not on twos like a drawn film. The host sets it, from GameUi::ones
    double nudge = 0;     // or was brushed: how fast that tips them to the right, rad/s. The host adds it to State::leanRate and clears it
    static constexpr int player = 0;  // in trails

    struct Person {
        int id = 0;            // new each time somebody turns up
        int who = 0;           // the same whenever it is the same person, as in Regulars.h
        Manner manner = Manner::Mellow;
        int voice = 0;         // of those who recorded that manner
        double pitch = 1;
        Nature nature;
        std::vector<Trait> traits;
        double energy = 0.7, heart = 0.7;  // tired to fresh, shaken to sure
        rider::Outfit outfit;
        Doing doing = Doing::Ride;
        BoardSim sim;
        double wait = 0;       // s left of whatever they are doing
        int leader = -1;       // the friend or teacher they ride with
        bool pupil = false;    // rides in the teacher's track
        bool teacher = false;
        bool home = false;     // at the bottom
        bool gone = false;     // off the end of their line, to be let go
        bool gliding = false;  // too far off for the real physics
        std::unique_ptr<Part> part;  // for those who are in a mission

        // For drawing and steering.
        rider::Animator animator;
        std::unique_ptr<Pilot> pilot;
        TrailRider woods;
        int trail = -1;        // on the open mountain
        bool inWoods = false;
        Input hands;
        Snow::Wake wake;
        std::vector<Limb> limbs;  // where a fallen body was in the last picture
        Vec3 before;           // position one step ago
        double sink = 0, offset = 0, offsetTo = 0, swing = 0, swingTo = 0, wave = 60, phase = 0;
        double leg = 0, since = 0, fright = 0, pop = 0, popWait = 5, waveTime = 0, look = 0, breath = 0, plume = 0, down = 0, scrub = 0, aside = 0, dodge = 0;
        bool wantsStop = false, passed = false, met = false, waited = false, flying = false;
        int tick = 0;                      // steps until the ground is looked at again
        std::vector<Shape::Vertex> drawn, drawnCast;  // how they looked at the last pose, for those further off
        Vec3 drawnAt, drawnHand;
        int drawnPose = -1;
        double drawnAge = 0, left = 0;  // s since they were let go
        double act = 0;  // s left of showing the player what they are like
        double scoot = 0;          // m/s to the right, out of the way of somebody who comes down at them
        double came = 1;           // 0 to 1: those who turn up in plain sight fade in
        bool seen = false;         // in the last picture
        // For the moments between people, see direct().
        bool scene = false;        // has a part in one, and isn't let go
        bool mate = false, slow = false;  // rides in a group of friends, and takes it easy
        double beside = 0, behind = 0;    // where in it, from the first one
        double wedge = -1;         // on skis: how much of a pizza they make, or below 0 as anybody would
        bool loose = false;        // falls with the loose body, however far off
        bool stays = false;        // where they are, from now on
        bool skis = false;         // and no board
        bool whisks = false;       // past the player, and nothing stops them
        bool watches = false, stalks = false;  // looks at `eyes`, and has stopped for an animal
        Vec3 eyes;
        double pace = 0;           // m/s that they ride, whoever they are, or 0
        double cheers = 0;         // s left with both arms up
        int shots = 0;             // pictures left to take
        double snap = 0, aims = 0; // s until the next, and how far the camera is up
        bool shown = false;
        double deep = 0;           // m that they have sunk into deep snow
        std::vector<float> path;  // y at each metre of x, for those who follow
        uint32_t luck = 1;
        double random() { luck = luck * 1664525u + 1013904223u; return double(luck >> 8) / 16777216.0; }
        double random(double lo, double hi) { return lo + (hi - lo) * random(); }

        Mood mood() const {
            if (heart < 0.35) return Mood::Nervous;
            if (energy < 0.35) return Mood::Tired;
            if (energy > 0.75 && heart > 0.8) return Mood::InTheZone;
            return energy > 0.75 ? Mood::Energized : Mood::Settled;
        }
        std::string describe() const {
            std::string s;
            for (Trait t : traits) s += std::string(nameOf(t)) + ", ";
            return s + nameOf(mood());
        }
    };

    explicit Riders(const Course& c) : course(c), luck_(90210u + 7919u * uint32_t(c.id)) { if (c.mountain) { trails.old = &oldTracks(); oldTracks().relay(); groomer = std::make_unique<Groomer>(*c.mountain); trails.groomer = groomer.get(); } }

    void setLight(const Daylight& day, const ShadeMap* shade) { day_ = day; shade_ = shade; }
    const std::vector<std::unique_ptr<Person>>& people() const { return people_; }
    const State& playerState() const { return me_; }

    // On the open mountain the player's line stays when the ride is over, on a groomed run until the cats come. Call it before the ride is lost;
    // reset does so by itself.
    void keepLine() {
        if (course.mountain) trails.retire(player, [](double, double) { return true; });
    }

    // The player has just been put somewhere. With `alone` nobody else is about, as in a lesson.
    void reset(const State& s, bool alone = false) {
        course.swell = {};  // a scene may have been left with the snow up
        course.slide = {};
        course.gem = {};
        course.cabin.inside = false; course.cabin.real = 0;
        people_.clear();
        leaving_.clear();
        seen_.clear();
        events.clear();
        keepLine();
        trails.clear(true);
        trails.relay();
        alone_ = alone;
        struck = spares = false;
        nudge = 0;
        pace_ = 7;
        look_ = 0;
        me_ = s;
        aid_ = {}; other_ = {};
        fading_ = false;
        if (!course.fold.empty()) { tune.ahead = 1000; tune.behind = 1150; tune.farther = 900; }  // far down the run is right overhead
        noMoments();
        race_.clear();
        raced_ = 0;
        if (alone) return;
        if (rivals && course.startLine() > 0 && s.pos.x < course.startLine()) { lineUp(s); return; }
        const int count = wanted();
        thick_ = thick(count);
        const bool top = s.pos.x < 25;
        if (top && !course.mountain && hardness() < 0.25) lesson(20 + 10 * random());
        for (int i = int(people_.size()); i < count; ++i) {
            if (top && i % 3 == 0) arrive(s.pos.x + random(3, 12), true);
            else arrive(s.pos.x + 12 + (course.fold.empty() ? mix(230, 190, thick_) : 500) * std::pow((i + random()) / count, course.fold.empty() ? 1.7 : 1.1), false);  // closest together near the player
        }
    }
    // Those who race the player, or nobody: there is no race, or the player went back to a spot in the middle of it.
    const std::vector<Rival>& race() const { return race_; }
    // The player's place in it, from 1. `finish` is their time once they are down, else 0.
    int place(double finish) const {
        int first = 1;
        for (const Rival& r : race_) first += !r.out && (finish > 0 ? r.time > 0 && r.time < finish : r.time > 0 || r.x > me_.pos.x);
        return first;
    }

    // Somebody with a part to play, at x, y. Returns their id. Call it after reset, which sends them away again.
    int bring(double x, double y, const Part& part) {
        auto made = somebody(part.self);
        Person& p = *made;
        p.part = std::make_unique<Part>(part);
        p.traits.clear();
        p.nature = {part.skill, 0.5, 0.5, 0, 0, 0};
        p.energy = p.heart = 0.9;
        p.outfit.scarf = part.scarf;
        p.trail = part.trail;
        p.inWoods = course.mountain && part.trail >= 0 && !course.mountain->trails[size_t(part.trail)].groomed;
        p.offset = p.offsetTo = part.aside;
        p.swing = 0;
        p.phase = 0;
        plan(p);
        const Ground g = course.sample(x, y);
        const double next = part.waits ? y : p.inWoods ? middle(p, x + 2) : part.behind ? y : lane(p, x + 2);
        p.sim.reset(g.point, onPlane({part.stands ? 0.3 : 2, part.stands ? 2 : part.waits ? 0 : clamp(next - y, -1, 1), 0}, g.normal), part.waits ? 0 : 2 * ridePace);
        p.sim.s.up = g.normal;
        p.before = g.point;
        if (part.waits) settle(p, !part.stands); else steerWith(p);
        people_.push_back(std::move(made));
        return people_.back()->id;
    }
    // Taken to another place on the run, riding, while nobody sees it.
    void catchUp(int id, double x, double speed) {
        Person* p = find(id);
        if (!p || !p->part) return;
        p->offset = p->offsetTo = p->part->edge != 0 ? p->part->edge : p->part->aside;
        p->swing = 0;
        const double y = lane(*p, x);
        const Ground g = course.sample(x, y);
        p->animator.resting = p->animator.glances = false;
        p->sim.reset(g.point, onPlane({2, lane(*p, x + 2) - y, 0}, g.normal), speed);
        p->sim.s.up = g.normal;
        p->before = g.point;
        p->wake = {};
        p->doing = Doing::Ride;
        p->down = p->leg = p->sink = 0;
        p->since = 0.01;
        p->wantsStop = p->flying = false;
        steerWith(*p);
    }
    // Stood somewhere, facing somewhere, between two pictures of a scene.
    void put(int id, const Vec3& at, const Vec3& faces) {
        Person* p = find(id);
        if (!p || !p->part) return;
        p->part->waits = p->part->stands = true;
        p->part->faces = faces;
        p->sim.s.pos = at;
        p->sim.s.heading = standing(faces, p->animator.goofy);
        settle(*p, false);
        p->animator.reset();  // or their scarf would come flying after them
        p->look = 0;
    }
    // Which way the board, or the feet, point for a chest that faces `way`.
    static Vec3 standing(const Vec3& way, bool goofy) { return Vec3{way.y, -way.x, 0} * ((goofy ? -1 : 1) / std::max(1e-6, flat(way))); }
    // Gone from the hill, while nobody sees it.
    void dismiss(int id) { people_.erase(std::remove_if(people_.begin(), people_.end(), [id](const auto& p) { return p->id == id; }), people_.end()); }
    // Already on the way, at this speed.
    void hurry(int id, double speed) { if (Person* p = find(id)) p->sim.s.vel = p->sim.s.heading * (speed * ridePace); }
    // Comes to a stop within a few steps of the board, and stands there: a little of it, for one step.
    void drawUp(int id, double dt) {
        Person* p = find(id);
        if (!p || !p->part || p->doing != Doing::Ride) return;
        p->sim.s.vel = p->sim.s.vel * std::exp(-drawnUp * dt);
        if (length(p->sim.s.vel) < 0.35 && p->sim.s.fall == Fall::None) { p->part->waits = p->part->stands = true; settle(*p, false); }
    }
    static constexpr double drawnUp = 1.6;  // 1/s, on top of what the edge does
    // Somebody goes down, for a scene.
    void trip(int id) { if (Person* p = find(id); p && p->doing == Doing::Ride && p->sim.s.fall == Fall::None) { p->sim.s.fall = Fall::OverNose; p->sim.s.vel = p->sim.s.vel * 0.7; } }
    // Loose snow drags at them, by this share of their speed a second.
    void slowDown(int id, double rate, double dt) { if (Person* p = find(id)) p->sim.s.vel = p->sim.s.vel * std::exp(-rate * dt); }
    // Whoever has that id, or null once they are gone.
    const Person* person(int id) const { for (auto& p : people_) if (p->id == id) return p.get(); return nullptr; }
    Part* partOf(int id) { Person* p = find(id); return p ? p->part.get() : nullptr; }

    // Back at a saved spot: the snow is as it was, and people make room.
    // `falls`: they went down in a gap and are put back above it. A race goes on then, or starts again with them at the top.
    void restored(const State& s, bool falls = false) {
        endHelp();
        endHelp(other_);
        if (scene_.kind != Moment::None) over();
        noMoments();
        const bool again = falls && !race_.empty() && s.pos.x < course.startLine();
        if (!falls || again) { for (const Rival& r : race_) dismiss(r.id); race_.clear(); }
        me_ = s;
        trails.relay();
        struck = false;
        nudge = 0;
        for (size_t i = 0; i < people_.size();) if (people_[i]->part) ++i; else if (flat(people_[i]->sim.s.pos - s.pos) < 6 || people_[i]->sim.s.pos.x > s.pos.x + tune.ahead) { const int who = people_[i]->who; drop(i); seen_.erase(who); } else ++i;  // and those who had to go are the first to come back
        leaving_.clear();
        if (again) { raced_ = 0; lineUp(s); }
    }

    // The player lies there and wants to get up: somebody friendly who is near turns up from just out of the picture, comes to a
    // stop below them and pulls them onto their feet. False if nobody can, and they get up by themselves. `body` is the player's,
    // and has to stay where it is until they are up. If true, set State::helped along with State::rising.
    bool help(const State& s, rider::Animator& body) {
        if (aid_.up) endHelp();
        if (s.fall == Fall::None || s.airborne || !body.limp || course.under(s.pos).bends || length(s.vel) > 4) return false;
        std::vector<std::pair<double, Person*>> near;
        for (auto& p : people_) {
            const double off = flat(p->sim.s.pos - s.pos);
            if (off > tune.helps || p->doing == Doing::Fallen || p->doing == Doing::Rise || p->sim.s.airborne || p->gone || p->teacher || p->pupil) continue;
            if (p->part && (!p->part->helps || p->part->waits || p->part->lies)) continue;
            // Friends first, then whoever nobody will miss from where they are.
            near.push_back({off + (p->seen ? 25 : 0) - (p->manner == Manner::Nice ? 20 : 0) - (p->part ? 100 : 0) + (p->outfit.child() ? 30 : 0), p.get()});  // a child leaves it to somebody bigger
        }
        std::sort(near.begin(), near.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        if (near.empty()) return false;
        const Vec3 up = course.sample(s.pos.x, s.pos.y).normal, fall = onPlane({0, 0, -1}, up);
        const Vec3 down = length(fall) > 0.03 ? fall * (1 / length(fall)) : onPlane({1, 0, 0}, up);
        for (const double turn : {0.0, 0.3, -0.3}) {
            const Vec3 toes = down * std::cos(turn) + cross(up, down) * std::sin(turn);
            const Vec3 spot = s.pos + toes * (0.2 + between);
            for (auto& [score, p] : near) if (wayTo(aid_, s.pos, spot, toes)) {
                if (p->seen) {  // they thin away where they were
                    faded_ = {p->animator, p->outfit, p->sim.s, p->sink, 0};
                    fading_ = true;
                }
                come(aid_, *p, toes);
                aid_.up = &body;
                aid_.of = &me_;
                body.help = {toes, false};
                body.grip.share = 0;
                return true;
            }
        }
        return false;
    }
    int helping() const { return aid_.up ? aid_.helper : -1; }

    // Somebody stops to see whether the player is all right, and goes on after a while.
    void stopFor(int id) {
        Person* p = find(id);
        if (p && p->pupil) p = find(p->leader);  // a class stops when its teacher does
        if (p && p->doing == Doing::Ride && !p->inWoods) { p->wantsStop = true; p->swingTo = 0; }
    }

    // After each step of the player's ride, with the same time step.
    void step(const State& s, const Tuning& ride, const Ground& ground, Snow& snow, double dt) {
        me_ = s;
        trails.note(player, s, ride, ground, true);
        if (aid_.up && ((s.fall == Fall::None && aid_.lets < 0) || (s.fall != Fall::None && !s.helped) || !find(aid_.helper))) endHelp();
        if (groomer && s.fall == Fall::None && groomer->hit(s)) struck = true;
        if (alone_ && people_.empty()) return;
        pace_ += (length(s.vel) - pace_) * dt / 8;
        if ((look_ -= dt) <= 0) { look_ = 0.1; notice(); direct(0.1); }
        for (auto& p : people_) {
            if (!p->part) { move(*p, snow, dt); continue; }
            const Part& own = *p->part;
            const double quick = 1 / std::max(0.05, own.pace);
            p->sim.tune.quickEdge = own.learns == Part::Edge ? quick : 1;
            p->sim.tune.quickLean = own.learns == Part::Lean ? quick : 1;
            p->sim.tune.quickTwist = own.learns == Part::Twist ? quick : 1;
            move(*p, snow, dt * own.pace);
        }
        touch();
        if (!race_.empty()) runRace(dt);
    }

    // How near a long lens brings everybody: below 1 they are made as finely as if they stood that much closer. For a photographer's picture,
    // whom a far figure's plain shape would spoil. Set it back to 1 for the player's own eyes.
    double lens = 1;

    // Once a frame, after the snow has moved. `blend` is how far the picture is between the last two steps.
    // eye and way: where the camera is and which way it looks; those behind it are not drawn.
    void draw(Snow& snow, const Vec3& eye, const Vec3& way, double dt, double blend = 1) {
        clock_ += dt;
        eye_ = eye;
        way_ = way;
        if (!alone_ && dt > 0) populate(dt);
        if (groomer) { groomer->set(hours); groomer->update(me_, snow, dt); }
        trails.update(me_.pos, snow, day_, shade_, dt, &eye_);
        mesh.vertices.clear();
        mesh.indices.clear();
        cast.vertices.clear();
        cast.indices.clear();
        for (auto& each : people_) {
            Person& p = *each;
            State s = p.sim.s;
            s.pos = p.before + (s.pos - p.before) * blend;
            const Vec3 off = course.fold.seen(s.pos) - eye;  // on land that folds they may be overhead
            const double away = length(off);
            const bool seen = p.seen = dot(off, way) > 0.45 * away - 4 && away < std::min(500.0, tune.ahead + 20);
            if (dt > 0 && seen) hold(p, dt);
            p.drawnAge += dt;
            p.animator.afoot = p.part && p.part->afoot;
            p.animator.bodyScale = p.outfit.tall;
            if ((p.animator.skis.on = p.outfit.skis != rider::Outfit::NoSkis)) {
                p.animator.skis.pizza = p.part && p.part->pizza >= 0 ? p.part->pizza : p.wedge >= 0 && !p.wantsStop ? p.wedge : p.outfit.child() ? 1 : p.doing == Doing::Ride && p.wantsStop ? 0.8 : 0;
                p.animator.skis.tuck = p.part ? p.part->tuck : p.whisks && p.cheers <= 0 ? 1 : 0;
                s = rider::Animator::across(s, p.animator.skis);
            }
            p.animator.posesPerSecond = (p.part && p.part->ones ? p.part->ones == 1 : ones) ? 0 : 12;
            if (p.doing == Doing::Help) lendHands(p, dt);
            else if (dt > 0 && (p.shots > 0 || p.shown)) holdCamera(p, s, dt);
            if (p.sim.s.helped) p.animator.sunk = p.sink;
            p.animator.limp = (seen && away < 20) || p.loose;  // the rest fall by the numbers
            const double deep = p.sink + (p.part ? p.part->buried : 0);
            if (p.part) { p.animator.offer = p.part->offer; p.animator.panel = p.part->panel; if (p.part->afoot) p.animator.grip = p.part->grip, p.animator.sunk = p.sink + p.part->buried / p.outfit.tall; }  // as the body measures, and it is drawn that much larger or smaller
            // Out of sight the body only needs to be roughly right, unless it is tumbling.
            if (seen || p.doing == Doing::Fallen || p.doing == Doing::Rise)
                p.animator.update(s, p.hands, p.sim.tune, dt * (p.part ? p.part->pace : 1), p.doing == Doing::Sit || p.doing == Doing::Rise, &course);
            if (p.doing == Doing::Fallen && p.animator.skis.on) {  // the body goes where it goes, and the ride with it
                State lies = rider::Animator::across(p.sim.s, p.animator.skis);
                p.animator.holdBack(lies, dt);
                p.sim.s.pos = lies.pos; p.sim.s.vel = lies.vel;
            } else if (p.doing == Doing::Fallen) p.animator.holdBack(p.sim.s, dt);
            if (p.doing == Doing::Help) joinHands(p, dt);
            rider::tumble(p.animator, s, course, snow, dt, p.sink, p.limbs);
            if (p.part && p.part->buried >= 3) { p.drawn.clear(); continue; }
            if (!seen) {
                p.drawn.clear();
                if (away < 15) stand(p.animator, p.outfit, deep, s, 0);  // just out of the picture, but its shadow may reach in
            }
            else if (p.came < 1) {
                const size_t from = mesh.vertices.size();
                p.came = std::min(1.0, p.came + dt / 1.2);
                paint(p.animator, p.outfit, deep, s, away, snow);
                rider::thin(mesh, from, p.came);
                p.drawn.clear();
            }
            else if (away < 12 || deep > p.sink) { paint(p.animator, p.outfit, deep, s, away, snow, rider::beforeLens(s, eye)); p.drawn.clear(); }
            else if (p.part && p.part->above && away > 35) {  // larger than life, as somebody that far up is a speck
                rider::Outfit wears = p.outfit;
                const double larger = 1 + 3 * smooth((away - 30) / 45);
                wears.tall *= larger;
                paint(p.animator, wears, p.sink, s, away / larger, snow);  // and as detailed as they look
                p.drawn.clear();
            }
            else again(p, s, away, snow);
        }
        drawCameras(dt);
        drawSplash(snow, dt);
        if (fading_) {
            State& s = faded_.s;
            if ((faded_.gone += dt) > 0.5) fading_ = false;
            else {
                s.pos = s.pos + s.vel * dt;
                if (!s.airborne) s.pos.z = course.height(s.pos.x, s.pos.y);
                drawGuest(faded_.body, faded_.outfit, s, faded_.sink, snow, eye, 1 - faded_.gone / 0.5);
            }
        }
        if (groomer) groomer->draw(mesh, cast, eye, day_.onRider(1));
        // Those overhead only glide, and small dark figures are easy to miss, so each trails a cloud of snow.
        if (above_ > 0 && dt > 0) for (auto& p : people_) {
            const State& s = p->sim.s;
            if (const bool cast_ = p->part && p->part->above; (p->gliding || cast_) && p->doing == Doing::Ride && hangs(s.pos, 20) && p->random() < (cast_ ? 34 : 9) * dt)
                snow.plume(s.pos + s.up * 0.3 - s.vel * 0.05, s.vel * 0.3 + s.up * p->random(1.2, 2.8) + Vec3{0, p->random(-1.5, 1.5), 0}, 0.002);
        }
        // Whoever was let go in plain sight rides on a little and thins away.
        for (size_t i = 0; i < leaving_.size();) {
            Person& p = *leaving_[i];
            State& s = p.sim.s;
            if ((p.left += dt) > 0.8) { leaving_[i] = std::move(leaving_.back()); leaving_.pop_back(); continue; }
            s.pos = s.pos + s.vel * dt;
            if (!s.airborne) s.pos.z = course.height(s.pos.x, s.pos.y);
            drawGuest(p.animator, p.outfit, s, p.sink, snow, eye, 1 - p.left / 0.8);
            ++i;
        }
    }
    // Somebody from elsewhere, such as a friend on another machine, in the same ink and with a shadow. After draw().
    // `there` is how much of them to show, 0 to 1.
    void drawGuest(const rider::Animator& body, const rider::Outfit& outfit, const State& s, double sink, const Snow& snow, const Vec3& eye, double there = 1) {
        const size_t from = mesh.vertices.size(), under = cast.vertices.size();
        // All of them or nothing: a camera can come past the other player slowly, and then holes would show.
        paint(body, outfit, sink, s, length(s.pos - eye), snow, rider::beforeLens(s, eye) < 0.5 ? 0 : 1);
        rider::thin(mesh, from, there);
        if (there < 0.5) { cast.vertices.resize(under); cast.indices.resize(under); }  // a live shadow can't thin, so it goes halfway
    }

private:
    const Course& course;
    std::vector<std::unique_ptr<Person>> people_, leaving_;
    Daylight day_ = daylights[0];
    const ShadeMap* shade_ = nullptr;
    State me_;
    Shape flat_;
    std::vector<double> nearest_;
    bool alone_ = false;
    double pace_ = 7, look_ = 0, clock_ = 0, fill_ = 0;
    Vec3 eye_, way_{1, 0, 0};       // the camera in the last picture
    struct Faded { rider::Animator body; rider::Outfit outfit; State s; double sink = 0, gone = 0; } faded_;
    bool fading_ = false;
    // Somebody who helps somebody else up, and their way there.
    struct Aid {
        rider::Animator* up = nullptr;  // the body of whoever lies there, for as long as somebody helps
        const State* of = nullptr;      // and where it is
        int helper = -1;
        int down = -1;                  // who that is, or -1 for the player
        int comes = -1;                 // and who is on their way, before they help
        double waits = 0;               // s that they have been waiting for it
        std::vector<Vec3> route;        // over the snow, a point every `every`
        Vec3 toes, leaves, lands;       // down the hill from whoever lies there, the way the helper goes on, and how far the end of the route has moved
        double ridden = 0, lets = -1, square = 0;  // m of it, s since they let go, and how far their shoulders are round toward the other
        double rush = rushes, brake = brakes;
    };
    Aid aid_, other_;  // the player's, and one between two others
    static constexpr double between = 0.77, every = 0.25;  // m between the two boards, and between points
    static constexpr double rushes = 10.5, brakes = 12;   // m/s and m/s2
    std::vector<Rival> race_;
    double raced_ = 0;  // s since the player crossed the start line
    int next_ = 1, above_ = 0;  // above_: how many are on land that hangs over the player
    std::map<int, double> seen_;  // when each of the regulars was last here, in turns
    double turn_ = 0, thick_ = 0;    // thick_: how packed the run is, 0 to 1
    mutable std::vector<Rating> signs_;  // of the open mountain's groomed runs
    uint32_t luck_;

    double random() { luck_ = luck_ * 1664525u + 1013904223u; return double(luck_ >> 8) / 16777216.0; }
    double random(double lo, double hi) { return lo + (hi - lo) * random(); }
    static double clamp(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
    static double part(double v) { return clamp(v, 0, 1); }
    static double smooth(double t) { t = part(t); return t * t * (3 - 2 * t); }
    static double mix(double a, double b, double t) { return a + (b - a) * t; }
    static double flat(const Vec3& v) { return std::hypot(v.x, v.y); }
    void tell(Event::What what, const Person& p) { if (events.size() < 64) events.push_back({what, p.id, p.sim.s.pos, length(p.sim.s.pos - me_.pos)}); }
    Person* find(int id) { for (auto& p : people_) if (p->id == id) return p.get(); return nullptr; }
    void drop(size_t i) {
        const int id = people_[i]->id;
        for (auto& p : people_) if (p->leader == id) { p->leader = -1; p->pupil = p->mate = false; }
        trails.forget(id);
        seen_[people_[i]->who] = ++turn_;
        if (people_[i]->seen) leaving_.push_back(std::move(people_[i]));
        people_[i] = std::move(people_.back());
        people_.pop_back();
    }

    // ---------- where, and how many ----------
    // How hard the hill is around here, 0 to 1: beginners keep to the easy ones.
    double hardness() const {
        if (isOwn(course.id)) { static constexpr double by[] = {0.2, 0.45, 0.85, 0.95, 0.6, 0.5}; return by[int(levelOf(course.id).rating)]; }
        switch (course.id) {
        case CourseId::BunnyHill: return 0.0;
        case CourseId::FallingLeaf: return 0.15;
        case CourseId::CatTrack: case CourseId::Sidewinder: case CourseId::MineRoad: case CourseId::HomeRun: return 0.3;
        case CourseId::LongCarve: case CourseId::Folding: return 0.35;
        case CourseId::Impossible: case CourseId::Blasting: case CourseId::Restless: case CourseId::Groundswell: case CourseId::Lopsided: break;
        case CourseId::TopToBottom: case CourseId::LongWay: case CourseId::HighWire: case CourseId::Ricochet: return 0.45;
        case CourseId::Park: case CourseId::Gully: case CourseId::BigParkTwo: return 0.55;
        case CourseId::Powder: return 0.7;
        case CourseId::FrozenRiver: case CourseId::Frost: case CourseId::BoarderCross: case CourseId::BigPark: case CourseId::ParkAvenue: return 0.65;
        case CourseId::GoatPath: case CourseId::Knuckles: case CourseId::DeepWoods: case CourseId::Runout: case CourseId::KennysRun: return 0.85;
        case CourseId::Keyhole: case CourseId::Spines: return 0.95;
        case CourseId::TreeRun: case CourseId::LostLine: case CourseId::OldTracks: case CourseId::OnceMore: case CourseId::NightTrail: return 0.85;
        case CourseId::Mountain: return course.mountain->terrainAt(me_.pos.x, me_.pos.y).hard;
        }
        return 0.5;
    }
    // Easy runs are packed, as on a holiday weekend, and it thins out as they get harder.
    static constexpr double packed = 30, some = 11, few = 2.5, hardly = 1;
    static double busyAt(Rating r) {
        switch (r) {
        case Rating::Green: return packed;
        case Rating::Blue: return some;
        case Rating::Black: return few;
        case Rating::DoubleBlack: return hardly;
        case Rating::Park: return 8;
        default: return 5;
        }
    }
    Rating signOf(int trail) const {
        if (signs_.empty()) for (const Trail& t : course.mountain->trails) signs_.push_back(TrailMap::gradeOf(*course.mountain, t) == TrailMap::Grade::Easy ? Rating::Green : Rating::Blue);
        return signs_[size_t(trail)];
    }
    int wanted() const {
        if (!race_.empty()) return 0;  // the course is closed for the race
        double n = busyAt(levelOf(course.id).rating);
        const OwnLevel* own = riddenLevel(course.id);
        if (own && own->people >= 0) n = own->people;
        else if (!isOwn(course.id)) switch (course.id) {
        case CourseId::Impossible: case CourseId::Blasting: n = 0; break;  // they only know hills
        case CourseId::Restless: case CourseId::Groundswell: case CourseId::Lopsided: n = 4; break;
        case CourseId::LostLine: case CourseId::Runout: case CourseId::OldTracks: n = 0; break;  // far from the lifts
        case CourseId::HighWire: case CourseId::ParkAvenue: case CourseId::OnceMore: case CourseId::NightTrail: n = 0; break;  // they know nothing of a gap in the snow
        case CourseId::EasyStreet: case CourseId::ValleyRoad: case CourseId::HomeRun: n = 5; break;  // the story's own
        case CourseId::Folding: n = 10; break;  // and more on whatever hangs overhead, see crowdAbove
        case CourseId::BoarderCross: case CourseId::TreeRun: n = 2; break;
        case CourseId::Powder: n = 4; break;
        case CourseId::Mountain: {
            const auto here = course.mountain->terrainAt(me_.pos.x, me_.pos.y);
            if (here.trail >= 0 && here.groomed > 0.5) n = busyAt(signOf(here.trail));
            else {
                n = 0.6;
                for (double d : {0.0, 60.0, 140.0}) n += 14 * course.mountain->terrainAt(me_.pos.x + d, me_.pos.y).crowd / 3;
            }
            n *= groomer ? groomer->busy() : 1;  // most have gone home when the cats come
            break;
        }
        default: break;
        }
        return int(n * tune.crowd + 0.5);
    }
    // On a packed run they are closer together: 30 people within 400 m would still be a lonely ride.
    double thick(int count) const { return course.fold.empty() ? part((count - 12) / 14.0) * part((half(me_.pos.x) - 3) / 9) : 0; }  // less so where it is narrow

    // The run at x: its middle and half its width.
    double middle(const Person& p, double x) const {
        if (!course.mountain) return course.trackCentre(x) + course.dodge(x);
        const auto& t = course.mountain->trails[size_t(p.trail)].points;  // x always goes down the hill
        const auto after = std::lower_bound(t.begin(), t.end(), x, [](const Trail::Point& a, double at) { return a.x < at; });
        if (after == t.begin()) return t.front().y;
        if (after == t.end()) {  // onto the run that carries on from here
            for (const Trail& next : course.mountain->trails) if (next.groomed && std::hypot(next.points.front().x - t.back().x, next.points.front().y - t.back().y) < 40) {
                const auto on = std::lower_bound(next.points.begin(), next.points.end(), x, [](const Trail::Point& a, double at) { return a.x < at; });
                return on == next.points.end() ? next.points.back().y : on->y;
            }
            return t.back().y;
        }
        const auto &a = *(after - 1), &b = *after;
        return a.y + (b.y - a.y) * (x - a.x) / std::max(1e-6, b.x - a.x);
    }
    double half(double x) const { return course.mountain ? Mountain::groomedHalf(x) - 2 : std::min(28.0, course.trackHalf(x)); }
    double bottom() const { return course.length; }

    // The way beside the run that somebody has taken at x, or none. The signed ones only, and only those they can ride.
    const Way* wayOf(const Person& p, double x) const {
        for (size_t i = 0; i < course.ways().size(); ++i) {
            const Way& w = course.ways()[i];
            if (w.sign && !p.pupil && !p.teacher && !p.part && x > w.x0 && x < w.x1 && p.nature.skill > (w.carved ? 0.75 : 0.5) && sameChance(p.id, 400 + int(i)) < 0.3) return &w;
        }
        return nullptr;
    }

    double lane(const Person& p, double x) const {
        if (p.part && p.part->behind) {  // in somebody's track for as far as it goes, then on from there
            const auto& track = *p.part->behind;
            for (int i = std::min(int(x), int(track.size()) - 1); i >= 0; --i) if (track[size_t(i)] > -1e8f) return double(track[size_t(i)]);
        }
        if (p.mate) if (const Person* t = const_cast<Riders*>(this)->find(p.leader)) {
            const double wide = std::max(0.5, half(x) - 1), mid = middle(*t, x);
            return mid + clamp(lane(*t, x) - mid + p.beside + p.offset, -wide, wide);
        }
        if (p.pupil) if (const Person* t = const_cast<Riders*>(this)->find(p.leader)) {
            const int i = int(x);
            if (i >= 0 && i < int(t->path.size()) && t->path[size_t(i)] > -1e8f) return double(t->path[size_t(i)]) + p.offset;
        }
        // In the park rock lies between the boxes, which the run follows, and the jumps: 0 is one and 12 the other.
        if (course.id == CourseId::Park) return mix(middle(p, x), 6, clamp(p.offset / 12, 0, 1));
        if (course.id == CourseId::BigPark) {  // there 12 is the boxes, until both ways meet above the pipe
            const double t = clamp((x - 475) / 118, 0, 1);
            return mix(middle(p, x), mix(-10, middle(p, x), t * t * (3 - 2 * t)), clamp(p.offset / 12, 0, 1));
        }
        if (const Way* w = wayOf(p, x)) return w->line(x) + (w->carved ? 0 : clamp(p.offset, -0.4 * w->half(x), 0.4 * w->half(x)));
        const double wide = std::max(0.5, half(x) - 1.5);
        double off = p.offset + p.swing * std::sin(6.2832 * x / p.wave + p.phase);
        // They stop just past the finish, so on a wide run they come in to one side and leave the middle to the player.
        if (const double t = clamp((x - bottom() + 60) / 60, 0, 1); t > 0 && !course.mountain && !p.part && wide > 10)
            off = mix(off, std::copysign(std::max(8.0, std::fabs(off)), p.offset), t * t * (3 - 2 * t));
        if (!course.mountain) off /= 1 + std::fabs(course.dodge(x));  // up on a wall they all take the same way
        off = clamp(off, -wide, wide);
        off = course.pastCracks(x, off, -wide, wide);
        return middle(p, x) + off;
    }

    // ---------- people ----------
    bool is(const Person& p, Trait t) const { return std::find(p.traits.begin(), p.traits.end(), t) != p.traits.end(); }

    // Whose turn it is to turn up: those who have not been here since the last reset, always in the same order, then
    // whoever has been away for longest. So after every restart the same people are about. `quick`: somebody who
    // can come past from behind.
    const Regular& nextUp(bool quick, bool helpless = false) const {
        const auto& all = Regulars::of(Regulars::band(hardness()));
        const Regular* best = nullptr;
        double least = 1e18;
        for (const Regular& r : all) {
            const auto seen = seen_.find(r.who);
            double turn = seen == seen_.end() ? 0 : seen->second;
            for (auto& p : people_) if (p->who == r.who) turn += 1e12;  // twins only on a very crowded hill
            if (quick && r.manner != Manner::Panicked && (r.nature.skill < 0.5 || r.nature.nerve < 0.6)) turn += 1e6;
            if (helpless && r.manner != Manner::Panicked) turn += 1e5;
            if (turn < least) { least = turn; best = &r; }
        }
        return *best;
    }
    std::unique_ptr<Person> somebody(const Regular& r) {
        auto made = std::make_unique<Person>();
        Person& p = *made;
        p.id = next_++;
        p.luck = uint32_t(p.id) * 2654435761u ^ luck_;
        p.random();
        p.who = r.who;
        p.manner = r.manner;
        p.voice = r.voice;
        p.pitch = r.pitch;
        p.nature = r.nature;
        p.traits = r.traits;
        p.outfit = r.outfit;
        if (course.id == CourseId::TreeRun) { p.nature.skill = std::max(p.nature.skill, 0.9); p.nature.nerve = std::min(p.nature.nerve, 0.6); }  // only those who can
        // How they feel today.
        p.energy = p.random(0.2, 1);
        p.heart = part(p.random(0.45, 1) + 0.2 * (p.nature.nerve - 0.5));
        p.animator = rider::Animator(r.goofy, 12);
        p.animator.offBeat = 0.2 * (p.id % 5);  // not everybody's drawing changes in the same picture
        p.animator.scarf = p.animator.lively = false;  // those are the player's
        return made;
    }

    bool clear(double x, double y, double room) const {
        if (flat(Vec3{x, y, 0} - Vec3{me_.pos.x, me_.pos.y, 0}) < room + 2) return false;
        for (const auto& p : people_) if (std::hypot(x - p->sim.s.pos.x, y - p->sim.s.pos.y) < room) return false;
        for (double a : {-1.5, 0.0, 1.5}) for (double b : {-1.0, 0.0, 1.0}) {
            if (course.mountain ? course.mountain->trunkAt(x + a, y + b) != nullptr : course.featureAt(x + a, y + b) >= 0) return false;
        }
        return true;
    }

    // Somebody new near x. `waiting`: sitting there with the board already on.
    Person* arrive(double x, bool waiting, bool quick = false) { return arrive(x, waiting, nextUp(quick, quick && hardness() < 0.5 && random() < 0.3)); }  // on the easy runs there is always one who can't stop
    Person* arrive(double x, bool waiting, const Regular& self) {
        x = clamp(x, 1, bottom() - 5);
        auto made = somebody(self);
        Person& p = *made;
        if (course.mountain) {
            const Mountain& m = *course.mountain;
            const auto here = m.terrainAt(me_.pos.x, me_.pos.y);
            // On a line through the trees there may be somebody on the same line. Otherwise people keep to the runs.
            if (here.trail >= 0 && here.groomed < 0.5) { p.trail = here.trail; p.inWoods = true; }
            else {
                double best = 160;
                int found = -1;
                for (int i = 0; i < int(m.trails.size()); ++i) {
                    const auto& t = m.trails[size_t(i)];
                    if (!t.groomed || t.points.front().x > x - 2 || t.points.back().x < x + 30) continue;
                    p.trail = i;
                    const double off = std::fabs(middle(p, x) - me_.pos.y) * p.random(0.6, 1.2);
                    if (off < best) { best = off; found = i; }
                }
                if ((p.trail = found) < 0) return nullptr;
            }
            if (p.inWoods) {
                if (p.nature.skill < 0.6) p.nature.skill = p.random(0.6, 1);
                const auto& t = m.trails[size_t(p.trail)].points;
                if (t.back().x < x + 30 || t.front().x > x) return nullptr;
            }
        }
        plan(p);
        p.offset = p.offsetTo;
        p.swing = p.swingTo;
        double y = 0;
        for (int tries = 0;; ++tries) {
            y = p.inWoods ? middle(p, x) : lane(p, x);
            if (waiting) y = middle(p, x) + (p.random() < 0.5 ? -1 : 1) * p.random(0.55, 1) * std::max(4.0, half(x) - 2);
            if (clear(x, y, 5)) break;
            if (tries > 6) return nullptr;
            p.offset = p.random(-0.8, 0.8) * half(x);
            x += p.random(-4, 6);
        }
        const Ground g = course.sample(x, y);
        const double next = p.inWoods ? middle(p, x + 2) : lane(p, x + 2);
        p.sim.reset(g.point, onPlane({2, waiting ? 0 : next - y, 0}, g.normal), waiting ? 0 : ridePace * std::min(6.0, speedOf(p) * 0.7));
        p.sim.s.up = g.normal;
        p.before = g.point;
        steerWith(p);
        if (waiting) { settle(p, true); p.wait = p.random(1.5, 26); }
        seen_[p.who] = ++turn_;
        people_.push_back(std::move(made));
        return people_.back().get();
    }

    // A teacher with children in tow, all in one line.
    void lesson(double x) {
        Person* t = arrive(x, false, Regulars::teacher());
        if (!t) return;
        const int id = t->id;
        t->teacher = true;
        t->energy = 0.8;
        t->heart = 0.95;
        plan(*t);
        steerWith(*t);
        for (int k = 0; k < 5; ++k) {
            Person* c = arrive(x - 4.0 * (k + 1), false, Regulars::pupil(k));
            if (!c) continue;
            c->leader = id;
            c->pupil = true;
            const Person& teacher = *find(id);
            c->trail = teacher.trail;
            c->inWoods = false;
            const double at = teacher.sim.s.pos.x - 4.0 * (k + 1), y = lane(teacher, at);
            const Ground g = course.sample(at, y);
            c->sim.reset(g.point, onPlane({1, 0, 0}, g.normal), 3);
            c->before = g.point;
            c->offset = c->offsetTo = 0;
            steerWith(*c);
        }
    }

    void steerWith(Person& p) {
        const Person* self = &p;  // stays where it is for as long as the pilot does
        if (p.inWoods) {
            p.woods = TrailRider{};
            const Trail& t = course.mountain->trails[size_t(p.trail)];
            const auto& pts = t.points;
            double best = 1e9;
            size_t at = 0;
            for (size_t i = 0; i < pts.size(); ++i) { const double d = std::hypot(pts[i].x - p.sim.s.pos.x, pts[i].y - p.sim.s.pos.y); if (d < best) { best = d; at = i; } }
            p.woods.start(t, double(at));
            p.woods.offset = p.random(-0.3, 0.3);
            return;
        }
        PilotOptions o;
        const bool races = p.part && p.part->hands;
        if (!races) o.lane = [this, self](double x) { return lane(*self, x); };
        else o.lane = [this, bridges = p.part->bridges, aside = p.part->aside, until = ownLanes()](double x) {
            double y = course.trackCentre(x) + aside * smooth((until + 70 - x) / 70);
            y += (aside < 0 ? -1 : 1) * std::max(4.0, course.trackHalf(course.length) - 2) * smooth((x - course.length + 4) / 26);  // out of the way once they are down
            if (bridges) for (const Notch& n : course.notches()) if (n.broad > 0) y += n.bridge * smooth((x - n.x + 60) / 38) * smooth((n.x + n.gap + 45 - x) / 35);
            return y;
        };
        o.middle = [this, self](double x) { const Way* w = wayOf(*self, x); return w ? w->line(x) : middle(*self, x); };
        o.wide = [this, self](double x) { const Way* w = wayOf(*self, x); return w ? w->half(x) : half(x); };
        if (p.part) o.sidecut = Boards::at(p.part->board).sidecut;
        o.turn = p.id & 7;
        p.pilot = std::make_unique<Pilot>(course, skillOf(p), unsigned(p.id), std::move(o));
    }

    // ---------- how they ride ----------
    // In the ride's own time, like all of Pilot's speeds. ridePace times that is what they do over the snow.
    // Those who want past, or can't help it.
    static bool barges(Manner m) { return m == Manner::Panicked || m == Manner::Angry || m == Manner::Impatient || m == Manner::Hungry; }
    static bool barges(const Person& p) { return barges(p.manner); }
    double speedOf(const Person& p) const {
        if (p.part) return p.part->speed;
        if (p.pace > 0) return p.pace / ridePace;
        if (p.mate && (p.skis || p.slow)) return keepUp(p);
        if (p.slow) return 5.2;
        const Nature& n = p.nature;
        double v = mix(4.6, 11.5, n.skill) * mix(0.72, 1.4, n.nerve) * mix(0.82, 1.1, p.energy) * mix(0.7, 1.06, p.heart) * mix(1.2, 0.95, n.turns);
        if (p.manner == Manner::Drunk) v *= 0.78;
        if (p.manner == Manner::Nice) v *= 0.85;
        const double below = p.sim.s.pos.x - me_.pos.x;
        v *= mix(1, p.manner == Manner::Panicked ? 0.85 : mix(0.62, 0.48, thick_), part((below - 25) / 60));  // so that the player meets them
        if (barges(p) && below < 15) v = std::max(v, std::min(13.0, pace_ / ridePace + 2.2));  // and is flown past by some
        if (const Way* w = wayOf(p, p.sim.s.pos.x); course.id == CourseId::TreeRun || p.inWoods || (w && w->carved)) v = std::min(v, 8.5);
        if (p.teacher) v = 4.6;
        return clamp(v, 3.2, 17);
    }
    Skill skillOf(const Person& p) const {
        if (p.part && p.part->hands) {
            Skill k = *p.part->hands;
            // Nobody brakes ahead of a gap that they mean to jump.
            for (const Notch& n : course.notches()) if (const double to = n.x - p.sim.s.pos.x; to > -4 && to < 62 && !(p.part->bridges && n.broad > 0)) k.speed = 99;
            return k;
        }
        const double k = p.nature.skill, worn = part(0.55 - p.energy) * 1.4, upset = part(p.fright);
        Skill s{"somebody", mix(0.27, 0.12, k), mix(0.055, 0.010, k) * (1 + worn + 2.5 * upset * (1.1 - k)) * mix(0.9, 1.25, p.nature.nerve), mix(3, 6, k), mix(0.5, 0.85, k),
                mix(0.34, 0.8, k) * mix(0.85, 1.1, p.nature.nerve), speedOf(p), mix(1.35, 1.1, k), mix(1.1, 2, k), 0};
        if (p.manner == Manner::Panicked) s.noise *= 1.3, s.maxEdge = 0.45;
        if (p.manner == Manner::Drunk) s.noise *= 2, s.delay += 0.06;
        return s;
    }

    // Right in front of the player, who should have nobody drop at their feet.
    bool inTheWay(const Person& p) const {
        const Vec3 to = p.sim.s.pos - me_.pos;
        return to.x > 0 && to.x < 45 && std::fabs(to.y - me_.vel.y / std::max(3.0, me_.vel.x) * to.x) < 5;
    }
    // ---------- a race ----------
    // How far down everybody in a race keeps their own lane: past the first jump, where that comes soon.
    double ownLanes() const {
        for (const FlowJump& j : course.jumps()) if (j.lip < 120) return j.lip + 34;
        return 45;
    }
    void lineUp(const State& s) {
        struct Entry { const char* name; Manner manner; int voice, scarf; double aside; const Skill* hands; };
        static const Entry all[] = {{"Dot", Manner::Panicked, 1, 2, -3, &racers::beginner}, {"Cal", Manner::Impatient, 0, 3, 3, &racers::medium}, {"Vee", Manner::Showy, 1, 4, 6, &racers::expert}};
        for (const Entry& e : all) {
            Part part;
            part.self = Regulars::named(e.name, e.manner, e.voice);
            part.aside = e.aside;
            part.board = Boards::Race;
            part.hands = e.hands;
            part.upright = e.hands == &racers::expert ? 1 : e.hands == &racers::medium ? 1.5 : course.fatal() ? 2.1 : 2.5;  // over gaps with no bridge it takes some speed
            part.bridges = e.hands == &racers::beginner;
            part.speed = e.hands->speed;
            part.skill = 0.5;
            part.weave = 0;
            part.scarf = e.scarf;
            Rival r;
            r.name = e.name;
            r.scarf = e.scarf;
            r.x = s.pos.x;
            r.id = bring(s.pos.x, s.pos.y + e.aside, part);
            if (Person* p = find(r.id)) {  // straight down, not across the player's way
                const Vec3 at = p->sim.s.pos, up = p->sim.s.up;
                p->sim.reset(at, onPlane({1, 0, 0}, up), std::max(2.0, length(s.vel)));
                p->sim.s.up = up;
                steerWith(*p);
            }
            race_.push_back(r);
        }
    }
    void runRace(double dt) {
        raced_ = me_.pos.x <= course.startLine() ? 0 : raced_ + dt;  // as RideClock has it
        for (Rival& r : race_) {
            const Person* p = person(r.id);
            if (!p || r.out) continue;
            const State& s = p->sim.s;
            if (r.time <= 0) r.x = s.pos.x;
            if (r.time <= 0 && s.pos.x > course.length) r.time = std::max(0.01, raced_);
            if (r.held > 0) { if ((r.held -= dt) <= 0) catchUp(r.id, r.gap, 7 * ridePace); continue; }
            if (!course.inNotch(s.pos.x, s.pos.y) || (s.fall == Fall::None && course.under(s.pos.x, s.pos.y, s.pos.z) < 1.8)) continue;
            if (course.fatal()) { r.out = true; dismiss(r.id); continue; }  // as for the player
            // Above it again, as the player would be, and that costs them.
            r.held = 2.5;
            if (Part* part = partOf(r.id)) part->bridges = true;  // not again
            r.gap = s.pos.x;
            for (const Notch& n : course.notches()) if (s.pos.x > n.x - 2 && s.pos.x < n.x + n.gap + 2) r.gap = n.x;
            r.gap = std::max(2.0, r.gap - 70 - 6 * (++r.falls % 4));  // never twice in quite the same way
        }
    }

    // How often somebody goes down all by themselves, 1/s.
    static double clumsy(Manner m) { return m == Manner::Frustrated ? 1 / 26.0 : m == Manner::Panicked ? 1 / 30.0 : m == Manner::Drunk ? 1 / 45.0 : 0; }

    // What to do for the next stretch.
    void plan(Person& p) {
        const Nature& n = p.nature;
        const double x = p.sim.s.pos.x, room = std::max(0.5, half(x) - 2), v = speedOf(p);
        p.leg = p.random(5, 13);
        if (p.mate || p.pace > 0) {  // where the scene has them
            p.swingTo = 0;
            if (p.mate) p.offsetTo = 0;
        } else if (p.part) {
            p.swingTo = std::min(p.part->weave, 0.7 * room);
            p.offsetTo = clamp(p.part->aside, p.swingTo - room, room - p.swingTo);
        } else if (course.id == CourseId::Park || course.id == CourseId::BigPark) {  // jumps down the right, boxes down the left: whichever the player is not on
            const bool left = me_.pos.y < (course.id == CourseId::Park ? (middle(p, me_.pos.x) + 6) / 2 : -1);
            p.offsetTo = left == (course.id == CourseId::Park) ? 12 : 0;
            p.swingTo = 0;
        } else {
            p.swingTo = std::min(mix(0.3, 8.5, n.turns) * p.random(0.75, 1.15), 0.7 * room);
            if (n.turns > 0.3 && p.random() < 0.2 * n.nerve) p.swingTo *= 0.3;  // lets it run for a bit
            if (p.manner == Manner::Drunk) { p.swingTo = std::min(9.5 * p.random(0.35, 1.1), 0.7 * room); p.leg = p.random(2.5, 6); }  // no two turns alike
            const double free = std::max(0.0, room - p.swingTo);
            p.offsetTo = clamp(p.offsetTo + p.random(-9, 9), -free, free);
            if (p.leg > 0 && p.since == 0) p.offsetTo = p.random(-free, free);
            // Those below the player keep to the other part of the run.
            const double theirs = me_.pos.y - middle(p, me_.pos.x), apart = p.swingTo + tune.room;
            if (!p.inWoods && x > me_.pos.x && x < me_.pos.x + 150 && std::fabs(p.offsetTo - theirs) < apart) {
                const double side = p.offsetTo < theirs ? -1 : 1, way = theirs + side * apart, other = theirs - side * apart;
                p.offsetTo = clamp(std::fabs(way) <= free || std::fabs(way) < std::fabs(other) ? way : other, -free, free);
            }
        }
        // Turns as wide as that speed and that grip allow: the same rider draws them out when going faster.
        const Skill k = skillOf(p);
        const double sharp = std::min(0.6 * std::tan(k.maxEdge) / 9, 0.55 * k.lateral * 9.81 / (v * v));
        const double wave = clamp(6.2832 * std::sqrt(std::max(0.5, p.swingTo) / sharp), 26, 120);
        // Keep the place in the swing when its length changes.
        p.phase = std::remainder(p.phase + 6.2832 * x * (1 / p.wave - 1 / wave), 6.2832);
        p.wave = wave;
    }

    // Who is where, ten times a second: what each can see, and what to make of it.
    void notice() {
        nearest_.clear();
        for (auto& p : people_) nearest_.push_back(flat(p->sim.s.pos - me_.pos));
        if (int(nearest_.size()) > tune.real) std::nth_element(nearest_.begin(), nearest_.begin() + tune.real, nearest_.end());
        const double last = int(nearest_.size()) > tune.real ? std::max(12.0, nearest_[size_t(tune.real)]) : 1e9;
        for (auto& p : people_) {
            const double off = flat(p->sim.s.pos - me_.pos), room = p->gliding ? 0 : 6;
            const double reach = p->sim.s.pos.x > me_.pos.x ? tune.close : tune.closeBehind;
            if (off < std::min(reach, last) + room && !p->skis && !p->whisks && !p->slow) wake(*p); else rest_(*p);
        }
        for (auto& each : people_) {
            Person& p = *each;
            const State& s = p.sim.s;
            if (p.pilot && !p.gliding && p.doing == Doing::Ride) {
                std::vector<Mover>& list = p.pilot->others;
                list.clear();
                const Vec3 way = length(s.vel) > 1 ? s.vel * (1 / length(s.vel)) : s.heading * double(s.travel);
                const double reach = mix(16, 38, p.nature.skill) * mix(1.1, 0.75, p.nature.nerve);  // reckless riders look late
                const bool own = p.part && p.part->hands && s.pos.x < ownLanes();
                const auto see = [&](const State& o, double room) {
                    const Vec3 to = o.pos - s.pos;
                    if (own && std::fabs(to.y) > tune.elbows && o.fall == Fall::None) return;  // next to each other at the start, each in their lane
                    const double ahead = dot(to, way), d = flat(to);
                    if (d < 0.01 || d > reach + 1.5 * length(s.vel) * 0.5 || ahead < -1.5) return;  // nobody has eyes behind
                    list.push_back({o.pos.x, o.pos.y, o.fall == Fall::None ? o.vel.x : 0, o.fall == Fall::None ? o.vel.y : 0, room});
                };
                const int group = p.mate ? p.leader : p.id;
                for (auto& q : people_) if (q.get() != &p && !((p.mate || p.slow) && (q->id == group || (q->mate && q->leader == group)))) see(q->sim.s, p.pupil && q->id == p.leader ? 0.8 : mix(1.9, 1.1, p.nature.nerve));
                see(me_, mix(2.8, 1.7, p.nature.nerve));
                if (groomer) for (const Groomer::Cat& c : groomer->nearby()) { State cat; cat.pos = c.pos; cat.vel = c.way * 5; see(cat, 4.5); }
            }
            // The player going by.
            const Vec3 to = s.pos - me_.pos;
            // They hear a board coming down behind them, and leave it room.
            const Vec3 closing = me_.vel - s.vel;
            const double fast = flat(closing), when = fast > 1 ? (to.x * closing.x + to.y * closing.y) / (fast * fast) : -1;
            if (p.doing == Doing::Ride && !p.inWoods && !p.part && !p.whisks && me_.fall == Fall::None && when > 0 && when < 5) {
                const double beside = to.y - closing.y * when;
                if (std::fabs(beside) < tune.room) {
                    const double wide = std::max(0.5, half(s.pos.x) - 1.5), off = s.pos.y - middle(p, s.pos.x);
                    double side = beside < 0 ? -1 : 1;
                    if (std::fabs(beside) < 1.5 && side * off > wide - tune.room) side = -side;  // no way out on that side
                    p.offsetTo = p.mate ? clamp(side * tune.room - beside, -tune.room, tune.room) : clamp(off + side * tune.room - beside, -wide, wide);
                    p.swingTo = 0;
                    p.dodge = 0.5;
                    p.scrub = 0;  // no time to stop now
                }
            }
            // Whoever is down or sits there scrambles aside.
            p.scoot = 0;
            if ((p.doing == Doing::Fallen || p.doing == Doing::Sit || p.doing == Doing::Stand) && (!p.part || (p.part->hands && p.home)) && !s.airborne && length(s.vel) < 1 && me_.fall == Fall::None && when > 0.2 && when < 4.5) {
                const double beside = to.y - closing.y * when, side = beside < 0 ? -1 : 1;
                if (std::fabs(beside) < 2.4) p.scoot = 1.5 * side;
            }
            // And whoever rides there too slowly to steer clear in time gives a hop to the side.
            else if (p.doing == Doing::Ride && (!p.gliding || p.skis) && !p.whisks && !p.inWoods && !p.part && !s.airborne && me_.fall == Fall::None && when > 0 && when < 1.6 && fast > 5) {
                const double beside = to.y - closing.y * when;
                if (std::fabs(beside) < 1.4) p.scoot = beside < 0 ? -1.6 : 1.6;
            }
            const double away = flat(to), relative = length(s.vel - me_.vel);
            const double level = s.pos.x - me_.pos.x;
            if (away < 3 && relative > 3.5 && !p.part && me_.fall == Fall::None && p.fright <= 0 && p.doing != Doing::Fallen && !p.whisks) {
                p.fright = 1.4;
                p.heart = part(p.heart - 0.25 * (1.1 - p.nature.nerve));
                tell(Event::Startled, p);
            }
            if (away < 12) {
                if (p.met && p.passed != (level < 0)) tell(level < 0 ? Event::PlayerPassed : Event::PassedPlayer, p);
                p.passed = level < 0;
                if (!p.met) p.act = 2.4;
                p.met = true;
            } else p.met = false;
            if (p.nature.show > 0.6 && away < 25 && p.popWait > 1.5) p.popWait = 1.5 * p.random();
            if ((p.doing == Doing::Stand || p.doing == Doing::Sit) && away < tune.curious && length(me_.vel) < 5 && p.waveTime < -12 && !(p.part && p.part->gazes) && p.random() < 0.15) { p.waveTime = 1.8; tell(Event::Waved, p); }
        }
    }

    void move(Person& p, Snow& snow, double dt) {
        p.fright -= dt;
        p.waveTime -= dt;
        p.act -= dt;
        p.cheers -= dt;
        if (p.scoot != 0) scramble(p, dt);
        if (p.part && p.part->hands && p.doing != Doing::Ride) regain(p, dt);
        p.before = p.sim.s.pos;
        switch (p.doing) {
        case Doing::Ride: ride(p, snow, dt); break;
        case Doing::Fallen: lie(p, snow, dt); break;
        case Doing::Sit: case Doing::Stand: stay(p, dt); break;
        case Doing::Rise:
            if ((p.wait -= dt) <= 0) { p.doing = Doing::Turn; p.wait = 0; tell(Event::GotUp, p); }
            break;
        case Doing::Turn: setOff(p, dt); break;
        case Doing::Help: helpUp(p, snow, dt); break;
        }
        if (p.part) mount(p);  // also once they have sat down or got up, which starts their ride anew
    }

    void scramble(Person& p, double dt) {
        State& s = p.sim.s;
        const double y = s.pos.y + p.scoot * dt;
        if (!course.clear(s.pos.x, y + 0.5 * p.scoot, 0.4)) return;
        const Ground g = course.sample(s.pos.x, y);
        if (std::fabs(g.point.z - s.pos.z) < 0.05) s.pos = g.point;
    }

    // Out of the net, or from behind a rock, and back toward the track, for somebody who went down there in a race. They would only ride into it again.
    void regain(Person& p, double dt) {
        State& s = p.sim.s;
        const double off = s.pos.y - course.trackCentre(s.pos.x), over = std::fabs(off) - std::max(2.0, course.trackHalf(s.pos.x) - 3);
        bool rock = false;
        for (const Feature& f : course.features) rock = rock || (f.kind == Feature::Boulder && f.x1 > s.pos.x - 1 && f.x0 < s.pos.x + 9 && f.y0 < std::max(s.pos.y + 1.5, course.trackCentre(s.pos.x)) && f.y1 > std::min(s.pos.y - 1.5, course.trackCentre(s.pos.x)));  // ahead, or between them and the track
        if ((over <= 0 && !rock) || s.airborne || length(s.vel) > 1) return;
        const double in = off < 0 ? 1 : -1;
        const bool free = course.clear(s.pos.x, s.pos.y + 0.8 * in, 0.5);  // else up the hill first, past the rock
        const Ground g = course.sample(s.pos.x - (!free ? 2 : over > 2 ? 0.5 : 0) * dt, s.pos.y + (free ? 2.5 * in * dt : 0));
        if (std::fabs(g.point.z - s.pos.z) < 0.08) s.pos = g.point;
    }

    void ride(Person& p, Snow& snow, double dt) {
        State& s = p.sim.s;
        p.since += dt;
        if (!p.part) p.energy = part(p.energy - dt * mix(0.006, 0.002, p.nature.skill) * (0.5 + length(s.vel) / 10));
        p.heart = part(p.heart + dt * 0.012);
        p.dodge -= dt;
        const double quick = p.dodge > 0 || p.aside > 0 ? 3.2 : 1.2;
        if (p.part && p.part->edge != 0) { p.offsetTo = p.part->edge; p.swingTo = 0; }
        p.offset += clamp(p.offsetTo - p.offset, -quick * dt, quick * dt);
        if (p.aside > 0 && ((p.aside -= dt) <= 0 || std::fabs(p.offsetTo - p.offset) < 1)) { p.aside = 0; p.wantsStop = true; }
        p.swing += clamp(p.swingTo - p.swing, -(p.dodge > 0 ? 4 : 1.5) * dt, 1.5 * dt);
        if ((p.leg -= dt) <= 0 && !p.wantsStop && p.aside <= 0) {
            plan(p);
            const double tired = 1.5 - p.energy, unsure = std::max(1 - 2.2 * p.nature.skill, 0.8 - 2 * p.heart);
            if (!p.pupil && !p.teacher && !p.part && !p.scene && p.manner != Manner::Panicked && p.random() < unsure) p.scrub = p.random(1.2, 4);
            if (!p.pupil && !p.teacher && !p.part && !p.mate && !p.scene && !p.inWoods && p.since > 14 && half(s.pos.x) > 9 && p.random() < 0.38 * p.nature.rest * tired) pullOver(p);
        }
        company(p);
        const double v = length(s.vel);
        if (!p.home && s.pos.x > bottom() + 4 + 14 * chance(p.id)) { p.home = true; p.wantsStop = true; }

        if (p.gliding) { glide(p, dt); if (s.fall != Fall::None) wentDown(p, snow); else pause(p, length(s.vel), dt); return; }
        if (p.inWoods) {
            p.woods.boldness = p.part ? clamp(p.part->speed / 8.5, 0.3, 1.15) : mix(0.75, 1.0, p.nature.nerve);
            for (auto& q : people_) if (q.get() != &p) giveRoom(p, q->sim.s);
            giveRoom(p, me_);
            p.hands = p.woods.ride(s, p.sim.tune, dt);
            if (p.woods.finished()) { p.gone = true; }
        } else {
            Skill& k = p.pilot->skill();
            if (int(p.since * 4) != int((p.since - dt) * 4)) { k = skillOf(p); if (p.pupil || p.mate) k.speed = keepUp(p); }
            // The unsure turn the board across and slide until it feels slow again.
            p.scrub = v < 2.6 ? 0 : p.scrub - dt;
            if (!(p.part && p.part->hands) && v > 13 * ridePace && v > 1.35 * ridePace * speedOf(p)) p.scrub = std::max(p.scrub, 0.4);  // nobody means to go that fast
            p.pilot->halt = p.wantsStop || p.scrub > 0 || (p.part && p.part->halt);
            p.hands = (*p.pilot)(s, dt);
        }
        jump(p, dt);
        if (!p.part && !p.scene && !p.inWoods && p.since > 9 && !s.airborne && v > 3 && s.fall == Fall::None && !inTheWay(p) && p.random() < dt * clumsy(p.manner)) { s.fall = Fall::WashedOut; s.vel = s.vel * 0.8; }

        const bool races = p.part && p.part->hands;  // over gaps, where the others never go, it takes all that the player's ride has
        const Ground g = races ? course.beneath(s.pos) : course.under(s.pos);
        const bool flew = s.airborne;
        if (p.part) mount(p);
        if (races) p.sim.step(p.hands, g, course, dt); else p.sim.step(p.hands, g, dt);
        if (flew && !s.airborne && p.flying) { p.flying = false; tell(Event::Landed, p); }
        const bool near = snow.reaches(s.pos.x, s.pos.y, 1);
        if ((p.tick ^= 1) != 0) {  // every other step is enough: the snow fills in the way between
            const double deep = near ? snow.other(p.wake, s, p.sim.tune, g, 2 * dt) : s.sink;  // further off the ride itself says how deep
            p.sink += (deep - p.sink) * 2 * dt / 0.05;
        }
        trails.note(p.id, s, p.sim.tune, g, near);
        if (!near && g.surface.loose > 0 && !Sheets::at(s.pos.x, s.pos.y, g.surface.icy)) spray(p, snow, dt);
        if (const int i = int(s.pos.x); (p.teacher) && i >= 0) {
            if (int(p.path.size()) <= i) p.path.resize(size_t(i) + 40, -1e9f);
            p.path[size_t(i)] = float(s.pos.y);
        }
        if (s.fall != Fall::None) wentDown(p, snow); else pause(p, v, dt);
    }
    // Onto the board of their part, which rides differently with its tail first.
    static void mount(Person& p) {
        Part& part = *p.part;
        if (part.board == Boards::AllMountain) return;
        p.sim.s.board = part.board;
        const int leads = p.sim.s.travel < 0 ? -1 : 1;
        if (part.leads == leads) return;
        if (part.leads == 0) part.plain = p.sim.tune; else p.sim.tune = part.plain;
        part.leads = leads;
        Boards::fit(p.sim.tune, part.board, leads);
        p.sim.tune.airDrag *= part.upright;
    }
    void wentDown(Person& p, Snow& snow) {
        const State& s = p.sim.s;
        tell(Event::Fell, p);
        p.doing = Doing::Fallen;
        p.down = 0;
        p.heart = part(p.heart - mix(0.45, 0.1, p.nature.nerve));
        p.energy = part(p.energy - 0.08);
        // How long they lie there says a lot about them.
        if (p.part) p.wait = 0.4; else
        p.wait = p.random(0.5, 1.6) + 3.5 * (1 - p.energy) * p.random() + (is(p, Trait::Beginner) ? 1.5 : 0) - 0.5 * p.nature.nerve;
        if (p.scene && p.loose) p.wait = 1e3; else mindOthers(p);
        for (int i = 0; i < 14; ++i) snow.plume(s.pos + Vec3{p.random(-0.5, 0.5), p.random(-0.5, 0.5), 0.1}, s.vel * p.random(0.3, 0.8) + Vec3{p.random(-1.5, 1.5), p.random(-1.5, 1.5), p.random(0.5, 2.5)}, 5e-5);
    }
    void pause(Person& p, double v, double dt) {
        // Standing still, wanted or not.
        p.down = v < 0.6 ? p.down + dt : 0;
        if (p.part && !p.home) { if (p.down > (p.part->halt ? 1 : 2.5)) { settle(p, false); p.wait = 0.2; } return; }  // off again at once, or as soon as they are told
        if ((p.wantsStop && v < 0.9) || p.down > 2.5) {
            const bool sits = p.random() < mix(0.75, 0.15, p.energy) + (is(p, Trait::Beginner) ? 0.3 : 0) - (p.waited || p.teacher ? 0.6 : 0);
            settle(p, sits);
            p.wait = p.home ? p.random(15, 60) : p.waited ? 60 : p.random(4, 16) * (1.4 - 0.6 * p.energy);
            tell(p.waited ? Event::WaitsForFriend : sits ? Event::SatDown : Event::GotUp, p);
        }
    }
    // Far from the player people slide along the line they mean to ride, at the pace and lean it takes.
    // Every fourth step looks at the ground, and in between they go straight on.
    bool canGlide(const Person& p) const { return !p.inWoods && course.id != CourseId::Park && course.id != CourseId::BigPark && course.id != CourseId::BoarderCross && course.id != CourseId::TreeRun; }
    void rest_(Person& p) {
        State& s = p.sim.s;
        if (p.gliding || p.part || !canGlide(p) || p.doing != Doing::Ride || s.airborne || s.fall != Fall::None || s.slipAngle > 0.35) return;
        p.gliding = true;
        p.tick = p.id % 4;
        p.scrub = p.pop = 0;
        s.strain = s.slip = s.slipAngle = s.skid = s.pile = s.push = s.catchImpulse = s.leanRate = 0;
        s.catching = p.flying = false;
        s.load = 9.81;
    }
    void wake(Person& p) {
        if (!p.gliding) return;
        p.gliding = false;
        p.tick = 0;
        p.wake = {};
        if (p.doing == Doing::Ride) steerWith(p);
    }
    void glide(Person& p, double dt) {
        State& s = p.sim.s;
        if (--p.tick < 0) {
            p.tick = 3;
            const double t = 4 * dt, x = s.pos.x, want = p.wantsStop ? 0 : ridePace * (p.pupil || p.mate ? keepUp(p) : speedOf(p));
            // Over the ground as seen from above. The length down the slope is more, and stepping that far
            // each time would make them faster at every step.
            double v = flat(s.vel);
            v = std::max(0.0, v + clamp(want * s.up.z - v, -(p.skis ? 5 : 2.5) * t, (p.whisks ? 6 : 1.6) * t));
            const double side = (lane(p, x + 1) - lane(p, x - 1)) / 2 + clamp((lane(p, x) - s.pos.y) / 8, -0.5, 0.5);
            const double before = std::atan2(s.vel.y, std::max(0.1, s.vel.x)), turn = clamp(std::atan(side) - before, -1.2 * t, 1.2 * t), way = before + turn;
            const Ground g = course.sample(x + std::cos(way) * v * t, s.pos.y + std::sin(way) * v * t);
            s.vel = (g.point - s.pos) * (1 / t);
            // Off a ledge or over a log they go down or up in a few steps. All in one, that was 100 km/h straight down. The
            // ground says nothing useful about its slope right at such an edge, so there they stay as they were.
            const Vec3 stands = g.normal.z > 0.6 ? g.normal : s.up;
            const double slopes = -(stands.x * s.vel.x + stands.y * s.vel.y) / std::max(0.6, stands.z);
            s.vel.z = clamp(s.vel.z, slopes - 4, slopes + 8);
            if (v > 0.3) s.heading = onPlane(s.vel, stands) * (double(s.travel) / std::max(1e-6, length(onPlane(s.vel, stands))));
            s.up = stands;
            s.yawRate = v > 0.3 ? turn / t : 0;
            s.sideForce = v * s.yawRate / (9.81 * ridePace * ridePace);
            const double lean = clamp(1.2 * std::atan(s.sideForce), -0.9, 0.9);
            s.lean += (lean - s.lean) * t / 0.15;
            s.edge = s.balancedLean = s.leanTarget = s.lean;
            p.hands = {clamp(s.lean / 0.6, -1, 1), part(-s.edge / 0.6), part(s.edge / 0.6)};
            trails.note(p.id, s, p.sim.tune, g, false);
            // As often as they would have fallen for real, more or less.
            if (v > 3 && !p.scene && p.random() < t / 60 * mix(0.6, 0.15, p.nature.skill) * mix(0.5, 1.5, p.nature.nerve)) { s.fall = Fall::WashedOut; s.lean = p.random() < 0.5 ? 0.5 : -0.5; }
        }
        s.pos = s.pos + s.vel * dt;
    }

    // ---------- helping the player up ----------
    // From out of the picture to a stop at `spot`, below a player who lies at `at`: the shortest way that is clear.
    bool wayTo(Aid& aid, const Vec3& at, const Vec3& spot, const Vec3& toes) {
        const auto open = [&](double x, double y, double room) {
            if (x < 1 || !course.clear(x, y, room)) return false;
            return course.mountain || std::fabs(y - course.trackCentre(x)) < course.trackHalf(x) + 3;
        };
        const Vec3 across = cross(course.sample(spot.x, spot.y).normal, toes);
        const double gaze = std::max(0.05, length(way_));
        std::vector<Vec3> best;
        double least = 1e9;
        if (!open(spot.x, spot.y, 0.6)) return false;
        for (const double side : {1.0, -1.0}) {  // the way they are going as they stop, and on from there
            bool room = true;
            for (double far = 0.8; far < 3.5; far += 0.6) room = room && open(spot.x + across.x * side * far, spot.y + across.y * side * far, 0.5);
            if (!room) continue;
            for (const double back : {7.0, 9.0, 11.0, 13.0, 16.0, 20.0, 4.0, 1.0}) for (const double wide : {2.5, 5.0, 8.0, 11.0}) {
                const Vec3 from = spot - toes * back - across * (side * wide);
                const Vec3 seen = from + Vec3{0, 0, course.height(from.x, from.y) - from.z + 0.9} - eye_;
                if (dot(seen, way_) > 0.55 * gaze * length(seen)) continue;  // in the picture, or nearly
                const double far = std::hypot(back, wide);
                if (far >= least) continue;
                const Vec3 out = toes * far, in = (across * (0.95 * side) + toes * 0.2) * (1.1 * far);
                std::vector<Vec3> way;
                bool good = true;
                Vec3 last = from;
                double gone = 0, run = 0;
                for (int i = 0; i <= 120 && good; ++i) {
                    const double u = i / 120.0, u2 = u * u, u3 = u2 * u;
                    const Vec3 p = from * (2 * u3 - 3 * u2 + 1) + out * (u3 - 2 * u2 + u) + spot * (3 * u2 - 2 * u3) + in * (u3 - u2);
                    const double step = flat(p - last);
                    run += step;
                    last = p;
                    if (i && (gone += step) < every && i < 120) continue;
                    gone = 0;
                    good = open(p.x, p.y, 0.5) && (flat(p - at) > 1.1 || flat(p - spot) < 1.0);
                    way.push_back({p.x, p.y, 0});
                }
                if (good && run < least) { least = run; best = std::move(way); aid.leaves = across * side; }
            }
        }
        if (best.empty()) return false;
        evenly(aid, best);
        return true;
    }
    // Made even, so that a place in the list is a distance.
    static void evenly(Aid& aid, const std::vector<Vec3>& best) {
        aid.route.assign(1, best[0]);
        for (size_t i = 1; i < best.size(); ++i) {
            Vec3 to = best[i] - aid.route.back();
            while (flat(to) > every) { aid.route.push_back(aid.route.back() + to * (every / flat(to))); to = best[i] - aid.route.back(); }
        }
        aid.route.push_back(best.back());
    }
    void come(Aid& aid, Person& p, const Vec3& toes, bool unseen = true) {
        wake(p);
        aid.helper = p.id;
        aid.toes = toes;
        aid.ridden = 0;
        aid.lets = -1; aid.square = 0;
        aid.lands = {};
        const Vec3 at = aid.route[0], next = aid.route[1];
        const Ground g = course.sample(at.x, at.y);
        const Vec3 on = onPlane(next - at, g.normal);
        // With the toes up the hill at the end, nose or tail first, whichever that takes.
        const double face = p.animator.goofy ? -1 : 1;
        const int travel = dot(cross(aid.leaves, course.sample(aid.route.back().x, aid.route.back().y).normal), aid.toes) * face > 0 ? 1 : -1;
        p.sim.reset(g.point, on * travel, rushes * travel);
        p.sim.s.up = g.normal;
        p.before = g.point;
        p.wake = {};
        p.drawn.clear();
        if (unseen) p.animator.reset();
        p.animator.scarf = p.animator.lively = false;
        p.animator.manner = rider::Animator::nothing();
        p.animator.inStep = nullptr;
        p.doing = Doing::Help;
        p.sink = p.down = p.pop = p.scrub = p.aside = p.fright = 0;
        p.wantsStop = p.flying = p.waited = p.home = false;
    }
    static Vec3 routeAt(const Aid& aid, double far) {
        const double i = clamp(far / every, 0, double(aid.route.size() - 1));
        const size_t k = std::min(size_t(i), aid.route.size() - 2);
        return aid.route[k] + (aid.route[k + 1] - aid.route[k]) * (i - double(k));
    }
    void helpUp(Person& p, Snow& snow, double dt) {
        Aid& aid = aidOf(p);
        State& s = p.sim.s;
        if (!aid.up) { carryOn(p); return; }
        const double whole = every * double(aid.route.size() - 1), left = whole - aid.ridden, face = p.animator.goofy ? -1 : 1;
        // The end of it is wherever the player really comes to sit.
        if (aid.of->fall != Fall::None && aid.lets < 0) {
            const Vec3 off = aid.of->pos + (aid.up->reaching() ? aid.toes * between : aid.toes * (0.2 + between)) - aid.route.back();
            const Vec3 to{off.x, off.y, 0};
            aid.lands = aid.lands + (to - aid.lands) * (1 - std::exp(-dt / 0.12));
        }
        const Vec3 end = cross(s.up, aid.toes) * (dot(cross(s.up, aid.toes), aid.leaves) > 0 ? 1.0 : -1.0);
        double v = 0;
        Vec3 going = end;
        if (aid.lets >= 0) {  // off along the board, out of the player's way
            aid.lets += dt;
            v = std::min(4.5, 5 * aid.lets);
            const double bend = 0.9 * smooth(aid.lets / 1.0);
            going = onPlane(end * std::cos(bend) + aid.toes * std::sin(bend), s.up);
            going = going * (1 / length(going));
            const Vec3 at = s.pos + going * (v * dt);
            s.pos = {at.x, at.y, 0};
        } else {
            v = left > 0 ? std::min(aid.rush, std::sqrt(2 * aid.brake * left)) : 0;
            const Vec3 a = routeAt(aid, aid.ridden), b = routeAt(aid, aid.ridden + 0.3);
            aid.ridden = std::min(whole, aid.ridden + std::max(v, 0.15) * dt);
            if (flat(b - a) > 0.05) going = b - a; else going = onPlane(routeAt(aid, whole) - routeAt(aid, whole - 0.3), s.up);
            s.pos = routeAt(aid, aid.ridden) + aid.lands * smooth(aid.ridden / whole);
        }
        const Ground g = course.sample(s.pos.x, s.pos.y);
        s.pos = g.point;
        s.up = g.normal;
        going = onPlane(going, g.normal);
        going = going * (1 / std::max(1e-6, length(going)));
        // The board comes round across the hill to stop, and scrapes.
        const double stops = aid.lets >= 0 ? 1 : smooth((3.2 - left) / 2.2), scrape = aid.lets >= 0 ? 0 : stops * part(v / 3);
        Vec3 along = onPlane(going * (1 - stops) + (aid.lets >= 0 ? going : end) * stops, g.normal);
        along = along * (double(s.travel) / std::max(1e-6, length(along)));
        s.yawRate = clamp(dot(cross(s.heading, along), g.normal) / std::max(1e-4, dt), -6, 6);
        s.heading = along;
        s.vel = going * v;
        const Vec3 right = cross(s.up, s.heading);
        // Toes up the hill: leaning into it, hard while braking, and a little for the slope once stood there.
        const double stands = std::asin(clamp(right.z, -0.6, 0.6)), want = aid.lets >= 0 ? stands * (1 - part(aid.lets / 0.6)) : stands * stops + 0.55 * face * scrape;
        s.lean += (want - s.lean) * (1 - std::exp(-dt / 0.08));
        s.edge = s.leanTarget = s.balancedLean = s.lean;
        s.slip = std::fabs(dot(s.vel, right));
        s.slipAngle = v > 0.3 ? std::asin(part(s.slip / v)) : 0;
        s.skid = scrape * smooth(s.slipAngle / 0.35);
        s.sideForce = scrape * face * 0.9;
        s.load = 9.81;
        s.airborne = false;
        p.hands = {};
        if (v > 0.3 && (p.tick ^= 1) != 0) {
            const double deep = snow.reaches(s.pos.x, s.pos.y, 1) ? snow.other(p.wake, s, p.sim.tune, g, 2 * dt) : s.sink;
            p.sink += (deep - p.sink) * 2 * dt / 0.05;
        }
        trails.note(p.id, s, p.sim.tune, g, true);
        if (aid.lets < 0) {
            aid.up->help.here = left < 0.02 && flat(aid.of->pos + aid.toes * between - s.pos) < 0.12;
            if (aid.up->pulled() > 0.86) { aid.lets = 0; p.animator.inStep = nullptr; tell(Event::SetOff, p); }
        } else if (aid.lets > 0.8) endHelp(aid);
    }
    // Bent down with both arms out, then back on the heels and up as the player comes.
    void lendHands(Person& p, double dt) {
        Aid& aid = aidOf(p);
        using rider::Figure;
        rider::Animator& a = p.animator;
        const double there = aid.lets >= 0 ? 0 : smooth((3.5 - every * double(aid.route.size() - 1) + aid.ridden) / 3), pull = aid.up ? aid.up->pulled() : 1;
        const double low = there * (1 - smooth(pull / 0.75)) * clamp((a.bodyScale - 0.5) / 0.4, 0, 1), back = there * smooth(pull / 0.25) * (1 - smooth((pull - 0.55) / 0.4));
        Figure f = rider::Animator::nothing();
        f.hips.z = -0.30 * low - 0.05 * back; f.hips.y = -0.12 * low - 0.16 * back;
        f.hipsForward = 0.55 * low - 0.10 * back; f.chestForward = 0.50 * low; f.chestTurn = aid.square * low; f.headForward = -0.50 * low - 0.1 * back;
        const double reach = there * (aid.lets >= 0 ? 0 : 1);
        for (double side : {1.0, -1.0}) { Vec3& h = side > 0 ? f.left : f.right; h = Vec3{side * -0.20, 0.34, 0.30} * reach; }
        const double share = 1 - std::exp(-dt / 0.09);
        for (int i = 0; i < rider::figureSize; ++i) { double& at = rider::numbers(a.manner)[i]; at += (rider::numbers(f)[i] - at) * share; }
        a.sunk = p.sink;
        a.grip.share = aid.up && aid.lets < 0 ? aid.up->grip.share : a.grip.share * std::exp(-dt / 0.05);
        a.inStep = aid.up && a.grip.share > 0.001 && aid.lets < 0 ? aid.up : nullptr;
    }
    // Where the hands meet: halfway from shoulder to shoulder. Both have just been drawn holding the last place.
    void joinHands(Person& p, double dt) {
        Aid& aid = aidOf(p);
        if (!aid.up || aid.lets >= 0) return;
        const auto at = [](const rider::Animator& a, const State& s, rider::Bone b) {
            const Vec3 q = (a.pose[size_t(b)].pos - Vec3{0, 0, a.sunk}) * a.bodyScale;
            return s.pos + s.heading * q.x + cross(s.up, s.heading) * q.y + s.up * q.z;
        };
        std::array<double, 2> far{};
        for (size_t i = 0; i < 2; ++i) {
            const Vec3 mine = at(*aid.up, *aid.of, i ? rider::UpperArmR : rider::UpperArmL), theirs = at(p.animator, p.sim.s, i ? rider::UpperArmL : rider::UpperArmR);
            // Close together the hands sink between them, or the elbows would have to fold flat.
            const double half = length(theirs - mine) / 2, sinks = std::sqrt(std::max(0.0, 0.33 * 0.33 - half * half));
            const Vec3 to = theirs - mine, clasp = to * (0.04 / std::max(0.1, length(to))), middle = (mine + theirs) * 0.5 - aid.of->up * (0.03 + sinks);
            aid.up->grip.at[i] = middle - clasp;
            p.animator.grip.at[1 - i] = middle + clasp;
            far[i] = length(to);
        }
        if (far[0] + far[1] < 3.2) aid.square = clamp(aid.square - 8 * dt * (far[1] - far[0]), -0.7, 0.7);  // the shoulders come round until both arms are as long
    }
    // Back to their own ride, from wherever they are by now.
    void carryOn(Person& p) {
        const State was = p.sim.s;
        const double v = std::max(1.5, std::min(5.0, length(was.vel)));
        p.animator.inStep = nullptr;
        p.animator.grip.share = 0;
        p.animator.sunk = 0;
        p.sim.reset(was.pos, was.heading, v * was.travel);
        p.sim.s.up = was.up;
        p.sim.s.lean = was.lean;
        p.doing = Doing::Ride;
        p.leg = p.down = 0;
        plan(p);
        if (!p.inWoods) p.offset = clamp(was.pos.y - middle(p, was.pos.x), -half(was.pos.x), half(was.pos.x));
        p.swing = 0;
        p.since = 0.01;
        steerWith(p);
    }
    void endHelp() { endHelp(aid_); }
    void endHelp(Aid& aid) {
        if (aid.up) { aid.up->help.here = false; aid.up->grip.share = 0; }
        aid.up = nullptr;
        if (Person* p = find(aid.helper); p && p->doing == Doing::Help) carryOn(*p);
        aid.helper = -1;
    }
    static double chance(int id) { return grow::chance(id, 5, 77); }

    // ---------- moments between people ----------
    // Now and then, something goes on further down that has nothing to do with the player: somebody is helped up, photographs a bear or
    // falls out of a chair. One at a time and with long rides between, each kind once before any comes again, so that none wears out.
    // They start out of reach, at the sides, and play as the player comes near enough to see them.
public:
    enum class Moment { None, HandUp, Portrait, Friends, Class, FallsOut, Cheer, Pizza, Giraffe, Earl, Bros, Animal, Count };
    static const char* nameOfMoment(Moment m) { static const char* const n[] = {"none", "hand up", "portrait", "friends", "class", "falls out", "cheer", "pizza", "giraffe", "earl", "bros", "animal"}; return n[int(m)]; }
    Moment playing() const { return scene_.kind; }
    const std::vector<int>& cast_of() const { return scene_.who; }
    int played[int(Moment::Count)] = {};
    bool quiet = false;          // none of them: the host may set it, and a test that is about something else
    Moment wish = Moment::None;  // for tests and pictures: this one next, and soon
    struct Flash { Vec3 at; double age = 0; };
    const std::vector<Flash>& flashes() const { return flashes_; }

private:
    struct Scene { Moment kind = Moment::None; std::vector<int> who; Vec3 at; double age = 0, due = 0; int step = 0, lift = -1, chair = 0, seat = 0; } scene_;
    std::vector<Moment> deck_;
    std::vector<Flash> flashes_;
    double brosIn_ = 12;  // s until somebody may stand beside a big jump again
    double quietFor_ = 20, handy_ = 20;  // s of riding until the next scene, and until somebody may help another again

    Aid& aidOf(const Person& p) { return p.id == other_.helper ? other_ : aid_; }
    bool eventful() const {
        if (quiet || alone_ || !race_.empty() || !course.fold.empty() || wanted() <= 0) return false;
        for (auto& p : people_) if (p->part) return false;  // a mission has its own story
        return true;
    }
    static bool kind(Manner m) { return m != Manner::Panicked && m != Manner::Impatient && m != Manner::Angry && m != Manner::Hungry && m != Manner::Drunk; }
    static bool hasCamera(const Person& p) { return kind(p.manner) && !p.pupil && !p.teacher && !p.skis && grow::chance(p.who, 7, 411) < 0.45; }
    // The one of the regulars who has been away longest and is the right sort.
    template <class Fits> const Regular& oneWho(Fits fits) const {
        const auto& all = Regulars::of(Regulars::band(hardness()));
        const Regular* best = &all.front();
        double least = 1e18;
        for (const Regular& r : all) {
            const auto seen = seen_.find(r.who);
            double turn = seen == seen_.end() ? 0 : seen->second;
            for (auto& p : people_) if (p->who == r.who) turn += 1e12;
            if (!fits(r)) turn += 1e6;
            if (turn < least) { least = turn; best = &r; }
        }
        return *best;
    }
    // Somebody new for the scene, or null where there is no room.
    Person* enter(const Regular& r, double x, bool waiting) {
        if (x > bottom() - 60 || x < 5) return nullptr;
        for (auto& q : people_) if (q->who == r.who) return nullptr;  // still about from the last time
        Person* p = arrive(x, waiting, r);
        if (!p) return nullptr;
        p->scene = true;
        p->came = 0;
        p->energy = std::max(p->energy, 0.6);
        p->heart = std::max(p->heart, 0.6);
        scene_.who.push_back(p->id);
        return p;
    }
    bool open(double x, double y, double room) const { return course.clear(x, y, room) && course.sample(x, y).normal.z > 0.8; }
    // Stood at a spot, with the chest toward another.
    void stand(Person& p, double x, double y, const Vec3& eyes) {
        p.sim.s.pos = course.sample(x, y).point;
        p.sim.s.travel = 1;
        p.sim.s.heading = standing(eyes - p.sim.s.pos, p.animator.goofy);
        settle(p, false);
        p.wait = 1e3;
        p.eyes = eyes;
        p.watches = true;
        p.offset = p.offsetTo = y - middle(p, x);
    }
    // A free spot at the side of the run, out of the player's way.
    bool spot(const Person& p, double x, double room, double& y) const {
        const double wide = half(x), mid = middle(p, x), side = me_.pos.y - middle(p, me_.pos.x) > 0 ? -1 : 1;
        for (double k : {0.72, 0.9, 0.55}) for (double s : {side, -side}) if (wide > 3.5 && open(x, y = mid + s * k * wide, room)) return true;
        return false;
    }
    void over() {
        for (int id : scene_.who) if (Person* p = find(id)) {
            p->scene = p->watches = false;
            p->cheers = 0;
            p->pace = 0;
            if (p->skis || p->stays) { p->home = true; p->wait = 30; continue; }
            if (p->doing == Doing::Sit || p->doing == Doing::Stand) p->wait = p->random(0.4, 2.5);
        }
        course.moments.lifted.wild = 0;
        scene_ = {};
        quietFor_ = random(40, 75);
    }
    void noMoments() { scene_ = {}; deck_.clear(); flashes_.clear(); other_ = {}; quietFor_ = random(14, 30); handy_ = 15; brosIn_ = random(5, 20); course.moments.clear(); }

    // Ten times a second.
    void direct(double dt) {
        for (Flash& f : flashes_) f.age += dt;
        flashes_.erase(std::remove_if(flashes_.begin(), flashes_.end(), [](const Flash& f) { return f.age > 0.5; }), flashes_.end());
        aidOthers(dt);
        if (!eventful()) { if (scene_.kind != Moment::None) over(); return; }
        if (me_.fall == Fall::None && length(me_.vel) > 2) { quietFor_ -= dt; handy_ -= dt; brosIn_ -= dt; }
        photograph();
        if (scene_.kind != Moment::None) {
            scene_.age += dt;
            if (!play(dt)) over();
            return;
        }
        if (brosIn_ <= 0 || wish == Moment::Bros) {  // these wait for the right jump, and not for their turn
            scene_ = {};
            scene_.kind = Moment::Bros;
            if (begin(Moment::Bros)) { ++played[int(Moment::Bros)]; if (wish == Moment::Bros) wish = Moment::None; return; }
            for (int id : scene_.who) for (size_t k = 0; k < people_.size(); ++k) if (people_[k]->id == id) { people_[k]->seen = false; drop(k); break; }
            scene_ = {};
            if (wish == Moment::Bros) return;
        }
        if (wish != Moment::None) quietFor_ = std::min(quietFor_, 1.0);
        if (quietFor_ > 0) return;
        if (deck_.empty()) {
            for (int i = int(Moment::HandUp); i <= int(Moment::Earl); ++i) deck_.push_back(Moment(i));
            for (size_t i = deck_.size(); i > 1; --i) std::swap(deck_[i - 1], deck_[size_t(random() * double(i))]);
        }
        // The first that this hill has room for. The others keep their turn.
        quietFor_ = 3;
        for (size_t i = 0; i < deck_.size(); ++i) {
            const Moment m = wish != Moment::None ? wish : deck_[i];
            scene_ = {};
            scene_.kind = m;
            if (begin(m)) { ++played[int(m)]; if (wish == Moment::None) deck_.erase(deck_.begin() + long(i)); wish = Moment::None; return; }
            for (int id : scene_.who) for (size_t k = 0; k < people_.size(); ++k) if (people_[k]->id == id) { people_[k]->seen = false; drop(k); break; }
            scene_ = {};
            if (wish != Moment::None) return;
        }
    }

    bool begin(Moment m) {
        const double v = std::max(6.0, length(me_.vel)), x = me_.pos.x + clamp(9.5 * v, 95, 170), wide = half(x);
        double y = 0;
        switch (m) {
        case Moment::HandUp: {
            Person* p = enter(oneWho([](const Regular& r) { return kind(r.manner) && r.nature.skill < 0.75; }), x, false);
            if (!p || !spot(*p, x, 2.5, y)) return false;
            State& s = p->sim.s;
            s.pos = p->before = course.sample(x, y).point;
            s.fall = Fall::WashedOut;
            s.lean = p->random() < 0.5 ? 0.5 : -0.5;
            s.vel = s.heading * (3.5 * s.travel);
            p->loose = true;
            p->gliding = false;
            p->doing = Doing::Fallen;
            p->down = 0;
            p->wait = 1e3;
            p->offset = p->offsetTo = y - middle(*p, x);
            return true;
        }
        case Moment::Portrait: {
            Person* p = enter(oneWho([](const Regular& r) { return kind(r.manner); }), x, true);
            if (!p || wide < 6 || !spot(*p, x, 2, y)) return false;
            const double side = y < middle(*p, x) ? -1 : 1;  // the group stands further up the hill, at the edge
            const Vec3 group{x - 3.6, y + side * 1.6, 0};
            stand(*p, x, y, course.sample(group.x, group.y).point + Vec3{0, 0, 1.1});
            const Vec3 to = p->sim.s.pos - group, across{-to.y / flat(to), to.x / flat(to), 0};
            for (int i = 0; i < 3; ++i) {
                const Vec3 at = group + across * (1.05 * (i - 1));
                if (!open(at.x, at.y, 0.5)) return false;
                Person* q = enter(oneWho([](const Regular& r) { return r.manner != Manner::Panicked; }), at.x - 2, true);
                if (!q) return false;
                stand(*q, at.x, at.y, find(scene_.who[0])->sim.s.pos + Vec3{0, 0, 1.3});
            }
            return true;
        }
        case Moment::Friends: {
            if (wide < 5) return false;
            Person* p = enter(oneWho([](const Regular& r) { return r.nature.skill > 0.5 && r.nature.skill < 0.85 && r.manner != Manner::Impatient; }), x, false);
            if (!p) return false;
            p->slow = true;
            p->nature.rest = 0.1;
            const int id = p->id, many = wide > 9 ? 4 : 3;
            for (int i = 0; i < many; ++i) {
                Person* q = enter(oneWho([](const Regular& r) { return r.nature.skill > 0.45 && !barges(r.manner); }), x - 3 * (i + 1), false);
                if (!q) break;
                q->leader = id;
                q->mate = q->slow = true;
                q->beside = (i % 2 ? -1 : 1) * std::min(0.25 * wide, 1.6 + 0.5 * i);
                q->behind = 1.2 + 2.4 * i;
                join(*q, *find(id), x - q->behind);
            }
            return scene_.who.size() >= 3;
        }
        case Moment::Class: {
            if (hardness() > 0.46 || wide < 6) return false;
            for (auto& p : people_) if (p->who >= 900 && p->who < 920) return false;  // some of the last one are still about
            lesson(x);
            for (auto& p : people_) if (p->teacher || p->pupil) scene_.who.push_back(p->id), p->scene = true, p->came = 0;
            return scene_.who.size() > 3;
        }
        case Moment::FallsOut: return course.moments.liftSeconds >= 0 && !course.lifts().empty() && chooseChair();
        case Moment::Cheer: {
            if (wide < 6) return false;
            for (int i = 0; i < 2 + int(random() < 0.5); ++i) {
                Person* p = enter(oneWho([](const Regular& r) { return kind(r.manner); }), x + 1.3 * i, true);
                if (!p || (i == 0 && !spot(*p, x, 2.5, y))) return false;
                stand(*p, x + 1.3 * i, y, {x - 12, y + (middle(*p, x) < y ? -3.5 : 3.5), course.hill(x - 12, y) + 1});
            }
            scene_.at = {x, y, 0};
            return true;
        }
        case Moment::Pizza: {
            if (hardness() > 0.6 || wide < 4) return false;
            Person* kid = enter(Regulars::child(), x, false);
            if (!kid) return false;
            const int id = kid->id;
            kid->skis = true;
            kid->nature.turns = 0;
            kid->pace = 7;
            kid->wedge = 0;
            kid->offset = kid->offsetTo = (me_.pos.y > middle(*kid, me_.pos.x) ? -0.35 : 0.35) * wide;
            kid->swing = kid->swingTo = 0;
            join(*kid, *kid, x);
            Person* p = enter(Regulars::parent(), x - 7, false);
            if (!p) return false;
            p->skis = p->mate = true;
            p->leader = id;
            p->beside = find(id)->offset > 0 ? 2.6 : -2.6;  // out of the line from the player to the kid
            p->behind = 5;
            p->wedge = 0.9;  // to show how it is done
            join(*p, *find(id), x - 6);
            return true;
        }
        case Moment::Giraffe: case Moment::Earl: {  // from behind, faster than anybody
            if (wide < 4 || me_.pos.x < 60 || v < 7 || me_.airborne || me_.fall != Fall::None || course.length - me_.pos.x < 250) return false;
            Person* p = enter(m == Moment::Earl ? Regulars::earl() : Regulars::giraffe(), me_.pos.x - 46, false);
            if (!p) return false;
            p->came = 1;  // behind the player's back
            if (m == Moment::Giraffe) if (random() < 0.5) p->skis = true, p->outfit.skis = rider::Outfit::OnSkis;
            p->whisks = true;
            p->pace = length(me_.vel) + 17;
            const double off = me_.pos.y - middle(*p, me_.pos.x);
            p->offset = p->offsetTo = clamp(off + (off > 0 ? -3.6 : 3.6), 1 - wide, wide - 1);
            p->swing = p->swingTo = 0;
            join(*p, *p, me_.pos.x - 46);
            p->sim.s.vel = p->sim.s.heading * (p->pace * p->sim.s.travel);
            if (m == Moment::Giraffe) return true;
            // And a friend who has no hope of catching up.
            const double pace = p->pace - 4, aside = p->offset;
            Person* q = enter(Regulars::earlsFriend(), me_.pos.x - 60, false);
            if (!q) return false;
            q->came = 1;
            q->whisks = true;
            q->pace = pace;
            q->offset = q->offsetTo = aside;
            q->swing = q->swingTo = 0;
            join(*q, *q, me_.pos.x - 60);
            q->sim.s.vel = q->sim.s.heading * (pace * q->sim.s.travel);
            return true;
        }
        case Moment::Bros: {
            for (const FlowJump& j : course.jumps()) {
                const double to = j.lip - me_.pos.x;
                if (to < 60 || to > 190 || j.shape.high < 1.3) continue;
                if (wish != Moment::Bros && random() < 0.5) { brosIn_ = (to + 40) / v; return false; }  // not at every one
                const double first = me_.pos.y < j.y ? 1 : -1;
                for (double side : {first, -first}) {
                    const double at = j.lip - 1.5, across = j.y + side * (j.half + 2.6);
                    if (!open(at, across, 1) || !open(at - 1.6, across + side * 0.5, 1)) continue;
                    if (std::fabs(course.hill(at, across) - course.hill(at - 6, across)) > 5) continue;
                    for (int i = 0; i < 2; ++i) {
                        Person* p = enter(Regulars::bro(i), at - 1.6 * i - 1, true);
                        if (!p) return false;
                        stand(*p, at - 1.6 * i, across + side * 0.5 * i, me_.pos);
                    }
                    scene_.at = {j.lip, j.y, j.half};
                    brosIn_ = random(50, 100);
                    return true;
                }
            }
            return false;
        }
        default: return false;
        }
    }
    // Put on the line they are to ride, at the speed of the other one.
    void join(Person& p, const Person& with, double x) {
        p.trail = with.trail;
        p.inWoods = false;
        if (p.mate) p.offset = p.offsetTo = p.swing = p.swingTo = 0;
        const double y = lane(p, x);
        const Ground g = course.sample(x, y);
        p.sim.reset(g.point, onPlane({2, lane(p, x + 2) - y, 0}, g.normal), ridePace * speedOf(p));
        p.sim.s.up = g.normal;
        p.before = g.point;
        p.since = 0.01;
        p.gliding = false;
        steerWith(p);
        rest_(p);
    }

    bool play(double dt) {
        Scene& c = scene_;
        std::vector<Person*> who;
        for (int id : c.who) who.push_back(find(id));
        if (who.empty() ? c.kind != Moment::FallsOut : !who[0]) return false;
        const Vec3 at = who.empty() ? c.at : who[0]->sim.s.pos;
        const double ahead = at.x - me_.pos.x, v = std::max(4.0, length(me_.vel)), due = ahead / v;  // s until the player is there
        if (ahead < -45 || c.age > 90 || (std::fabs(ahead) > 320)) return false;
        switch (c.kind) {
        case Moment::HandUp:
            if (c.step == 0 && who[0]->doing == Doing::Fallen && due < 7.5 && length(who[0]->sim.s.vel) < 0.4) {
                const double fallen = who[0]->offset;
                Person* p = helperFor(*who[0]);
                if (!p || flat(p->sim.s.pos - at) > 28) {
                    p = enter(oneWho([](const Regular& r) { return kind(r.manner) && r.nature.skill > 0.5; }), at.x - 20, false);
                    if (p) p->swing = p->swingTo = 0, p->offset = p->offsetTo = fallen * 0.8, join(*p, *p, at.x - 20);
                }
                other_ = {};
                other_.down = c.who[0];
                if (p) other_.comes = p->id, p->scene = true;
                if (p && c.who.size() < 2) c.who.push_back(p->id);
                c.step = 1;
            }
            return c.step == 0 || other_.down >= 0 || who[0]->doing == Doing::Fallen;
        case Moment::Portrait:
            if (c.step == 0 && due < 4.5) { c.step = 1; aim(*who[0], who[0]->eyes, 3, 0.5); tell(Event::Snaps, *who[0]); for (size_t i = 1; i < who.size(); ++i) if (who[i]) who[i]->cheers = 7; }
            else if (c.step == 1 && who[0]->shots <= 0 && who[0]->aims < 0.1) {  // and on together
                for (size_t i = 1; i < who.size(); ++i) if (who[i]) { who[i]->leader = who[0]->id; who[i]->mate = who[i]->slow = true; who[i]->beside = 1.7 * (i % 2 ? 1 : -1); who[i]->behind = 2.0 * double(i); }
                who[0]->slow = true;
                return false;
            }
            return true;
        case Moment::Friends: case Moment::Class: return true;
        case Moment::FallsOut: return fallsOut(dt);
        case Moment::Cheer:
            if (c.step == 0 && due < 6) {
                Person* p = enter(oneWho([](const Regular& r) { return r.nature.skill > 0.7 && r.nature.air > 0.3; }), c.at.x - 42, false);
                if (!p) return due > 2;  // somebody is in the way just now
                c.due = p->id;
                p->nature.skill = std::max(p->nature.skill, 0.85);
                p->nature.turns = 0;
                p->popWait = 1e3;
                p->offset = p->offsetTo = c.at.y - middle(*p, c.at.x) + (middle(*p, c.at.x) < c.at.y ? -3.5 : 3.5);
                p->swing = p->swingTo = 0;
                p->leg = 1e3;
                p->pace = 10 * ridePace;
                join(*p, *p, c.at.x - 42);
                wake(*p);
                c.step = 1;
            } else if (c.step == 1) {
                Person* p = find(int(c.due));
                if (!p || p->doing != Doing::Ride) return false;
                for (Person* q : who) if (q && q != p) q->eyes = p->sim.s.pos + Vec3{0, 0, 1};
                if (c.at.x - p->sim.s.pos.x < 7 && p->pop <= 0 && !p->sim.s.airborne) { p->pop = 0.24; p->cheers = 1.2; c.step = 2; c.due = 0; for (Person* q : who) if (q && q != p) q->cheers = 3; tell(Event::Cheered, *who[0]); }
            } else if (c.step == 2 && (c.due += dt) > 4) return false;
            return true;
        case Moment::Pizza: {
            Person& kid = *who[0];
            Person* p = who.size() > 1 ? who[1] : nullptr;
            if (!p) return false;
            if (kid.doing == Doing::Ride) kid.cheers = 1;  // arms up, all the way
            if (c.step == 0) { if (ahead < 48) { c.step = 1; c.due = 0; } return true; }
            if (c.step == 1) {  // about as fast as the player for a while, so that it can be heard
                kid.pace = clamp(0.84 * v, 7, 17);
                c.due += dt;
                if (int(c.due / 2.9) != int((c.due - dt) / 2.9) || c.due <= dt) tell(Event::Pizza, *p);
                if (c.due > 8 || ahead < 24) { c.step = 2; c.due = 0; kid.loose = true; kid.wait = 1e3; kid.sim.s.fall = Fall::OverNose; kid.sim.s.lean = 0.4; p->pace = 0; }
                return true;
            }
            c.due += dt;
            if (c.step == 2 && p->doing == Doing::Ride && p->sim.s.pos.x > kid.sim.s.pos.x - 9) p->wantsStop = true;
            if (c.step == 2 && c.due > 1.4) { c.step = 3; tell(Event::IsOkay, kid); if (kid.doing == Doing::Fallen) { settle(kid, true); kid.wait = 1e3; } kid.cheers = 2; }
            return c.due < 9;
        }
        case Moment::Giraffe: case Moment::Earl: {
            Person& p = *who[0];
            for (Person* q : who) if (q && q->sim.s.pos.x < me_.pos.x + 4) {  // past the player with room to spare, wherever they go
                const double off = me_.pos.y - middle(*q, me_.pos.x), side = q->sim.s.pos.y > me_.pos.y ? 1 : -1;
                q->offsetTo = clamp(off + 3.6 * side, 1 - half(q->sim.s.pos.x), half(q->sim.s.pos.x) - 1);
                q->pace = std::max(q->pace, length(me_.vel) + (q == &p ? 15 : 11));
            }
            if (c.kind == Moment::Earl) {
                if (c.step == 0 && ahead > -19) { c.step = 1; c.due = 0; tell(Event::TooFast, p); }
                else if (c.step == 1 && (c.due += dt) > 2.1) { c.step = 2; if (who.size() > 1 && who[1]) tell(Event::Earl, *who[1]); }
                return ahead < 220 && p.doing == Doing::Ride;
            }
            if (c.step == 0 && ahead > -19) { c.step = 1; p.cheers = 2.2; tell(Event::Giraffe, p); }
            return ahead < 220 && p.doing == Doing::Ride;
        }
        case Moment::Bros: {
            if (who.size() < 2 || !who[1]) return false;
            for (Person* q : who) q->eyes = me_.pos + Vec3{0, 0, 1};
            const double to = c.at.x - me_.pos.x;
            const auto both = [&](double s) { for (Person* q : who) q->cheers = s; };
            c.due += dt;
            if (c.step == 0) { if (to / v < 2.6) { c.step = 1; c.due = 0; both(4); tell(Event::Hype, *who[0]); } }
            else if (c.step == 1) {
                if (to < 7 && me_.airborne) { c.step = 2; c.due = 0; both(3); tell(Event::Hype, *who[1]); }
                else if (to < -14) { both(0); if (me_.fall == Fall::None) tell(Event::Meh, *who[1]); return false; }  // went round it
            } else if (c.step == 2) { if (!me_.airborne || me_.fall != Fall::None) { c.step = 3; c.due = 0; } }
            else if (me_.fall != Fall::None) { both(0); for (Person* q : who) q->act = 0; tell(Event::Groan, *who[0]); return false; }
            else if (c.due > 0.7) { both(4); tell(Event::Stuck, *who[random() < 0.5]); return false; }
            return true;
        }
        default: return false;
        }
    }

    // ---- one helps another ----
    Person* helperFor(const Person& down) {
        Person* best = nullptr;
        double least = 46;
        for (auto& q : people_) {
            const double above = down.sim.s.pos.x - q->sim.s.pos.x, off = flat(down.sim.s.pos - q->sim.s.pos);
            if (q.get() == &down || q->scene || q->part || q->doing != Doing::Ride || q->sim.s.airborne || !kind(q->manner) || q->pupil || q->teacher || q->mate || q->inWoods || above < 9 || off > least) continue;
            if (flat(q->sim.s.pos - me_.pos) < 9) continue;
            least = off; best = q.get();
        }
        return best;
    }
    // Somebody went down by themselves. Now and then whoever comes down above them stops for it.
    void mindOthers(Person& p) {
        if (handy_ > 0 || other_.down >= 0 || p.part || p.scene || p.inWoods || p.pupil || p.skis || !eventful()) return;
        const double ahead = p.sim.s.pos.x - me_.pos.x;
        if (ahead < 18 || ahead > 110 || inTheWay(p)) return;
        Person* q = helperFor(p);
        if (!q) return;
        handy_ = random(70, 130);
        p.loose = true;
        p.wait = 1e3;
        other_ = {};
        other_.down = p.id;
        other_.comes = q->id;
    }
    void aidOthers(double dt) {
        Aid& aid = other_;
        if (aid.down < 0) return;
        Person* p = find(aid.down);
        if (aid.up) {  // on the way, or at it
            if (!p || !find(aid.helper)) { endHelp(aid); if (p) leave(*p); aid = {}; return; }
            if (aid.lets > 0.5 || p->doing != Doing::Fallen) { endHelp(aid); aid = {}; }
            return;
        }
        if (aid.helper >= 0 || !p || p->doing != Doing::Fallen || (aid.waits += dt) > 12) { if (p) leave(*p); aid = {}; return; }
        if (length(p->sim.s.vel) > 0.35 || p->sim.s.airborne || p->down < 1 || !p->animator.ragdoll().awake) return;
        Person* q = find(aid.comes);
        if (!q || q->doing != Doing::Ride || q->sim.s.airborne) { leave(*p); aid = {}; return; }
        const double off = flat(q->sim.s.pos - p->sim.s.pos);
        if (off > 34 && q->sim.s.pos.x < p->sim.s.pos.x) return;  // still on the way
        const Vec3 up = course.sample(p->sim.s.pos.x, p->sim.s.pos.y).normal, fall = onPlane({0, 0, -1}, up);
        const Vec3 down = length(fall) > 0.03 ? fall * (1 / length(fall)) : onPlane({1, 0, 0}, up);
        for (const double turn : {0.0, 0.3, -0.3}) {
            const Vec3 toes = down * std::cos(turn) + cross(up, down) * std::sin(turn), at = p->sim.s.pos + toes * (0.2 + between);
            if (!wayFrom(aid, q->sim.s, p->sim.s.pos, at, toes)) continue;
            const double v = length(q->sim.s.vel);
            come(aid, *q, toes, false);
            aid.rush = clamp(v, 4.5, 11);
            aid.brake = 5.5;
            aid.up = &p->animator;
            aid.of = &p->sim.s;
            p->animator.help = {toes, false};
            p->animator.grip.share = 0;
            p->sim.s.rising = p->sim.s.helped = true;
            tell(Event::Lends, *q);
            return;
        }
        leave(*p);
        aid = {};
    }
    // Nobody came after all.
    void leave(Person& p) { if (p.doing == Doing::Fallen) { p.sim.s.helped = p.sim.s.rising = false; p.wait = 0; } }
    // From where somebody rides to a stop at `spot`, round whoever lies at `at`.
    bool wayFrom(Aid& aid, const State& s, const Vec3& at, const Vec3& spot, const Vec3& toes) {
        const Vec3 across = cross(course.sample(spot.x, spot.y).normal, toes), from = s.pos;
        const double far = flat(spot - from), v = std::max(0.5, flat(s.vel));
        const Vec3 out = Vec3{s.vel.x, s.vel.y, 0} * (far / v);
        std::vector<Vec3> best;
        double least = 1e9;
        if (!open(spot.x, spot.y, 0.5)) return false;
        for (const double side : {1.0, -1.0}) for (const double swing : {1.1, 1.8}) {
            const Vec3 in = (across * (0.95 * side) + toes * 0.2) * (swing * far);
            std::vector<Vec3> way;
            bool good = open(spot.x + across.x * side * 2, spot.y + across.y * side * 2, 0.5);
            Vec3 last = from;
            double run = 0;
            for (int i = 0; i <= 120 && good; ++i) {
                const double u = i / 120.0, u2 = u * u, u3 = u2 * u;
                const Vec3 p = from * (2 * u3 - 3 * u2 + 1) + out * (u3 - 2 * u2 + u) + spot * (3 * u2 - 2 * u3) + in * (u3 - u2);
                run += flat(p - last);
                last = p;
                good = course.clear(p.x, p.y, 0.4) && (flat(p - at) > 1.0 || flat(p - spot) < 1.0);
                way.push_back({p.x, p.y, 0});
            }
            if (good && run < least) { least = run; best = std::move(way); aid.leaves = across * side; }
        }
        if (best.empty()) return false;
        evenly(aid, best);
        return aid.route.size() > 2;
    }

    // ---- a camera ----
    void aim(Person& p, const Vec3& at, int shots, double first) { p.eyes = at; p.watches = true; p.shots = shots; p.snap = first; }
    // Those who carry one look out for animals, and stop for them.
    void photograph() {
        const auto& out = course.moments.animals;
        for (auto& each : people_) {
            Person& p = *each;
            if (p.stalks && (p.doing == Doing::Stand || p.doing == Doing::Sit)) {
                const Moments::Animal* a = nearestAnimal(p.sim.s.pos, 60);
                if (!a) { p.stalks = p.watches = false; p.wait = 1; continue; }
                if (!p.watches) {
                    stand(p, p.sim.s.pos.x, p.sim.s.pos.y, a->pos + Vec3{0, 0, 0.5});
                    aim(p, p.eyes, 3, 0.5);
                    tell(Event::Snaps, p);
                }
                p.eyes = a->pos + Vec3{0, 0, 0.5};
                if (p.shots <= 0 && p.aims < 0.1) { p.stalks = p.watches = false; p.wait = p.random(0.5, 2); }
            }
        }
        if (out.empty() || sighted_ > clock_) return;
        for (auto& each : people_) {
            Person& p = *each;
            const double ahead = p.sim.s.pos.x - me_.pos.x;
            if (!hasCamera(p) || p.scene || p.part || p.mate || p.inWoods || p.doing != Doing::Ride || p.sim.s.airborne || p.wantsStop || ahead < 14 || ahead > 95) continue;
            const Moments::Animal* a = nearestAnimal(p.sim.s.pos, 42);
            if (!a || a->pos.x < p.sim.s.pos.x - 2 || inTheWay(p)) continue;
            p.stalks = p.wantsStop = true;
            p.swingTo = 0;
            sighted_ = clock_ + 45;
            ++played[int(Moment::Animal)];
            return;
        }
        // Nobody about who would: then somebody has stopped there already, out of sight until now.
        for (const auto& a : out) {
            const double ahead = a.pos.x - me_.pos.x;
            if (a.moves || ahead < 48 || ahead > 130) continue;
            sighted_ = clock_ + 45;
            if (people_.size() > 40 || random() < 0.4) return;
            Person* p = arrive(a.pos.x - 6, true, oneWho([](const Regular& r) { return kind(r.manner); }));
            if (!p) return;
            p->came = 0;
            const double mid = middle(*p, a.pos.x - 4), side = a.pos.y > mid ? 1 : -1, y = mid + side * std::min(half(a.pos.x - 4) - 1, std::fabs(a.pos.y - mid) - 9);
            if (std::fabs(a.pos.y - y) > 40 || (y - mid) * side < 0 || !open(a.pos.x - 4, y, 1)) { p->wait = 1; return; }
            stand(*p, a.pos.x - 4, y, a.pos + Vec3{0, 0, 0.5});
            aim(*p, p->eyes, 4, 1.2);
            p->stalks = true;
            ++played[int(Moment::Animal)];
            return;
        }
    }
    const Moments::Animal* nearestAnimal(const Vec3& at, double within) const {
        const Moments::Animal* best = nullptr;
        for (const auto& a : course.moments.animals) if (a.kind != Moments::Animal::Bird && flat(a.pos - at) < within) { within = flat(a.pos - at); best = &a; }
        return best;
    }
    double sighted_ = 0;
    static Vec3 boneAt(const Person& p, const State& s, rider::Bone b) {
        const Vec3 q = p.animator.pose[size_t(b)].pos * p.outfit.tall;
        return s.pos + s.heading * q.x + cross(s.up, s.heading) * q.y + s.up * (q.z - p.sink);
    }
    static Vec3 lensAt(const Person& p, const State& s) {
        const Vec3 head = boneAt(p, s, rider::Head) + s.up * 0.07, to = p.eyes - head;
        return head + to * (0.27 / std::max(0.3, length(to)));
    }
    // Both hands before the face, for as long as there are pictures to take.
    void holdCamera(Person& p, const State& s, double dt) {
        const bool up = p.shots > 0 && p.watches && (p.doing == Doing::Stand || p.doing == Doing::Sit);
        p.aims = part(p.aims + (up ? 2.2 : -2.2) * dt);
        if (p.aims <= 0) { if (p.shown) p.animator.grip.share = 0; p.shown = false; return; }
        p.shown = true;
        const Vec3 at = lensAt(p, s), way = p.eyes - at, side = cross(way, s.up) * (0.07 / std::max(0.1, length(cross(way, s.up))));
        p.animator.sunk = p.sink;
        p.animator.grip.at = {at - side, at + side};  // the chest faces that way, so the left hand is on the left
        p.animator.grip.share = smooth(p.aims);
        if (up && p.aims >= 1 && (p.snap -= dt) <= 0) {
            flashes_.push_back({at + way * (0.10 / std::max(0.1, length(way)))});
            p.snap = p.random(0.9, 1.7);
            if (--p.shots == 0) p.wait = std::min(p.wait, p.random(2.5, 4.5));
        }
    }
    void tri(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& n, double tone) {
        const bool turn = dot(cross(b - c, a - c), n) < 0;  // the front of it is where n points
        for (const Vec3* v : {&a, turn ? &c : &b, turn ? &b : &c}) { mesh.indices.push_back(unsigned(mesh.vertices.size())); mesh.vertices.push_back({float(v->x), float(v->y), float(v->z), float(n.x), float(n.y), float(n.z), float(tone)}); }
    }
    void box(const Vec3& at, const Vec3& f, const Vec3& r, const Vec3& u, double tone) {  // half sizes in f, r and u
        const Vec3 half[] = {f, r, u};
        for (int k = 0; k < 3; ++k) for (double side : {1.0, -1.0}) {
            const Vec3 n = half[k] * side, a = half[(k + 1) % 3] * side, b = half[(k + 2) % 3], out = n * (1 / std::max(1e-6, length(n)));
            tri(at + n + a + b, at + n - a + b, at + n - a - b, out, tone);
            tri(at + n + a + b, at + n - a - b, at + n + a - b, out, tone);
        }
    }
    void drawCameras(double dt) {
        for (auto& each : people_) if (each->seen && each->aims > 0.4) {
            const Person& p = *each;
            const Vec3 at = lensAt(p, p.sim.s), to = p.eyes - at, f = to * (1 / std::max(0.1, length(to))), r = cross(f, p.sim.s.up), u = cross(r, f);
            box(at, f * 0.03, r * 0.08, u * 0.05, 0.04);
            box(at + f * 0.05, f * 0.03, r * 0.032, u * 0.032, 0.25);
        }
        // A star of light, larger than life: it is the one thing that says from 60 m away what they are doing there. It is as bright as
        // bare paper, with a dark star behind it, or it would be lost against the snow.
        for (Flash& f : flashes_) {
            f.age += dt;
            const Vec3 to = eye_ - f.at;
            const double away = std::max(1.0, length(to)), t = f.age / 0.36;
            if (t > 1 || away > 220) continue;
            const Vec3 n = to * (1 / away), r0 = cross({0, 0, 1}, n), r = r0 * (1 / std::max(0.05, length(r0))), u = cross(n, r);
            const double big = (1.1 + 0.026 * away) * (t < 0.3 ? 1 : 1 - 0.8 * (t - 0.3) / 0.7);
            for (int layer = 0; layer < 2; ++layer) {
                const double out = big * (layer ? 1 : 1.28);
                const Vec3 mid = f.at + n * (layer ? 0.24 : 0.16);
                constexpr int points = 8;
                const auto tip = [&](int i) { const double a = i * 3.14159265 / points + 0.2, l = out * (i % 2 ? 0.30 : i % 4 ? 0.62 : 1); return mid + r * (l * std::cos(a)) + u * (l * std::sin(a)); };
                for (int i = 0; i < 2 * points; ++i) tri(mid, tip(i), tip(i + 1), n, layer ? 1 : 0.03);
            }
        }
    }

    // ---- out of the chair ----
    Lift::Stranger sitter(int lift, int chair, int seat, double seconds) const {
        return course.lifts()[size_t(lift)].stranger(chair, Lift::seatOf(chair, seat), seconds, [this](double x, double y) { return course.snowTop(x, y); });
    }
    bool chooseChair() {
        const double now = course.moments.liftSeconds, v = std::max(3.0, flat(me_.vel));
        const Vec3 way = Vec3{me_.vel.x, me_.vel.y, 0} * (1 / v);
        int first = 0;
        double best = 1e9;
        for (size_t l = 0; l < course.lifts().size(); ++l) {
            const Lift& lift = course.lifts()[l];
            for (int i = 0; i < lift.chairs; ++i) for (int k = 0; k < Lift::strangers(i); ++k) {
                const Lift::Stranger s = sitter(int(l), i, k, now + 2), w = sitter(int(l), i, k, now + 2.1);
                if (!s.here || s.seated < 1 || !w.here) continue;
                const Vec3 to = s.board - me_.pos;
                const double high = s.board.z - course.hill(s.board.x, s.board.y), off = flat(to), ahead = (to.x * way.x + to.y * way.y) / std::max(1.0, off);
                if (high < 2.5 || high > 11 || off < 25 + 3 * v || off > 70 + 4.2 * v || ahead < 0.9) continue;  // it takes 2 s until they fall, one to come down and one more to the shout, and all of it should be in the picture
                if (!course.clear(s.board.x, s.board.y, 1.3)) continue;
                const double score = std::fabs(off - 30 - 3.5 * v) + 40 * (1 - ahead) + 2 * std::fabs(high - 6);
                if (score < best) { best = score; scene_.lift = int(l); scene_.chair = i; scene_.seat = k; scene_.at = s.board; course.moments.lifted = {first + i, k, 0, false}; }
            }
            first += lift.chairs;
        }
        return best < 1e9;
    }
    bool fallsOut(double dt) {
        Scene& c = scene_;
        Moments::Lifted& lifted = course.moments.lifted;
        c.due += dt;
        if (c.step == 0) {  // rocking about, arms in the air
            lifted.wild = smooth(c.due / 0.8);
            if (c.due < 1.9) return true;
            const double now = course.moments.liftSeconds;
            const Lift::Stranger s = sitter(c.lift, c.chair, c.seat, now), w = sitter(c.lift, c.chair, c.seat, now - 0.1);
            if (!s.here || !w.here) return false;
            auto made = somebody(oneWho([](const Regular& r) { return r.manner == Manner::Stoked || r.manner == Manner::Keen || r.manner == Manner::Drunk || r.manner == Manner::Showy; }));
            Person& p = *made;
            p.sim.reset(s.board, {-s.way.y, s.way.x, 0}, 0);
            State& b = p.sim.s;
            b.up = {0, 0, 1};
            b.vel = (s.board - w.board) * 10 + s.way * 0.9 + Vec3{0, 0, 1.6};
            b.airborne = true;
            b.fall = Fall::OverNose;
            b.lean = 0.5;
            p.before = b.pos;
            p.doing = Doing::Fallen;
            p.loose = p.scene = p.stays = true;
            p.wait = 1e3;
            c.who = {p.id};
            seen_[p.who] = ++turn_;
            people_.push_back(std::move(made));
            lifted.off = true;
            tell(Event::FellOut, *people_.back());
            c.step = 1;
            c.due = 0;
            return true;
        }
        Person& p = *find(c.who[0]);
        if (c.step == 1) {
            if (p.sim.s.airborne && c.due < 4) return true;
            c.step = 2;
            c.due = 0;
            splash_ = p.sim.s.pos;
            p.deep = 0.34;
            course.moments.flumps.push_back({p.sim.s.pos, 1});
        } else if (c.step == 2 && c.due > 1.0) {  // not a moment longer, or it would stop being funny
            c.step = 3;
            tell(Event::IsOkay, p);
            settle(p, true);
            p.wait = 1e3;
            p.cheers = 4;
        } else if (c.step == 3 && c.due > 9) return false;
        return true;
    }
    Vec3 splash_, crown_;
    double crownAge_ = 9;
    // Flecks of snow alone hardly show from 60 m away, so the snow also stands up in a crown of points, as in a comic, for half a second.
    void drawSplash(Snow& snow, double dt) {
        if ((crownAge_ += dt) < 0.75) {
            const double t = std::floor(crownAge_ * 12) / 12 / 0.75, up = std::sin(3.14159265 * std::min(1.0, 0.18 + 0.82 * t)), low = ground(crown_.x, crown_.y) - 0.1;
            constexpr int points = 15;
            for (int i = 0; i < points; ++i) {
                const double a = 6.2832 * (i + 0.6 * grow::chance(i, 3, 91)) / points, size = 0.9 + 0.8 * grow::chance(i, 4, 91), out = (0.35 + 1.5 * t) * size, high = 3.1 * size * up;
                const Vec3 way{std::cos(a), std::sin(a), 0}, aside{-way.y, way.x, 0}, mid = Vec3{crown_.x, crown_.y, low} + way * out;
                const Vec3 tip = mid + way * (0.9 * size * (0.4 + t)) + Vec3{0, 0, high}, l = mid + aside * (0.42 * size), r = mid - aside * (0.42 * size), in = mid - way * 0.3;
                tri(l, r, tip, way, 0.95); tri(l, in, tip, aside, 0.8); tri(in, r, tip, aside * -1, 0.8);
            }
        }
        if (length(splash_) <= 0) return;
        const Vec3 at = crown_ = splash_;
        crownAge_ = 0;
        splash_ = {};
        for (int i = 0; i < 240; ++i) {
            const double a = random(0, 6.2832), out = random(0.3, 3.6), up = random(1.2, 7.5) * (1.15 - out / 5);
            const Vec3 way{std::cos(a), std::sin(a), 0};
            if (i % 3) snow.plume(at + way * random(0.1, 0.9) + Vec3{0, 0, 0.1}, way * out + Vec3{0, 0, up}, random(6e-5, 4e-4));
            else snow.sift(at + way * random(0.1, 1.2) + Vec3{0, 0, random(0.1, 0.9)}, way * (0.6 * out) + Vec3{0, 0, 0.45 * up}, 3e-6);
        }
    }

    // Off to the side first, as one should.
    void pullOver(Person& p) {
        const double room = std::max(0.5, half(p.sim.s.pos.x) - 3), here = p.sim.s.pos.y - middle(p, p.sim.s.pos.x);
        p.offsetTo = (here < 0 ? -1 : 1) * std::max(0.8 * room, std::min(room, std::fabs(here)));  // out of everybody's way, at the side
        p.swingTo = 0;
        p.leg = 1e9;
        p.aside = 10;
    }

    // Friends wait for each other, and a class keeps together.
    void company(Person& p) {
        if (!hasFriends(p.id) || p.wantsStop || p.home) return;
        double last = 0;
        for (auto& q : people_) if (q->leader == p.id) last = std::max(last, p.sim.s.pos.x - q->sim.s.pos.x);
        if (last > (p.teacher ? 20 : 34)) { pullOver(p); p.offsetTo = p.offset; p.waited = true; }
    }
    bool hasFriends(int id) const { for (auto& q : people_) if (q->leader == id) return true; return false; }
    double keepUp(const Person& p) const {
        const Person* t = person(p.leader);
        if (!t) return 5;
        if (p.mate) return clamp(speedOf(*t) + 0.4 * (t->sim.s.pos.x - p.sim.s.pos.x - p.behind), t->doing == Doing::Ride ? 2.5 : 0.8, std::max(8.0, 1.5 * speedOf(*t)));
        int place = 1;
        for (auto& q : people_) place += q->leader == p.leader && q->id < p.id;
        const double gap = t->sim.s.pos.x - p.sim.s.pos.x - 4.0 * place;
        return clamp(4.6 + 0.35 * gap, t->doing == Doing::Ride ? 2.5 : 0.8, 7);
    }
    void giveRoom(Person& p, const State& o) {
        const Vec3 to = o.pos - p.sim.s.pos;
        if (dot(to, p.sim.s.vel) > 0 && flat(to) < 14) p.woods.boldness = std::min(p.woods.boldness, 0.25 + 0.04 * flat(to));
    }

    // A crouch, then a push off the snow with both feet. The physics takes it from there.
    void jump(Person& p, double dt) {
        State& s = p.sim.s;
        const double v = length(s.vel);
        if (p.pop > 0) {
            if ((p.pop -= dt) > 0) return;
            if (s.airborne || s.strain > 0.6) return;
            const double strong = mix(1.7, 3.1, p.nature.skill) * p.random(0.75, 1.1);
            s.vel = s.vel + s.up * (strong * ridePace);
            s.airborne = true;
            s.airTime = s.load = s.pile = 0;
            s.leanRate *= 0.3;
            p.flying = true;
            tell(Event::Jumped, p);
            return;
        }
        if (p.nature.air < 0.3 || p.inWoods || (p.popWait -= dt) > 0) return;
        if (v < 4.5 || s.airborne || s.strain > 0.3 || s.skid > 0.1 || std::fabs(s.edge) > 0.16 || std::fabs(s.lean) > 0.18 || p.wantsStop) return;
        p.pop = 0.24;
        p.popWait = p.random(3, 14) * (1.5 - p.nature.air) * mix(1.6, 0.8, p.energy);
    }

    // Seen from afar the board only needs a wisp of snow behind it.
    void spray(Person& p, Snow& snow, double dt) {
        const State& s = p.sim.s;
        const double v = length(s.vel), work = s.airborne || flat(s.pos - me_.pos) > 75 ? 0 : std::max(s.skid * smooth(v / 5), std::fabs(s.sideForce) * smooth((v - 4) / 5));
        if ((p.plume += work * 32 * dt) < 1) return;
        p.plume = 0;
        const Vec3 right = cross(s.up, s.heading);
        const double out = s.sideForce > 0 ? -1 : 1;
        snow.plume(s.pos + s.heading * p.random(-0.6, 0.3) + right * (out * 0.15) + s.up * 0.05, right * (out * p.random(0.6, 2.4)) + s.up * p.random(0.6, 1.9) + s.vel * p.random(0.2, 0.6), p.random(4e-5, 1.4e-4));
    }

    // ---------- down, sitting, standing ----------
    void lie(Person& p, Snow&, double dt) {
        State& s = p.sim.s;
        p.down += dt;
        const Ground g = course.under(s.pos);
        p.hands = {};
        p.sim.step({}, g, dt);
        trails.note(p.id, s, p.sim.tune, g, false);
        if (!s.airborne) p.sink += (std::max(p.deep, Snow::lying(g.surface)) - p.sink) * dt / 0.25;  // soft snow takes a body in
        if (s.fall == Fall::None) {  // pulled up by somebody
            settle(p, false);
            p.loose = false;
            p.animator.sunk = 0;
            p.wait = p.random(1.6, 3);
            p.waveTime = 1.8;
            tell(Event::GotUp, p);
            tell(Event::Thanks, p);
            return;
        }
        if (s.rising) return;
        if (p.part) { p.animator.glances = p.part->gazes; p.animator.glance = p.part->eyes; if (p.part->lies) return; }
        if (length(s.vel) > 0.3 && p.down < 9) return;
        if ((p.wait -= dt) > 0 || p.down < 2.2) return;
        // Up to sit or kneel first. The careful and the tired stay there for a while.
        settle(p, true);
        const double middling = std::fabs(p.sim.s.pos.y - middle(p, p.sim.s.pos.x)) < 0.6 * half(p.sim.s.pos.x) ? mix(0.25, 0.1, thick_) : 1;  // not for long in the middle of the run
        p.wait = 0.8 + middling * 9 * p.random() * part(1.1 - p.energy) * mix(1.3, 0.3, p.nature.nerve) + (p.heart < 0.3 ? 5 : 0);
        if (p.part) p.wait = 0.2;
        tell(Event::SatDown, p);
    }
    // Holds the ride still where it is.
    void settle(Person& p, bool sits) {
        State s;
        s.pos = p.sim.s.pos;
        const Ground g = course.sample(s.pos.x, s.pos.y);
        if (!course.mountain || !course.mountain->trunkAt(s.pos.x, s.pos.y)) s.pos = g.point;
        s.up = g.normal;
        s.heading = onPlane(p.sim.s.heading, g.normal);
        s.heading = s.heading * (1 / std::max(1e-6, length(s.heading)));
        s.travel = p.sim.s.travel;
        s.load = 9.81;
        p.sim.s = s;
        p.before = s.pos;
        p.doing = sits ? Doing::Sit : Doing::Stand;
        p.animator.resting = sits;
        p.hands = {};
        p.wake = {};
        p.wantsStop = p.flying = false;
        p.aside = 0;
        p.pop = 0;
    }
    void stay(Person& p, double dt) {
        p.wait -= dt;
        p.deep *= std::exp(-dt / 6);
        p.sink = p.deep + (p.sink - p.deep) * std::exp(-dt / 0.4);  // up out of the hole
        p.energy = part(p.energy + 0.02 * dt);
        p.heart = part(p.heart + 0.02 * dt);
        if (p.part && p.part->turned && p.doing == Doing::Stand) {  // on their board, a little at a time
            State& s = p.sim.s;
            const Vec3 want = onPlane({0.15, p.part->turned * (p.animator.goofy ? -1.0 : 1.0), 0}, s.up);
            const double off = std::atan2(dot(cross(s.heading, want), s.up), dot(s.heading, want)), turn = clamp(off, -2.6 * dt, 2.6 * dt);
            s.heading = s.heading * std::cos(turn) + cross(s.up, s.heading) * std::sin(turn);
        }
        if (p.home || (p.part && (p.part->waits || p.part->halt))) return;
        if (p.waited) {  // until everybody is here
            bool all = true;
            for (auto& q : people_) if (q->leader == p.id && (p.sim.s.pos.x - q->sim.s.pos.x > (p.teacher ? 14 : 9) || q->doing == Doing::Fallen || (q->doing == Doing::Sit && !p.teacher))) all = false;
            if (all && p.wait > 2.5) { p.wait = p.random(1, 2.5); tell(Event::FriendArrived, p); }
        }
        if (p.pupil || p.mate) if (const Person* t = find(p.leader); t && t->doing != Doing::Ride && t->sim.s.pos.x - p.sim.s.pos.x < 18 && p.wait < 0.5) p.wait = 0.5 + p.random();
        if (p.wait > 0) return;
        // Nobody sets off in front of somebody coming down.
        if (!p.part || !p.part->eager) for (const State* o : {&me_}) if (o->pos.x < p.sim.s.pos.x && p.sim.s.pos.x - o->pos.x < 3 * std::max(2.0, o->vel.x) && std::fabs(o->pos.y - p.sim.s.pos.y) < 5 && length(o->vel) > 2 && p.nature.nerve < 0.8) return;
        p.waited = false;
        p.animator.resting = false;
        tell(Event::SetOff, p);
        if (p.doing == Doing::Sit) { p.doing = Doing::Rise; p.wait = rider::Animator::riseSeconds - 0.6; }
        else { p.doing = Doing::Turn; p.wait = 0; }
    }
    // Shuffles the board round to point down the hill, then lets it go.
    void setOff(Person& p, double dt) {
        State& s = p.sim.s;
        const Ground g = course.sample(s.pos.x, s.pos.y);
        const double x = s.pos.x + 6, y = p.inWoods ? middle(p, x) : lane(p, x);
        const Vec3 want = onPlane({6, y - s.pos.y, 0}, g.normal);
        const double to = std::atan2(want.y, want.x), at = std::atan2(s.heading.y * s.travel, s.heading.x * s.travel), off = std::remainder(to - at, 6.2832);
        const double turn = clamp(off, -2.2 * dt, 2.2 * dt);
        s.heading = s.heading * std::cos(turn) + cross(s.up, s.heading) * std::sin(turn);
        p.wait += dt;
        if (std::fabs(off) > 0.35 && p.wait < 3) return;
        const Vec3 pos = s.pos, heading = s.heading;
        const int travel = s.travel;
        p.sim.reset(pos, heading, (p.part ? 5 : 0.9) * travel);  // with a push, for somebody who has a place to be
        p.sim.s.up = g.normal;
        p.doing = Doing::Ride;
        p.leg = p.since = p.down = 0;
        plan(p);
        // From here, not from where the line was.
        if (!p.pupil) p.offset = clamp(s.pos.y - middle(p, s.pos.x), -half(s.pos.x), half(s.pos.x));
        p.swing = 0;
        p.since = 0.01;
        steerWith(p);
    }

    // Two boards, or two bodies, in the same place.
    void touch() {
        for (size_t i = 0; i < people_.size(); ++i) {
            Person& a = *people_[i];
            if (a.doing == Doing::Help || a.whisks) continue;  // on their way to hold the player's hands
            if (!a.gliding) for (size_t j = 0; j < people_.size(); ++j) {
                Person& b = *people_[j];
                if (j == i || b.doing == Doing::Help || b.whisks || a.skis || b.skis || a.watches || b.watches || (a.mate && b.mate) || (j < i && !b.gliding)) continue;  // each pair once, and none that both glide
                const Vec3 to = b.sim.s.pos - a.sim.s.pos;
                const bool rub = a.part && b.part && a.part->hands && b.part->hands;  // elbows are part of a race
                const double room = rub ? tune.elbows : tune.bump;
                if (std::fabs(to.x) > room || std::fabs(to.y) > room || length(to) > room) continue;
                if (rub) part_(b, to);
                if (!rub && length(a.sim.s.vel - b.sim.s.vel) > tune.hard) { knock(a, b.sim.s); knock(b, a.sim.s); } else part_(a, to * -1);
            }
            const Vec3 to = a.sim.s.pos - me_.pos;
            if (a.part && a.part->hands && (a.home || me_.pos.x > course.length)) continue;  // the race is over, and nobody should fall over who won it
            if (a.part && a.part->hands && a.doing == Doing::Ride && me_.fall == Fall::None && length(to) < tune.elbows) {
                // They go round the player, never through: aside sooner than ahead or behind, and no faster into them than they can give way.
                const Vec3 way = flat(me_.vel) > 1 ? Vec3{me_.vel.x, me_.vel.y, 0} * (1 / flat(me_.vel)) : Vec3{1, 0, 0}, right{-way.y, way.x, 0};
                const double along = dot(to, way), off = dot(to, right), side = off < 0 ? -1 : 1;
                Vec3 out = way * (0.4 * along) + right * (side * std::max(0.3, std::fabs(off)));
                out = out * (1 / flat(out));
                part_(a, out);
                part_(a, out);
                const double into = dot(me_.vel - a.sim.s.vel, to) / std::max(0.05, length(to));
                if (into > 0) a.sim.s.vel = a.sim.s.vel + onPlane(out, a.sim.s.up) * (0.02 * into);
            }
            if (std::fabs(to.x) > 1 || std::fabs(to.y) > 1 || length(to) > tune.bump) continue;
            const double fast = length(a.sim.s.vel - me_.vel);
            // How squarely they meet. A glancing blow is only a brush.
            const double square = std::max(0.0, dot(me_.vel - a.sim.s.vel, to)) / std::max(0.05, length(to));
            // Whoever comes from above is to blame. Somebody running into the player from behind goes down alone.
            const bool mine = me_.fall == Fall::None && length(me_.vel) > 3 && dot(to, me_.vel) > 0 && dot(me_.vel - a.sim.s.vel, me_.vel) > 0;
            if (a.part && a.part->hands && a.doing == Doing::Ride && me_.fall == Fall::None && square < tune.rough) {  // shoulder to shoulder in a race: both wobble and ride on
                part_(a, to);
                if (fast > 1 && raced_ - a.part->rubbed > 0.6) { a.part->rubbed = raced_; tell(Event::Bumped, a); nudge += (dot(to, cross(me_.up, me_.heading)) > 0 ? -1 : 1) * std::min(tune.shove, 0.06 * fast); }
                continue;
            }
            if (fast > tune.hard) {
                const bool easy = hardness() < 0.5;
                if (a.doing != Doing::Fallen) { knock(a, me_); tell(Event::Bumped, a); if (mine && !spares && square > (easy ? tune.firmEasy : tune.firm)) struck = true;
                    else if (me_.fall == Fall::None) nudge += (dot(to, cross(me_.up, me_.heading)) > 0 ? -1 : 1) * std::min(mine ? tune.wobble : tune.shove, 0.08 * fast); }
            } else part_(a, to);
        }
    }
    void knock(Person& p, const State& by) {
        if (p.doing == Doing::Fallen) return;
        State& s = p.sim.s;
        if (p.doing != Doing::Ride) { p.animator.resting = false; s.vel = by.vel * 0.35; }
        s.vel = s.vel * 0.6 + by.vel * 0.25;
        s.fall = Fall::Collided;
        s.lean = p.random() < 0.5 ? 0.4 : -0.4;
        p.doing = Doing::Fallen;
        p.down = 0;
        p.wait = p.random(1, 3);
        p.heart = part(p.heart - 0.4);
        tell(Event::Fell, p);
    }
    void part_(Person& p, const Vec3& away) {
        if (p.doing != Doing::Ride) return;
        const double l = std::max(0.05, flat(away));
        p.sim.s.pos = p.sim.s.pos + onPlane(Vec3{away.x / l, away.y / l, 0}, p.sim.s.up) * 0.01;
    }

    // ---------- coming and going ----------
    // Somewhere on land that has folded over the player and hangs above the way ahead, or -1. People up there are worth seeing.
    double overhead() {
        if (course.fold.empty()) return -1;
        for (int i = 0; i < 25; ++i) {
            const double x = me_.pos.x + random(-1150, 1000);
            if (x < 5 || x > bottom() - 60) continue;
            if (hangs({x, 0, course.hill(x, 0)}, 150)) return x;
        }
        return -1;
    }
    bool hangs(const Vec3& spot, double from) const {
        const Vec3 seen = course.fold.seen(spot), at = seen - me_.pos;
        return at.x > from && at.x < 420 && at.z > 12 - 0.2 * at.x && at.z < 90 && course.fold.seen(spot + Vec3{0, 0, 1}).z < seen.z - 0.8;
    }
    // Riding toward each other they pass quickly, so new ones keep coming, on top of those who are on the run anyway.
    void crowdAbove() {
        above_ = 0;
        if (course.fold.empty()) return;
        for (auto& p : people_) above_ += hangs(p->sim.s.pos, 0);
        if (above_ >= 24) return;
        if (const double x = overhead(); x >= 0 && arrive(x, false)) ++above_;
    }
    void populate(double dt) {
        if ((fill_ -= dt) > 0) return;
        const int count = wanted();
        thick_ = thick(count);
        fill_ = course.fold.empty() ? mix(0.4, 0.12, thick_) : 0.2;
        crowdAbove();
        const double farthest = mix(tune.ahead, 230, thick_), back = mix(tune.behind, 55, thick_);
        for (size_t i = 0; i < people_.size();) {
            const Person& p = *people_[i];
            const double ahead = p.sim.s.pos.x - me_.pos.x, away = flat(p.sim.s.pos - me_.pos), v = length(p.sim.s.vel);
            const bool left = ahead < -back && (v < pace_ + 0.5 || ahead < -2 * std::min(back, 600.0));
            if (p.part || p.scene || p.doing == Doing::Help || p.id == other_.down) { ++i; continue; }
            if (p.gone || away > std::max(farthest, course.fold.empty() ? 0 : tune.behind) + 40 || left || (p.home && p.wait < 0 && away > 45)) drop(i); else ++i;
        }
        int want = count + above_;
        for (auto& p : people_) want += p->part != nullptr || (p->scene && scene_.kind != Moment::Class);
        if (int(people_.size()) >= want) {
            if (int(people_.size()) > want + 2) for (size_t i = 0; i < people_.size(); ++i) if (!people_[i]->part && !people_[i]->scene && flat(people_[i]->sim.s.pos - me_.pos) > 120 && (above_ == 0 || !hangs(people_[i]->sim.s.pos, 0))) { drop(i); break; }
            return;
        }
        // Slower ones turn up ahead, to be caught up with. Faster ones come past from behind.
        const bool behind = me_.pos.x > 60 && random() < 0.35;
        Person* p = arrive(behind ? me_.pos.x - random(48, 66) : me_.pos.x + random(mix(tune.far, 95, thick_), mix(tune.farther, 200, thick_)), false, behind);
        if (!p) return;
        p->came = 0;
        if (me_.pos.x + mix(tune.far, 95, thick_) > bottom() - 40 && !behind) { drop(people_.size() - 1); return; }
        if (behind) {
            if (!barges(*p)) p->nature.skill = std::max(p->nature.skill, 0.6), p->nature.nerve = std::max(p->nature.nerve, 0.55);
            p->sim.s.vel = p->sim.s.heading * std::min(13.0 * ridePace, std::max(speedOf(*p) * ridePace, pace_ + 2));
            plan(*p);
            steerWith(*p);
        } else if (random() < 0.3 && people_.size() > 1) {
            Person* friend_ = arrive(p->sim.s.pos.x - 6, false);  // people come in pairs
            if (friend_) { friend_->came = 0; friend_->leader = people_[people_.size() - 2]->id; friend_->nature.rest = 0.1; }
        }
    }

    // ---------- the body ----------
    // Everything about the pose that is theirs and not the physics'.
    void hold(Person& p, double dt) {
        using rider::Figure;
        const State& s = p.sim.s;
        const Nature& n = p.nature;
        Figure f = rider::Animator::nothing();
        const double v = length(s.vel), tired = part(0.6 - p.energy) * 1.6, new_ = part(0.55 - n.skill) * 1.8, still = p.doing == Doing::Stand || p.doing == Doing::Sit ? 1 : 0;
        const double tuck = p.doing == Doing::Ride && !s.airborne && p.manner != Manner::Panicked && p.manner != Manner::Drunk ? smooth((v - 7.5) / 3) * smooth((0.35 - n.turns) / 0.2) * smooth((n.nerve - 0.35) / 0.3) : 0;
        const double cool = part(n.skill - 0.7) * 3 * (1 - tuck);
        f.hips.z += -0.15 * tuck + 0.03 * new_ - 0.03 * tired * (1 - still);
        f.hipsForward += 0.30 * tuck - 0.06 * new_;
        f.chestForward += 0.50 * tuck + 0.26 * tired + 0.06 * new_;
        f.headForward += -0.45 * tuck + 0.18 * tired + 0.16 * new_;
        for (double side : {1.0, -1.0}) {
            Vec3& h = side > 0 ? f.left : f.right;
            h = h + Vec3{side * -0.16, 0.22, 0.02} * tuck + Vec3{side * 0.14, 0.02, 0.24} * (new_ * (1 - still)) + Vec3{side * -0.05, -0.05, -0.10} * cool + Vec3{0, 0.02, -0.08} * tired;
            h.z += 0.05 * new_ * std::sin(clock_ * 3.1 + p.id + side) * (1 - still);
        }
        if (p.fright > 0) { const double k = part(p.fright); f.left = f.left + Vec3{0.12, 0, 0.3} * k; f.right = f.right + Vec3{-0.12, 0, 0.3} * k; }
        if (!p.part && !p.pupil && !p.teacher && !p.skis && p.aims <= 0 && p.cheers <= 0 && p.doing != Doing::Fallen && p.doing != Doing::Rise) temper(p, f, still > 0);
        if (p.cheers > 0) {  // both arms in the air
            const double k = smooth(p.cheers / 0.3), t = clock_ * 12 + p.id;
            f.left = f.left + Vec3{0.12 + 0.05 * std::sin(t), 0.05, 0.95 + 0.07 * std::sin(0.8 * t)} * k;
            f.right = f.right + Vec3{-0.12 + 0.05 * std::sin(t), 0.05, 0.95 - 0.07 * std::sin(0.8 * t)} * k;
        }
        if (p.pop > 0) { const double k = smooth((0.24 - p.pop) / 0.2); f.hips.z -= 0.17 * k; f.hipsForward += 0.3 * k; f.chestForward += 0.25 * k; }
        if (still > 0) {
            p.breath += dt * mix(4.2, 1.7, p.energy);
            f.chestForward += mix(0.09, 0.03, p.energy) * std::sin(p.breath);
            // Looks at the player if near, up the hill for a friend, or about.
            const double face = p.animator.goofy ? -1 : 1;
            const Vec3 right = cross(s.up, s.heading);
            const auto toward = [&](const Vec3& at) { const Vec3 d = at - s.pos; return std::atan2(dot(d, s.heading) * face, dot(d, right) * face); };  // 0 is over the toes, positive to the left foot
            double want = 0.9 * std::sin(std::floor(clock_ / 3.3 + p.id * 0.37) * 2.3);
            if (p.part && p.part->gazes) want = toward(p.part->eyes);
            else if (p.watches) want = toward(p.eyes);
            else if (p.waited) { for (auto& q : people_) if (q->leader == p.id) want = toward(q->sim.s.pos); }
            else if (flat(me_.pos - s.pos) < tune.curious * 1.6) want = toward(me_.pos);
            want = clamp(want, -1.35, 1.35);
            p.look += (want - p.look) * (1 - std::exp(-dt / 0.25));
            const double base = p.doing == Doing::Stand ? 1.3 * s.travel * face : 0.5;  // where the pose already looks
            f.headTurn += (p.look - base) * 0.75;
            f.chestTurn += (p.look - base) * 0.15;
            if (p.waveTime > 0) {
                const double k = smooth(p.waveTime / 0.25) * smooth((1.8 - p.waveTime) / 0.3);
                f.right = f.right + Vec3{-0.05 + 0.16 * std::sin(clock_ * 11), 0.10, p.doing == Doing::Sit ? 1.05 : 0.85} * k;
            }
        } else p.look *= std::exp(-dt / 0.3);
        // Nothing about a person changes in one frame.
        const double share = 1 - std::exp(-dt / 0.14);
        for (int i = 0; i < rider::figureSize; ++i) {
            double& at = rider::numbers(p.animator.manner)[i];
            at += (rider::numbers(f)[i] - at) * share;
        }
    }

    // What somebody is like, so that it shows from 30 m away: larger than life, like the way they talk.
    void temper(const Person& p, rider::Figure& f, bool still) const {
        const double t = clock_ + 1.7 * p.id, act = smooth(p.act / 0.3) * smooth((2.4 - p.act) / 0.25), fast = smooth((length(p.sim.s.vel) - 2) / 4);
        const auto arms = [&](const Vec3& by, double k) { f.left = f.left + by * k; f.right = f.right + Vec3{-by.x, by.y, by.z} * k; };
        switch (p.manner) {
        case Manner::Panicked:  // both arms going round, sat back, away from where it is all heading
            if (still) { arms({0, 0.05, 0.12 + 0.03 * std::sin(9 * t)}, 1); break; }
            arms({0.16, 0.05, 0.95}, 0.4 + 0.6 * fast);
            f.hips.z += 0.10 * fast;
            f.left = f.left + Vec3{0.10 * std::sin(12 * t), 0.24 * std::cos(12 * t), 0.24 * std::sin(12 * t)} * (0.4 + 0.6 * fast);
            f.right = f.right + Vec3{-0.10 * std::sin(12.9 * t), 0.24 * std::cos(12.9 * t), 0.24 * std::sin(12.9 * t + 2)} * (0.4 + 0.6 * fast);
            f.hips.y -= 0.10 * fast; f.chestForward -= 0.40 * fast; f.headForward -= 0.10;
            break;
        case Manner::Angry:  // chin out, elbows out, and a fist for whoever is near
            f.chestForward += 0.18; f.headForward -= 0.15;
            arms({0.10, 0.08, 0.10}, 1);
            f.right = f.right + Vec3{0.05, 0.20, 0.62 + 0.14 * std::sin(17 * t)} * act;
            f.headTurn += 0.25 * std::sin(17 * t) * act;
            break;
        case Manner::Frustrated: {  // hangs their head, and beats the snow when sat in it
            f.chestForward += 0.48; f.headForward += 0.35;
            arms({-0.16, 0.10, -0.22}, 1);
            const double beat = std::fmod(t, 6.0) < 2.2 ? std::fabs(std::sin(7 * t)) : 0;
            if (still) arms({0.05, 0.10, 0.45 * beat}, 1);
            f.headTurn += still ? 0.35 * std::sin(2.6 * t) : 0;
            break;
        }
        case Manner::Stoked: {  // arms up, whenever there is somebody to see it
            const double up = p.flying ? 1 : act;
            arms({0.10, 0.05, 0.85 + 0.08 * std::sin(13 * t)}, up);
            f.headForward -= 0.18 * up;
            f.hips.z += 0.03 * std::sin(6.5 * t) * up;
            break;
        }
        case Manner::Impatient:  // low and pointed, or tapping their foot
            if (still) { f.hips.z += 0.02 * std::fabs(std::sin(8 * t)); f.headTurn += 0.4 * std::sin(1.9 * t); arms({-0.22, 0.10, 0.12}, 1); }
            else { f.chestForward += 0.22; f.hips.z -= 0.06; f.headForward -= 0.2; f.left = f.left + Vec3{0.05, 0.25, 0.35} * act; }
            break;
        case Manner::Hungry:  // a hand on the belly
            f.right = f.right + Vec3{0.44, 0.06, 0.06}; f.left = f.left + Vec3{-0.34, 0.08, 0.02}; f.chestForward += 0.30; f.headForward += 0.10;
            break;
        case Manner::Drunk:  // all of them sways, a beat behind the board
            f.chestSide += 0.30 * std::sin(1.7 * t) + 0.10 * std::sin(2.9 * t);
            f.chestForward += 0.12 + 0.16 * std::sin(1.3 * t + 1);
            f.hipsSide -= 0.14 * std::sin(1.7 * t);
            f.headSide += 0.28 * std::sin(1.7 * t - 0.9); f.headForward += 0.12;
            f.left = f.left + Vec3{0.14, 0, 0.22 + 0.18 * std::sin(1.9 * t)}; f.right = f.right + Vec3{-0.14, 0, 0.22 - 0.18 * std::sin(1.9 * t)};
            break;
        case Manner::Nice:  // a wave for everybody
            f.right = f.right + Vec3{-0.05 + 0.15 * std::sin(10 * t), 0.08, 0.85} * (still && p.waveTime > 0 ? 0 : act);
            break;
        default: break;
        }
    }

    // ---------- drawing ----------
    double ground(double x, double y) const { return course.hill(x, y); }
    // Further off, a figure is only made again with its next pose, and moved along until then.
    void again(Person& p, const State& s, double away, const Snow& snow) {
        const Vec3 hand = p.animator.pose[rider::Head].pos;
        if (lens < 1) { paint(p.animator, p.outfit, p.sink, s, away, snow); p.drawn.clear(); return; }
        const bool posed = hand.x != p.drawnHand.x || hand.y != p.drawnHand.y || hand.z != p.drawnHand.z || (p.animator.panel.on && p.drawnPose != p.animator.drawings());
        const size_t from = mesh.vertices.size(), under = cast.vertices.size();
        if (p.drawn.empty() || (posed && (away < 65 || p.drawnAge > 0.15))) {
            paint(p.animator, p.outfit, p.sink, s, away, snow);
            p.drawn.assign(mesh.vertices.begin() + long(from), mesh.vertices.end());
            p.drawnCast.assign(cast.vertices.begin() + long(under), cast.vertices.end());
            p.drawnAt = s.pos;
            p.drawnHand = hand;
            p.drawnPose = p.animator.drawings();
            p.drawnAge = 0;
            return;
        }
        const Vec3 by = s.pos - p.drawnAt;
        moved(mesh, p.drawn, by);
        moved(cast, p.drawnCast, by);
    }
    static void moved(Shape& to, const std::vector<Shape::Vertex>& kept, const Vec3& by) {
        const float x = float(by.x), y = float(by.y), z = float(by.z);
        const size_t from = to.vertices.size();
        to.vertices.insert(to.vertices.end(), kept.begin(), kept.end());
        to.indices.resize(to.vertices.size());
        for (size_t i = from; i < to.vertices.size(); ++i) {
            Shape::Vertex& v = to.vertices[i];
            v.x += x, v.y += y, v.z += z;
            to.indices[i] = unsigned(i);
        }
    }
    void paint(const rider::Animator& body, const rider::Outfit& outfit, double sink, const State& s, double away, const Snow& snow, double there = 1) {
        const int detail = rider::detailAt(away * lens);
        const size_t from = mesh.vertices.size();
        rider::drawRider(mesh, body, s, outfit, detail, sink - 0.025);
        const double lit = shade_ ? shade_->at(s.pos.x, s.pos.y) : 1, light = day_.onRider(lit);
        const double fade = smooth((away * lens - tune.farther + 30) / (tune.ahead - tune.farther - 20));  // into the pale distance
        const Vec3 sun = day_.toSun();
        for (size_t i = from; i < mesh.vertices.size(); ++i) {
            const Shape::Vertex& v = mesh.vertices[i];
            float& tone = mesh.vertices[i].tone;
            // A low sun gives what faces it far more light than level snow gets. Pale cloth and skin would be bare white
            // there, without folds or a face, so nobody gets much more than the snow does.
            const double by = day_.sky() + day_.facing() * lit * std::max(0.0, v.nx * sun.x + v.ny * sun.y + v.nz * sun.z), over = by - 1;
            if (over > 0 && !scarf::dyed(tone)) tone = float(tone * (1 + 0.1 * over / (over + 0.1)) / by);
            tone = scarf::dyed(tone) ? scarf::lit(tone, light) : float(mix(double(tone) * light, 0.7, fade));  // a scarf is there to be found by
        }
        rider::thin(mesh, from, there);  // the shadow stays
        if (away < tune.live) stand(body, outfit, sink, s, away < 14 ? 1 : 0);
        else if (away < 95) shadow(body, outfit, sink, s, snow, lit, 0, detail == 0 ? from : size_t(-1));
    }
    // A plain body in the same pose, only to cast a shadow. It stands a little down the sun's rays from the
    // one that is seen: the shadow falls in the same place, and none of it lands on the figure's own lit side.
    void stand(const rider::Animator& body, const rider::Outfit& outfit, double sink, const State& s, int detail) {
        if (day_.sun < 0.13) return;
        const size_t from = cast.vertices.size();
        rider::drawRider(cast, body, s, outfit, detail, sink - 0.025);
        const Vec3 sun = day_.toSun(), n = s.up;
        const double z = ground(s.pos.x, s.pos.y), facing = std::max(0.05, dot(n, sun));
        for (size_t i = from; i < cast.vertices.size(); ++i) {
            Shape::Vertex& v = cast.vertices[i];
            const double high = (v.x - s.pos.x) * n.x + (v.y - s.pos.y) * n.y + (v.z - z) * n.z;
            const double back = clamp(0.5 * high / facing, 0, 0.14);  // never into the snow
            v.x -= float(sun.x * back), v.y -= float(sun.y * back), v.z -= float(sun.z * back);
        }
    }
    // For those further off: down the sun's rays onto the snow, from a simpler figure than the one that is seen, or from that
    // one, which starts at `from`, when it is as simple.
    void shadow(const rider::Animator& body, const rider::Outfit& outfit, double sink, const State& s, const Snow& snow, double lit, int detail, size_t from) {
        if (day_.sun < 0.13 || lit < 0.4) return;
        const Vec3 sun = day_.toSun(), up = s.up, normal{up.x / up.z, up.y / up.z, 1};
        const double facing = dot(normal, sun), direct = facing / length(normal) / sun.z;
        if (facing < 0.05) return;
        flat_.vertices.clear();
        flat_.indices.clear();
        if (from < mesh.vertices.size()) flat_.vertices.assign(mesh.vertices.begin() + long(from), mesh.vertices.end());
        else rider::drawRider(flat_, body, s, outfit, detail, sink - 0.025);
        const double z = ground(s.pos.x, s.pos.y);
        const Vec3 on{s.pos.x, s.pos.y, z + snow.heightAt(s.pos.x, s.pos.y) + 0.02 + 0.0015 * flat(s.pos - me_.pos)};
        const float tone = float(0.8 * (1 - 0.97 * day_.sun) / (1 - day_.sun + day_.sun * direct));
        const Vec3 n = normal * (1 / length(normal));
        const size_t first = mesh.vertices.size();
        mesh.vertices.resize(first + flat_.vertices.size());
        mesh.indices.resize(first + flat_.vertices.size());
        size_t at = first;
        for (size_t i = 0; i + 2 < flat_.vertices.size(); i += 3) {
            Vec3 q[3];
            for (size_t k = 0; k < 3; ++k) {
                const Shape::Vertex& v = flat_.vertices[i + k];
                const Vec3 a{double(v.x), double(v.y), double(v.z)};
                q[k] = a - sun * (std::max(-0.1, dot(a - on, normal)) / facing);
            }
            if (cross(q[1] - q[2], q[0] - q[2]).z < 0) std::swap(q[1], q[2]);
            for (const Vec3& v : q) {
                mesh.indices[at] = unsigned(at);
                mesh.vertices[at++] = {float(v.x), float(v.y), float(v.z), float(n.x), float(n.y), float(n.z), tone};
            }
        }
        mesh.vertices.resize(at);
        mesh.indices.resize(at);
    }
};

}  // namespace board
