// Missions: runs a missions/Mission.h, whatever it asks for, and says how it is going. Standard C++17, no engine dependency.
//
// It never touches the player's ride. The other people in it are Riders with a Part, so they carve, fall and get up by the
// same physics, and all it changes about them is how fast they mean to go.
//
// How a host runs one:
//     missions.choose(i);                          or play(mission) for one that is not in the list
//     put the rider at missions.start();           then riders.reset(state, !missions.crowd()) and missions.begin(...)
//     missions.update(state, riders, course, dt);  after every step of the ride and of the riders
//     missions.view();                             what to show
// To try again, put the rider at the start and call begin again.
#pragma once
#include "AtCabin.h"
#include "Search.h"
#include "Blasts.h"
#include "Following.h"
#include "Lessons.h"
#include "LiftRide.h"
#include "Riders.h"
#include "Scenes.h"
#include "Stillness.h"
#include "Gone.h"
#include "Pilot.h"
#include "School.h"
#include "missions/List.h"

namespace board {

enum class Setback { None, Late, Fell, Lost, GotAway, Beaten, RodePast, Caught, Gap, Dropped, OffTrack };

struct MissionView {
    bool active = false, passed = false, failed = false;
    bool run = false;      // no mission, but a run whose gaps end it (Missions::watch). Only what is about being gone counts then
    const Mission* mission = nullptr;
    std::string status;    // the numbers that matter now, in one short line
    std::string warning;   // what is about to go wrong, or empty
    int air = 0;           // over the first gap, when time nearly stops: 1 until they take hold of the board and 2 while they have it
    std::string result;    // afterwards, how it went
    Setback setback = Setback::None;
    double deadly = 0;     // black ink at the edges of the picture, 0 to 1: whoever falls here is gone, or they are about to fail some other way
    int ends = 0;          // how they would be or are gone, a Gone::Kind. Nothing where it's about failing some other way
    double black = 0;      // how far the ink has closed over somebody who is
    bool gone = false, spared = false, gonePast = false;  // it is happening; it is the free one; all of it has been seen
    double since = 1e9;    // s since they were put back after a free one
    int stars = 0;         // 1..3 once passed
    double time = 0;       // s since the start
    double whole = 1;      // what is left of something fragile, 0..1
    struct Person { std::string name; int scarf; Vec3 head; bool shown; Vec3 pos, vel; Vec3 faces{}; double tall = 1; };  // faces: the way their chest looks, where shots of them go by that
    std::vector<Person> people;  // the cast, then whoever a scene brought
    // A class.
    std::string lesson;    // what the talk is about now: the key of a move in School.h, or "chair", "again", "learned"
    std::string brief;     // what to do, with its button
    bool chair = false;    // still on the way up
    bool welcome = false;  // everybody stands at the top and the ride has not begun, so its first scene can
    bool good = false;
    int learned = 0, moves = 0;
    double progress = 0;   // through this one
    double cover = 0;      // how much bare paper lies over the ride, on the way to another place
    double close = 0;      // how far the camera has come in on what is being shown, and what that is
    School::Look look = School::Everything;
    double side = 1;
    // An outing.
    bool waiting = false;  // the group has pulled over for the player
    int waited = 0;        // how often they have
    int falls = 0;         // the player's
    // For the two goals of a mission (Progress.h), all of it since they last stood at the top: s that they rode, how often they fell or had to be
    // put back, and whether a class has needed one run only.
    double ridden = 0;
    int spills = 0;
    bool once = true;
    int cue = 0;           // how far a live scene has got, counted from 1 through Mission::cues
    Vec3 spot;             // and the place that it is about
    Vec3 holder, faces;    // where whoever has the gem on them stands, and which way their chest looks
    int ones = 0;          // as Mission::ones, for now. It may change on the way
    bool busy = false;     // something is being taught there, so the others hold their tongues
    bool amid = false;     // it has stopped halfway for its scene amid
    std::vector<double> odd;  // s since each thing in Mission::odd happened, below 0 for not yet or not at all
};

class Missions {
public:
    static int count() { return int(missions().size()); }

    int current() const { return id_; }                 // in missions(), or -1
    bool chosen() const { return mission_.key[0] != 0; }
    bool running() const { return view_.active && !view_.passed && !view_.failed; }
    const Mission& mission() const { return mission_; }
    const MissionView& view() const { return view_; }
    bool crowd() const { return mission_.crowd; }
    void leave() { id_ = -1; mission_ = {}; view_ = {}; ids_.clear(); extras_.clear(); stage_ = Hill; going_ = -1; hands_.reset(); trips_ = false; heaved_ = -1; }
    void choose(int i) { play(missions()[size_t(std::max(0, std::min(count() - 1, i)))]); id_ = std::max(0, std::min(count() - 1, i)); }
    void play(const Mission& m) { leave(); mission_ = m; fresh(); }

    // ---------- falls that end it ----------
    Gone gone;
    bool taught[3] = {};       // by Gone::Kind, from the host: the free one has been used up
    Vec3 foldedAt(const State& s) const { return gone.kind == Gone::Sky ? gone.at : s.pos; }
    // They stand above the place again, after a free one.
    void putBack() { view_.since = view_.spared ? 0 : 1e9; gone.clear(); view_.gone = view_.spared = view_.gonePast = false; view_.black = view_.deadly = 0; down_ = false; }

    // ---------- a class ----------
    School school;             // the host tells it who holds what: goofy, device, stick, level and speaking
    // Two people playing it together. Each has their own copy of the game with the whole mission in it, so lessons, slow time and
    // camera are each one's own, and the copies only tell each other how far they are: word() goes to the other one and hear()
    // takes theirs. From that both work out the same thing: a new run once both are down, and the end once both know it all.
    // The host sets `duo` and `seat` before start() and begin(). Then nobody rides as the partner, who is the other player.
    bool duo = false;
    int seat = 0;               // 1 has the partner's place
    struct Word { int stage = 0, run = 0, learned = 0; bool knows = false, down = false; int far = 0; };  // far: m down the run
    Word word() const { return {int(stage_), runs_, school.learned(), school.finished(), over_, far_}; }
    void hear(const Word& w) { theirs_ = w; }
    // The same as bytes, for the way between two machines.
    std::vector<uint8_t> packed() const { const Word w = word(); return {uint8_t(w.stage), uint8_t(w.run), uint8_t(w.learned), uint8_t((w.knows ? 1 : 0) + (w.down ? 2 : 0)), uint8_t(w.far & 255), uint8_t(w.far >> 8)}; }
    void hear(const std::vector<uint8_t>& b) { if (b.size() == 6 && b[0] <= Onward) hear(Word{b[0], b[1], b[2], (b[3] & 1) != 0, (b[3] & 2) != 0, b[4] + 256 * b[5]}); }
    // What the scene on the screen asks for, from GameUi::act: empty when there is none that the hill moves under. The host sets it
    // before each step. The words are in Mission::acts. One may be skipped past, so a later one stands for those before it too.
    std::string act;
    enum Stage { Chair, Hill, Foot, Found, Onward };  // on the way up, riding, and everybody together at the bottom. Then stopped halfway at what they found, and riding on from there
    // How fast the player's own time goes. The host steps the player, their snow and their body by this much of each step, and
    // everything else by all of it. Before the player's step it calls prepare().
    double slow() const { return holds() ? 0.002 : teaching() ? school.slow() : floats_; }
    // The same for the player's body, which goes on breathing while they stand and watch.
    double body() const { return holds() ? 1 : slow(); }
    void prepare(Tuning& tune, State& s) {
        if (wants_ != Gone::Nothing) { gone.begin(wants_, s, *over_what_, view_.run ? view_.spared : !view_.failed, hole_); wants_ = Gone::Nothing; }
        reaches_ = tune.handHolds > 0;
        tune.handTime = Tuning{}.handTime * floats_;  // hands as quick as ever
        if (floats_ < 0.9 && s.fall == Fall::None) s.grace = 1;
        if (afoot()) {  // on their feet, wherever the scene has them
            const double load = s.load;
            s = {};
            s.pos = searching() ? search_.at : cabin_.at; s.load = load;
            s.heading = Riders::standing(searching() ? search_.faces : cabin_.faces, school.goofy);
        }
        if (pushes_ && s.fall == Fall::None) s.vel = s.vel + s.heading * (0.04 * (s.heading.x < 0 ? -1 : 1));
        if (trips_ && s.fall == Fall::None) { s.fall = Fall::OverNose; s.vel = s.vel * 0.7; }
        if (push_ > length(s.vel)) s.vel = s.heading * (push_ * s.travel);
        if (gathers() && plays() && !searching() && s.pos.x > foot() - 7) {  // comes to a stop, and stays right there: a slope would have them creep on
            if (length(s.vel) >= 0.35 && !rests_) s.vel = s.vel * std::exp(-Riders::drawnUp / 120);
            else { if (!rests_) rest_ = s.pos; rests_ = true; s.pos = rest_; s.vel = {}; }
        } else rests_ = false;
        if (teaching()) school.apply(tune, s); else tune.quickEdge = tune.quickLean = tune.quickTwist = tune.quickFore = 1; }
    // The end of an outing rides the player as well: the host asks play() for their hands instead of the player's, each step.
    bool plays() const { return view_.active && ((((mission_.outing && !mission_.finds) || chased()) && stage_ == Foot) || stage_ == Found); }
    Input play(const State& s, const Course& course, double dt) {
        if (afoot()) return {};
        if (!hands_) {
            PilotOptions o;
            const double aside = s.pos.y - course.trackCentre(s.pos.x);
            o.lane = [&course, aside](double x) { return course.trackCentre(x) + aside; };
            Skill k = skills::expert;
            k.speed = inPace;
            k.weave = 0;
            hands_ = std::make_shared<Pilot>(course, k, 9, o);
        }
        hands_->halt = gathers() && s.pos.x > foot() - 7;
        return s.fall == Fall::None ? (*hands_)(s, dt) : Input{};
    }
    // There is nothing for the player to do but watch, until it says otherwise.
    bool idle() const { return running() && (stage_ == Chair || view_.welcome || plays()); }
    // On their feet there: the board stays outside, and this is how they hold themselves, for the player's Animator.
    bool afoot() const { return (stage_ == Found || searching()) && view_.active; }
    // So they do at the end, when one of them is under the snow.
    bool searching() const { return mission_.avalanche.lost >= 0 && stage_ == Foot && !moved_; }
    rider::Figure manner() const { if (afoot() && !searching()) return cabin_.manner;
        rider::Figure f = rider::Animator::nothing();
        if (seat != 1 && took_ >= 0 && stage_ == Foot) { f.headForward = 0.30 * offer_.share; f.chestForward = 0.08 * offer_.share * (1 - offer_.out); }  // eyes on their own hand
        return f;
    }
    // The player takes something out of their jacket.
    rider::Animator::Offer offer() const { return afoot() && !searching() ? cabin_.offer : seat == 1 || stage_ != Foot || !view_.active ? rider::Animator::Offer{} : offer_; }
    // Once a frame, before anybody is drawn: in a scene they hold their poses, `me` being the player's body. Snow, light and whatever
    // the mission moves go on. Before they have found what is in the cabin nothing of them moves at all. After it their
    // scarves blow about, on ones, but not for whoever it has not touched. `ones`: the player has everybody on ones.
    void hold(const ScenePlayer* scene, Riders& riders, rider::Animator& me, const State& s, bool ones) {
        const bool posed = scene && scene->posed() && view_.active;
        const bool live = posed && scene->scene()->live;
        const auto shows = [&](const std::string& name) { for (const MissionView::Person& p : view_.people) if (p.name == name) return true; return false; };
        const auto eyesOf = [&](const std::string& name) {
            if (name == "spot") return view_.spot;
            for (const MissionView::Person& p : view_.people) if (p.name == name) return p.pos + Vec3{0, 0, 1.6 * p.tall};
            return s.pos + Vec3{0, 0, 1.6};
        };
        const auto pose = [&](const std::string& name, rider::Animator::Still& still, const State& at, bool flutters, const Vec3* eyes) {
            if (!posed || (live && length(at.vel) > (at.fall == Fall::None ? 0.8 : 0.1))) { still.on = false; return; }  // they are riding
            const ScenePlayer::Held h = scene->poseOf(name);
            const bool silent = name == "rider" || name == "Partner";
            const char* own = h.pose.empty() && searching() ? search_.poseOf(name) : nullptr;
            const rider::Pose* p = own ? rider::poseCalled(own) : h.pose.empty() ? nullptr : rider::poseCalled(h.pose);
            rider::strike(still, p ? *p : rider::poseFor(name, h.mood, h.speaks && !silent, h.speaks ? h.times : h.times + h.change % 1000 / 4), h.turn * 3.14159265358979 / 180);
            still.on = true;
            still.flutters = flutters;
            still.change = h.change;
            still.looks = h.look != "self";
            const std::string& talks = scene->speaker();
            const std::string& to = name == talks ? scene->answered() : talks;  // whoever they answer, or whoever speaks
            still.look = !h.look.empty() ? eyesOf(h.look) : eyes ? *eyes : eyesOf(shows(to) ? to : name == "rider" ? "Partner" : "rider");
        };
        stand(scene, me, s);
        const bool flutters = view_.ones ? view_.ones == 1 : ones;
        pose("rider", me.panel, s, flutters, afoot() ? searching() ? &search_.eyes : &cabin_.eyes : nullptr);
        const auto other = [&](int id, const std::string& name) {
            Part* p = riders.partOf(id);
            const Riders::Person* who = riders.person(id);
            if (p && who) pose(name, p->panel, who->sim.s, p->ones ? p->ones == 1 : ones, p->gazes ? &p->eyes : nullptr);
        };
        for (size_t i = 0; i < ids_.size(); ++i) other(ids_[i], mission_.cast[i].name);
        for (const Extra& e : extras_) other(e.id, e.name);
    }
    // Shots are set up for somebody who rides regular, and show a goofy player from behind. So a player who only stands there is drawn
    // regular, whatever they ride, and in their own stance again when they ride. Not at the cabin: AtCabin turns them to face the right way.
    // Whoever rides into the picture changes with the next cut, where nobody sees it. `me.goofy` is what they ride.
    void stand(const ScenePlayer* scene, rider::Animator& me, const State& s) {
        const bool own = me.goofy;
        if (!scene || !scene->posed() || !view_.active) {
            // After the last scene the picture glides back to the ride, so they stay like that for as long as they stand there.
            regular_ = regular_ && own && after_ && s.fall == Fall::None && length(s.vel) < 0.8 && length(s.pos - stood_) < 2;
            rode_ = false;
            if (regular_) me.goofy = false;
            return;
        }
        after_ = scene->scene()->when == Scene::After;
        stood_ = s.pos;
        if (scene->scene()->live && length(s.vel) > (s.fall == Fall::None ? 0.8 : 0.1)) { rode_ = true; rodeAt_ = scene->cuts(); }
        regular_ = own && !afoot() && s.fall == Fall::None && !scene->leaves(length(s.vel)) && !(duo && loops()) && (!rode_ || scene->cuts() != rodeAt_);
        if (!regular_) return;
        me.goofy = false;
        if (seat != 1 && stage_ == Foot) view_.faces = chestWay(s, false);  // the camera looks before the next step
    }
    // Where the snow rises, for Stillness::Place. The host sets it before each step of the snow.
    // With `rises` 0 it hangs in the air there instead, as it did at first.
    static constexpr double rises = 0.7;  // how fast, of what it falls at
    std::vector<Stillness::Spot> hush() const {
        if (!mission_.finds || !view_.active || hush_ <= 0) return {};
        return {{hut_.at, rises > 0 ? 28.0 : 13.0, rises > 0 ? 80.0 : 46.0, hush_, false, rises}};  // turned round for the last 7 s or so of the way there
    }
    // And somebody down in the snow looks across at the other one.
    bool glances(Vec3& at) const { if (stage_ != Foot || omens() || view_.cue < (chased() ? Lit : 2)) return false; at = took_ >= 0 ? view_.spot : mate_at_; return true; }
    // The mission wants everybody in another place, behind bare paper: the host starts the ride again as for a restart.
    bool moves() const { return going_ >= 0 && cover_ >= 1; }
    // The player begins in a chair, once begin() is done: LiftRide::board, with this much still to go.
    double chair() const { return stage_ == Chair ? mission_.lift : 0; }
    // Whoever sits beside them there.
    bool partner(rider::Outfit& wears, bool& goofy) const {
        for (const Cast& c : mission_.cast) if (c.does == Cast::Learns) { const Regular r = Regulars::named(c.name, c.manner, c.voice); wears = r.outfit; wears.scarf = c.scarf; goofy = r.goofy; return true; }
        return false;
    }
    // And the others, in the two chairs behind: LiftRide::also, after board().
    std::vector<LiftRide::Also> along() const {
        std::vector<LiftRide::Also> all;
        if (stage_ != Chair || !mission_.outing) return all;
        for (const Cast& c : mission_.cast) if (c.does == Cast::Joins) {
            LiftRide::Also a{1 + int(all.size()) / 2, all.size() % 2 ? -1.0 : 1.0, {}, false};
            const Regular r = Regulars::named(c.name, c.manner, c.voice);
            a.wears = r.outfit; a.wears.scarf = c.scarf; a.goofy = r.goofy;
            all.push_back(a);
        }
        return all;
    }
    // Straight to where one of its scenes plays, for looking at that. The host starts the ride again after it.
    void stand(Scene::When when) { if (staged()) { view_.passed = false; going_ = when == Scene::After ? Foot : when == Scene::Amid && mission_.finds ? Found : Hill; cover_ = 1; } }

    LessonStart start() const {
        LessonStart from;
        from.course = mission_.course;
        if (staged() && next() == Foot && moved_) {  // as `loops`, on another hill
            const Mission& to = onto();
            from.course = to.course;
            from.x = foot() - 4; from.y = levelOf(from.course).layout().line(from.x) - (duo && seat == 1 ? beside : 0); from.speed = 0; from.heading = Riders::standing({1, 0, 0}, duo && school.goofy);
            return from;
        }
        if (staged() && next() == Foot) {
            const Layout l = levelOf(from.course).layout();
            const bool comes = ((mission_.outing && !mission_.finds) || chased()) && !loops();
            if (mission_.avalanche.lost >= 0) { const Vec3 at = Search::from(l.length); from.x = at.x; from.y = l.line(at.x) + at.y; from.speed = 0; return from; }
            if (loops()) { from.x = foot() - 4; from.y = l.line(from.x) - (duo && seat == 1 ? beside : 0); from.speed = 0; from.heading = Riders::standing({1, 0, 0}, duo && school.goofy); return from; }  // see stand()
            from.x = foot() - (comes ? inFrom : 0); from.y = l.line(from.x) - (duo && seat == 1 ? beside : 0);
            if (comes) from.speed = inPace * ridePace;
            return from;
        }
        if (staged() && (next() == Found || next() == Onward)) {
            const Layout l = levelOf(from.course).layout();
            const Vec3 at = next() == Found ? AtCabin::of(l).out(AtCabin::before(seat)) : Vec3{l.cabin.x + onFrom, l.line(l.cabin.x + onFrom) - (duo && seat == 1 ? beside : 0), 0};
            from.x = at.x; from.y = at.y; from.speed = next() == Onward ? mission_.speed * ridePace : 0;
            return from;
        }
        const Vec3 at = place(mission_.from, from.course, from.heading);
        from.x = at.x; from.y = at.y;
        if (duo && seat == 1) for (const Cast& c : mission_.cast) if (c.does == Cast::Learns) { from.x += c.from.at - mission_.from.at; from.y += c.from.aside; }
        from.speed = mission_.speed * ridePace;
        return from;
    }
    // The time of day, as in DayClock.h, or below 0 when the mission leaves that alone.
    double hours() const {
        if (moved_) return mission_.topHours > 0 ? mission_.topHours : onto().hours > 0 ? onto().hours : -1;
        if (mission_.hours <= 0) return -1;
        const double t = mission_.seconds > 0 ? std::min(1.0, view_.time / mission_.seconds) : 0;
        return mission_.hours + (std::max(mission_.hours, mission_.hoursLate) - mission_.hours) * t;
    }

    // The player stands at the start, and the riders have just been reset.
    void begin(Riders& riders, const Course& course, const State& s) {
        if (staged()) {
            const int to = next();
            if (view_.passed && !(moved_ && going_ == Foot)) fresh();
            top_ = stage_ != Hill;
            if (Stage(to) == Hill || stage_ != to) { cabin_.begin(); search_.begin(); told_scene_ = false; asked_ = 0; }
            stage_ = Stage(to);
            going_ = -1;
        }
        if (stage_ != Foot) moved_ = false;
        if (moved_) cover_ = 0;
        const double ran = view_.time;
        gone.clear(); wants_ = Gone::Nothing; behind_ = 1e9;
        view_ = {};
        view_.active = true;
        view_.mission = &mission_;
        view_.ones = mission_.finds && (stage_ == Onward || stage_ == Foot) ? 1 : mission_.ones;
        view_.amid = stage_ == Found;
        hush_ = mission_.finds && (stage_ == Hill || stage_ == Found) ? 1 : 0; pushes_ = false; idle_ = stuck_ = 0;
        ids_.clear(); extras_.clear(); ways_.clear(); done_.clear();
        track_.clear();
        loose_ = spoilt_ = told_ = 0;
        down_ = false;
        if (!staged() || (stage_ == Hill && (!mission_.school || top_))) { ridden_ = 0; spills_ = 0; }
        if (staged()) gather(ran); else falls_ = 0;
        course.swell = {};
        course.gem = {};
        course.slide = {};
        course.burial = {};
        course.fold.shut = -1e9; closes_ = 0; shuts_ = false;
        course.ahead = -1e9;
        trip_ = 0; due_ = 0; glow_ = 0; tripped_.assign(mission_.omens.trips.size(), 0); lights_.clear();
        view_.odd.assign(mission_.odd.size(), -1.0);
        floats_ = 1; hovers_ = held_ = 0; grabbed_ = false;
        if (omens() && !moved_) { snaps_ = int(std::count_if(course.snaps().begin(), course.snaps().end(), [](const Snap& t) { return t.folds > 0; })); lightUp(course); }
        push_ = gap_ = 0; rests_ = regular_ = rode_ = false; flown_ = lit_ = took_ = shown_ = -1; offer_ = {}; let_ = false;
        course.cabin.inside = course.cabin.boards = false; course.cabin.real = 0;
        hut_ = course.cabin;
        hands_.reset(); trips_ = false; heaved_ = -1; stop_ = 0; far_ = int(s.pos.x);
        for (const Cast& c : mission_.cast) {
            if (c.does == Cast::Teaches && (stage_ == Found || stage_ == Onward)) { ids_.push_back(-1); continue; }  // nobody knows where
            if (c.does == Cast::Meets && stage_ != Foot) { ids_.push_back(-1); continue; }
            if (c.does == Cast::Learns && (duo || stage_ == Chair)) { ids_.push_back(-1); continue; }  // played by somebody, or sits in it, and the host draws them
            Part p;
            p.self = Regulars::named(c.name, c.manner, c.voice);
            p.skill = c.skill; p.speed = c.speed; p.weave = c.weave; p.scarf = c.scarf; p.aside = c.from.aside;
            p.waits = c.does == Cast::Waits;
            p.eager = mission_.finds && !follows();  // the trees have room for one after the other, so they go first
            p.trail = lineOf(c.from.line);
            p.helps = c.does != Cast::Rides && c.does != Cast::Waits && !(staged() && stage_ == Foot) && !chased();  // with that behind them they only shout
            if (c.does == Cast::Follows) p.behind = &track_;
            Vec3 way;
            Vec3 at = place(c.from, course.id, way);
            if (staged()) {  // stand about until it is time to go
                p.waits = p.stands = true;
                if (stage_ == Foot) { const Vec3 me = place({foot()}, course.id, way); at = {me.x + c.from.at - mission_.from.at, me.y + c.from.aside, 0}; }
                if (stage_ == Onward) { at.x = hut_.at.x + onFrom + c.from.at - mission_.from.at; at.y = course.trackCentre(at.x) + 0.7 * c.from.aside; }
                if (stage_ == Foot && mission_.outing && !mission_.finds && !omens()) await(c, p, at, course);
                if (chased() || (omens() && stage_ == Foot)) muster(c, p, at, course);
            }
            const Vec3 spot = p.waits && !staged() ? besideTrees(course, at) : at;
            ids_.push_back(riders.bring(spot.x, spot.y, p));
            if (stage_ == Foot && mission_.finds) meet(riders, course, c);
            if (stage_ == Foot && (loops() || moved_)) riders.put(ids_.back(), course.sample(spot.x, spot.y).point, {1, 0, 0});  // looking down the hill from the first picture on
            if (!p.waits && stage_ == Foot) if (const Riders::Person* one = riders.person(ids_.back())) riders.hurry(one->id, inPace);
        }
        if (const Scene* scene = scenes().find(mission_.key, Scene::Before)) for (const Scene::Person& one : scene->people) {
            const Speaker* known = scenes().speaker(one.name);
            Part p;
            p.self = Regulars::named(one.name.c_str(), Manner::Mellow, 0);
            p.scarf = known ? known->scarf : -1;
            p.waits = true;
            p.stands = !one.sits;
            Vec3 way;
            const Vec3 at = place(mission_.from, course.id, way) + way * (one.ahead / std::max(1e-6, flat(way))) + Vec3{-way.y, way.x, 0} * (one.side / std::max(1e-6, flat(way)));
            extras_.push_back({riders.bring(at.x, at.y, p), one.name, p.scarf});
        }
        ways_.resize(ids_.size());
        // The snowcats would take a leap in time for a night's work, and comb the hill smooth.
        if (riders.groomer && hours() >= 0) { riders.hours = hours(); riders.groomer->set(riders.hours); }
        done_.assign(ids_.size(), 0.0);
        layTracks(riders, course);
        with_ = {};
        if (follows()) { layTraces(riders, course); course.gem.hum = 1; }
        if (loops() && stage_ == Foot && !moved_) layOwn(riders, course);
        overhead_ = -1;
        end_ = endOf(course);
        remember(s, riders);
        tell(s, riders);
        if (staged() && stage_ == Foot) finish(s, riders);
        if (chased() && !moved_) ready(s, riders, course);
        cabin_.returns = mission_.returns;
        if (stage_ == Found) cabin_.update({}, ids_, mission_.cast, seat, school.goofy, riders, course, 0);
        move(riders);
    }

    // Instead of update(), every step without a mission. On a run whose gaps end it (Layout::fatal), whoever falls into one is gone as in a
    // mission: the first time ever they are put back above it, and from then on they start again at the top. Not while they practice.
    void watch(const State& s, const Course& course, double dt, bool practicing = false) {
        if (chosen()) return;
        if (!course.fatal() || practicing || (gone.on() && s.pos.x < gone.at.x - 20)) { if (view_.run) { gone.clear(); wants_ = Gone::Nothing; view_ = {}; } return; }  // or the player started over in the middle of it
        view_.run = true;
        if (!gone.on() && wants_ == Gone::Nothing && missed(s, course)) {
            wants_ = Gone::Pit; over_what_ = &course; hole_ = middleOf(s, course);
            view_.ends = Gone::Pit; view_.gone = true; view_.spared = !taught[Gone::Pit]; view_.result.clear();
        }
        gone.top = gone.on() && !view_.spared;
        gone.step(dt);
        view_.black = gone.ink(); view_.gonePast = gone.over(); view_.since += dt;
        double want = 0;
        if (!gone.on()) for (const Notch& n : course.notches()) want = std::max(want, nears(s, n.x, n.x + n.gap + 1.5));
        if (want > 0) view_.ends = Gone::Pit;
        ink(want, dt);
    }

    void update(const State& s, Riders& riders, const Course& course, double dt) {
        if (!view_.active) return;
        // `act moved`: the hill goes from under them, and they stand where the next mission begins. A cut, with no paper over it.
        if (stage_ == Foot && !moved_ && *mission_.top && asks("moved")) { moved_ = true; going_ = Foot; cover_ = 1; return; }
        riders.spares = !mission_.omens.trips.empty();
        if (going_ >= 0) cover_ = std::min(1.0, cover_ + dt / 0.5);
        else if ((bare_ -= dt) <= 0) cover_ = std::max(0.0, cover_ - dt / 0.5);
        view_.cover = cover_;
        move(riders);
        for (size_t i = 0; i < ids_.size(); ++i) if (const Riders::Person* p = riders.person(ids_[i])) {  // names stay up afterwards too
            if (view_.people.size() <= i) continue;
            view_.people[i].head = p->sim.s.pos + p->sim.s.up * (p->doing == Riders::Doing::Sit || p->doing == Riders::Doing::Fallen ? 1.3 : 1.9) * sizeOf(*p);
            view_.people[i].tall = sizeOf(*p);
            view_.people[i].pos = p->sim.s.pos; view_.people[i].vel = p->sim.s.vel;
            if (searching()) view_.people[i].faces = squarely(p->sim.s, p->animator.goofy);
        }
        if ((stage_ == Hill || stage_ == Onward) && !over_ && !gone.on() && !holds()) ridden_ += dt;
        view_.ridden = ridden_; view_.spills = spills_; view_.once = runs_ <= 1;
        if (moved_) { view_.cue = int(mission_.cues.size()); view_.time += dt; view_.spot = s.pos + s.up * 1.12; return; }  // they only stand there
        warn(s, riders, course, dt);
        if (chased()) { chase(s, riders, course, dt); return; }
        if (stage_ == Found) { discover(riders, course, dt); return; }
        if (plays()) { if (omens()) comeTogether(s, riders, course, dt); else arrive(s, riders, course, dt); }
        if (!running()) return;
        view_.time += dt;
        const bool fell = s.fall != Fall::None;
        if (fell && !down_) { ++falls_; ++spills_; }
        down_ = fell;
        remember(s, riders);
        if (mission_.school) { teach(s, riders, dt); return; }
        hover(s, course, dt);
        if (mission_.outing) { stroll(s, riders, course, dt); return; }
        drive(s, riders);
        if (mission_.fragile) spill(s, dt);

        if (mission_.falls >= 0 && falls_ > mission_.falls) { fail(Setback::Fell); return; }
        // Done?
        for (size_t i = 0; i < ids_.size(); ++i) if (done_[i] == 0 && mission_.cast[i].does != Cast::Waits) if (const Riders::Person* p = riders.person(ids_[i])) if (there(p->sim.s.pos)) done_[i] = view_.time;
        if (mission_.first && place(s, riders) > 1 && std::any_of(done_.begin(), done_.end(), [](double t) { return t > 0; })) { fail(Setback::Beaten); return; }
        if (mission_.meet >= 0) {
            const Riders::Person* p = riders.person(ids_[size_t(mission_.meet)]);
            if (p && !fell && length(p->sim.s.pos - s.pos) < mission_.within) {
                if (Part* part = riders.partOf(p->id)) part->halt = true;
                pass(s, riders); return;
            }
            if (done_[size_t(mission_.meet)] > 0) { fail(Setback::GotAway); return; }
            if (p && mission_.cast[size_t(mission_.meet)].does == Cast::Waits && s.pos.x > p->sim.s.pos.x + 60) { fail(Setback::RodePast); return; }
        } else if (!fell && there(s.pos)) {
            pass(s, riders); return;
        }
        if (mission_.seconds > 0 && view_.time > mission_.seconds) { fail(Setback::Late); return; }
        if (mission_.tie.who >= 0) {
            const bool with = together(s, riders);
            loose_ = with ? std::max(0.0, loose_ - 0.5 * dt) : loose_ + dt;
            if (!with) spoilt_ += dt;
            if (loose_ > mission_.tie.patience) { fail(Setback::Lost); return; }
        }
        if ((told_ -= dt) <= 0) { told_ = 0.1; tell(s, riders); }
    }

    // For tests and pictures: the id in Riders of one of the cast.
    int idOf(int i) const { return size_t(i) < ids_.size() ? ids_[size_t(i)] : -1; }
    double looseFor() const { return loose_; }

    int runs() const { return runs_; }  // how often they have ridden down

private:
    Stage stage_ = Hill;
    int going_ = -1;                       // the stage it wants, once the paper covers everything
    double cover_ = 0, bare_ = 0, off_ = 0;  // how much of it there is, s before it goes, and s since the chair
    int runs_ = 0;
    double ridden_ = 0;
    int spills_ = 0;                       // see MissionView
    bool top_ = false;                     // this run is the first
    // The partner's own lessons. They have the same moves shown to them, at other moments than the player.
    Word theirs_;                          // the last heard of the other player
    bool over_ = false;                    // past the line on this run
    struct Mate { int learned = 0; double wait = 4, left = 0, pace = 1; } mate_;

    int id_ = -1;
    Mission mission_;
    MissionView view_;
    std::vector<int> ids_;
    struct Extra { int id; std::string name; int scarf; };
    std::vector<Extra> extras_;            // whoever a scene brought
    std::vector<std::vector<Vec3>> ways_;  // where each of the cast has been, a metre apart
    std::vector<double> done_;             // when each got to the end, or 0
    std::vector<float> track_;             // the player's, y at each metre of x, for whoever follows
    Vec3 end_;                             // on the mountain
    int falls_ = 0;
    double loose_ = 0, spoilt_ = 0, told_ = 0;  // s apart now, s apart in all
    bool down_ = false;

    // What they find on the way, for one that does.
    static constexpr double onFrom = 21;   // m past the cabin, where the ride goes on
    AtCabin cabin_;
    Search search_;                        // and how they look for whoever the snow took
    Cabin hut_;                            // where it is
    double hush_ = 0, asked_ = 0;          // how still the snow hangs round it, and s that its scene has been asked for
    bool told_scene_ = false;              // it has begun

    // An outing.
    static constexpr double inFrom = 40, inPace = 6, beside = 2.6;  // the last bit: from how far above the others, m/s in the ride's own time, and m between the two
    static constexpr double heave = 0.34, heaves = 1.7;               // s that the snow takes to rise, and until it lies still
    std::shared_ptr<Pilot> hands_;         // the player's, there
    bool trips_ = false;
    // The first jump over a gap. Time nearly stops halfway, until the player has hold of the board or a few seconds have gone.
    static constexpr double floating = 0.05, holding = 0.9, patience = 7;
    double floats_ = 1, hovers_ = 0, held_ = 0;
    bool reaches_ = false, grabbed_ = false;
    void hover(const State& s, const Course& course, double dt) {
        view_.air = 0;
        const bool over = mission_.grabs && reaches_ && !grabbed_ && s.airborne && s.airTime > 0.12 && s.fall == Fall::None && !course.notches().empty()
            && s.pos.x > course.notches()[0].x - 0.5 && s.pos.x < course.notches()[0].x + 25;
        if (over) {
            hovers_ += dt;
            if (std::max(s.handLeft, s.handRight) > 0.6) held_ += dt; else held_ = 0;
            view_.air = held_ > 0 ? 2 : 1;
            if (held_ > holding || hovers_ > patience) grabbed_ = true;
        } else hovers_ = held_ = 0;
        const double to = over && !grabbed_ ? floating : 1;
        floats_ += std::max(-6 * dt, std::min(1.6 * dt, to - floats_));
        if (!s.airborne) floats_ = 1;
    }
    double heaved_ = -1;                   // s since the snow moved, or -1
    Vec3 mate_at_;                         // the other one
    int stop_ = 0, far_ = 0;               // the next place to wait at, and how far down the player is
    double still_ = 0;                     // s that the group has stood there
    static constexpr double slipsAt = 300;  // m down, where the teacher begins to get away from them
    double idle_ = 0;                      // s that they have stood still, pointing down the hill, where the snow is flat or a small rise holds them
    bool pushes_ = false;                  // so they push off with a foot: a small rise is enough to hold a board
    double stuck_ = 0;                     // s that the player has stood in sight of the cabin

    // ---------- a hill that does odd things ----------
    bool omens() const { return mission_.omens.any(); }
    bool gathers() const { return chased() || omens(); }  // they end standing about, with everybody
    int trip_ = 0;                         // the one of Omens::trips that is under way
    std::vector<char> tripped_;            // which of them have been
    double due_ = 0;                       // s that it has been waiting for the right moment
    double glow_ = 0;                      // of what is in the jacket
    struct Light { double before, till; double others = 1e9; bool on = false; };  // m down the run, of what it comes ahead of, where it goes out, and `others`: the same for whoever is furthest down, where they can set it off.
    std::vector<Light> lights_;            // times and not metres, as nobody knows how fast they come
    static constexpr double warns = 3.4;   // s
    static constexpr double comesUp = 0.28, stays = 0.62, gone_ = 1.25;  // s that the snow takes to come up, begins to go down after, and until it lies flat
    // Always a good three seconds ahead of what it means, and on until that has happened.
    // Everything the level has that changes: trees that fold, waves and leaning ground, snow that bursts and hangs, a way in underground.
    void lightUp(const Course& course) {
        for (const Snap& t : course.snaps()) if (t.folds > 0) lights_.push_back({t.x, t.x - 14});
        for (const Heave& h : course.heaves()) lights_.push_back({h.from, h.to + 12});
        for (const Fold& f : course.folds()) lights_.push_back({f.from, f.from + 0.7 * (f.to - f.from)});  // it has all but stopped
        for (const Charge& c : course.charges()) if (c.hangs) lights_.push_back({c.x - BlastTuning{}.hangMost, c.x - 5});
        if (course.cavern().any()) lights_.push_back({course.cavern().x0 + 17 - BlastTuning{}.lidLead - 0.7 * BlastTuning{}.lidFuse, course.cavern().x0 + 6, course.cavern().x0 + 17 - BlastTuning{}.lidLeast - 0.7 * BlastTuning{}.lidFuse});
    }
    double lightAt(double x, double v, double furthest) {
        double want = 0;
        for (size_t i = 0; i < lights_.size(); ++i) {
            Light& l = lights_[i];
            const double takes = i < size_t(snaps_) ? warns + 3.0 : warns;  // a tree is down that much before anybody gets there
            if (x > l.before - std::max(6.0, v) * takes || furthest > l.others - 11 * takes) l.on = true;
            if (l.on && x < l.till) want = 1;
        }
        return want;
    }
    int snaps_ = 0;
    // ---------- old tracks to go by ----------
    Following with_;
    bool follows() const { return mission_.follow.any(); }
    // What hangs in the old tree where they end, at eye level.
    static Vec3 tree(const Course& course) {
        for (const Sight& t : course.sights()) if (t.kind == Sight::OldTree) { const double y = course.trackCentre(t.x) + t.off; return {t.x - 0.7, y, course.height(t.x - 1.6, y) + 1.9}; }
        return {};
    }
    // False once they are lost.
    bool keepTo(const State& s, const Course& course, double dt) {
        with_.update(s, course, mission_.follow, school.level == Helper::Beginner ? 1.7 : school.level == Helper::Medium ? 1.3 : 1, dt);
        course.gem.hum = with_.lost ? 0 : with_.clear;
        const size_t n = mission_.odd.size();
        if (n >= 3 && with_.called) happens(n - 4 + size_t(std::min(2, with_.strays)) );
        if (n >= 3 && with_.returned) happens(n - 1);
        return !with_.lost;
    }
    void layTraces(Riders& riders, const Course& course) const {
        const Tuning tune;
        int who = Trails::guests - 100;  // nobody has these numbers
        for (const Trace& t : course.traces()) for (int foot_ = 0; foot_ < (t.skis ? 2 : 1); ++foot_, ++who) {
            const auto at = [&](double x) { const double y = course.trackCentre(x) + t.off(x); return Vec3{x, y, 0}; };
            double turned = 0;
            Vec3 last = at(t.x0);
            for (double x = t.x0; x < t.x1; ) {
                const Vec3 to = at(x + 0.3), way = to - at(x);
                const double l = flat(way), aside = t.skis ? (foot_ ? 0.17 : -0.17) : 0, heads = std::atan2(way.y, way.x);
                const Vec3 spot{x - way.y / l * aside, at(x).y + way.x / l * aside, 0};
                const Ground g = course.sample(spot.x, spot.y);
                State s;
                s.pos = g.point; s.up = g.normal;
                s.heading = onPlane({way.x / l, way.y / l, 0}, g.normal);
                s.heading = s.heading * (1 / std::max(1e-6, length(s.heading)));
                s.vel = s.heading * 6;
                s.edge = heads < turned ? -0.6 : 0.6;
                s.slipAngle = t.skis ? 0 : 0.36;  // a board's is scraped wide, to be read at a glance
                for (const Notch& n : course.notches()) s.airborne = s.airborne || (x > n.x - 0.3 && x < n.x + n.gap + 11);
                riders.trails.note(who, s, tune, g, false, true);
                turned = heads;
                x += 0.46 * way.x / l + 1e-4;
            }
        }
    }

    int overhead_ = -1;                    // those who ride overhead do
    // Degrees that the land there has turned from how it lay.
    static double turnedAt(const Course& course, double x) { const Vec3 u = course.fold.felt(x, course.trackCentre(x)).lies({0, 0, 1}); return std::acos(std::max(-1.0, std::min(1.0, u.z))) * 57.29578; }
    void happens(size_t i) { if (i < view_.odd.size() && view_.odd[i] < 0) view_.odd[i] = 0; }
    // The jacket of whoever is player 1. It is dark or lit, with a flutter as it comes on.
    void glow(const State& s, const Course& course, double want, double dt) {
        glow_ += (want - glow_) * (1 - std::exp(-dt / (want > glow_ ? 0.35 : 0.55)));
        course.gem.shown = false;
        course.gem.glow = glow_ < 0.01 ? 0 : glow_ * (stage_ == Hill ? 1.6 : 1) * (0.88 + 0.12 * std::sin(7.3 * view_.time) * std::sin(2.9 * view_.time + 1));
        course.gem.at = s.pos + s.up * 1.12;
    }
    void unsettle(const State& s, Riders& riders, const Course& course, double dt) {
        for (double& t : view_.odd) if (t >= 0) t += dt;
        double first_ = s.pos.x;
        for (int id : ids_) if (const Riders::Person* p = riders.person(id)) first_ = std::max(first_, p->sim.s.pos.x);
        if (duo && theirs_.stage == int(Hill)) first_ = std::max(first_, double(theirs_.far));
        course.ahead = first_;
        // The snow under one of them.
        const auto& trips = mission_.omens.trips;
        const size_t after = trips.size();
        if (heaved_ >= 0) {
            heaved_ += dt;
            const double up = part(heaved_ / comesUp), left = part((gone_ - heaved_) / (gone_ - stays));
            course.swell.high = heaved_ >= gone_ ? 0 : 1.15 * up * up * (3 - 2 * up) * left * left * (3 - 2 * left) * (1 + 0.1 * std::sin(31 * heaved_));
            const Riders::Person* p = riders.person(ids_[size_t(trips[size_t(trip_)].who)]);
            if (p && heaved_ < gone_ && (p->sim.s.pos.x > course.swell.x - 1.4 || heaved_ > 0.5)) riders.trip(p->id);
            if (heaved_ >= gone_) { heaved_ = -1; course.swell = {}; happens(size_t(trip_)); tripped_[size_t(trip_)] = 1; due_ = 0; }
        } else if (lights_.empty() || s.pos.x < lights_[0].before - 145) for (size_t n = 0, queue = 0; n < after && heaved_ < 0; ++n) {  // whoever is where the player sees it. After this nobody goes down that way
            if (tripped_[n] || s.pos.x < trips[n].at) continue;
            const bool longest = queue++ == 0;
            if (longest) due_ += dt;
            const Riders::Person* p = riders.person(ids_[size_t(trips[n].who)]);
            const double v = length(s.vel), gap = p ? p->sim.s.pos.x - s.pos.x : 0, patient = part((due_ - 10) / 8);
            const bool rides = p && p->doing == Riders::Doing::Ride && p->sim.s.fall == Fall::None && !p->sim.s.airborne && length(p->sim.s.vel) > 3;
            const bool seen = gap > std::max(16.0, 1.4 * v) && gap < 42 + 30 * patient && s.fall == Fall::None && v > 2;
            if (longest && p && gap < 6 && v > 4 && int((due_ + 5) / 6.5) != int((due_ - dt + 5) / 6.5)) riders.catchUp(p->id, s.pos.x + 62, 0.9 * v);  // nobody keeps ahead of somebody that quick, so they turn out to be there, round the next bend
            const Vec3 at = p ? p->sim.s.pos + p->sim.s.vel * 0.30 : Vec3{};
            if (rides && seen && std::fabs(at.y - course.trackCentre(at.x)) < course.trackHalf(at.x) - 0.5) {
                heaved_ = 0;
                trip_ = int(n);
                course.swell.x = at.x; course.swell.y = at.y; course.swell.length = 2.9; course.swell.width = 3.6;
            }
        }
        // The light, and what comes after it.
        const double want = lightAt(s.pos.x, length(s.vel), first_);
        if (want > 0) happens(after);
        glow(s, course, want, dt);
        const auto& marks = mission_.omens.marks;
        for (size_t i = 0; i < marks.size(); ++i) if (s.pos.x > marks[i]) happens(after + 1 + i);
        if (!marks.empty()) return;
        if (!course.snaps().empty() && s.pos.x > course.snaps()[0].x) happens(after + 1);
        if (!course.heaves().empty() && s.pos.x > course.heaves()[0].from + 130) happens(after + 2);
        if (course.cavern().any()) {
            if (s.pos.x > course.cavern().full + 12) happens(after + 3);
            if (s.pos.x > course.cavern().x1 + 12) happens(after + 4);
        }
    }
    // Whoever is to go down next rides where the player sees it.
    bool isNext(size_t i, double x) const {
        const auto& trips = mission_.omens.trips;
        if (!lights_.empty() && x > lights_[0].before - 145) return false;
        for (size_t n = 0; n < trips.size(); ++n) if (trips[n].who == int(i) && !tripped_[n]) return x > trips[n].at - 150;
        return false;
    }
    // At the bottom: the two ride in and stop with the others. `act glow` lights it up once more.
    void comeTogether(const State& s, Riders& riders, const Course& course, double dt) {
        const Riders::Person* mate = nullptr;
        for (size_t i = 0; i < ids_.size(); ++i) if (mission_.cast[i].does == Cast::Learns) {
            mate = riders.person(ids_[i]);
            if (Part* p = riders.partOf(ids_[i]); p && mate && mate->sim.s.pos.x > foot() - 7) { p->halt = true; riders.drawUp(ids_[i], dt); }
        }
        const State& holder = seat == 1 && mate ? mate->sim.s : s;
        mate_at_ = (mate ? mate->sim.s.pos : Vec3{s.pos.x, s.pos.y + (seat == 1 ? beside : -beside), s.pos.z}) + Vec3{0, 0, 1.2};
        view_.spot = follows() ? tree(course) : holder.pos + holder.up * 1.12;
        if (follows()) course.gem.hum = 1;
        view_.spot = holder.pos + holder.up * 1.12;
        if (loops() && !moved_) { const double x = mission_.loops - 3; view_.spot = course.sample(x, course.trackCentre(x)).point; }  // where the tracks stop
        if (mission_.credits && !course.lifts().empty()) { const Lift& l = course.lifts()[0]; view_.spot = {l.xAt(45, 0), l.yAt(45, 0), l.cableAt(45) - 2.5}; }  // and the last look is at the chairs
        if (view_.cue < 1 && length(s.vel) < 0.4 && (!mate || length(mate->sim.s.vel) < 0.5)) view_.cue = 1;
        view_.time += dt;  // only the light goes by it now
        const bool on = asks("glow");
        glow(holder, course, on ? 1 : 0, dt);
        if (!on) return;
        lit_ = std::max(0.0, lit_) + dt;
        for (int id : ids_) if (Part* p = riders.partOf(id)) { p->gazes = true; p->eyes = view_.spot; }
        if (lit_ > 1.6 && view_.cue < 2) view_.cue = 2;
    }

    bool staged() const { return mission_.school || mission_.outing || chased(); }
    // Where the snow heaves up: between the two, just before the others.
    Vec3 heap(const Course& course) const {
        const double x = foot() - 5, y = course.trackCentre(x) - beside / 2;
        return {x, y, course.height(x, y)};
    }
    // One of those at the bottom, in a loose row and in the middle of a story, so with their backs up the hill. The partner is still on the way.
    void await(const Cast& c, Part& p, Vec3& at, const Course& course) const {
        if (c.does == Cast::Learns) {
            at = {foot() - inFrom - 1.2, course.trackCentre(foot() - inFrom) - beside, 0};
            p.waits = p.stands = false; p.lies = true; p.speed = inPace; p.weave = 0; p.aside = -beside;
            return;
        }
        static constexpr double ring[][2] = {{10.0, 3.2}, {0, 0}, {10.2, 5.6}, {9.9, 8.0}, {10.2, 10.4}, {10.0, 12.8}};
        const size_t i = std::min<size_t>(5, size_t(&c - mission_.cast.data()));
        const double x = foot() + ring[i][0];
        at = {x, course.trackCentre(x) + ring[i][1], 0};
        p.turned = -1; p.gazes = true;
        p.eyes = {foot() + 14, course.trackCentre(x) + 7.7, course.height(x, course.trackCentre(x) + 7) + 1.5};
    }
    // The two come in. The snow lifts in front of them, shivers and lies down again while they fall.
    void arrive(const State& s, Riders& riders, const Course& course, double dt) {
        const Riders::Person* mate = nullptr;
        for (size_t i = 0; i < ids_.size(); ++i) if (mission_.cast[i].does == Cast::Learns) mate = riders.person(ids_[i]);
        const Vec3 at = heap(course);
        if (heaved_ < 0) {
            view_.spot = at;
            if (s.pos.x < at.x - course.swell.length - 1.15 * heave * std::max(4.0, length(s.vel)) && s.fall == Fall::None) return;
            heaved_ = 0;
            view_.cue = 1;
        }
        heaved_ += dt;
        const double up = part(heaved_ / heave), left = part((heaves - heaved_) / (heaves - heave)), eased = up * up * (3 - 2 * up);
        course.swell.x = at.x; course.swell.y = at.y;
        course.swell.high = heaved_ >= heaves ? 0 : 0.85 * eased * left * left * (1 + 0.28 * std::sin(heaved_ * 27) * left);
        const auto met = [&](double x) { return x > at.x - 1.3; };
        if (met(s.pos.x) || heaved_ > 0.9) trips_ = true;
        if (mate && (met(mate->sim.s.pos.x) || heaved_ > 0.9)) riders.trip(mate->id);
        const Vec3 up1{0, 0, 0.4};
        mate_at_ = (mate ? mate->sim.s.pos : Vec3{s.pos.x, s.pos.y + (seat == 1 ? beside : -beside), s.pos.z}) + up1;
        if (view_.cue < 2 && heaved_ > heaves + 0.4 && length(s.vel) < 0.4 && (!mate || length(mate->sim.s.vel) < 0.4)) view_.cue = 2;
        for (size_t i = 0; i < ids_.size(); ++i) if (Part* p = riders.partOf(ids_[i])) {
            const bool learns = mission_.cast[i].does == Cast::Learns;
            if (learns) { p->gazes = view_.cue == 2; p->eyes = s.pos + up1; continue; }
            if (heaved_ < heaves + 0.15 * double(i)) continue;  // too late to have seen it
            p->turned = 1;
            p->eyes = (i % 2 ? s.pos : mate_at_) + up1;
        }
    }
    // The scene at the cabin has the hill. Once it is over, or if there is none, the ride goes on.
    void discover(Riders& riders, const Course& course, double dt) {
        if (view_.passed) return;
        cabin_.returns = mission_.returns;
        cabin_.update(act, ids_, mission_.cast, seat, school.goofy, riders, course, dt);
        view_.ones = cabin_.ones; view_.cue = cabin_.cue; hush_ = cabin_.hush;
        view_.spot = course.cabin.rests();
        move(riders);
        view_.time += dt;
        if (!act.empty()) told_scene_ = true;
        asked_ = told_scene_ ? 0 : asked_ + dt;
        if (going_ < 0 && ((told_scene_ && act.empty()) || asked_ > 2)) { cover_ = 1; if (mission_.returns) { bare_ = 9; finish(State{}, riders); } else go(Onward); }
    }
    // At the end the teacher has them all in front of him.
    void meet(Riders& riders, const Course& course, const Cast& c) const {
        static constexpr double around[][2] = {{5.5, 0.8}, {0.3, -1.6}, {2.0, 3.0}, {0.6, 3.9}, {3.4, -3.2}, {1.7, -4.0}};
        const auto at = [&](size_t i) { const double x = foot() + around[i][0], y = course.trackCentre(foot()) + around[i][1]; return Vec3{x, y, course.height(x, y)}; };
        const size_t i = std::min<size_t>(5, size_t(&c - mission_.cast.data()));
        riders.put(ids_.back(), at(i), i ? at(0) - at(i) : Vec3{-1, -0.15, 0});
    }
    // Ahead of everybody in the trees, further and further, until he isn't there any more. Nor is he once he is behind their backs.
    void slipAway(size_t i, double slowest, double mine, Riders& riders) {
        Part* p = riders.partOf(ids_[i]);
        const Riders::Person* who = riders.person(ids_[i]);
        if (!p || !who) return;
        const double gap = who->sim.s.pos.x - slowest;
        p->halt = false; p->edge = 0;
        p->speed = mission_.cast[i].speed;
        p->pace = gap > 30 ? 1.5 : 1.25;
        if (gap > 62 || gap < -15 || (gap < 0 && who->sim.s.pos.x < mine - 12) || who->sim.s.pos.x > hut_.at.x - 75) { riders.dismiss(ids_[i]); ids_[i] = -1; }
    }
    // On the way down: everybody a little ahead of the slower of the two, and off to the side at the next stop until both are near.
    void stroll(const State& s, Riders& riders, const Course& course, double dt) {
        if (stage_ == Chair) {  // up out of it, and to where everybody stands, as in teach()
            off_ = s.seated ? 0 : off_ + dt;
            if (off_ > 0.8) go(Hill);
            if ((told_ -= dt) <= 0) { told_ = 0.1; tell(s, riders); }
            return;
        }
        far_ = std::max(0, int(s.pos.x));
        if (mission_.deadly && going_ < 0 && !over_ && !gone.on()) {
            for (size_t i = 0; i < course.charges().size(); ++i) {
                const Charge& c = course.charges()[i];
                if (c.across > 1 && (course.inHole(i, s.pos) || (s.fall != Fall::None && course.blown(i) && std::fabs(s.pos.x - c.x) < 0.8 * c.radius && c.covers(s.pos.x, s.pos.y)))) { lose(Gone::Pit, course, c.x); return; }
            }
            if (missed(s, course) || (course.under(s.pos.x, s.pos.y, s.pos.z) > 2.5 && !course.brinks().empty())) { lose(Gone::Pit, course, middleOf(s, course)); return; }  // or off the side of a piece
            if (s.fall != Fall::None && !course.fold.empty() && turnedAt(course, s.pos.x) > standsAt) { lose(Gone::Sky, course); return; }
        }
        if (omens() && stage_ == Hill) unsettle(s, riders, course, dt);
        if (stage_ == Hill && !zip(s, course, dt)) return;
        if (follows() && stage_ == Hill && !keepTo(s, course, dt)) { tell(s, riders); fail(Setback::OffTrack); return; }
        if (mission_.overAt > 0 && s.pos.x > mission_.overAt && overhead_ < 0) {
            overhead_ = 0;
            for (size_t k = 0; k < mission_.over.size(); ++k) riders.catchUp(ids_[size_t(mission_.over[k])], mission_.overTo - 9 * double(k), 4);
        }
        const double length_ = course.length;
        if (s.pos.x > length_) over_ = true;
        const bool points = mission_.finds && s.fall == Fall::None && s.pos.x > 20 && std::fabs(s.heading.x) > 0.6;
        idle_ = points && length(s.vel) < (pushes_ ? 3 : 0.4) ? idle_ + dt : 0;
        pushes_ = idle_ > 2 && idle_ < 4;
        if (idle_ > 6) idle_ = 0;
        const bool seeks = mission_.finds && stage_ == Hill;
        if (seeks && going_ < 0 && (s.pos.x > hut_.at.x - 13 || (duo && theirs_.stage >= Found) || (s.pos.x > hut_.at.x - 40 && length(s.vel) < 0.4 && s.fall == Fall::None && (stuck_ += dt) > 3))) { stuck_ = 0; go(Found); }
        double slowest = s.pos.x, theirs = length(s.vel) / ridePace * slow();
        if (!mission_.teaches.empty()) {
            if (!over_) school.update(s, length_ - s.pos.x > 75 && going_ < 0, dt, course.sample(s.pos.x, s.pos.y).surface.depth > 0.12);
            view_.close = school.close(); view_.look = school.look(); view_.side = school.side();
            view_.busy = school.busy();
        }
        if (duo) { if (theirs_.stage == int(stage_) && theirs_.far > 0 && theirs_.far < slowest) { slowest = theirs_.far; theirs = 7; } }
        else for (size_t i = 0; i < ids_.size(); ++i) if (mission_.cast[i].does == Cast::Learns) if (const Riders::Person* p = riders.person(ids_[i]); p && p->sim.s.pos.x < slowest) slowest = std::max(p->sim.s.pos.x, s.pos.x - 12);  // that one catches up by itself, and the player shouldn't lose the group over it
        while (size_t(stop_) < mission_.stops.size() && slowest > mission_.stops[size_t(stop_)] - 24) ++stop_;
        const double stop = size_t(stop_) < mission_.stops.size() ? mission_.stops[size_t(stop_)] : 1e9;
        int stands = 0, others = 0;
        for (size_t i = 0; i < ids_.size(); ++i) {
            Part* p = riders.partOf(ids_[i]);
            const Riders::Person* who = riders.person(ids_[i]);
            if (!p || !who) continue;
            const Cast& c = mission_.cast[i];
            // On the other side of the fold they take it slowly, or they'd be out of the picture before the player looked up.
            p->above = overhead_ >= 0 && s.pos.x < mission_.overAt + 175 && std::count(mission_.over.begin(), mission_.over.end(), int(i));
            if (p->above) { p->halt = false; p->pace = 1; p->edge = 0; p->speed = 2.6; continue; }
            if (seeks && c.does == Cast::Teaches && slowest > slipsAt) { slipAway(i, slowest, s.pos.x, riders); continue; }
            if (p->waits) { p->waits = follows() ? s.pos.x < c.from.at - c.lead && view_.time < 20 : view_.time < (c.does == Cast::Teaches ? 0.0 : 0.25 * double(i)); continue; }
            const double x = who->sim.s.pos.x;
            // Whoever is far behind, stuck in the trees or picking themselves up, is back on the run by the time anybody looks round.
            if (x < s.pos.x - 75 && x < slowest - 1 + (c.does == Cast::Learns ? 2 : 0) && length(s.vel) > 4 && s.fall == Fall::None) { riders.catchUp(ids_[i], s.pos.x - 48 - 3 * double(i), length(s.vel)); continue; }
            // Between trees nobody can pass. Whoever has dropped back is with them again where the trees hide it, further down or close behind.
            const double hidden = c.does == Cast::Learns || follows() ? s.pos.x - 11 : s.pos.x + 50 + 5 * double(i);
            if (course.trackHalf(x) < 4 && x < s.pos.x - 20 && length(s.vel) > 4 && s.fall == Fall::None && course.trackHalf(hidden) < 4) { riders.catchUp(ids_[i], hidden, length(s.vel)); continue; }
            // Nor is there room to brake on that track: told to wait, they slide on for 150 m. So once trees hide them they stand nearer, where trees hide them too.
            const double waitsAt = s.pos.x + 50 + 5 * double(i);
            if (!duo && c.does != Cast::Teaches && p->halt && course.trackHalf(x) < 4 && x > waitsAt + 12 && length(who->sim.s.vel) > 1 && course.trackHalf(waitsAt) < 4
                && screened(course, s.pos, who->sim.s.pos) && screened(course, s.pos, course.sample(waitsAt, course.trackCentre(waitsAt) + p->edge).point)) { riders.catchUp(ids_[i], waitsAt, 2); continue; }
            // Behind the player and out of sight, whoever has dropped back gets a little more out of every second.
            // Those who should be ahead of a quick one get a little of it in sight too, too little to be seen.
            const bool leads = c.does != Cast::Learns;
            p->pace = x > s.pos.x - 8 ? 1 + (leads ? 0.12 * part((s.pos.x + c.lead - x) / 10) : 0) : 1.12 + (leads ? 0.33 : 0.18) * part((s.pos.x - 8 - x) / 25);
            // One line each through the quick turns, the same one between trees, and on the wide face they leave the rough half to whoever wants it.
            const double half = course.trackHalf(x), own = half > 26 ? 3.5 + 3.6 * double(i) : half < 4 ? 0.02 : half < 12.5 ? 0.55 * c.from.aside : 0;
            const double most = half < 4 ? std::min(c.speed, 7.6) : half < 12.5 ? std::min(c.speed, omens() && isNext(i, s.pos.x) ? 14.0 : 11.0) : half > 26 && x > s.pos.x ? std::min(c.speed, std::max(5.0, theirs + 1)) : c.speed;  // it takes them long to stop on something steep
            if (omens() && isNext(i, s.pos.x)) p->pace = 1 + 0.4 * part((16 + 1.1 * length(s.vel) - x + s.pos.x) / 12);
            p->edge = own;
            if (follows()) {  // one after the other behind the player
                const double gap = x - s.pos.x;
                p->speed = std::max(2.5, std::min(most, theirs + 0.35 * (c.lead - gap)));
                p->halt = p->halt ? gap > c.lead - 1 : gap > 0.5 * c.lead;
                if (gap > 0.35 * c.lead && length(who->sim.s.vel) > 0.8 * length(s.vel)) riders.drawUp(ids_[i], dt);  // nobody rides past, whatever it takes
                continue;
            }
            if (c.does == Cast::Learns) {  // with the player
                const double gap = x - s.pos.x;
                p->speed = std::max(2.5, std::min(most, length(s.vel) / ridePace + 0.3 * (2 - gap) + (gap < 2 ? 1 : 0)));
                p->halt = p->halt ? gap > 12 : gap > 20;
                continue;
            }
            ++others;
            const double keeps = omens() && isNext(i, s.pos.x) ? 14 + 1.1 * length(s.vel) : c.lead;
            const double gap = x - slowest, limit = keeps + (half > 26 ? 14 : 34), here = stop - 2.5 * double(i);
            p->speed = std::max(2.5, std::min(most, theirs + 0.25 * (keeps - gap) + (gap < keeps ? 1 : 0)));
            const bool held = x > here && (p->halt || gap > 42);     // at the junction, with the slower one still well above it
            p->halt = held || (p->halt ? gap > keeps + 10 : gap > limit);
            if (half < 26 && (p->halt || (x > here - 38 && gap > 30))) p->edge = (c.from.aside < 0 ? -1 : 1) * std::max(2.0, half - 2.6 - 0.5 * double(i % 3));  // out of the way
            if (seeks && x > hut_.at.x - 30 - 2.5 * double(i)) { p->halt = true; p->edge = -4 - 1.6 * double(i); }  // out of the trees, they stop and stare
            stands += p->halt && length(who->sim.s.vel) < 0.8;
        }
        const bool all = others > 0 && 2 * stands > others;
        still_ = all ? still_ + dt : 0;
        if (still_ > 1.2 && !view_.waiting) ++view_.waited;
        view_.waiting = still_ > 1.2;
        view_.falls = falls_;
        const bool both = !duo || theirs_.stage == Foot || theirs_.down;
        if (over_ && going_ < 0 && both) go(Foot);
        if ((told_ -= dt) > 0) return;
        told_ = 0.1;
        tell(s, riders);
    }

    // Whether at least two grown trees stand between two places, branches included.
    static bool screened(const Course& course, const Vec3& from, const Vec3& to) {
        const double dx = to.x - from.x, dy = to.y - from.y, all = dx * dx + dy * dy;
        int between = 0;
        for (const Feature& f : course.features) {
            if (f.kind != Feature::Trunk || f.young) continue;
            const double tx = 0.5 * (f.x0 + f.x1) - from.x, ty = 0.5 * (f.y0 + f.y1) - from.y, along = (tx * dx + ty * dy) / std::max(1.0, all);
            if (along > 0 && along < 1 && std::hypot(tx - along * dx, ty - along * dy) < 1.2 && ++between == 2) return true;
        }
        return false;
    }

    // Land whose sides close from behind (Fold::zips). Like an avalanche it keeps close to whoever it is after, and it never opens again.
    // False once it has them.
    double closes_ = 0;                    // m/s
    bool shuts_ = false;                   // it has begun
    static constexpr double shutPace = 17, shutClose = 33, shutFrom = 65, shutGains = 3;  // m/s in the ride's own time, m behind them that it keeps, and that it begins, and m/s that it gains on whoever is down
    bool zip(const State& s, const Course& course, double dt) {
        for (const Fold& f : course.folds()) if (f.zips) {
            const double from = f.curl.first(), to = f.curl.last();
            double& at = course.fold.shut;
            if (!shuts_) { if (s.pos.x < from - 8) return true; shuts_ = true; at = s.pos.x - shutFrom; closes_ = 0.8 * length(s.vel); }
            const double gap = s.pos.x - at, pace = shutPace * ridePace * (school.level == Helper::Beginner ? 0.55 : school.level == Helper::Medium ? 0.82 : 1);
            const double band = std::max(0.7, std::min(1.8, 1 + (gap - shutClose) / 50)), up = s.fall != Fall::None ? 0.5 : 0.4 + 0.6 * part(length(s.vel) / (0.6 * pace));
            behind_ = s.pos.x > to - 6 ? 1e9 : gap;
            // Nobody gets away from it by speed alone, and a body slides down there faster than anybody rides.
            const double goes = std::max(0.0, s.vel.x), wants = s.fall != Fall::None ? std::max(pace * band * up, goes + shutGains) : std::max(pace * up, 0.97 * goes) * band;
            closes_ += (wants - closes_) * (1 - std::exp(-dt / 0.6));
            at = std::min(at + closes_ * dt, to - 4);  // it ends where the clearing begins
            if (gap > 1.5 || s.pos.x > to - 6) return true;
            trips_ = s.fall == Fall::None;
            fail(Setback::Caught);
            view_.result = "It closed on you.";
            return false;
        }
        return true;
    }

    bool teaching() const { return (mission_.school || !mission_.teaches.empty()) && stage_ == Hill && running(); }
    // ---------- an avalanche ----------
    // They stand at the top while a scene goes on, and it comes loose there (`act throw`, `act break`, `act run`). When that scene
    // is over, or there is none, it is behind the player and everybody rides. At the bottom they come in and it lies down.
    enum Cue { Landed = 1, Loose = 2, In = 3, Lit = 4, Out = 5 };  // as in Mission::cues
    static constexpr double flight = 1.7;  // s that the gem is in the air
    Vec3 rest_;                            // where they came to a stop, and whether they have
    bool rests_ = false;
    bool regular_ = false, rode_ = false;  // they are drawn regular though they ride goofy, and they came riding into this scene
    bool after_ = false;                   // the last scene was the one at the end
    int rodeAt_ = 0;                       // the picture they last rode in
    Vec3 stood_;                           // where they were in it
    double push_ = 0;                      // m/s they set off with, for one step
    bool let_ = false;                     // they are on their way
    double flown_ = -1, lit_ = -1, took_ = -1, shown_ = -1;  // s since the throw, since the light came on, since the hand went for it and since it is out, or -1
    rider::Animator::Offer offer_;
    double gap_ = 0;                       // m that it is behind
    int caught_ = 0;                       // how often
    Vec3 hand_;                            // that the gem leaves

    bool chased() const { return mission_.avalanche.head > 0; }
    // The player stands still for the scene at the top.
    bool holds() const { return chased() && stage_ == Hill && view_.active && !let_; }
    bool asks(const std::string& word) const {
        const auto& all = mission_.acts;
        const auto now = std::find_if(all.begin(), all.end(), [&](const char* w) { return act == w; });
        return now != all.end() && now >= std::find_if(all.begin(), all.end(), [&](const char* w) { return word == w; });
    }
    // Everybody in their place: at the top as the mission says, and in a row at the bottom.
    void muster(const Cast& c, Part& p, Vec3& at, const Course& course) const {
        if (stage_ == Hill) { p.turned = 1; p.gazes = true; p.eyes = {mission_.from.at, course.trackCentre(mission_.from.at), course.height(mission_.from.at, course.trackCentre(mission_.from.at)) + 1.5}; return; }  // in a loose ring, looking at the two
        if (loops() || (moved_ && stage_ == Foot)) {  // where they stood before they left, all looking down the hill
            static constexpr double stand[][2] = {{5.5, 4.4}, {-4, 0}, {3.0, -5.6}, {1.6, 6.8}, {6.6, -2.9}, {4.0, 8.6}};
            const size_t i = std::min<size_t>(5, size_t(&c - mission_.cast.data()));
            const double x = foot() + stand[i][0], down = moved_ ? foot() + 100 : mission_.loops;
            at = {x, course.trackCentre(x) + (c.does == Cast::Learns ? -beside : stand[i][1]), 0};
            p.gazes = p.stands = p.waits = true;
            p.eyes = {down, course.trackCentre(down), course.height(down, course.trackCentre(down)) + 1};
            return;
        }
        if (c.does == Cast::Learns) {
            at = {foot() - inFrom - 1.2, course.trackCentre(foot() - inFrom) - beside, 0};
            p.waits = p.stands = false; p.speed = inPace; p.weave = 0; p.aside = -beside;
            return;
        }
        if (follows()) {  // round the tree that the tracks end at, looking up at what hangs there
            static constexpr double ring[][2] = {{3.4, 4.6}, {0, 0}, {5.4, -2.2}, {1.2, -4.0}, {0.4, 5.6}, {6.4, 4.6}};
            const size_t i = std::min<size_t>(5, size_t(&c - mission_.cast.data()));
            const double x = foot() + ring[i][0];
            at = {x, course.trackCentre(x) + ring[i][1], 0};
            p.turned = 1; p.gazes = p.stands = true;
            p.eyes = tree(course);
            return;
        }
        static constexpr double row[][2] = {{4.5, 3.6}, {0, 0}, {6.2, 5.8}, {5.4, 8.2}, {7.0, 10.4}, {6.0, 12.8}};
        const size_t i = std::min<size_t>(5, size_t(&c - mission_.cast.data()));
        const double x = foot() + row[i][0], up = foot() - 90;
        at = {x, course.trackCentre(x) + row[i][1], 0};
        p.turned = 1; p.gazes = true;  // back up at what is left of it
        p.stands = true;
        p.eyes = {up, course.trackCentre(up), course.height(up, course.trackCentre(up)) + 6};
    }
    static double fleeing(const Cast& c, double half) { return std::max(2 - half, std::min(half - 2, c.from.aside * (half > 18 ? 1.3 : half < 11 ? 0.7 : 1))); }
    Vec3 gemTo(const Course& course) const {
        const Mission::Avalanche& a = mission_.avalanche;
        const Spot& by = a.thrower >= 0 ? mission_.cast[size_t(a.thrower)].from : mission_.from;
        const double x = by.at + a.into.x, y = course.trackCentre(by.at) + by.aside + a.into.y;
        return {x, y, course.height(x, y) + a.into.z};
    }
    void ready(const State& s, Riders& riders, const Course& course) {
        view_.spot = gemTo(course);
        if (searching()) search_.update(0, ids_, mission_, seat, riders, course);
        if (stage_ == Foot) {
            Slide& it = course.slide;
            it.loose(course.length - 74);
            it.speed = 9; it.power = 1; it.clock = 60; it.arms = 8; it.watched = true;
            if (searching()) { it.loose(course.length - Search::back - 14); it.speed = 0.8; it.lies = 0.8; it.power = 0.6; it.clock = 60; it.arms = 4; it.watched = true; }
        }
    }
    // The ride begins, with the snow where it has to be by now.
    void release(const State& s, const Course& course) {
        let_ = true;
        course.gem = {};
        Slide& it = course.slide;
        const double clock_ = it.clock, rolled = it.rolled;
        it.loose(s.pos.x - mission_.avalanche.head);
        it.clock = clock_; it.rolled = rolled; it.power = 1; it.speed = 8;
        view_.cue = Loose;
        push_ = std::max(length(s.vel), 5.5 * ridePace);
    }
    void chase(const State& s, Riders& riders, const Course& course, double dt) {
        push_ = 0;
        if (s.fall != Fall::None) trips_ = false;
        course.slide.step(dt);
        gap_ = s.pos.x - course.slide.front;
        behind_ = stage_ == Hill && !holds() && course.slide.on ? gap_ : 1e9;
        if (stage_ == Foot) { comeIn(s, riders, course, dt); return; }
        if (view_.failed) {  // over them, and on
            course.slide.watched = true;
            course.slide.speed = gap_ > -7 ? std::max(course.slide.speed, length(s.vel) + 5 + std::max(0.0, gap_)) : course.slide.speed * std::exp(-dt / 1.6);
            return;
        }
        if (holds()) { watch(s, riders, course, dt); return; }
        view_.time += dt;
        const bool fell = s.fall != Fall::None;
        if (fell && !down_) { ++falls_; ++spills_; }
        down_ = fell;
        far_ = std::max(0, int(s.pos.x));
        if (s.pos.x > course.length) over_ = true;
        if (missed(s, course)) {
            view_.status.clear();
            lose(Gone::Pit, course, middleOf(s, course));
            return;
        }
        follow(s, course, dt);
        flee(s, riders, course, dt);
        if (!over_ && s.pos.x < course.slide.at(s.pos.y - course.trackCentre(s.pos.x), course.trackHalf(s.pos.x)) - 3) {
            ++caught_;
            trips_ = !fell;
            course.slide.speed = std::max(course.slide.speed, 9.0);
            tell(s, riders);
            fail(Setback::Caught);
            view_.status.clear();
            return;
        }
        // With two, whoever is down first waits for the other.
        if (over_ && (!duo || theirs_.stage == Foot || (theirs_.stage == Hill && theirs_.down))) go(Foot);
        if ((told_ -= dt) <= 0) { told_ = 0.1; tell(s, riders); }
    }
    // At the top.
    void watch(const State& s, Riders& riders, const Course& course, double dt) {
        const Mission::Avalanche& a = mission_.avalanche;
        if (act.empty()) { release(s, course); setOff(riders); return; }
        const Riders::Person* by = a.thrower >= 0 ? riders.person(ids_[size_t(a.thrower)]) : nullptr;
        if (asks("hold") && by) {  // it lies in their open hand, until that goes back for the throw
            if (Part* p = riders.partOf(by->id)) { p->offer = flown_ < 0 && !asks("throw") ? rider::Animator::Offer{1, 0.8, 1} : rider::Animator::Offer{}; if (flown_ < 0) p->gazes = true, p->eyes = course.gem.shown ? course.gem.at : by->sim.s.pos + Vec3{0, 0, 1.3}; }
            if (flown_ < 0) {
                course.gem.held = 1;
                course.gem.at = view_.spot = hand_ = carried(course.gem, by->animator, by->sim.s);
                course.gem.held = 0;
                course.gem.shown = true;
            }
        }
        if (asks("throw") && flown_ < 0) {
            flown_ = 0;
            if (!course.gem.shown) hand_ = (by ? by->sim.s.pos : s.pos) + Vec3{0.2, 0.3, 1.9};
        }
        if (flown_ >= 0) {
            flown_ += dt;
            const double t = part((flown_ - 0.25) / flight);  // the arm goes first
            course.gem.shown = t < 1;
            course.gem.at = hand_ + (gemTo(course) - hand_) * t + Vec3{0, 0, 4 * 6.5 * t * (1 - t) + 0.75 * std::sin(3.14159265 * std::min(1.0, flown_ / 0.5))};  // up over the shoulder and away
            course.gem.turned = 5 * flown_;
            view_.spot = course.gem.at;
            if (Part* p = by ? riders.partOf(by->id) : nullptr) p->eyes = course.gem.at;
            if (t >= 1 && view_.cue < Landed) view_.cue = Landed;
        }
        if (asks("break")) {
            Slide& it = course.slide;
            if (!it.on) { it.loose(a.breaks); it.arms = 5; }
            // It runs up to where it can chase them from, and creeps on from there for as long as somebody takes to read.
            const double left = s.pos.x - a.head - 14 - it.front;
            it.watched = true;
            it.speed = std::min({26.0, 9 * it.clock, std::max(1.2 * part(left / 3), 0.55 * left)});
            if (it.clock > 1.4 && view_.cue < Loose) view_.cue = Loose;
            const double y = course.trackCentre(std::max(0.0, it.front));
            for (int id : ids_) if (Part* p = riders.partOf(id); p && p->waits) { p->turned = 1; p->gazes = true; p->eyes = {it.front, y, course.height(it.front, y) + 4}; }
        }
        if (asks("run")) { setOff(riders); flee(s, riders, course, dt); }
        if ((told_ -= dt) <= 0) { told_ = 0.1; tell(s, riders); }
    }
    void setOff(Riders& riders) const {
        for (int id : ids_) if (Part* p = riders.partOf(id); p && p->waits) { p->waits = p->stands = p->gazes = false; p->turned = 0; }
    }
    // It comes at one pace, that of somebody who takes it a little slow, and waits for nobody (Josh, 2026-12-29). So a fall costs what
    // it takes to get up, and only whoever has ridden well has that much to spend.
    void follow(const State& s, const Course& course, double dt) {
        const Mission::Avalanche& a = mission_.avalanche;
        Slide& it = course.slide;
        const double pace = a.pace * ridePace * (school.level == Helper::Beginner ? a.soft : school.level == Helper::Medium ? a.middling : 1);
        double want = pace;
        if (over_) want = std::min(want, std::max(0.0, course.length - 40 - it.front));  // it runs out of hill
        it.speed += (want - it.speed) * (1 - std::exp(-dt / 0.7));
        it.watched = down_;
        // In the woods on both sides it is ahead of them, where somebody who looks down the hill sees it.
        const double reach = std::max(0.0, std::min(80.0, gap_ + 17 + 9 * std::sin(0.55 * it.clock) + 4 * std::sin(1.31 * it.clock)));
        it.arms += (reach - it.arms) * (1 - std::exp(-dt / 0.9));
    }
    // Everybody a little ahead, each by as much as they like, and on their own side.
    void flee(const State& s, Riders& riders, const Course& course, double dt) {
        const double theirs = length(s.vel) / ridePace;
        for (size_t i = 0; i < ids_.size(); ++i) {
            Part* p = riders.partOf(ids_[i]);
            const Riders::Person* who = riders.person(ids_[i]);
            if (!p || !who) continue;
            const Cast& c = mission_.cast[i];
            const double x = who->sim.s.pos.x, gap = x - s.pos.x;
            // One is lost: goes down in front of the player, and once they are out of sight behind the snow has them.
            if (const double from = mission_.from.at + mission_.avalanche.loses; let_ && int(i) == mission_.avalanche.lost && std::max(x, s.pos.x) > from) {
                if (x > from) riders.trip(ids_[i]);
                if (who->sim.s.fall != Fall::None) riders.slowDown(ids_[i], 0.9, dt);
                p->lies = p->halt = true;
                if (gap < -12) { riders.dismiss(ids_[i]); ids_[i] = -1; }
                continue;
            }
            // Nobody is lost to it: whoever fell or dropped back is on their way again close behind the player, out of sight.
            if (let_ && gap < -26 && theirs > 4 && !down_) { riders.catchUp(ids_[i], s.pos.x - 13 - 2 * double(i), length(s.vel) + 1.5); continue; }
            p->pace = gap > -5 ? 1 + 0.12 * part((c.lead - gap) / 12) : 1.4;
            p->edge = fleeing(c, course.trackHalf(x));
            p->speed = std::max(let_ ? 4.0 : 6.5, std::min(c.speed, theirs + 0.25 * (c.lead - gap) + (gap < c.lead ? 1.5 : 0)));
            // The steep parts carry them off faster than they mean to go, away from somebody slow: they lose a little of it, too little to be seen.
            if (let_ && gap > c.lead + 15 && length(who->sim.s.vel) > length(s.vel)) riders.slowDown(ids_[i], 0.35, dt);
            p->halt = let_ && gap > c.lead + 45;
        }
    }
    // Down, and it lies still. Then the light, in the jacket of whoever is player 1.
    void comeIn(const State& s, Riders& riders, const Course& course, double dt) {
        course.slide.speed *= std::exp(-dt / 2.2);
        course.slide.lies += (1 - course.slide.lies) * (1 - std::exp(-dt / 2.2));
        course.slide.arms += (3 - course.slide.arms) * (1 - std::exp(-dt / 3));
        const Riders::Person* mate = nullptr;
        for (size_t i = 0; i < ids_.size(); ++i) if (mission_.cast[i].does == Cast::Learns) {
            mate = riders.person(ids_[i]);
            if (Part* p = riders.partOf(ids_[i]); p && mate && !searching() && mate->sim.s.pos.x > foot() - 7) { p->halt = true; riders.drawUp(ids_[i], dt); }
        }
        if (searching()) {
            int asked = 0;
            for (int i = 0; i < Search::Free; ++i) if (asks(Search::acts[i])) asked = i + 1;
            if (!act.empty()) told_scene_ = true; else if (told_scene_) asked = Search::Free;  // skipped: they have got them out all the same
            search_.update(asked, ids_, mission_, seat, riders, course);
        }
        const Vec3 mates = mate ? mate->sim.s.pos : Vec3{s.pos.x, s.pos.y + (seat == 1 ? beside : -beside), s.pos.z};
        mate_at_ = mates + Vec3{0, 0, 1.2};
        const Vec3 chest = (seat == 1 ? mates : s.pos) + s.up * 1.12;
        view_.spot = searching() && lit_ < 0 ? search_.there + Vec3{0, 0, 0.1} : chest;
        const Riders::Person* one = seat == 1 ? mate : nullptr;
        const State& holder = one ? one->sim.s : s;
        view_.holder = seat == 1 ? mates : s.pos;
        const bool goofy = one ? one->animator.goofy : school.goofy && !regular_;
        const Vec3 toes = cross(holder.up, holder.heading) * (goofy ? -1 : 1);
        view_.faces = searching() ? squarely(holder, goofy) : chestWay(holder, goofy);
        if (view_.cue < In && length(s.vel) < 0.4 && (!mate || length(mate->sim.s.vel) < 0.5)) view_.cue = In;
        if (lit_ < 0 && asks("glow")) lit_ = 0;
        if (lit_ < 0) return;
        lit_ += dt;
        course.gem.at = chest;
        course.gem.glow = part(lit_ / 2.6) * (1 - 0.15 * (0.5 + 0.5 * std::sin(lit_ * 9)) * part(1 - (lit_ - 2.6) / 3));  // it flutters at first
        for (size_t i = 0; i < ids_.size(); ++i) if (Part* p = riders.partOf(ids_[i]); p && lit_ > 1.6 + 0.4 * double(i)) { p->gazes = true; p->eyes = chest; }  // one after the other they see it
        if (lit_ > 2.8 && view_.cue < Lit) view_.cue = Lit;
        if (took_ < 0 && asks("take")) took_ = 0;
        if (took_ < 0) return;
        // One picture with the hand in the front pocket, and one with it out on a flat palm (Poses.h). Only the light moves by itself.
        took_ += dt;
        if (shown_ < 0 && asks("show")) shown_ = 0;
        if (shown_ >= 0) shown_ += dt;
        const bool out = shown_ >= 0;
        offer_ = {1, out ? 1.0 : 0.0, out ? 1.0 : 0.0};
        Gem& gem = course.gem;
        gem.held = gem.shown = out;
        gem.turned = 0.35;
        if (one) {  // in the other copy's game it is the partner who does it, and the gem follows their hand
            for (size_t i = 0; i < ids_.size(); ++i) if (mission_.cast[i].does == Cast::Learns) if (Part* p = riders.partOf(ids_[i])) p->offer = offer_;
            gem.at = carried(gem, one->animator, holder);
            gem.held = 0;
        }
        view_.spot = chest + (toes * 0.62 + s.up * 0.12) * offer_.out;
        for (int id : ids_) if (Part* p = riders.partOf(id); p && p->gazes) p->eyes = view_.spot;
        if (shown_ > 1) view_.cue = Out;
    }

    int next() const { return moved_ && going_ == Foot ? int(Foot) : view_.passed || going_ < 0 ? (view_.passed ? first() : int(stage_)) : going_; }
    int first() const { return mission_.lift > 0 ? Chair : Hill; }
    // For where the camera looks, their name hangs and eyes meet theirs. Grown-ups are all alike there, as the shots were set up with them.
    static double sizeOf(const Riders::Person& p) { return p.outfit.child() ? p.outfit.tall : 1; }
    // Which way somebody's chest looks, a little toward the nose. They may have stopped with their back to the valley.
    static Vec3 chestWay(const State& s, bool goofy) { return cross(s.up, s.heading) * (goofy ? -0.97 : 0.97) + s.heading * 0.26; }
    // On foot there is no board to stand across, so it is straight ahead of them.
    static Vec3 squarely(const State& s, bool goofy) { return cross(s.up, s.heading) * (goofy ? -1.0 : 1.0); }
    bool loops() const { return mission_.loops > 0; }
    bool moved_ = false;                   // the ground was swapped under them, see Mission::top
    const Mission& onto() const { for (const Mission& m : missions()) if (!std::strcmp(m.key, mission_.top)) return m; return mission_; }
    double foot() const { return moved_ ? onto().from.at + 6 : loops() ? mission_.from.at + 14 : levelOf(mission_.course).layout().length + 14; }  // past the line, where it gets flatter
    void fresh() { gone.clear(); behind_ = 1e9; wants_ = Gone::Nothing; stage_ = Stage(first()); going_ = -1; cover_ = 0; moved_ = false; runs_ = falls_ = caught_ = spills_ = 0; ridden_ = 0; mate_ = {}; school.follow(mission_.teaches); theirs_ = {}; top_ = true; }
    // Everybody is put in their places.
    void gather(double ran) {
        if (mission_.outing && stage_ == Hill) school.begin(); else school.again();  // from the top
        over_ = false;
        view_.time = (stage_ == Hill && !top_ && mission_.school) || stage_ >= Foot ? ran : 0;  // laps of a lesson count on, but an outing from the top starts over
        view_.chair = stage_ == Chair;
        view_.welcome = (mission_.school || mission_.lift > 0) && stage_ == Hill && top_;
        view_.moves = mission_.school ? school.count() : 0;
        off_ = 0;
        bare_ = 0.5;
        mate_.left = 0; mate_.pace = 1; mate_.wait = 5;
        if (stage_ == Hill && chased()) falls_ = 0;  // every try is its own
        if (stage_ == Hill) { ++runs_; if (runs_ > 1 && mission_.school) view_.lesson = "again"; }
        if (stage_ == Chair) view_.lesson = "chair";
        view_.cover = cover_;
    }
    void go(Stage to) { if (going_ < 0) going_ = to; }

    void teach(const State& s, Riders& riders, double dt) {
        if (stage_ == Chair) {
            // Up out of the chair, and to where everybody stands. The lift slides them off for 1.4 s, and the paper is down by
            // then, so the player is never given the ride for a moment only to lose it again.
            off_ = s.seated ? 0 : off_ + dt;
            if (off_ > 0.8) go(Hill);
        } else {
            const double left = levelOf(mission_.course).layout().length - s.pos.x;
            if (left < 0) over_ = true;
            if (!over_) school.update(s, left > 75 && going_ < 0, dt);  // what they know at the line is what the other copy hears
            learnAlong(s, riders, left, dt);
            lead(s, riders);
            // With two, whoever is down first waits for the other, unless that one has already gone on.
            const bool went = theirs_.run > runs_ || theirs_.stage == Foot, both = !duo || went || (theirs_.run == runs_ && theirs_.stage == Hill && theirs_.down);
            if (over_ && going_ < 0 && both) {
                const bool all = school.finished() && (!duo || theirs_.knows) && !(duo && theirs_.run > runs_);
                if (all) mate_.learned = school.shows();
                go(all ? Foot : Hill);
            }
            view_.close = school.close(); view_.look = school.look(); view_.side = school.side();
        }
        if ((told_ -= dt) > 0) return;
        told_ = 0.1;
        tell(s, riders);
    }
    // The partner is slowed as well when it is their turn, for as long as it takes to see them at it. Never while the player is.
    void learnAlong(const State& s, Riders& riders, double left, double dt) {
        Part* mate = nullptr;
        const Riders::Person* p = nullptr;
        for (size_t i = 0; i < ids_.size(); ++i) if (mission_.cast[i].does == Cast::Learns) { mate = riders.partOf(ids_[i]); p = riders.person(ids_[i]); }
        if (!mate || !p) return;
        const bool rides = p->doing == Riders::Doing::Ride && length(p->sim.s.vel) > 2, seen = flat(p->sim.s.pos - s.pos) < 45;
        if (mate_.left > 0) {
            if ((mate_.left -= dt) <= 0) { ++mate_.learned; mate_.wait = 5; }
        } else if ((mate_.wait -= dt) <= 0 && mate_.learned < school.shown() && school.slow() > 0.95 && rides && seen && left > 40) mate_.left = 3.6;
        mate_.pace += std::max(-1.6 * dt, std::min(1.3 * dt, (mate_.left > 0 ? School::slowest : 1) - mate_.pace));
        mate->pace = mate_.pace;
        const School::Look at = school.lookOf(mate_.learned);
        mate->learns = mate_.left <= 0 ? Part::Nothing : at == School::Body ? Part::Lean : at == School::Board ? Part::Nothing : Part::Edge;  // a pilot steers by how the board answers
    }
    // Where everybody means to be: the teacher a little ahead, the partner beside, and the rest on their way down.
    void lead(const State& s, Riders& riders) const {
        const double theirs = length(s.vel) / ridePace * school.slow();
        for (size_t i = 0; i < ids_.size(); ++i) {
            Part* p = riders.partOf(ids_[i]);
            const Riders::Person* who = riders.person(ids_[i]);
            if (!p || !who) continue;
            const Cast& c = mission_.cast[i];
            if (p->waits) { p->waits = view_.time < (c.does == Cast::Teaches ? 0.0 : c.does == Cast::Learns ? 0.4 : 1.5 + 1.3 * double(i)); continue; }
            const double gap = who->sim.s.pos.x - s.pos.x;  // above 0 while they are below the player
            if (c.does == Cast::Joins) continue;
            const double near = c.does == Cast::Teaches ? 11 : 2, far = c.does == Cast::Teaches ? 30 : 20;
            p->speed = std::max(2.5, std::min(c.speed, theirs + 0.3 * (near - gap) + (gap < near ? 1 : 0)));
            p->halt = p->halt ? gap > 0.6 * far : gap > far;
        }
    }
    void finish(const State& s, const Riders& riders) {
        view_.passed = true;
        view_.stars = std::max(1, 3 - falls_ / 2);
        if (chased()) { view_.result = caught_ == 0 ? "It never caught you." : caught_ == 1 ? "It caught you once." : "It caught you " + std::to_string(caught_) + " times."; view_.result += " Down in " + clock(ridden_) + "."; view_.stars = std::max(1, 3 - caught_ - falls_ / 2); }
        else if (mission_.outing) view_.result = "Down in " + clock(ridden_) + ".";
        else view_.result = (runs_ == 1 ? std::string("One run") : std::to_string(runs_) + " runs") + (falls_ == 0 ? " and no falls." : falls_ == 1 ? " and 1 fall." : " and " + std::to_string(falls_) + " falls.");
        tell(s, riders);
    }
    void tellClass() {
        view_.learned = school.learned(); view_.moves = school.count();
        view_.progress = school.progress(); view_.good = school.good();
        view_.brief.clear(); view_.warning.clear(); view_.status.clear();
        if (!teaching()) return;
        view_.brief = over_ && going_ < 0 ? "You're down first. Hang on for the other one." : school.finished() && school.brief().empty() ? "That's everything. Ride down to the others." : school.brief();
        view_.warning = school.fix();
        if (school.finished()) view_.lesson = "learned";
        else if (*school.key()) view_.lesson = school.key();
    }

    // The same on the way down with a group, where it comes and goes.
    void tellWay() {
        view_.brief.clear(); view_.warning.clear();
        view_.lesson.clear();
        view_.progress = 0; view_.good = false;
        if (!teaching()) return;
        view_.brief = school.brief(); view_.warning = school.fix(); view_.lesson = school.said();
        view_.progress = school.progress(); view_.good = school.good();
    }

    // On ones or on twos.
    void move(Riders& riders) const {
        for (size_t i = 0; i < ids_.size(); ++i) if (Part* p = riders.partOf(ids_[i])) p->ones = mission_.cast[i].twos ? 2 : view_.ones;
        for (const Extra& e : extras_) if (Part* p = riders.partOf(e.id)) p->ones = view_.ones;
    }

    static double part(double v) { return std::max(0.0, std::min(1.0, v)); }
    static double flat(const Vec3& v) { return std::hypot(v.x, v.y); }
    static int lineOf(const char* name) {
        if (name) for (size_t i = 0; i < theMountain().trails.size(); ++i) if (theMountain().trails[i].name == name) return int(i);
        return -1;
    }
    // A spot on the map, and the way down from it.
    static Vec3 place(const Spot& spot, CourseId id, Vec3& way) {
        if (id == CourseId::Mountain) {
            const int line = lineOf(spot.line);
            if (line < 0) { way = {1, 0, 0}; return {spot.at, spot.aside, 0}; }
            Vec3 at;
            theMountain().dropAt(line, int(spot.at), at, way);
            const double l = std::max(1e-6, flat(way));
            way = way * (1 / l);
            return at + Vec3{-way.y, way.x, 0} * spot.aside;
        }
        const Layout l = levelOf(id).layout();
        way = {1, l.line(spot.at + 1) - l.line(spot.at), 0};
        return {spot.at, (spot.at <= 0 ? l.startY : l.line(spot.at)) + spot.aside, 0};
    }
    // Clear of the trees and of whoever comes down the line.
    static Vec3 besideTrees(const Course& c, const Vec3& at) {
        Vec3 best = at;
        double least = 1e9;
        for (double x = -14; x <= 6; x += 1) for (double y = -7; y <= 7; y += 1) {
            const Vec3 p = at + Vec3{x, y, 0};
            const Mountain::Near n = c.mountain ? c.mountain->nearest(p.x, p.y, 8) : Mountain::Near{};
            double off = 9;
            if (n.trail >= 0) { const auto& q = c.mountain->trails[size_t(n.trail)].points[size_t(n.point)]; off = std::hypot(q.x - p.x, q.y - p.y); }
            const double cost = std::hypot(x, y) + 8 * std::max(0.0, 2.6 - off);
            if (cost < least && c.clear(p.x, p.y, 1)) { least = cost; best = p; }
        }
        return best;
    }

    Vec3 endOf(const Course& course) const {
        Vec3 way;
        if (course.mountain) return place(mission_.to, course.id, way);
        return {mission_.to.at > 0 ? mission_.to.at : course.length, 0, 0};
    }
    // Whether somebody at `at` has got to the end.
    bool there(const Vec3& at) const {
        if (mission_.course != CourseId::Mountain) return at.x > end_.x;
        return mission_.to.line && std::hypot(at.x - end_.x, at.y - end_.y) < 14;
    }

    // The tracks they all made when they left, down to where there is nobody.
    void layOwn(Riders& riders, const Course& course) const {
        riders.trails.clear();
        const Tuning tune;
        for (int k = 0; k < 7; ++k) {
            const Cast* c = k > 0 && size_t(k) <= mission_.cast.size() ? &mission_.cast[size_t(k) - 1] : nullptr;
            if (k > 0 && !c) break;
            const int id = c && ids_[size_t(k) - 1] >= 0 ? ids_[size_t(k) - 1] : Riders::player;
            Vec3 last, turned{1, 0, 0};
            bool any = false;
            const double aside = c ? c->from.aside : 0, from = foot() + 5 + (c ? 0.4 * std::fabs(aside) : 0), to = mission_.loops - 1.3 * ((k * 3) % 5);
            for (double x = from; x < to; x += 0.5) {
                const double half = course.trackHalf(x), lane = std::max(-0.5 * half, std::min(0.5 * half, aside));
                step(riders, course, tune, id, {x, course.trackCentre(x) + lane + std::min(1.4, 0.16 * half) * std::sin((x - from) / (6.5 + 0.5 * k) + 1.7 * k) * part((x - from) / 12), 0}, last, turned, any);
            }
            riders.trails.taper(id, 7);
        }
    }
    // Tracks of somebody who has been here, as a rider of no great skill would leave them.
    void layTracks(Riders& riders, const Course& course) const {
        const Tuning tune;
        Vec3 last, turned{1, 0, 0};
        bool any = false;
        for (const Mission::Tracks& t : mission_.tracks) {
            const int line = lineOf(t.line);
            if (line < 0) continue;
            const Trail& trail = theMountain().trails[size_t(line)];
            const auto& p = trail.points;
            for (double at = t.from; at < std::min(t.to, double(p.size()) - 2); at += 0.5) {
                const size_t i = size_t(at);
                const double k = at - double(i), wide = trail.groomed ? 3.5 : 0.25, dx = p[i + 1].x - p[i].x, dy = p[i + 1].y - p[i].y, l = std::max(1e-6, std::hypot(dx, dy));
                const double ends = part((at - t.from) / 40) * part((t.to - at) / 40), off = wide * ends * std::sin(at / 7);
                step(riders, course, tune, ids_[size_t(t.who)], {p[i].x + dx * k - dy / l * off, p[i].y + dy * k + dx / l * off, 0}, last, turned, any);
            }
        }
    }
    void step(Riders& riders, const Course& course, const Tuning& tune, int who, const Vec3& to, Vec3& last, Vec3& turned, bool& any) const {
        // From one line to the next they rode straight.
        const double gap = any ? flat(to - last) : 0;
        const int n = std::max(1, int(gap / 0.45));
        for (int i = 1; i <= n; ++i) {
            const Vec3 at = any ? last + (to - last) * (double(i) / n) : to;
            const Ground g = course.sample(at.x, at.y);
            State s;
            const Vec3 way = any && gap > 1e-6 ? (to - last) * (1 / gap) : turned;
            s.pos = g.point; s.up = g.normal;
            s.heading = onPlane(way, g.normal);
            s.heading = s.heading * (1 / std::max(1e-6, length(s.heading)));
            s.vel = s.heading * 6;
            s.edge = 0.6; s.slipAngle = 0.45;  // scraped wide and deep, to be read at a glance, and on one edge: a change of edge shifts the track sideways
            riders.trails.note(who, s, tune, g, false, true);
            turned = way;
        }
        last = to;
        any = true;
    }

    void remember(const State& s, const Riders& riders) {
        const int x = int(s.pos.x);
        if (x >= 0 && s.fall == Fall::None) {
            const size_t from = track_.size();
            if (int(track_.size()) <= x) track_.resize(size_t(x) + 1, from ? float(s.pos.y) : -1e9f);
            track_[size_t(x)] = float(s.pos.y);
        }
        for (size_t i = 0; i < ids_.size(); ++i) if (const Riders::Person* p = riders.person(ids_[i])) if (ways_[i].empty() || flat(p->sim.s.pos - ways_[i].back()) > 1) ways_[i].push_back(p->sim.s.pos);
    }

    // How fast everybody means to go now.
    void drive(const State& s, Riders& riders) const {
        for (size_t i = 0; i < ids_.size(); ++i) {
            Part* part_ = riders.partOf(ids_[i]);
            const Riders::Person* p = riders.person(ids_[i]);
            if (!part_ || !p) continue;
            const Cast& c = mission_.cast[i];
            const double gap = flat(p->sim.s.pos - s.pos) * (p->sim.s.pos.x > s.pos.x ? 1 : -1);  // above 0 while they are below the player
            if (c.does == Cast::Leads) part_->speed = c.speed * std::max(0.4, std::min(1.1, 1.3 - 0.02 * gap));
            if (c.does == Cast::Follows) {
                // Lets a gap open rather than run into whoever leads.
                const double theirs = length(s.vel) / ridePace;
                part_->speed = std::max(1.5, std::min(c.speed, 0.8 * theirs + 0.45 * (-gap - 6)));
                part_->halt = gap > -4 || (theirs < 0.8 && gap > -9);
            }
        }
    }

    // How far off the track that somebody left.
    double besideTrack(size_t i, const Vec3& at) const {
        double least = 1e9;
        const auto& way = ways_[i];
        for (size_t k = way.size() > 120 ? way.size() - 120 : 0; k < way.size(); ++k) least = std::min(least, flat(way[k] - at));
        return least;
    }
    bool together(const State& s, const Riders& riders) const {
        const Mission::Tie& t = mission_.tie;
        const Riders::Person* p = riders.person(ids_[size_t(t.who)]);
        if (!p) return false;
        if (flat(p->sim.s.pos - s.pos) > t.farthest) return false;
        return t.beside <= 0 || view_.time < 3 || besideTrack(size_t(t.who), s.pos) < t.beside;
    }

    // Soup on the snow: when the rider fights for balance, and when a bump throws them about.
    void spill(const State& s, double dt) {
        const double shaken = std::max(0.0, std::min(1.5, s.strain) - 0.7) * 0.5 + std::max(0.0, std::min(6.0, s.load / Tuning{}.gravity) - 2.2) * 0.6;
        view_.whole = std::max(0.0, view_.whole - shaken * dt);
    }

    int place(const State& s, const Riders& riders) const {
        int ahead = 0;
        for (size_t i = 0; i < ids_.size(); ++i) {
            if (mission_.cast[i].does == Cast::Waits) continue;
            const Riders::Person* p = riders.person(ids_[i]);
            ahead += done_[i] > 0 || (p && !there(s.pos) && p->sim.s.pos.x > s.pos.x);
        }
        return ahead + 1;
    }

    static std::string clock(double seconds) {
        char t[16];
        const int s = int(std::ceil(std::max(0.0, seconds)));
        std::snprintf(t, sizeof t, "%d:%02d", s / 60, s % 60);
        return t;
    }
    void tell(const State& s, const Riders& riders) {
        const Mission& m = mission_;
        std::string& all = view_.status;
        all.clear();
        const auto add = [&](const std::string& words) { if (!all.empty()) all += "    "; all += words; };
        if (m.seconds > 0) add(clock(m.seconds - view_.time) + " left");
        if (m.first) {
            static const char* const places[] = {"1st", "2nd", "3rd", "4th", "5th", "6th", "7th", "8th"};
            add(std::string(places[std::min(7, place(s, riders) - 1)]) + " of " + std::to_string(ids_.size() + 1));
        }
        const int who = m.meet >= 0 ? m.meet : m.tie.who;
        if (who >= 0 && !m.cast[size_t(who)].secret) if (const Riders::Person* p = riders.person(ids_[size_t(who)])) {
            const Vec3 to = p->sim.s.pos - s.pos;
            add(std::string(m.cast[size_t(who)].name) + " " + std::to_string(int(flat(to) + 0.5)) + " m " + (to.x > 0 ? "ahead" : "behind"));
        }
        if (m.fragile) add(std::to_string(int(100 * view_.whole + 0.5)) + "% of the " + m.fragile);
        view_.warning.clear();
        if (m.tie.who >= 0 && loose_ > 0.8) {
            const Cast& c = m.cast[size_t(m.tie.who)];
            const Riders::Person* p = riders.person(ids_[size_t(m.tie.who)]);
            const bool apart = !p || flat(p->sim.s.pos - s.pos) > m.tie.farthest;
            view_.warning = !apart ? std::string("Get back in the track.") : c.does == Cast::Follows ? std::string("Too far ahead. Slow down for ") + c.name + "." : "They're getting away.";
            if (apart && c.does == Cast::Rides && p && p->sim.s.pos.x < s.pos.x) view_.warning = "You passed them. Slow down and let them come to you.";
            if (apart && c.does == Cast::Leads) view_.warning = std::string("You're losing ") + c.name + ".";
        } else if (m.seconds > 0 && m.seconds - view_.time < 10) view_.warning = "Almost out of time.";
        if (follows() && stage_ == Hill && with_.called) view_.warning = "Get back to the tracks.";
        if (m.school) tellClass();
        else if (!m.teaches.empty()) tellWay();
        if (chased() && stage_ == Hill && let_ && running()) {
            add("Avalanche " + std::to_string(std::max(0, int(gap_ + 0.5))) + " m behind");
            if (gap_ < 14 && !over_) view_.warning = down_ ? "Get up, it's right on top of you!" : "It's right behind you!";
        }
        if ((m.outing || chased()) && over_ && running() && going_ < 0) view_.status = "You're down first. Hang on for the other one.";
        view_.people.clear();
        for (size_t i = 0; i < ids_.size(); ++i) {
            const Riders::Person* p = riders.person(ids_[i]);
            view_.people.push_back({m.cast[i].name, m.cast[i].scarf, p ? p->sim.s.pos + p->sim.s.up * (1.9 * sizeOf(*p)) : Vec3{}, p && stage_ != Chair && (!m.cast[i].secret || (view_.passed && !staged())), p ? p->sim.s.pos : (m.outing || chased()) && stage_ == Foot ? mate_at_ : Vec3{}, p ? p->sim.s.vel : Vec3{}});
        }
        for (size_t i = 0; i < ids_.size() && i < view_.people.size(); ++i) if (const Riders::Person* p = riders.person(ids_[i])) view_.people[i].tall = sizeOf(*p);
        for (const Extra& e : extras_) if (const Riders::Person* p = riders.person(e.id)) view_.people.push_back({e.name, e.scarf, p->sim.s.pos + p->sim.s.up * (p->doing == Riders::Doing::Sit ? 1.3 : 1.9), false, p->sim.s.pos, {}});
    }

    void pass(const State& s, const Riders& riders) {
        const Mission& m = mission_;
        view_.passed = true;
        double well = 1;
        char t[96];
        if (m.seconds > 0) {
            if (m.fine > 0) well = std::min(well, part((m.seconds - view_.time) / (m.seconds - m.fine)));
            std::snprintf(t, sizeof t, "%.0f s to spare.", m.seconds - view_.time);
            view_.result = t;
        }
        if (m.first) {
            double lead = 1e9;
            for (size_t i = 0; i < ids_.size(); ++i) if (const Riders::Person* p = riders.person(ids_[i])) lead = std::min(lead, s.pos.x - p->sim.s.pos.x);
            well = std::min(well, part(lead / 25));
            std::snprintf(t, sizeof t, "%.0f m ahead of the next rider.", lead);
            view_.result = t;
        }
        if (m.fragile) {
            well = std::min(well, view_.whole);
            std::snprintf(t, sizeof t, "%.0f%% of the %s made it.", 100 * view_.whole, m.fragile);
            view_.result = t;
        }
        if (m.tie.who >= 0) well = std::min(well, part(1 - 4 * spoilt_ / std::max(1.0, view_.time)));
        if (view_.result.empty()) { std::snprintf(t, sizeof t, "%.0f s.", view_.time); view_.result = t; }
        view_.stars = std::max(1, (well > 0.66 ? 3 : well > 0.33 ? 2 : 1) - falls_);
        tell(s, riders);
        view_.warning.clear();
    }
    // Down in a gap that had to be cleared. Being put back above it, as on other runs (Lost.h), is no use with something behind them,
    // so it is from the top again, and at once (GameUi.h).
    static double middleOf(const State& s, const Course& course) {
        for (const Notch& n : course.notches()) if (s.pos.x > n.x - 2 && s.pos.x < n.x + n.gap + 3) return n.x + 0.35 + n.gap / 2;
        return s.pos.x;
    }
    static bool missed(const State& s, const Course& course) { return course.inNotch(s.pos.x, s.pos.y) && (s.fall != Fall::None || course.under(s.pos.x, s.pos.y, s.pos.z) > 1.8); }  // as Lost.h, which would put them back
    static constexpr double standsAt = 55;  // degrees that the land has turned, from which a fall is one off it
    Gone::Kind wants_ = Gone::Nothing;      // begins with the next step, which may change the ride
    const Course* over_what_ = nullptr;
    double hole_ = 0;
    // Somebody is gone. The first time of each kind doesn't cost them the run, unless something is behind them.
    void lose(Gone::Kind how, const Course& course, double hole = 0) {
        if (gone.on() || wants_ != Gone::Nothing) return;
        ++spills_;
        wants_ = how; over_what_ = &course; hole_ = hole;
        view_.ends = how; view_.gone = true;
        view_.spared = !taught[how] && !chased();
        if (!view_.spared) fail(how == Gone::Pit ? Setback::Gap : Setback::Dropped);
        view_.warning.clear();
    }
    // The ink at the edges: there about 3 s before such a place, and gone right after it.
    // How close somebody is to failing in a way that has nothing to do with the place they are at, 0 to 1.
    double nearing(const State& s, const Riders& riders, const Course& course) const {
        if (behind_ < 1e8) return part((nearFrom - behind_) / (nearFrom - 6));
        if (follows()) return stage_ == Hill ? 0.9 * part((with_.strayed - 0.6 * mission_.follow.calls) / (mission_.follow.loses - 0.6 * mission_.follow.calls)) : 0;
        if (mission_.outing || mission_.school) return 0;
        double risk = mission_.seconds > 0 ? 0.9 * part(1 - (mission_.seconds - view_.time) / 9) : 0;
        if (mission_.tie.who >= 0) risk = std::max(risk, 0.9 * part((loose_ - 0.8) / std::max(1.0, mission_.tie.patience - 0.8)));
        // Somebody else about to be down first, by the seconds they still need.
        const auto down = [&](size_t i) {
            const Riders::Person* p = riders.person(ids_[i]);
            if (!p || mission_.course == CourseId::Mountain || p->sim.s.pos.x < s.pos.x) return 0.0;
            return 0.9 * part(1 - (end_.x - p->sim.s.pos.x) / std::max(3.0, length(p->sim.s.vel)) / 6);
        };
        if (mission_.meet >= 0) {
            const size_t i = size_t(mission_.meet);
            if (mission_.cast[i].does != Cast::Waits) risk = std::max(risk, down(i));
            else if (const Riders::Person* p = riders.person(ids_[i])) risk = std::max(risk, 0.9 * part((s.pos.x - p->sim.s.pos.x - 8) / 50));
        }
        if (mission_.first) for (size_t i = 0; i < ids_.size(); ++i) if (mission_.cast[i].does != Cast::Waits) risk = std::max(risk, down(i));
        return risk;
    }
    // How far behind the player something is that ends the run when it gets to them, m. A mission with such a thing sets it every step, the
    // ink follows, and `fail(Setback::Caught)` closes it. 1e9 while there is nothing.
    double behind_ = 1e9;
    static constexpr double nearFrom = 34;  // the ink first shows there
    void warn(const State& s, const Riders& riders, const Course& course, double dt) {
        gone.step(dt);
        view_.black = gone.ink(); view_.gonePast = gone.over(); view_.since += dt;
        double want = 0;
        int how = view_.ends;
        if (!view_.failed && !gone.on() && !over_ && stage_ == Hill && (mission_.deadly || chased())) {
            const double x = s.pos.x, soon = std::max(18.0, 3.2 * length(s.vel));
            const auto hole = [&](double from, double to) { if (const double near_ = nears(s, from, to); near_ > 0) { want = std::max(want, near_); how = Gone::Pit; } };
            if (mission_.deadly) for (const Charge& c : course.charges()) if (c.across > 1) hole(c.x - c.radius, c.x + c.radius);
            for (const Notch& n : course.notches()) hole(n.x, n.x + n.gap + 1.5);
            if (mission_.deadly) for (const Brink& b : course.brinks()) if (b.lost && b.off < -1) hole(b.x0, b.last);  // the floor of the run is gone there
            if (mission_.deadly && !course.fold.empty()) for (double t : {0.0, 0.33, 0.66, 1.0}) if (turnedAt(course, x + t * soon) > standsAt) { want = 1; how = Gone::Sky; }
        }
        // Any other way to fail comes on more slowly, and the ink with it.
        if (const double risk = running() && !gone.on() && !over_ ? nearing(s, riders, course) : 0; risk > want) { want = risk; how = Gone::Nothing; }
        if (want > 0) view_.ends = how;
        ink(want, dt);
    }
    // How near a hole that somebody would be gone in is, 0 to 1, from about 3 s before it.
    static double nears(const State& s, double from, double to) {
        const double soon = std::max(18.0, 3.2 * length(s.vel));
        return s.pos.x > from - soon && s.pos.x < to ? part((s.pos.x - from + soon) / (0.35 * soon)) : 0;
    }
    void ink(double want, double dt) {
        if (!view_.gone && !view_.failed) view_.deadly += (want - view_.deadly) * (1 - std::exp(-dt / (want > view_.deadly ? 0.45 : 0.3)));
        else view_.deadly += (1 - view_.deadly) * (1 - std::exp(-dt / 0.2));
    }
    void fail(Setback why) {
        static const char* const plain[] = {"", "Out of time.", "You fell.", "You got separated.", "They got away.", "Someone beat you to the bottom.", "You rode right past.", "The avalanche caught you.", "You didn't make it across.", "You fell off the world.", "You lost the tracks."};
        view_.failed = true;
        view_.setback = why;
        view_.result = plain[int(why)];
        view_.warning.clear();
    }
};

}  // namespace board
