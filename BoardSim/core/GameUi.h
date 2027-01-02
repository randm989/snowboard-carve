// GameUi: the menus and what is drawn over the ride, as one state machine that both the browser
// page and Unreal run. Standard C++17, no engine dependency. It reads the ride and never changes
// it: it says what it would like done in `Commands`, and the host does it. Drawing goes through Ui.h.
//
// The calm view, which is the default, leaves the rider, the snow and the sound to say how the
// ride is going, and adds a few words when a lesson has some. The learning view shows the sums.
#pragma once
#include "BoardSim.h"
#include "Courses.h"
#include "Credits.h"
#include "Demands.h"
#include "Duet.h"
#include "Helper.h"
#include "Lessons.h"
#include "LightLevel.h"
#include "Missions.h"
#include "Photos.h"
#include "Practice.h"
#include "Progress.h"
#include "RideCamera.h"
#include "RideClock.h"
#include "RunDesign.h"
#include "Scarves.h"
#include "FirstLook.h"
#include "Scenes.h"
#include "TrailMap.h"
#include "Trials.h"
#include "Ui.h"
#include "Update.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>

namespace ui {

// What players know the game by: the title screen, the window and the page all read it here. Only
// Config/DefaultGame.ini repeats it, for the moment before the game has started.
inline constexpr const char* gameName = "Heelside";

enum Pad : uint32_t { Cross = 1, Circle = 2, Square = 4, Triangle = 8, Up = 16, Down = 32, Left = 64, Right = 128, Options = 256, Create = 512 };

// What was pressed since the last frame. Keys go by Unreal's names: "A", "Up", "Enter", "SpaceBar",
// "Escape", "BackSpace", "One", "LeftShift" and so on.
struct MenuInput {
    std::vector<std::string> keys;
    uint32_t pressed = 0, held = 0;       // Pad bits
    bool holding = false;                 // the key for getting up and starting again is down
    bool jumping = false;                 // and the key for a jump
    bool leaving = false;                 // and Escape
    double stickX = 0, stickY = 0;        // left stick, right and down positive
    double keysX = 0, keysY = 0;          // the same from W, A, S and D held down
    double trigger = 0;                   // the harder pressed of the two, 0..1
    bool hasPad = false, xbox = false, nintendo = false;  // whose names its buttons have, if not PlayStation's
    double mouseX = -1, mouseY = -1;      // in the 720-high picture
    bool click = false;
    double filmLeft = -1;                 // s of the opening film still to run, or -1 while none is running
};

// Who the player is riding with, and who they could be. Left out where there is no way to connect.
struct FriendsView {
    enum Stage { Alone, Hosting, Joining, Joined };
    struct Person {
        uint64_t id = 0;
        std::string name;
        bool asked = false;
        int color = 0;             // of the scarf, from Scarves.h
        bool seen = false;         // riding, as far as is known here; the rest only counts then
        board::Vec3 head{};        // the top of it, m
        double there = 1;          // how much of them shows, 0..1
    };
    int stage = Alone;
    bool ready = false;            // there is something to connect through
    std::string hint;              // what to do when there is not, or what else to know
    bool stacked = false;          // the halves of a split screen lie one above the other
    bool whole = false;            // and the first one has all of the screen for now, as both only watch
    int half = 0;                  // of a split screen: 0 for a whole one, 1 for the player whose game it is, 2 for the one beside them
    bool canSplit = false;         // a second player can have half of this screen
    bool canSwap = false;          // each half has a controller, and they can change them
    bool waking = false;           // the second half is on its way
    bool homely = false;           // the hill is open, but only to the second half
    std::vector<Person> here;      // on the hill, without the player
    std::vector<Person> asking;    // whose hill can be joined
    std::vector<Person> around;    // for a host: who could be asked along
    std::string code;              // five digits that let anybody in, as long as the hill is open
    bool codes = false;            // sessions can be found by theirs
    std::string news;              // the last thing that happened
    double newsStrength = 0;       // 0..1
    int color = 0;                 // of the player's own scarf
    // Where the host would like everybody to go next, once all of them are ready.
    struct Plan {
        int course = 0, mission = -1;  // as in Commands; no plan without a course
        int ready = 0, all = 0;        // how many are, with the host
        bool said = false;             // the player is
        double age = 0;                // s
    };
    Plan plan;
    bool asks = false;             // the player hosts, and there is somebody to ask before the hill changes
    bool guest() const { return stage == Joining || stage == Joined; }  // the host picks the hill
};

struct RideView {
    const board::State* state = nullptr;
    const board::Tuning* tune = nullptr;
    const board::Course* course = nullptr;
    board::Input input;
    double time = 0, finish = 0;                 // finish is 0 until the line is crossed
    const board::LessonView* lesson = nullptr;   // drawn while active
    const board::MissionView* mission = nullptr; // the same
    std::string advice;                          // after a fall: what would have saved it, or empty
    bool landed = false;                         // and that is about how they landed, which says more than what the edges did
    std::string note;                            // a passing remark, such as "Spot saved"
    double noteStrength = 0;                     // 0..1
    std::string clip;                            // what became of the last press of the button for clips
    double clipStrength = 0;                     // 0..1
    std::string found;                           // a place come upon for the first time, until the next one
    int returns = 0;                             // to a saved spot since the top; such a run sets no best time
    const FriendsView* friends = nullptr;
    const board::Update* update = nullptr;       // of the game itself
    const board::StickLean* stick = nullptr;     // which way the lean stick leans
    const std::vector<board::TreePlace>* trees = nullptr;  // beside the run, from its Scenery, so that nothing is seen through them
    const board::Riders* riders = nullptr;       // for the names and the places of those who race the player
    const board::RideCamera* camera = nullptr;   // what the ride is seen through, for names over friends
    bool spot = true;                            // there is a saved spot to go back to
    bool lifted = false;                         // the chairlift has the rider (LiftRide.h)
    bool idle = false;                           // the mission has the player only watching (Missions::idle)
    enum Live { Off, Nobody, BuiltIn, Listens };  // changing the level by talking to Claude, for development only (LiveEdit.h in Source): there is no such thing, nobody listens, this run has no file, or go ahead
    int live = Off;
    std::string talk;                            // what is said about that
    const std::vector<board::Photo>* photos = nullptr;  // taken of the player on this run. The pictures hang in ui::paintings() once they are made
    std::string photoSaid;                       // where the one saved last went, or what went wrong
    double skip = 0, cover = 0;                  // how strongly to offer the way straight to the top, and how much bare paper lies over the ride, 0..1
};

struct Commands {
    int course = 0;               // ride this one freely, from 1 in the order of CourseId; 0 for no change
    int lesson = -1;              // run this one, from 0; -1 for no change
    int mission = -1;             // and the same for a mission, by its place in board::missions()
    bool restart = false;         // from the top, or the start of the lesson
    bool getUp = false;           // off the snow, where they lie
    bool back = false;            // to the saved spot, or as restart when there is none
    bool saveSpot = false, quit = false;
    bool saveClip = false;        // the last seconds of the ride, as a video
    int savePhoto = -1;           // the picture from RideView::photos with this Photo::slot, for the player to keep, in Settings::pictures. Without one, or if it's gone, ask for it first
    bool pickPictures = false;    // ask the player for that folder
    bool skip = false;            // straight to the top of the lift
    bool settingsChanged = false; // apply `settings` and store `save()`
    enum Friends { NoChange, Host, Join, Invite, GoTo, Leave, Split, Swap, Stack, Unsplit, Agree, Stay, JoinCode };  // Agree: ready for the next hill, or for the host, off to it now; Stay: not after all; JoinCode: `who` is the code
    int friends = NoChange;       // and with whom, by the id in FriendsView
    uint64_t who = 0;
    bool update = false;          // fetch the new version, or if that is done, close the game and put it in
    enum Practice { None, Pick, Place, Drop, Cancel };  // see core/Practice.h
    int practice = None;
};

enum class Action { LeanLeft, LeanRight, FootLeft, FootRight, TwistLeft, TwistRight, Restart, LeanForward, LeanBack, Jump, FrontFoot, BackFoot, HandLeft, HandRight, SaveClip, ActionCount };  // saved by number: add new ones at the end

struct Settings {
    enum View { Calm, Learning, Nothing, ViewCount };
    int view = Calm;
    int camera = board::RideCamera::DownHill;
    bool goofy = false;
    int board = board::Boards::AllMountain;
    bool onTwos = true;  // everybody holds each pose for a beat, like a drawn film. The campaign shows that it can be otherwise, see knowsOnes()
    bool swapSticks = false;  // the left stick twists the board and the right one leans
    int level = board::Helper::Expert;  // how much of the riding is the player's own
    bool screenLean = true;  // the rider leans toward where the stick points on the screen, not across the board
    board::Trials trials;    // new changes that can be switched off; only Pump is saved
    bool ghost = true;  // your best ride goes ahead of you
    bool rivals = true; // three others race the player on courses with a start line
    bool stacked = false;  // a split screen has one half above the other, not side by side
    int light = 0;      // 0 picks by how fast the graphics are, and from 1 on it is one of board::lightLevels
    bool zany = false;  // the runs that wait for the end of the story are there already, to try them while that is being made
    bool everything = false;  // every run, board and menu is open, whatever has been earned (Progress.h)
    int clip = 30;      // s of the ride that are kept for a clip, one of clipLengths, or 0
    std::string pictures; // the folder that the photographers' pictures are kept in. Empty until the player has picked one: the host asks at the first
    double volume = 1, music = 0.6, triggers = 1, rumble = 1;  // 0..1
    std::string keys[int(Action::ActionCount)] = {"A", "D", "J", "L", "Q", "E", "R", "W", "S", "SpaceBar", "I", "K", "V", "N", "G"};
};
inline constexpr int clipLengths[] = {0, 15, 30, 60};

class GameUi {
public:
    Settings settings;
    bool canQuit = true;  // false where there is nothing to quit, such as a browser page
    bool canTime = true;  // false where nobody can tell how fast the graphics are, such as there
    bool canClip = false; // the host can save the last seconds as a video
    bool canPick = false; // the host can have the player pick a folder for pictures. A browser has one of its own
    int autoLight = 0;    // the light level that automatic has settled on, from 0, for the host to set
    int lightLevel() const { return settings.light > 0 ? settings.light - 1 : autoLight; }  // in board::lightLevels
    // The last part of a path, short enough for a line.
    static std::string folderName(std::string path) {
        while (path.size() > 1 && (path.back() == '/' || path.back() == '\\')) path.pop_back();
        const size_t cut = path.find_last_of("/\\");
        std::string name = cut == std::string::npos || cut + 1 == path.size() ? path : path.substr(cut + 1);
        for (char& c : name) if (c < 32 || c > 126) c = '?';  // the fonts have nothing else
        return name.size() > 28 ? name.substr(0, 25) + "..." : name;
    }

    // Once a frame, before the ride is stepped. A hill that has yet to be built holds the picture still while the host
    // builds it, so its painting goes up first and the host hears of it two frames later.
    Commands update(const MenuInput& in, const RideView& ride, double dt) {
        if (coming_ > 0) {
            Commands out;
            if (++held_ < 2) return out;
            if (mission_ >= 0) out.mission = mission_; else if (lesson_ >= 0) out.lesson = lesson_; else out.course = coming_;
            coming_ = 0;
            riding_ = 4.5;  // its name has just been up, below the painting
            veil_ = 0.7;
            return out;
        }
        const bool clip = canClip && screen_ != Film && waiting_ < 0 && ((in.pressed & Create) || has(in, settings.keys[int(Action::SaveClip)].c_str()));
        MenuInput rest = in;  // that button does nothing else, on any screen
        rest.pressed &= ~uint32_t(Create);
        Commands out = decide(rest, ride, dt);
        if (out.settingsChanged && screen_ == Ride) refresh();  // elsewhere the mountain may still be on its way from the disk
        if (unsaved_) { unsaved_ = false; out.settingsChanged = true; }
        if (in.pressed & Create) pad_ = true;
        out.saveClip = clip;
        if (out.restart || out.course > 0 || out.lesson >= 0 || out.mission >= 0 || out.friends != Commands::NoChange) practice_.stop();
        tellPartner(in, ride, dt, out);
        if (asksFirst()) return out;  // the others are asked, and the ride goes on until arrive()
        if (out.course > 0 && ride.course && int(ride.course->id) + 1 != out.course) {
            coming_ = loading_ = out.course;
            out.course = held_ = 0;
        }
        if (out.lesson >= 0 && ride.course && ride.course->id != board::Lessons::courseOf(out.lesson)) {
            coming_ = loading_ = int(board::Lessons::courseOf(out.lesson)) + 1;
            out.lesson = -1;
            held_ = 0;
        }
        if (out.mission >= 0 && ride.course && ride.course->id != missionNow().course) {
            coming_ = loading_ = int(missionNow().course) + 1;
            out.mission = -1;
            held_ = 0;
        }
        if (out.restart) { radio_.stop(); wants_ = nullptr; }  // nobody finishes a talk from the ride before
        return out;
    }

    // Hold the ride, its sound and the triggers still.
    // What to ride with. In company everybody has the same.
    board::Trials trials() const { return alone() ? settings.trials : board::Trials{}; }
    // Which Helper::Level is being ridden. Lessons are about the lean and the edges, so there the player has all of it.
    int control() const { return lesson_ >= 0 ? int(board::Helper::Expert) : settings.level; }
    // Which of board::Boards is under the rider. What a lesson asks for was tried out on the first one, so there everybody has that.
    int board() const { return lesson_ >= 0 || (mission_ >= 0 && missionNow().school) ? int(board::Boards::AllMountain) : rides(settings.board) ? settings.board : int(board::Boards::AllMountain); }
    bool paused() const { return (screen_ != Ride && !live()) || coming_ > 0; }
    // A scene is on that the ride goes on under. The mission has the player's hands then.
    bool live() const { return screen_ == Telling && tale_.on() && tale_.scene()->live; }
    // For Missions::act: empty without a live scene, "on" until the first `act` in one, then the word of the last.
    std::string act() const { return !live() ? "" : tale_.act().empty() ? "on" : tale_.act(); }
    // The rider is getting ready for a jump, for Input::jump. A press that chose something in a menu does not count.
    bool jumping() const { return screen_ == Ride && jump_; }
    // How much of what the player does the rider gets, 0 to 1: nothing while a scene or the opening shot hands over to the ride. Hosts multiply by it.
    double reins() const { return screen_ == Ride ? std::min(tale_.reins(), opening_.reins()) : 1; }
    // How fast the ride's own time goes, 0 to 1, for the same moment. Hosts step the ride by this much of each frame.
    double pace() const { return screen_ == Ride ? std::min(tale_.pace(), opening_.pace()) : 1; }

    // The opening film, which leads into the title. The host plays it underneath what is drawn here.
    void startFilm() { show(Film); film_ = filmSound_ = 1; stalled_ = 0; }
    bool filming() const { return screen_ == Film; }
    // How much of its picture and its sound is left, 0..1. The sound goes more slowly, and the
    // mountain's own should come up as it does. The host can put the film away when both are 0.
    double film() const { return rise(film_, 0, 1); }
    double filmSound() const { return filmSound_; }

    // The player is looking for friends, so the host should be too.
    bool atFriends() const { return screen_ == Friends || screen_ == Code; }
    // The words of the choice that is marked now, for tests.
    std::string choosing() const { const auto all = choices(); return all[size_t(std::max(0, std::min(int(all.size()) - 1, chosen_[screen_])))]; }

    // The way on that is marked at the end of a ride, for tests: what it's called and which of them it is.
    std::string ahead() const { return ahead_.empty() ? "" : ahead_[size_t(chosen_[Ahead])].name; }
    int aheadAt() const { return ahead_.empty() ? -1 : chosen_[Ahead]; }

    // The start of a practice is being placed: the ride waits, but the rider is drawn where the start is.
    bool pausing() const { return screen_ == Pause && coming_ <= 0; }
    bool placing() const { return screen_ == Spot && coming_ <= 0; }
    // One spot is ridden again and again. Going back to it leads to `practice()`, and the hill is empty.
    bool practicing() const { return practice_.on() && alone() && lesson_ < 0 && mission_ < 0; }
    board::Practice& practice() { return practice_; }

    // Somebody other than the owner is playing, and what they do should not be kept.
    bool visiting() const { return visitor_; }

    // The controller was touched last, not the keyboard.
    bool onPad() const { return pad_; }
    // What the first choice on the title rides, so the host can have it standing behind: a course
    // from 1, and a lesson from 0 or -1 for none.
    int course() const { return course_; }
    int loading() const { return loading_; }  // whose painting covers the ride, or 0
    int lesson() const { return lesson_; }
    int mission() const { return mission_; }  // the one being ridden, or -1
    // People move on ones: smoothly, a pose for every picture. In a mission that says so, the story decides.
    bool ones(const board::MissionView& m) const { return m.active && m.ones ? m.ones == 1 : !settings.onTwos && knowsOnes(); }
    // The campaign has got as far as showing that. Until then nothing says there is such a thing.
    // The runs that wait for the end of the story, see board::isZany.
    bool afterStory() const { return settings.zany || record("mission.", lastPart) > 0; }
    bool hidden(const board::Level& l) const { return l.story || (board::isZany(l.id) && !afterStory()); }  // no menu names it
    static constexpr const char* lastPart = "put-it-back";  // the key that its last mission will have
    bool knowsOnes() const { return record("mission.", onesFrom) > 0; }
    static constexpr const char* onesFrom = "clearing";  // the key of that mission
    // Straight to a mission, without the title. The host has it standing already.
    void startMission(int i) { mission_ = i; lesson_ = -1; begun(); under_.clear(); openMission(); }
    // For looking at one scene of a mission that stands ready, without playing up to it.
    void startScene(board::Scene::When when) { if (const board::Scene* s = board::scenes().find(missionNow().key, when)) { ready(); if (when == board::Scene::During) radio_.start(*s); else tellNow(*s); } }

    // A scene holds the ride still like a menu, but the people breathe and look about, so the host goes on drawing them.
    bool telling() const { return screen_ == Telling && coming_ <= 0; }
    // The scene that has the screen, for Missions::hold, or nothing.
    const board::ScenePlayer* stage() const { return telling() ? &tale_ : nullptr; }
    // What to see the hill through, given the ride's own camera. Once a frame, whether a scene is on or not. `rider` is where they are
    // drawn, for a host that draws them between two steps, or the camera would shiver.
    board::ScenePlayer::View through(const board::ScenePlayer::View& game, const RideView& ride, const board::Vec3* rider = nullptr) {
        board::ScenePlayer::Stage s = stageOf(ride);
        if (rider && !s.figures.empty()) s.figures[0].pos = *rider;
        const board::MissionView* m = mission(ride);
        tale_.goofy = settings.goofy;
        if (m && ride.state && ride.course && screen_ != Telling) return tale_.through(board::School::closeUp(game, *ride.state, s.figures[0].pos, *ride.course, m->look, m->side, m->close), s);
        if (opening_.on() && coming_ <= 0 && screen_ != Telling && ride.state && ride.course) {
            const bool drops = drop() != nullptr;
            const std::vector<board::Vec3> run = opening_.starting() ? board::FirstLook::runFrom(*ride.course, ride.state->pos, drops ? drop_.trail : -1, drops ? drop_.point : 0) : std::vector<board::Vec3>{};
            return opening_.through(game, rider ? *rider : ride.state->pos, *ride.course, ride.trees, run);
        }
        return tale_.through(game, s);
    }
    // A run is being shown from afar before it is ridden, see core/FirstLook.h.
    bool opening() const { return opening_.away() && screen_ == Ride && coming_ <= 0; }
    static constexpr double headUp = 1.8;  // m from the snow to the top of a head
    static board::ScenePlayer::Stage stageOf(const RideView& ride) {
        board::ScenePlayer::Stage s;
        s.course = ride.course;
        if (ride.state) s.figures.push_back({"rider", ride.state->pos, ride.state->vel, {}});
        if (const board::MissionView* m = mission(ride)) {
            // With two players nobody rides as the partner: that is the other player, so the camera looks for them where they really are.
            const FriendsView::Person* other = ride.friends && ride.friends->here.size() == 1 && ride.friends->here[0].seen ? &ride.friends->here[0] : nullptr;
            for (const auto& p : m->people) {
                if (other && p.name == "Partner" && length(p.pos) == 0) s.figures.push_back({p.name, other->head - board::Vec3{0, 0, headUp}, ride.state ? ride.state->vel : board::Vec3{}, {}});
                else s.figures.push_back({p.name, p.pos, p.vel, p.faces, p.tall});
            }
            if (m->mission && !m->mission->cues.empty()) {
                s.figures.push_back({"spot", m->spot, {}, {}});
                s.figures.push_back({"holder", m->holder, {}, m->faces});
            }
        }
        return s;
    }
    // Who is speaking and what of it is written so far, for tests.
    // Somebody talks over the ride now. A class waits for its teacher to finish.
    // On a split screen it doesn't wait for what the teacher says to the other one.
    bool talking() const { return radio_.on() && !(follows_ && toOne(radio_) && radio_.scene()->lesson != taught_); }
    board::Duet duet;   // what two players in one mission tell each other about its scenes, for the host to carry
    // A scene that hasn't begun, as the other player isn't there yet.
    bool waiting() const { return screen_ == Telling && duet.on && !joined_; }
    // The other half of the screen sounds what is said now: one voice for both.
    bool hushed() const { return friends_.half > 0 && (screen_ == Telling ? friends_.half == 2 && duet.on && !duet.mine.alone : follows_ > 0); }
    std::string scene() const { const board::ScenePlayer& p = screen_ == Telling ? tale_ : radio_; return p.saying() && !waiting() ? p.saying()->who + ": " + p.saying()->words.substr(0, p.letters()) : ""; }
    // The pitch of a letter's sound to play now, or 0.
    double blip() const { return saidBy() && !hushed() ? saidBy()->blip() : 0; }
    // The recording of a scene's words to be heard now, or nothing, and a number that changes whenever what plays has to stop and
    // this one starts. Behind the pause menu both stay as they were: hold the voice there.
    std::string voiceClip() const { const board::ScenePlayer* p = saidBy(); return p && !hushed() && !waiting() ? p->clip() : ""; }
    int voiceSerial() const { return 4 * (tale_.spoken() + radio_.spoken()) + (hushed() ? 1 : 0) + (waiting() ? 2 : 0); }
    // Somebody in a scene is being heard, or only read, so nobody else on the hill should start.
    bool aloud() const { return screen_ == Telling ? tale_.on() : saidBy() && (saidBy()->aloud() || (saidBy()->saying() && saidBy()->clip().empty())); }
    const board::ScenePlayer* saidBy() const { return screen_ == Telling ? &tale_ : screen_ == Ride ? &radio_ : nullptr; }
    // Where a free ride on the mountain starts, as picked on the map. The host puts the rider there on every restart.
    const board::Mountain::Drop* drop() const { return onMountain() && drop_.trail >= 0 && size_t(drop_.trail) < board::theMountain().trails.size() ? &drop_ : nullptr; }
    void dropAt(int trail, int point) { drop_ = {trail >= 0 ? board::theMountain().trails[size_t(trail)].name : "", trail, point}; }

    // Which of the falls that nobody gets up from (Gone.h) the player has met before. The first of each is free.
    bool taught(int kind) const { const auto it = records_.find("gone." + std::to_string(kind)); return it != records_.end() && it->second > 0; }

    // Straight to a ride, without the title: a course from 1, or a lesson from 0.
    void startRide(int course, int lesson = -1) { practice_.stop(); mission_ = -1; course_ = course; lesson_ = lesson; begun(); ready(); }

    // For the second half of a split screen, once its hill stands: whoever sits there says how they ride, every time.
    // The first player is asked as they split it. Each half keeps its own answer, and either can change it from the pause menu.
    void startSecond() { ask_ = Newcomer; under_.clear(); show(Skill); chosen_[Skill] = settings.level; }

    // The same for whoever is taken to the host's hill, or for the host once all are ready: its painting for a moment, until its light has settled.
    void arrive(int course) { drop_ = course == int(board::CourseId::Mountain) + 1 ? nextDrop_ : board::Mountain::Drop{"", -1, 0}; nextDrop_ = {"", -1, 0}; const Screen was = screen_; startRide(course); if (ask_ == Newcomer && (was == Skill || was == Stance)) show(was); veil_ = 1.3; loading_ = course; riding_ = 4.5; }

    // The same for a mission that the host has picked for the two of them.
    void arriveMission(int i) { arrive(course_); mission_ = i; loading_ = int(missionNow().course) + 1; if (ask_ != Newcomer) openMission(); }  // or once they have said how they ride

    // Triangles for a window of this shape (width / height), in 720-high units.
    const std::vector<Vertex>& draw(const RideView& ride, double aspect) {
        // Menus need the room of an ordinary screen. On half a one they are drawn smaller, over paper from top to bottom.
        constexpr double least = 1.5;
        const bool narrow = aspect < least && screen_ != Ride && screen_ != Telling && screen_ != Film && screen_ != Where;
        shrink_ = narrow ? aspect / least : 1;
        c_.clear(Canvas::height * aspect / shrink_);
        // They have moved since update(). Who is there stays, as the choices were made from that.
        if (together_ && ride.friends && ride.friends->here.size() == friends_.here.size())
            for (size_t i = 0; i < friends_.here.size(); ++i) if (friends_.here[i].id == ride.friends->here[i].id) { friends_.here[i].head = ride.friends->here[i].head; friends_.here[i].there = ride.friends->here[i].there; }
        rows_.clear();
        if (veil_ > 0 && screen_ != Title && loading_ == 0) c_.sprite(Solid, 0, 0, c_.width, 720, fade(paper, rise(veil_, 0, 0.7)));
        if (ride.cover > 0) c_.sprite(Solid, 0, 0, c_.width, 720, fade(paper, ride.cover));  // on the way to the top of a lift
        if (const board::MissionView* m = mission(ride); m && m->cover > 0 && screen_ != Telling && !bared_) c_.sprite(Solid, 0, 0, c_.width, 720, fade(paper, m->cover));
        if (!mission(ride)) night_ = false;  // left for another ride
        if (night_ && (screen_ == Ride || screen_ == Pause)) c_.sprite(Solid, 0, 0, c_.width, 720, dark);
        const board::MissionView* inked = fated(ride);
        if (inked && screen_ == Ride) drawEdges(rise(inked->deadly, 0, 1));
        if (screen_ == Ride) drawRide(ride);
        else drawMenu(ride);
        if (inked && screen_ == Ride) drawBlack(*inked);
        if (veil_ > 0 && screen_ == Title) c_.sprite(Solid, 0, 0, c_.width, 720, fade(paper, rise(veil_, 0, 0.6)));
        if (ride.clipStrength > 0 && !ride.clip.empty()) strip(ride.clip, seam() && friends_.half == 1 && !friends_.stacked && !friends_.whole ? 200 : c_.width - 200, 60, 20, 320, ride.clipStrength);
        if (loading_ > 0) drawLoading(coming_ > 0 ? 1 : rise(veil_, 0, 0.5));
        if (narrow) {
            const float k = float(shrink_), down = float(360 * (1 - shrink_));
            for (Vertex& v : c_.list) { v.x *= k; v.y = v.y * k + down; }
            // What the paper and the shades leave open above and below.
            std::vector<Vertex> drawn;
            std::vector<Hung> hung;
            drawn.swap(c_.list);
            hung.swap(c_.hung);
            const double wide = Canvas::height * aspect, cover = screen_ == Map || loading_ > 0 ? 1 : 0.9;
            c_.sprite(Solid, 0, 0, wide, down, fade(paper, cover));
            c_.sprite(Solid, 0, 720 - down, wide, down, fade(paper, cover));
            const size_t before = c_.list.size();
            c_.list.insert(c_.list.end(), drawn.begin(), drawn.end());
            for (Hung& h : hung) { h.at += before; c_.hung.push_back(h); }
        }
        if (film_ > 0 && screen_ != Film) for (Vertex& v : c_.list) v.color.a *= float(1 - film());
        return c_.list;
    }
    // Which of those triangles are paintings.
    const std::vector<Hung>& hung() const { return c_.hung; }

    // Whether a run on the trail map has been finished, and if so, whether it is still the way it was then (RunDesign.h).
    enum Mark { Unfinished, Finished, Changed };
    Mark markOf(const std::string& run) const {  // the key of a level, or "mountain/" and the name of a run or line there
        const double then = finishedAs(run), now = then < 0 ? 0 : designOf(run);
        return then < 0 ? Unfinished : !board::tellChangedRuns || now <= 0 || then == now ? Finished : Changed;
    }
    // The host knows from before that the player got to the end of this one, as from their best rides (Ghosts.h).
    void finishedBefore(const std::string& run) {
        if (visitor_ || finishedAs(run) >= 0) return;
        const board::EarlierRun* was = board::earlierRun(run);
        if (const double design = was ? was->design : designOf(run); design > 0) records_["done." + run] = design;
    }

    int stars(int lesson) const { return int(record("star.", board::Lessons::titleOf(lesson))); }

    // Settings, best times and stars as text, for the host to keep.
    std::string save() const {
        std::string all;
        const auto put = [&](const std::string& name, double v) { char t[32]; std::snprintf(t, sizeof t, "%.3f", v); all += name + "=" + t + "\n"; };
        put("view", settings.view); put("shot", settings.camera); put("goofy", visitor_ ? own_.goofy : settings.goofy); put("board", visitor_ ? own_.board : settings.board); put("drawn", settings.onTwos); put("twistleft", settings.swapSticks); put("level", visitor_ ? own_.level : solo_ >= 0 ? solo_ : settings.level); put("aim", settings.screenLean); put("rivals", settings.rivals); put("ghost", settings.ghost); put("stacked", settings.stacked); put("light", settings.light); put("lit", autoLight); put("clip", settings.clip); put("zany", settings.zany); put("everything", visitor_ ? own_.everything : settings.everything);
        put("pump", settings.trials.on[board::Trials::Pump]);
        put("volume", settings.volume); put("music", settings.music); put("triggers", settings.triggers); put("rumble", settings.rumble);
        { const int at = visitor_ ? own_.course : course_; const board::OwnLevel* o = board::ownLevel(board::CourseId(at - 1)); put("course", o ? int(board::levels[0].id) + 1 : at); if (o) all += "own=" + o->key + "\n"; } put("lesson", visitor_ ? own_.lesson : lesson_); put("met", met_ || visitor_); put("told", told_);
        for (int i = 0; i < actions; ++i) all += "key." + std::to_string(i) + "=" + settings.keys[i] + "\n";
        if (!settings.pictures.empty()) all += "pictures=" + settings.pictures + "\n";
        for (const auto& r : visitor_ ? own_.records : records_) put(r.first, r.second);
        return all;
    }
    void load(const std::string& text) {
        size_t from = 0;
        met_ = !text.empty();  // anyone with something saved has been here, unless it says otherwise
        bool asked = false;
        while (from < text.size()) {
            const size_t end = std::min(text.find('\n', from), text.size());
            const std::string line = text.substr(from, end - from);
            from = end + 1;
            const size_t cut = line.find('=');
            if (cut == std::string::npos) continue;
            const std::string name = line.substr(0, cut), word = line.substr(cut + 1);
            const double v = std::atof(word.c_str());
            const auto share = [&] { return std::max(0.0, std::min(1.0, v)); };
            if (name == "view") settings.view = std::max(0, std::min(int(Settings::ViewCount) - 1, int(v)));
            else if (name == "shot") settings.camera = std::max(0, std::min(int(board::RideCamera::StyleCount) - 1, int(v)));
            else if (name == "goofy") settings.goofy = v > 0;
            else if (name == "board") settings.board = std::max(0, std::min(int(board::Boards::Count) - 1, int(v)));
            else if (name == "drawn") settings.onTwos = v > 0;  // "twos" was saved when smooth was the default, and doesn't count any more
            else if (name == "twistleft") settings.swapSticks = v > 0;  // "swap" and "sticks" were saved under other defaults, and don't count any more
            else if (name == "pump") settings.trials.on[board::Trials::Pump] = v > 0;
            else if (name == "level") settings.level = std::max(0, std::min(int(board::Helper::LevelCount) - 1, int(v)));
            else if (name == "aim") settings.screenLean = v > 0;
            else if (name == "ghost") settings.ghost = v > 0;
            else if (name == "rivals") settings.rivals = v > 0;
            else if (name == "stacked") settings.stacked = v > 0;
            else if (name == "light") settings.light = std::max(0, std::min(board::lightLevelCount, int(v)));
            else if (name == "lit") autoLight = std::max(0, std::min(board::lightLevelCount - 1, int(v)));
            else if (name == "clip") { for (int length : clipLengths) if (length == int(v)) settings.clip = length; }
            else if (name == "zany") settings.zany = v > 0;
            else if (name == "everything") { settings.everything = v > 0; asked = true; }
            else if (name == "pictures") settings.pictures = word;
            else if (name == "volume") settings.volume = share();
            else if (name == "music") settings.music = share();
            else if (name == "triggers") settings.triggers = share();
            else if (name == "rumble") settings.rumble = share();
            else if (name == "told") told_ = v > 0;
            else if (name == "met") met_ = v > 0;
            else if (name == "course") course_ = int(board::levelOf(board::CourseId(int(v) - 1)).id) + 1;  // the first level, if that one is gone
            else if (name == "own") { for (const auto& o : board::ownLevels()) if (o->key == word && o->good()) course_ = int(o->level.id) + 1; }  // by name, for their numbers change. After "course"
            else if (name == "lesson") lesson_ = std::max(-1, std::min(int(board::Lessons::Count) - 1, int(v)));
            else if (name.rfind("key.", 0) == 0) { const int i = std::atoi(name.c_str() + 4); if (i >= 0 && i < actions && !word.empty()) settings.keys[i] = word; }
            else if (name.rfind("time.", 0) == 0 || name.rfind("star.", 0) == 0 || name.rfind("mission.", 0) == 0 || name.rfind("way.", 0) == 0 || name.rfind("done.", 0) == 0 || name.rfind("gone.", 0) == 0 || name.rfind("goal.", 0) == 0 || name.rfind("win.", 0) == 0 || name.rfind("open.", 0) == 0) records_[name] = v;
        }
        if (!asked) settings.everything = met_;  // from before things had to be earned: nothing is taken away from anybody
        if (lesson_ >= 0) pick(Lessons, lesson_);
        // That key came later, so somebody may have given it to something else already.
        std::string& clip = settings.keys[int(Action::SaveClip)];
        for (const char* other : {"B", "H", "Y", "T"}) if (std::count(std::begin(settings.keys), std::end(settings.keys), clip) > 1) clip = other;
    }

private:
    enum Screen { Film, Title, Lessons, Options_, Keys, Pause, Friends, Code, Skill, Stance, How, Map, Notice, Where, News, Group, Errands, Story, Brief, Telling, Spot, Rack, Ahead, Ride, ScreenCount };
    static constexpr int actions = int(Action::ActionCount);
    int bindable() const { return canClip ? actions : int(Action::SaveClip); }  // the last one

    Canvas c_;
    Screen screen_ = Title;
    std::vector<Screen> under_;        // the screens behind this one
    int group_[ScreenCount] = {};  // which part of a long list is open
    int chosen_[ScreenCount] = {};
    std::string code_ = "00000";       // of somebody else's hill, as far as it has been put in
    int digit_ = 0;                    // the one being put in
    board::Update update_;
    bool updating_ = false;            // the player asked for it
    std::string row_;                  // the words of the last choice
    FriendsView friends_;              // as last seen
    bool together_ = false;            // there is a way to ride with friends here
    int waiting_ = -1;                 // the action waiting for a new key
    bool spot_ = true;                 // there is a saved spot
    enum Asked { Nobody, Newcomer, Changing };
    int ask_ = Nobody;                 // who chooses a difficulty in a split screen: somebody who just sat down at the second half, or whoever rides already
    int solo_ = -1;                    // how the first player rides alone, while the screen is split
    bool split_ = false;               // and it has been since they asked for it
    double apart_ = 0;                 // or how long ago they asked, s
    double shrink_ = 1;                // how much smaller a menu is drawn to fit half a screen
    int64_t backTo_ = -1;              // the friend last gone back to, or one of `Back`
    std::string refused_;              // why the last key was not taken
    board::Practice practice_;
    bool practicable_ = false;         // this ride can be practiced in parts
    bool tried_ = false;               // they have gone back to the start of the practice, so they know how
    double refusedFor_ = 0;            // s to go on saying that nobody can start there
    int course_ = 1, lesson_ = -1;     // what is being ridden
    int mission_ = -1;                 // or this one, in place of either
    board::FirstLook opening_;  // the first look at a run that was chosen
    board::ScenePlayer tale_, radio_;  // a scene that has the screen, and words during a ride
    bool joined_ = false;                // both players are in that scene
    double waited_ = 0, skipping_ = 0; // s for the other one to come, and that both have held the button
    double skipped_ = 99;              // s since that did something
    const board::Scene* wants_ = nullptr;  // on a split screen: to be said over the ride, once the other half's talk is over
    int follows_ = 0;                  // or what is being said there belongs to the other half, as Duet::Word::talk
    bool bared_ = false;               // a scene has taken over from the paper that hid the way to its place
    bool night_ = false;               // the last scene ended in the dark, and it stays dark behind the card
    bool spoken_ = false;              // this ride's end had its scene, so the card has only the result
    std::vector<const board::Scene*> heard_;   // since this mission was picked; trying it again does not bring them back
    std::string taught_;                       // the talk of a class that was started last
    const board::Scene* due_ = nullptr;        // comes in a moment, before the card
    bool told_ = false;                // has read that a gamepad is the way to play
    bool greeted_ = false;             // that has been seen to since the game started
    bool met_ = false;                 // has ridden before; until then the title offers to teach
    // Somebody else is having a go. What they do is forgotten when they reach the title again.
    struct Mine { std::map<std::string, double> records; int course = 1, lesson = -1, level = 0, board = 0; bool goofy = false, everything = false; int places = 0; } own_;
    bool visitor_ = false;
    int toward_ = -1;                  // the row of the title that a newcomer picked, while asked for the difficulty
    bool picked_ = false;              // and has answered that
    bool starting_ = false;            // the stance leads on to the first class
    bool testing_ = false;             // or, with the controls, to the test run
    std::vector<std::string> opened_;  // what this ride has opened, by name, until the next one
    int falls_ = 0;                    // in this ride
    board::Fall lastFall_ = board::Fall::None;
    bool goalNew_[3] = {};             // Fast, Clean and both at once, if this ride was the first to get there
    int tumbles_ = 0;                  // falls here, or misses in this lesson, since coming to it
    int bound_ = 0;                    // the course a lesson was taken on the way to, from 1
    std::map<std::string, double> records_;
    mutable std::map<std::string, double> designs_;  // of the runs asked for so far
    struct Along { int reached = -1; double away = 0; };  // how far down a run on the mountain, by its points, and s since it was left
    std::vector<Along> along_;         // of each of them
    double clock_ = 0, since_ = 0, moved_ = 0;  // s: ever, on this screen, on this row
    double repeatIn_ = 0;
    uint32_t heldWas_ = 0;
    int coming_ = 0, held_ = 0;  // a hill the host has yet to hear of, and for how many frames
    double inkTime_ = 0;         // s, for the black ink to move by
    int loading_ = 0;            // the hill whose painting covers the ride until the veil is gone
    double veil_ = 0;  // s left of the paper over a new hill
    double film_ = 0, filmSound_ = 0, stalled_ = 0;
    bool xbox_ = false, nintendo_ = false;
    bool lost_ = false;                // the one in use dropped out
    bool pads_ = false;                // one is connected, used or not
    bool pulled_ = false;              // a trigger was down
    bool pad_ = false;                 // which kind of button to show
    Point mouse_{-1, -1}, mouseAt_{-1, -1};  // in the menu as drawn, and in the picture
    struct Row { double x, y, w, h; };
    std::vector<Row> rows_;            // where the choices were last drawn
    std::vector<Row> tabs_;            // and the parts of the runs and the lessons
    std::vector<Row> digits_;          // and those of a code
    Row join_{};
    std::unique_ptr<board::Course> map_;
    int mapMade_ = 0;                  // the Level::remade it was made from
    std::vector<Row> written_;         // where the last picture of the ride had words, which names keep clear of

    // The ride as last seen.
    board::Vec3 from_;                 // where the mission began
    board::Vec3 at_;                   // where the player is now
    board::State seen_;                // from before a fall, so the reading that led to it stays up
    board::Input seenInput_;
    double reach_ = 0.4;               // how far the lean can be from balance before it is lost, rad
    bool high_ = false;                // the card stands in the sky, clear of a rider who is still up
    double fallen_ = 0, ended_ = 0, riding_ = 0;  // s since
    double edgeHad_ = 0;
    static constexpr double holdFor = 0.55;  // s
    double holding_ = 0;               // how long that button has been down in this ride
    double danger_ = 0;                // strain, following slowly
    bool newBest_ = false;
    int photo_ = 0, photoKept_ = -1, pushed_ = 0;  // the picture in the middle, the one saved last, and which way the stick is
    double photoAt_ = 0, pushedFor_ = 0;           // where the row of them stands, on its way there
    double bestBefore_ = 0;            // s, what it was before this ride, or 0
    bool raceBoard_ = false;  // ridden on the race board, if only for a part of it
    int easiest_ = board::Helper::Expert;  // the most help there has been in this ride, whose time it counts for
    std::string section_, found_, came_;  // came_: the last one the host told of
    double sectionSince_ = 0, foundSince_ = 99, cameraSince_ = 99;
    std::vector<Point> woods_;         // where trees stand on the mountain's map, in metres
    mutable std::unique_ptr<board::TrailMap> trailMap_;
    struct Drawn { int item; std::vector<Point> path; };
    std::vector<Drawn> runs_;          // where the runs were last drawn on it
    board::Mountain::Drop drop_{"", -1, 0};  // where rides start, as picked on the map
    board::Mountain::Drop nextDrop_{"", -1, 0};  // and where they will, once everybody is ready to go there
    int firstRow_ = 0;                 // of a list too long for the page
    bool jump_ = false;                // begun while riding, and still held

    // ---------- moving about ----------

    static bool has(const MenuInput& in, const char* key) { return std::find(in.keys.begin(), in.keys.end(), key) != in.keys.end(); }
    static uint32_t meaning(const std::string& k) {
        if (k == "Up" || k == "W") return Up;
        if (k == "Down" || k == "S") return Down;
        if (k == "Left" || k == "A") return Left;
        if (k == "Right" || k == "D") return Right;
        if (k == "Enter" || k == "SpaceBar") return Cross;
        if (k == "Escape" || k == "BackSpace" || k == "Tab") return Circle;
        return 0;
    }
    // The stick as a direction pad, and a held direction again and again.
    uint32_t repeats(const MenuInput& in, double dt) {
        uint32_t held = in.held & (Up | Down | Left | Right);
        if (in.stickY < -0.55) held |= Up;
        else if (in.stickY > 0.55) held |= Down;
        else if (in.stickX < -0.55) held |= Left;
        else if (in.stickX > 0.55) held |= Right;
        uint32_t now = held & ~heldWas_ & ~in.pressed;
        if (held && held == heldWas_) {
            repeatIn_ -= dt;
            if (repeatIn_ <= 0) { now = held; repeatIn_ = 0.11; }
        } else repeatIn_ = 0.4;
        heldWas_ = held;
        return now;
    }
    // What the first player picks for a split screen lasts as long as that does. Riding alone they have their own back.
    void rejoin(double dt) {
        if (solo_ < 0) return;
        if (friends_.half) { split_ = true; return; }
        if (!split_ && (apart_ += dt) < 1) return;  // it is only just starting
        if (screen_ == Skill && ask_ == Changing) goBack();
        settings.level = solo_;
        solo_ = -1;
    }
    void openRack() { open(Rack); const auto all = rack(); chosen_[Rack] = int(std::find(all.begin(), all.end(), board()) - all.begin()); if (chosen_[Rack] >= int(all.size())) chosen_[Rack] = 0; }
    bool picksBoard() const { return lesson_ < 0 && !(mission_ >= 0 && missionNow().school); }  // see board()
    void askLevel() { ask_ = Changing; open(Skill); chosen_[Skill] = settings.level; }
    void show(Screen next) { screen_ = next; since_ = moved_ = 0; rows_.clear(); }
    void open(Screen next) { under_.push_back(screen_); show(next); if (next == Pause || next == Friends) chosen_[next] = 0; if (next == Story) { const auto all = parts(); chosen_[Story] = int(std::find(all.begin(), all.end(), campaign()) - all.begin()); } row_.clear(); if (next == Lessons && lesson_ >= 0) pick(Lessons, lesson_); if (next == Map) { refresh(); opened_.clear(); pick(Map, here()); } if (next == Ahead) chosen_[Ahead] = std::max(0, std::min(int(ahead_.size()) - 1, chosen_[Ahead])); }
    void goBack() {
        if (under_.empty()) return;
        if (screen_ == Skill && ask_ == Changing) ask_ = Nobody;
        const Screen last = under_.back();
        under_.pop_back();
        if (last == Title) farewell();  // thought better of it
        show(last);
    }
    void ready() { opening_.stop(); under_.clear(); show(Ride); fallen_ = ended_ = riding_ = danger_ = edgeHad_ = 0; newBest_ = false; seen_ = board::State{}; section_.clear(); opened_.clear(); ahead_.clear(); goalNew_[0] = goalNew_[1] = goalNew_[2] = false; }
    void welcome() { drop_ = {"", -1, 0}; own_ = {records_, course_, lesson_, settings.level, settings.board, settings.goofy, settings.everything, placesFound()}; visitor_ = true; settings.everything = false; records_.clear(); course_ = 1; lesson_ = -1; settings.goofy = false; settings.board = board::Boards::AllMountain; }
    void farewell() { if (!visitor_) return; visitor_ = false; drop_ = {"", -1, 0}; records_ = own_.records; course_ = own_.course; lesson_ = own_.lesson; settings.goofy = own_.goofy; settings.everything = own_.everything; settings.board = own_.board; settings.level = own_.level; }
    void begun() { met_ = greeted_ = true; starting_ = false; tumbles_ = 0; bound_ = 0; }
    const board::Mission& missionNow() const { return board::missions()[size_t(std::max(0, mission_))]; }
    int missionStars(int i) const { return int(record("mission.", board::missions()[size_t(i)].key)); }
    // The mission's first scene, or without one a sheet with its words.
    void openMission() { night_ = false; heard_.clear(); taught_.clear(); radio_.stop(); wants_ = due_ = nullptr; if (missionNow().lift > 0) { ready(); riding_ = 4.5; } else if (const board::Scene* s = board::scenes().find(missionNow().key, board::Scene::Before)) tellNow(*s); else show(Brief); }
    void tellNow(const board::Scene& s) { bared_ = true; heard_.push_back(&s); radio_.stop(); wants_ = nullptr; follows_ = 0; joined_ = false; waited_ = skipping_ = 0; duet.mine = {}; tale_.goofy = settings.goofy; tale_.start(s); night_ = s.dark(); show(Telling); }
    bool heard(const board::Scene& s) const { return std::find(heard_.begin(), heard_.end(), &s) != heard_.end(); }
    // Its words come first, over the hill, and the ride waits for them.
    // With friends to ask first, whoever hosts rides on where they are, and arrive() comes when all are ready.
    bool asksFirst() const { return together_ && friends_.stage == FriendsView::Hosting && friends_.asks; }
    void rideMission(int i, Commands& out) { if (asksFirst()) { ready(); riding_ = 4.5; out.mission = i; return; } drop_ = {"", -1, 0}; mission_ = i; lesson_ = -1; if (const auto all = errands(); !missionNow().story) chosen_[Errands] = int(std::find(all.begin(), all.end(), i) - all.begin()); begun(); ready(); openMission(); out.mission = i; }
    void rideCourse(int number, Commands& out) { nextDrop_ = {"", -1, 0}; if (asksFirst() && (number != course_ || mission_ >= 0)) { ready(); riding_ = 4.5; out.course = number; return; } mission_ = -1; drop_ = {"", -1, 0}; course_ = number; lesson_ = -1; begun(); ready(); out.course = number; out.settingsChanged = true; openRun(); }
    // A run that was just chosen is shown first. Not one that is tried again, and not in company, where all set off together.
    void openRun() { if (alone()) opening_.arm(); }
    void rideLesson(int i, Commands& out, int bound = 0) { mission_ = -1; lesson_ = i; pick(Lessons, i); begun(); bound_ = bound; ready(); out.lesson = i; out.settingsChanged = true; }

    // Back to the title, with the owner's own ride standing behind it again.
    void leave(Commands& out) {
        const bool sent = mission_ >= 0;
        if (sent && asksFirst()) { out.course = course_; return; }  // their partner is in it too
        mission_ = -1;
        if (!visitor_ && !sent) { out.restart = true; return; }
        farewell();
        if (lesson_ >= 0) out.lesson = lesson_; else out.course = course_;
        out.settingsChanged = true;
    }

    // Where the card at the end of a ride leads: a lesson from 0, or a course from 1.
    struct Way { int lesson = -1, course = 0, bound = 0, mission = -1, trail = -1; };  // or a mission from 0. `trail` is where a ride on the mountain starts
    static const board::Level& levelOf(int course) { return board::levelOf(board::CourseId(course - 1)); }
    std::string nameOf(const Way& to) const { return to.lesson >= 0 ? board::Lessons::titleOf(to.lesson) : to.mission >= 0 ? board::missions()[size_t(to.mission)].story && missionStars(to.mission) <= 0 ? "New mission" : board::missions()[size_t(to.mission)].title : to.trail >= 0 ? board::theMountain().trails[size_t(to.trail)].name : std::string(levelOf(to.course).name); }
    void take(const Way& to, Commands& out) {
        if (to.lesson >= 0) { rideLesson(to.lesson, out, to.bound); return; }
        if (to.mission >= 0) { rideMission(to.mission, out); return; }
        rideCourse(to.course, out);
        if (to.trail >= 0) (level().id == board::CourseId::Mountain && mission_ < 0 ? drop_ : nextDrop_) = board::Mountain::Drop{board::theMountain().trails[size_t(to.trail)].name, to.trail, 0};
    }
    Way afterLesson() const {
        if (bound_ > 0) return {-1, bound_};
        // A first visit: glide, turn each way, brake, and off to the bunny hill. The other lessons can wait.
        static const int first[] = {board::Lessons::Glide, board::Lessons::HoldHeel, board::Lessons::HoldToe, board::Lessons::HeelSlide};
        const int* at = std::find(std::begin(first), std::end(first), lesson_);
        if (at != std::end(first) && record("time.", board::levels[0].key) <= 0) {
            while (++at != std::end(first)) if (stars(*at) == 0) return {*at};
            return {-1, int(board::levels[0].id) + 1};
        }
        if (!opened_.empty() && !fresh().empty()) return wayTo(fresh());  // what it just opened
        return {(lesson_ + 1) % int(board::Lessons::Count)};
    }
    // A lesson that leads on to nothing in particular is over like a run is: with what there is to do now.
    bool lessonDone() const { return lesson_ >= 0 && stars(lesson_) > 0 && bound_ <= 0 && (opened_.empty() || fresh().empty()) && finishedAs(Progress::starts[0]) >= 0; }
    Way afterLevel() const {
        if (const int n = int(board::ownLevels().size()); board::isOwn(board::CourseId(course_ - 1))) {  // the next one of the player's own, or the same again
            for (int i = 1; i <= n; ++i) if (const int id = board::firstOwn + (course_ - 1 - board::firstOwn + i) % n; board::standing(board::CourseId(id))) return {-1, id + 1};
            return {-1, 1};
        }
        int after = place();
        do after = (after + 1) % board::levelCount; while (hidden(board::levels[after]) || (after != place() && !isOpen(board::levels[after].key)));
        const board::Level& next = board::levels[after];
        const int course = int(next.id) + 1;
        // Nobody can guess how to slide sideways, and the second level is a narrow road where the brakes matter.
        if (alone() && settings.level == board::Helper::Expert && next.id == board::CourseId::MineRoad && stars(board::Lessons::HeelSlide) == 0 && record("time.", next.key) <= 0) return {board::Lessons::HeelSlide, 0, course};
        return {-1, course};
    }
    // After a few falls on one level: a lesson in what keeps going wrong that has not been passed, or nowhere.
    Way help(board::Fall fall) const {
        return tumbles_ < 3 || !alone() || control() != board::Helper::Expert ? Way{} : lessonFor(fall);
    }
    Way lessonFor(board::Fall fall) const {
        using L = board::Lessons;
        const int side = (seen_.lean < 0) != settings.goofy ? L::HoldHeel : L::HoldToe;
        std::vector<int> some;
        if (fall == board::Fall::WashedOut || fall == board::Fall::OverEdged) some = {side, L::HoldHeel, L::HoldToe, L::Link, L::Deep};
        if (fall == board::Fall::CaughtEdge) some = {L::HeelSlide, L::ToeSlide, L::Scrub};
        if (fall == board::Fall::OverNose) some = {L::Soft};
        for (int i : some) if (stars(i) == 0) return {i, 0, course_};
        return {};
    }
    static bool leads(const Way& to) { return to.lesson >= 0 || to.course > 0 || to.mission >= 0; }
    bool duo() const { return together_ && friends_.stage == FriendsView::Hosting && friends_.here.size() == 1; }  // two of them, who can play the campaign together
    bool alone() const { return !together_ || friends_.stage == FriendsView::Alone; }

    int place() const { for (int i = 0; i < board::levelCount; ++i) if (int(board::levels[i].id) + 1 == course_) return i; return 0; }
    const board::Level& level() const { return levelOf(course_); }
    // Best times are kept apart by how much help there was, and start over when a level was remade.
    std::string timed(const board::Level& l, int help) const {
        const std::string name = l.remade ? std::string(l.key) + "#" + std::to_string(l.remade) : l.key;
        return help == board::Helper::Expert ? name : name + "@" + board::Helper::nameOf(help);
    }
    // And by the race board, which is quicker: its times are a list of their own, so that they don't hide what was done without it.
    static std::string raceTime(const std::string& name) { return name + "~race"; }
    std::string timedNow() const { const std::string name = timed(level(), easiest_); return raceBoard_ ? raceTime(name) : name; }
    double record(const char* kind, const std::string& name) const { const auto r = records_.find(kind + name); return r == records_.end() ? 0 : r->second; }

    // The number of the run as it is now, or 0 if there is none. Working one out takes about a millisecond.
    double designOf(const std::string& run) const {
        const board::OwnLevel* own = nullptr;
        for (const auto& o : board::ownLevels()) if (o->key == run) own = o.get();
        int saves = 0;  // one of the game's own may be a file that somebody is changing
        for (const auto& [id, file] : board::runFiles()) if (file.ridden && run == file.ridden->level.key) saves = file.saves;
        double& known = designs_[own ? run + "#" + std::to_string(own->level.remade) : saves ? run + "#" + std::to_string(saves) : run];
        if (known > 0) return known;
        const board::Mountain& m = board::theMountain();
        if (own) return known = own->good() ? board::RunDesign::of(own->level.layout()) : 0;
        if (run == "mountain") return known = m.trails.empty() ? 0 : board::RunDesign::of(m, m.trails[0]);  // the run from the top stands for it
        if (run.rfind("mountain/", 0) == 0) {
            for (const board::Trail& t : m.trails) if (run.compare(9, std::string::npos, t.name) == 0) return known = board::RunDesign::of(m, t);
            return 0;
        }
        for (const board::Level& l : board::levels) if (run == l.key) return known = board::RunDesign::of(board::levelOf(l.id).layout());
        return 0;
    }
    // The number a run had when it was last finished, 0 for one from before anything we know of, or -1 if it never was.
    double finishedAs(const std::string& run) const {
        if (const double design = record("done.", run); design > 0) return design;
        // From before those were kept, a best time tells.
        const board::EarlierRun* was = board::earlierRun(run);
        double found = -1;
        const std::string time = "time." + run;
        for (auto r = records_.lower_bound(time); r != records_.end() && r->first.compare(0, time.size(), time) == 0; ++r) {
            const std::string rest = r->first.substr(time.size());
            if (r->second <= 0 || (!rest.empty() && rest[0] != '#' && rest[0] != '@')) continue;  // of one whose name goes on
            const int remade = rest[0] == '#' ? std::atoi(rest.c_str() + 1) : 0;
            found = std::max(found, !was ? designOf(run) : remade == was->remade ? was->design : 0);
        }
        return found;
    }
    bool finish(const std::string& run) {
        const double design = designOf(run);
        if (design <= 0 || record("done.", run) == design) return false;
        records_["done." + run] = design;
        return true;
    }
    // On the mountain a run is finished by riding it from about its top to about its end, wherever the ride began. A few seconds
    // off it don't matter. Each is followed by itself, because some share a stretch.
    bool followRuns(const board::Vec3& at, bool fresh, double dt) {
        const board::Mountain& m = board::theMountain();
        if (fresh || along_.size() != m.trails.size()) along_.assign(m.trails.size(), {});
        bool more = false;
        for (size_t i = 0; i < m.trails.size(); ++i) {
            const board::Trail& t = m.trails[i];
            Along& a = along_[i];
            const int size = int(t.points.size()), from = a.reached < 0 ? 0 : a.reached, to = std::min(size, a.reached < 0 ? size * 12 / 100 : a.reached + 150);
            double least = t.groomed ? 40 : 8;
            int spot = -1;
            for (int p = from; p < to; p += 3) if (const double d = std::hypot(t.points[size_t(p)].x - at.x, t.points[size_t(p)].y - at.y); d < least) { least = d; spot = p; }
            if (spot >= 0) a = {spot, 0};
            else if (a.reached >= 0 && (a.away += dt) > 4) a = {};
            if (a.reached > size * 92 / 100) { more = true; finish("mountain/" + t.name); a = {}; }
        }
        return more;
    }

    bool onMountain() const { return lesson_ < 0 && mission_ < 0 && course_ == int(board::CourseId::Mountain) + 1 && !board::theMountain().trails.empty(); }
    // The map was opened on the way down the mountain, not from the title or the levels.
    bool midRide() const { return onMountain() && !under_.empty() && (under_.back() == Ride || under_.back() == Pause); }
    // The trail map lists every way down: a number below levelCount is a level, and from there on a start on the
    // mountain (Mountain::drops), whose top stands for The Mountain itself.
    struct WayDown { int item; std::string name; board::Rating rating; bool race = false; enum Lock { Open, Teased, Veiled } lock = Open; };  // teased: it says what opens it. Veiled: only painted
    static constexpr int ownItem = 1000000;  // and from here on it is one of board::ownLevels(), which have no place on the painting
    std::vector<WayDown> waysDown() const {  // those that have a name so far
        std::vector<WayDown> all = everyWay();
        all.erase(std::remove_if(all.begin(), all.end(), [](const WayDown& w) { return w.lock == WayDown::Veiled; }), all.end());
        return all;
    }
    std::vector<WayDown> everyWay() const {
        std::vector<WayDown> all;
        const board::Mountain& m = board::theMountain();
        const auto drops = m.drops();
        const bool host = alone() || !friends_.guest();  // in company the host picks the hill
        const auto levels = [&](bool open) { for (int i = 0; i < board::levelCount; ++i) if (host && board::levels[i].id != board::CourseId::Mountain && !hidden(board::levels[i]) && (board::levels[i].rating == board::Rating::Open) == open) all.push_back({i, board::levels[i].name, board::levels[i].rating, board::levels[i].race}); };
        levels(false);
        for (size_t i = 0; i < drops.size(); ++i) {
            const int t = drops[i].trail;
            // A way into an area is not told from the area's name, so it doesn't show how hard it is either.
            const bool known = t >= 0 && drops[i].name == m.trails[size_t(t)].name;
            all.push_back({board::levelCount + int(i), i ? drops[i].name : board::levelOf(board::CourseId::Mountain).name, known ? board::Rating(int(ground().grade(m, t))) : board::Rating::Open});
        }
        levels(true);
        // Nobody else has the files of these, so in company they stay away. One that can't be read is listed too, to say why.
        const auto& own = board::ownLevels();
        if (alone() || friends_.homely) for (size_t i = 0; i < own.size(); ++i) if (!own[i]->gone && (settings.everything || !own[i]->whitebox || gateOf(own[i]->key))) all.push_back({ownItem + int(i), own[i]->title, own[i]->level.rating});
        if (settings.everything || !alone()) return all;
        const std::vector<std::string> next = teased();
        for (WayDown& w : all) if (const std::string key = keyOf(w); !isOpen(key)) w.lock = std::find(next.begin(), next.end(), key) != next.end() ? WayDown::Teased : WayDown::Veiled;
        return all;
    }
    // ---------- what is open, and what opens the rest: the rules are in Progress.h ----------

    using Progress = board::Progress;
    int placesFound() const { int n = 0; for (const board::Place& p : board::theMountain().places) n += p.found; return n - (visitor_ ? own_.places : 0); }
    Progress::Known progress() const {
        Progress::Known k;
        k.finished = [this](const std::string& run) { return finishedAs(run) >= 0; };
        k.record = [this](const std::string& name) { return record("", name); };
        k.nameOf = [this](const std::string& what) { for (const board::Mission& m : board::missions()) if (what == m.key) return std::string(m.title); return dotted(what); };
        int missions = 0, lessons = 0;
        for (const auto& it : records_) {
            const auto is = [&](const char* kind) { return it.second > 0 && it.first.rfind(kind, 0) == 0; };
            k.ways += is("way."); k.fast += is("goal.fast.") && !is("goal.fast.story/"); k.clean += is("goal.clean.") && !is("goal.clean.story/"); missions += is("mission."); lessons += is("star.");
        }
        for (const board::Mission& m : board::missions()) k.story += m.story && record("mission.", m.key) > 0;
        for (const board::Level& l : board::levels) k.runs += finishedAs(l.key) >= 0;
        for (const board::Trail& t : board::theMountain().trails) k.runs += finishedAs("mountain/" + t.name) >= 0;
        k.places = placesFound();
        k.done = k.runs + missions + lessons;
        k.tumbles = std::max(tumbles_, int(k.done >= 2));  // whoever never falls gets to see the lessons as well
        for (int i = 1; i < board::Boards::Count; ++i) k.boards += rides(i);
        return k;
    }
    static const Progress::Gate* gateOf(const std::string& key) { for (const Progress::Gate& g : Progress::runs()) if (key == g.key) return &g; return nullptr; }
    Progress::Ask askOf(const std::string& key) const {
        if (const Progress::Gate* g = gateOf(key)) return g->ask;
        for (const board::Level& l : board::levels) if (key == l.key) return Progress::otherwise(l.rating);
        return Progress::otherwise(board::Rating::Blue);
    }
    static const board::OwnLevel* ownOf(const std::string& key) { for (const auto& o : board::ownLevels()) if (o->key == key) return o.get(); return nullptr; }
    static int trailOf(const std::string& key) { const auto& all = board::theMountain().trails; for (size_t i = 0; i < all.size(); ++i) if (key == "mountain/" + all[i].name) return int(i); return -1; }
    // There is such a run in this copy of the game, and it's no secret.
    bool exists(const std::string& key) const {
        if (key == "mountain") return !board::theMountain().trails.empty();
        if (key.rfind("mountain/", 0) == 0) return trailOf(key) >= 0;
        if (const board::OwnLevel* o = ownOf(key)) return o->good();
        for (const board::Level& l : board::levels) if (key == l.key) return !hidden(l);
        return false;
    }
public:
    // How far somebody is with its goals: a dot after its name, wherever a run or a part of the story is named. Nothing before it has been finished,
    // empty with neither goal, half full with Fast or Clean or with both from different rides, and full only for one ride that was both.
    // A part of the story goes by "story/" and its key. Runs without goals have no dot, and the map ticks them off instead.
    enum Dots { NoDot, Empty = Canvas::RingDot, Half = Canvas::HalfDot, Full = Canvas::FullDot };
    Dots dotOf(const std::string& key) const {
        const bool story = key.rfind("story/", 0) == 0;
        if (!story && !Progress::hasGoals(key)) return NoDot;
        if (record("goal.both.", key) > 0) return Full;
        if (record("goal.fast.", key) > 0 || record("goal.clean.", key) > 0) return Half;
        return (story ? record("mission.", key.substr(6)) > 0 : finishedAs(key) >= 0) ? Empty : NoDot;
    }
private:
    std::string withDot(const std::string& name, const std::string& key) const { const Dots d = key.empty() ? NoDot : dotOf(key); return d == NoDot ? name : name + char(d); }
    std::string dotted(const std::string& run) const { return withDot(runName(run), run); }
    static std::string goalKey(const board::Mission& m) { return m.story ? std::string("story/") + m.key : std::string(); }
    std::string dotted(const board::Mission& m) const { return withDot(m.title, goalKey(m)); }
    std::string keyOf(const Way& to) const {
        if (to.lesson >= 0) return "";
        if (to.mission >= 0) return goalKey(board::missions()[size_t(to.mission)]);
        return to.trail >= 0 || to.course <= 0 ? "" : levelOf(to.course).key;
    }
    // The choices of a menu, with the dots of the runs and missions in them.
    std::vector<std::string> shown(std::vector<std::string> words) const {
        if (screen_ == Title && lesson_ < 0 && !words.empty() && words[0].rfind("Ride ", 0) == 0) words[0] = withDot(words[0], level().key);
        if (screen_ == Map) for (size_t i = 0; i < words.size() && i < inside().size(); ++i) for (const WayDown& w : waysDown()) if (w.item == inside()[i]) words[i] = withDot(words[i], keyOf(w));
        if (screen_ == Story) for (size_t i = 0; i < words.size() && i < parts().size(); ++i) words[i] = withDot(words[i], goalKey(board::missions()[size_t(parts()[i])]));
        return words;
    }
    std::string runName(const std::string& key) const {
        if (key.rfind("mountain/", 0) == 0) return key.substr(9);
        if (const board::OwnLevel* o = ownOf(key)) return o->title;
        for (const board::Level& l : board::levels) if (key == l.key) return l.name;
        return key;
    }
    // A run by its key, "menu.lessons" and so on, or "board.2". In company nothing is locked.
    bool isOpen(const std::string& key) const {
        if (settings.everything || !alone() || record("open.", key) > 0) return true;
        if (key.rfind("menu.", 0) == 0 || key.rfind("board.", 0) == 0) return false;
        if (Progress::first(key) || finishedAs(key) >= 0) return true;
        if (gateOf(key)) return false;
        if (key.rfind("mountain/", 0) == 0) {  // a way into some part of the mountain is as open as that, and a line is once it's found
            for (const board::Place& p : board::theMountain().places) if (p.found && p.trail >= 0 && key == "mountain/" + p.name) return true;
            return isOpen("mountain");
        }
        if (const board::OwnLevel* o = ownOf(key)) return !o->whitebox;  // the player's own
        for (const board::Level& l : board::levels) if (key == l.key) return board::isZany(l.id);  // those wait for the story and for nothing else
        return false;
    }
    bool rides(int which) const { return which == board::Boards::AllMountain || isOpen("board." + std::to_string(which)); }
    // The boards to pick from, and the one that can be had next.
    std::vector<int> rack() const {
        std::vector<int> all;
        for (int i = 0; i < board::Boards::Count; ++i) if (rides(i)) all.push_back(i);
        for (int i = 0; i < board::Boards::Count; ++i) if (!rides(i)) { all.push_back(i); break; }
        return all;
    }
    // The first locked run of each lane: these have a name on the map.
    std::vector<std::string> teased() const {
        std::vector<std::string> all;
        bool had[Progress::LaneCount] = {};
        for (const Progress::Gate& g : Progress::runs()) if (!had[g.lane] && !isOpen(g.key) && exists(g.key)) { had[g.lane] = true; all.push_back(g.key); }
        for (const board::Level& l : board::levels) if (all.size() < Progress::LaneCount && !gateOf(l.key) && !hidden(l) && !isOpen(l.key)) all.push_back(l.key);
        return all;
    }
    // Opens whatever has been earned by now, for good.
    void refresh() {
        if (settings.everything || !alone()) return;
        double batch = 1;
        for (auto it = records_.lower_bound("open."); it != records_.end() && it->first.rfind("open.", 0) == 0; ++it) batch = std::max(batch, it->second + 1);
        const auto opens = [&](const std::string& key, const std::string& name, double as) { records_["open." + key] = as; unsaved_ = true; if (!name.empty()) opened_.push_back(name); };
        const bool tested = record("goal.", "test") > 0;
        const auto upToBlack = [&](const std::string& key) {
            if (key == "mountain" || trailOf(key) >= 0) return true;
            const board::OwnLevel* o = ownOf(key);
            for (const board::Level& l : board::levels) if (key == l.key) return l.rating != board::Rating::DoubleBlack && (l.rating != board::Rating::Open);
            return o && o->level.rating != board::Rating::DoubleBlack;
        };
        for (const Progress::Gate& g : Progress::runs()) if (!isOpen(g.key) && exists(g.key) && ((tested && upToBlack(g.key)) || Progress::met(g.ask, progress()))) opens(g.key, runName(g.key), batch);
        for (const board::Level& l : board::levels) if (!gateOf(l.key) && !hidden(l) && !isOpen(l.key) && ((tested && upToBlack(l.key)) || Progress::met(askOf(l.key), progress()))) opens(l.key, l.name, batch);
        for (int i = 1; i < board::Boards::Count; ++i) if (!rides(i) && ((tested && i != board::Boards::Race) || Progress::met(Progress::boards()[size_t(i)], progress()))) opens("board." + std::to_string(i), std::string("the ") + board::Boards::at(i).name + " board", 1);
        for (const Progress::Menu& m : Progress::menus()) if (!isOpen(m.key) && (tested || Progress::met(m.ask, progress()))) opens(m.key, "", 1);
    }
    // A part of the menu stops asking to be looked at.
    void lookedAt(const std::string& key, Commands& out) { const auto r = records_.find("open." + key); if (r != records_.end() && r->second == 1) { r->second = 2; out.settingsChanged = true; } }
    // What this ride has opened, without a full stop.
    std::string newsWords() const {
        const size_t n = opened_.size(), named = n > 3 ? 2 : n;
        std::string all;
        for (size_t i = 0; i < named; ++i) all += (i == 0 ? "" : i + 1 == n ? " and " : ", ") + opened_[i];
        if (n > named) all += " and " + std::to_string(n - named) + " more";
        if (!all.empty() && all[0] == 't') all[0] = 'T';  // "the Soft board"
        return n ? all + (n == 1 ? " is open now" : " are open now") : "";
    }
    // The run that opened last and hasn't been ridden to its end, or nothing.
    std::string fresh() const {
        std::string newest;
        double most = 0;
        const auto look = [&](const std::string& key) { if (const double at = record("open.", key); at > most && exists(key) && finishedAs(key) < 0) { most = at; newest = key; } };
        for (const Progress::Gate& g : Progress::runs()) look(g.key);
        for (const board::Level& l : board::levels) if (!gateOf(l.key)) look(l.key);
        return newest;
    }
    static int firstClass() { for (int i = 0; i < board::Missions::count(); ++i) if (std::string(board::missions()[size_t(i)].key) == "welcome") return i; return 0; }

    Way wayTo(const std::string& key) const {
        if (key == "mountain") return {-1, int(board::CourseId::Mountain) + 1};
        if (const int t = trailOf(key); t >= 0) return {-1, int(board::CourseId::Mountain) + 1, 0, -1, t};
        if (const board::OwnLevel* o = ownOf(key)) return {-1, int(o->level.id) + 1};
        for (const board::Level& l : board::levels) if (key == l.key) return {-1, int(l.id) + 1};
        return {};
    }
    // The key of an open run with a side trail that nobody has found, or nothing.
    std::string unexplored() const {
        for (const board::Level& l : board::levels) {
            if (hidden(l) || !isOpen(l.key)) continue;
            for (const board::Way& w : board::levelOf(l.id).layout().ways) if (record("way.", std::string(l.key) + "." + w.key) <= 0) return l.key;
        }
        return "";
    }
    // The next open run that hasn't been finished, or else one with a goal left, but not this one.
    std::string unridden() const {
        const std::string now = mission_ < 0 && lesson_ < 0 ? level().key : "";
        for (int goals = 0; goals < 2; ++goals) {
            const auto wants = [&](const std::string& key) { return key != now && exists(key) && isOpen(key) && (goals ? Progress::hasGoals(key) && (record("goal.fast.", key) <= 0 || record("goal.clean.", key) <= 0) : finishedAs(key) < 0); };
            for (const char* key : Progress::starts) if (wants(key)) return key;
            for (const board::Level& l : board::levels) if (l.rating != board::Rating::DoubleBlack && l.id != board::CourseId::Mountain && wants(l.key)) return l.key;
            for (const board::Level& l : board::levels) if (l.id != board::CourseId::Mountain && wants(l.key)) return l.key;
        }
        return "";
    }
    // What can be done about it now: for a run that is locked itself, whatever opens that.
    Progress::Ask root(Progress::Ask a) const {
        for (int i = 0; i < 12 && (a.kind == Progress::Finish || a.kind == Progress::Fast || a.kind == Progress::Clean || a.kind == Progress::Win) && !isOpen(a.on); ++i) a = askOf(a.on);
        return a;
    }
    Way toward(Progress::Ask a) const {
        a = root(a);
        switch (a.kind) {
        case Progress::Finish: case Progress::Fast: case Progress::Clean: case Progress::Win: return wayTo(a.on);
        case Progress::Learn: return {a.many};
        case Progress::Errand: for (int i : errands()) if (std::string(board::missions()[size_t(i)].key) == a.on) return {-1, 0, 0, i}; return {};
        case Progress::Story: return {-1, 0, 0, campaign()};
        case Progress::Ways: return wayTo(unexplored());
        case Progress::Places: return isOpen("mountain") ? wayTo("mountain") : toward(askOf("mountain"));
        default: return wayTo(unridden());
        }
    }

    // ---------- the two goals of a run ----------

    // What one whole ride was. True if there is something in it that hadn't been done before.
    bool score(const std::string& key, bool fast, bool clean) {
        const bool now[] = {fast, clean, fast && clean};
        for (int i = 0; i < 3; ++i) if (now[i]) if (double& had = records_[goalKinds[i] + key]; had <= 0) { had = 1; goalNew_[i] = true; }
        return goalNew_[0] || goalNew_[1] || goalNew_[2];
    }
    static constexpr const char* goalKinds[] = {"goal.fast.", "goal.clean.", "goal.both."};
    // The same for a part of the story.
    bool reach(const board::MissionView& m) {
        if (!m.mission->story) return false;
        const double limit = Progress::limit(goalKey(*m.mission), 0);
        return score(goalKey(*m.mission), limit > 0 ? m.ridden <= limit : m.mission->school ? m.once : m.waited == 0, m.spills == 0);
    }
    // At the finish of a whole ride, from the top. True if something came of it.
    bool reach(const RideView& ride) {
        const std::string key = level().key;
        bool more = false;
        const auto got = [&](const std::string& goal) { double& had = records_["goal." + goal]; if (had > 0) return false; had = 1; return more = true; };
        if (const double limit = Progress::limit(key, ride.course ? ride.course->length : 0); limit > 0) more = score(key, ride.finish <= limit, falls_ == 0);
        if (key == Progress::test && falls_ <= Progress::testFalls) got("test");
        return more;
    }
    std::string testWords(const RideView& ride) const {
        if (level().key != std::string(Progress::test) || settings.everything || !alone() || practicing() || ride.returns > 0 || record("goal.", "test") > 0) return "";
        return " " + std::to_string(falls_) + " falls. With three or less, everything up to black opens.";
    }
    std::string goalWords() const {
        const std::string key = level().key;
        if (practicing() || !Progress::hasGoals(key)) return "";
        const bool fast = record("goal.fast.", key) > 0, clean = record("goal.clean.", key) > 0;
        return record("goal.both.", key) > 0 ? " Fast and Clean in one ride, done." : fast && clean ? " Fast and Clean are done. Now do both in one ride." : fast ? " Fast is done. Clean is still out there." : clean ? " Clean is done. Fast is still out there." : " Fast and Clean are still out there.";
    }
    // The way the run's own time is told at its end.
    static std::string limitWords(const board::Level* l, double limit) { const std::string t = board::RideClock::told(std::floor(limit)); return l && l->race ? t.substr(0, t.size() - 3) : std::to_string(int(limit)) + " s"; }
    void drawGoals(double x, double y, double size, const std::string& key_, double length, double show, bool stacked = false, bool centred = false) {
        const double limit = Progress::limit(key_, length);
        const board::Level* l = nullptr;
        for (const board::Level& it : board::levels) if (key_ == it.key) l = &it;
        const std::string words[] = {"Fast: " + (limit > 0 ? "under " + (key_.rfind("story/", 0) == 0 ? board::RideClock::told(limit).substr(0, 4) : limitWords(l, limit)) : key_ == "story/welcome" ? "all of it in one run" : "nobody waits for you"), "Clean: no crashes", "Both in one ride"};
        const auto wide = [&](int i) { return Canvas::textWidth(Body, words[i], size) + size * 2.6; };
        if (centred) x -= (wide(0) + wide(1) + wide(2) - size * 2.6) / 2;
        for (int i = 0; i < 3; ++i) {
            const bool had = record(goalKinds[i], key_) > 0;
            const double at = x + (stacked || i == 0 ? 0 : i == 1 ? wide(0) : wide(0) + wide(1)), line = y + (stacked ? i * size * 1.4 : 0);
            c_.turned(had ? Blot : Ring, {at, line - size * 0.3}, size * 1.15, size * 1.15, i * 1.3, fade(had ? rust : wash, show));
            c_.text(Body, words[i], at + size * 0.95, line, size, fade(had && goalNew_[i] && ended_ > 0 ? rust : ink, show));
        }
    }

    // ---------- three ways on, after every ride ----------

    struct Card { std::string kind, name, why; Way to; std::string run = {}; };  // `run`: whose dot goes after the name, as in dotOf
    std::vector<Card> ahead_;  // one to ride, one to learn, and one to find or to do with somebody
    std::vector<Row> cards_;   // where they were drawn
    std::map<std::string, std::string> asks_;  // of a board, by run: see Demands.h
    const std::string& asksOf(const board::Level& l) {
        std::string& asks = asks_[std::string(l.key) + "#" + std::to_string(l.remade)];
        if (asks.empty()) asks = board::demandsOf(map_ && map_->id == l.id ? *map_ : board::Course(l.id)) + ".";
        return asks;
    }
    bool unsaved_ = false;     // something opened that the host hasn't been told to keep
    std::string sideKeys() const { return pad_ ? key("d-pad", "") : "[Left] [Right]"; }
    void pickAhead(int i) { const int n = int(ahead_.size()); if (n) { chosen_[Ahead] = (i + n) % n; moved_ = 0; } }
    // What is done for the sake of a locked run.
    Card earning(const std::string& kind, const std::string& locked) const {
        const Progress::Ask whole = askOf(locked), a = root(whole);
        Card c{kind, "", (Progress::wants(whole) - Progress::have(whole, progress()) <= 1 && a.kind == whole.kind && std::string(a.on) == whole.on ? "Opens " : "On the way to ") + dotted(locked), toward(a)};
        if (a.kind == Progress::Fast || a.kind == Progress::Clean) c.name = (a.kind == Progress::Fast ? "Fast on " : "Clean on ") + runName(a.on);
        else if (leads(c.to)) c.name = nameOf(c.to);
        if (a.kind == Progress::Ways) c.why = "Find a side trail. " + c.why;
        return c;
    }
    void lookAhead() {
        ahead_.clear();
        const std::string now = mission_ < 0 && lesson_ < 0 ? level().key : "";
        std::string locked[Progress::LaneCount];
        if (!settings.everything) for (const std::string& key : teased()) if (const Progress::Gate* g = gateOf(key)) locked[g->lane] = key;
        const auto add = [&](const Card& c) {
            const auto same = [&](const Card& o) { return o.to.lesson == c.to.lesson && o.to.course == c.to.course && o.to.mission == c.to.mission && o.to.trail == c.to.trail; };
            if (!leads(c.to) || std::any_of(ahead_.begin(), ahead_.end(), same)) return false;
            ahead_.push_back(c);
            ahead_.back().run = keyOf(c.to);
            return true;
        };
        const auto run = [&](const std::string& key) {
            std::string why;
            for (const std::string& shut : locked) if (!shut.empty()) if (const Progress::Ask a = askOf(shut); a.kind <= Progress::Clean && key == a.on) why = (a.kind == Progress::Fast ? "Beat the Fast time. Opens " : a.kind == Progress::Clean ? "Don't crash. Opens " : "Opens ") + dotted(shut);
            if (why.empty() && record("open.", key) > 0 && finishedAs(key) < 0) why = "You opened this one";
            const int course = wayTo(key).course;
            if (why.empty() && course > 0) why = wayTo(key).trail >= 0 ? "A run on The Mountain" : levelOf(course).teaches;
            return Card{"Ride", runName(key), why, wayTo(key)};
        };
        // One to ride.
        const std::string first = Progress::starts[0], opened = settings.everything ? "" : fresh();
        if (finishedAs(first) < 0 && now != first) add(run(first));
        else if (!opened.empty() && opened != now) add(run(opened));
        else if (locked[Progress::Ride].empty() || !add(earning("Ride", locked[Progress::Ride]))) { if (const std::string next = unridden(); !next.empty()) add(run(next)); }
        if (ahead_.empty()) { const Way to = afterLevel(); add({"Ride", nameOf(to), to.lesson >= 0 ? board::Lessons::teaches(to.lesson) : levelOf(to.course).teaches, to}); }
        // One to get better: what they fell on, or the next skill. Lessons are about edges, so whoever lets the game do those has the goals of this run first.
        const size_t had = ahead_.size();
        const bool edges = settings.level == board::Helper::Expert, goals = !now.empty() && Progress::hasGoals(now);
        const auto goal = [&] {
            if (!goals) return;
            const bool clean = record("goal.clean.", now) <= 0;
            const std::string under = "under " + limitWords(&level(), Progress::limit(now, 0));
            if (!clean && record("goal.fast.", now) > 0) { if (dotOf(now) != Full) add({"Get better", "Fast and Clean on " + runName(now), "Both in one ride: " + under + " without a crash", wayTo(now)}); }
            else add({"Get better", (clean ? "Clean on " : "Fast on ") + runName(now), clean ? "The whole way down without a crash" : "U" + under.substr(1), wayTo(now)});
        };
        if (!edges) goal();
        if (ahead_.size() == had && edges && lastFall_ != board::Fall::None) if (const Way to = lessonFor(lastFall_); leads(to)) add({"Get better", nameOf(to), "This is what caught you out", {to.lesson}});
        if (ahead_.size() == had && !locked[Progress::Skill].empty()) add(earning("Get better", locked[Progress::Skill]));
        for (int i = 0; i < int(board::Lessons::Count) && ahead_.size() == had; ++i) if (stars(i) <= 0) add({"Get better", board::Lessons::titleOf(i), board::Lessons::teaches(i), {i}});
        if (ahead_.size() == had) goal();
        // And one to find something, or to ride with somebody.
        const size_t two = ahead_.size();
        const auto mission_ahead = [&](int i, const std::string& why) { add({"Ride along", nameOf(Way{-1, 0, 0, i}), why, {-1, 0, 0, i}}); };
        const bool telling_ = mission_ >= 0 && missionNow().story && onto() >= 0;
        if (!locked[Progress::Find].empty()) {
            Card c = earning("Look around", locked[Progress::Find]);
            if (c.to.mission >= 0) c.kind = "Ride along";
            if (!telling_ || c.to.mission == onto()) add(c);
        }
        if (telling_ && ahead_.size() == two) mission_ahead(onto(), "The story goes on");
        if (ahead_.size() == two && missionStars(campaign()) <= 0) mission_ahead(campaign(), "The story goes on");
        for (int i : errands()) if (ahead_.size() == two && missionStars(i) <= 0) mission_ahead(i, board::missions()[size_t(i)].kind);
        if (ahead_.size() == two) if (const std::string key = unexplored(); !key.empty()) add({"Look around", runName(key), "There's a side trail you haven't found", wayTo(key)});
        if (ahead_.size() == two && exists("mountain")) add({"Look around", runName("mountain"), "There's always more up there", wayTo("mountain")});
        chosen_[Ahead] = telling_ ? int(ahead_.size()) - 1 : 0;  // the story goes on by itself, as it always did
    }
    std::vector<Row> drawAhead(double x, double y, double w, double h, double show) {
        cards_.clear();
        const double apart = 14, n = double(ahead_.size()), each = (w - apart * (n - 1)) / std::max(1.0, n), big = h > 200 ? 1.45 : 1;
        for (size_t i = 0; i < ahead_.size(); ++i) {
            const Card& c = ahead_[i];
            const bool on = int(i) == chosen_[Ahead];
            const double left = x + (each + apart) * double(i), room = each - 28 * big;
            cards_.push_back({left, y, each, h});
            c_.sprite(Panel, left, y, each, h, on ? fade(ink, 0.92 * show) : fade(wash, 0.13 * show));
            c_.text(Body, c.kind, left + 14 * big, y + 24 * big, 15 * big, fade(on ? paper : rust, show));
            const std::string name = withDot(c.name, c.run);
            const double size = std::min(29 * big, 29 * big * room / std::max(1.0, Canvas::textWidth(ui::Title, name, 29 * big)));
            c_.text(ui::Title, name, left + 14 * big, y + 54 * big, size, fade(on ? paper : ink, show));
            c_.paragraph(Body, c.why, left + 14 * big, y + 78 * big, 15.5 * big, room, fade(on ? paper : ink, 0.9 * show));
        }
        return cards_;
    }
    // A part of the menu that has just come up is marked, and says why it's there.
    void drawFresh(const std::vector<std::string>& words) {
        bool told = false;
        for (const Progress::Menu& m : Progress::menus()) for (size_t i = 0; i < words.size() && i < rows_.size(); ++i) {
            if (words[i].rfind(m.name, 0) != 0 || record("open.", m.key) != 1) continue;
            c_.turned(Blot, {rows_[i].x - 14, rows_[i].y + rows_[i].h * 0.5}, 24, 24, 0.7, rust);
            if (!told) strip(m.why, std::max(900.0, c_.width - 300), 600, 21, 480, 1);
            told = true;
        }
    }
    WayDown::Lock lockOf(int item) const { for (const WayDown& w : waysDown()) if (w.item == item) return w.lock; return WayDown::Open; }
    // What markOf calls it.
    std::string keyOf(const WayDown& w) const {
        if (w.item >= ownItem) return board::ownLevels()[size_t(w.item - ownItem)]->key;
        if (w.item < board::levelCount) return board::levels[w.item].key;
        const int trail = board::theMountain().drops()[size_t(w.item - board::levelCount)].trail;
        return trail < 0 ? "mountain" : "mountain/" + board::theMountain().trails[size_t(trail)].name;
    }
    // The one being ridden, or last ridden.
    int here() const {
        if (board::isOwn(level().id)) return ownItem + int(level().id) - board::firstOwn;
        if (level().id != board::CourseId::Mountain) return place();
        const auto drops = board::theMountain().drops();
        for (size_t i = 1; i < drops.size(); ++i) if (drop_.trail >= 0 && drops[i].trail == drop_.trail) return board::levelCount + int(i);
        return board::levelCount;
    }
    const board::TrailMap& ground() const {
        if (!trailMap_) trailMap_ = std::make_unique<board::TrailMap>(board::theMountain());
        return *trailMap_;
    }

    std::vector<std::string> choices() const {
        std::vector<std::string> all;
        switch (screen_) {
        case Title:
            if (!met_ && alone()) {
                all = {"Start riding", "I already ride"};
                if (update_.stage) all.push_back(updateWords());
                if (together_) all.push_back("Friends");
                all.push_back("Settings");
                if (canQuit) all.push_back("Quit");
                return all;
            }
            all = {lesson_ >= 0 ? std::string("Learn: ") + board::Lessons::titleOf(lesson_) : std::string("Ride ") + level().name}; if (update_.stage) all.push_back(updateWords()); places(all); if (alone()) all.push_back("Pass to a friend"); if (canQuit) all.push_back("Quit"); return all;
        case Pause: all = {"Resume", practicing() ? "Back to the top" : "Restart"}; if (practicable_ && (practicing() || isOpen("menu.practice"))) all.push_back(practicing() ? "Change your spot" : "Practice a spot"); if (planned() && friends_.guest() && !friends_.plan.said) all.push_back("Ready for " + nextName()); if (planned() && !friends_.guest()) { all.push_back("Go to " + nextName() + " now"); all.push_back("Stay on this run"); } if (friends_.half) all.push_back(std::string("Difficulty: ") + board::Helper::nameOf(settings.level)); places(all); if (picksBoard() && isOpen("menu.board")) all.push_back(std::string("Board: ") + board::Boards::at(board()).name); all.push_back("How to ride"); if (friends_.half != 2) all.push_back("Main menu"); return all;
        case Friends: for (const Choice& c : company()) all.push_back(c.words); return all;
        case Code: return {"Join"};
        case Where: for (const Back& b : backs()) all.push_back(b.words); return all;
        case Skill: { for (int i = 0; i < board::Helper::LevelCount; ++i) all.push_back(board::Helper::nameOf(i)); return all; }
        case Stance: return {"Left foot", "Right foot"};
        case Rack: for (int i : rack()) all.push_back(board::Boards::at(i).name); return all;
        case Ahead: for (const Card& c : ahead_) all.push_back(c.name); if (all.empty()) all.push_back("Back"); return all;
        case How: return {starting_ ? "Drop in" : "Back"};
        case Map: for (const WayDown& w : waysDown()) if (tabFor(w) == group_[Map]) all.push_back(w.name); return all;
        case Errands: for (int i : errands()) all.push_back(board::missions()[size_t(i)].title); return all;
        case Story: for (int i : parts()) all.push_back(missionStars(i) > 0 ? board::missions()[size_t(i)].title : "New mission"); return all;
        case Lessons: for (int i : inside()) all.push_back(board::Lessons::titleOf(i)); return all;
        case News: for (int i = 0; i < board::Trials::Count; ++i) all.push_back(board::Trials::about(i).name); all.push_back("Back"); return all;
        case Options_: for (const char* name : optionGroups) all.push_back(name); if (alone()) all.push_back("New features"); all.push_back("Back"); return all;
        case Group: for (int i : inside()) all.push_back(optionNames[i]); all.push_back("Back"); return all;
        case Keys: all = {"Lean left", "Lean right", "Left foot", "Right foot", "Twist left", "Twist right", "Get up", "Lean forward", "Lean back", "Jump", "Press front foot", "Press back foot", "Left hand", "Right hand", "Save clip", "Reset to default", "Back"}; if (!canClip) all.erase(all.begin() + bindable()); return all;
        default: return {""};
        }
    }

    // The long lists come in parts. Those of the runs and the lessons are tabs across the top, by how hard they are; those of
    // Settings are screens of their own, because left and right change a setting there.
    struct Tab { const char* name; board::Rating rating; };
    static const std::vector<Tab>& tabsOf(Screen of) {
        static const std::vector<Tab> levels = {{"Easy", board::Rating::Green}, {"Medium", board::Rating::Blue}, {"Hard", board::Rating::Black}, {"Parks", board::Rating::Park}, {"Boarder cross", board::Rating::Race}, {"Skills", board::Rating::Skills}, {"Freeride", board::Rating::Open}, {"Whitebox", board::Rating::Whitebox}, {"Yours", board::Rating::Yours}};
        static const std::vector<Tab> lessons(levels.begin(), levels.begin() + 3), none;
        return of == Map ? levels : of == Lessons ? lessons : none;
    }
    static int tabFor(const WayDown& way) {
        if (way.item < ownItem) return tabFor(Map, way.race ? board::Rating::Race : way.rating);
        const board::OwnLevel& own = *board::ownLevels()[size_t(way.item - ownItem)];
        return tabFor(Map, !own.whitebox ? board::Rating::Yours : own.level.race ? board::Rating::Race : own.level.skills ? board::Rating::Skills : board::Rating::Whitebox);
    }
    static bool tabbed(Screen of) { return of == Map || of == Lessons; }
    static int tabFor(Screen of, board::Rating rating) {
        if (rating == board::Rating::DoubleBlack) rating = board::Rating::Black;
        const std::vector<Tab>& tabs = tabsOf(of);
        for (size_t t = 0; t < tabs.size(); ++t) if (tabs[t].rating == rating) return int(t);
        return 0;
    }
    int tabOf(Screen of, int i) const {
        if (of == Lessons) return tabFor(of, board::Lessons::ratingOf(i));
        for (const WayDown& w : waysDown()) if (w.item == i) return tabFor(w);
        return -1;
    }
    enum Option { OnScreen, StanceIs, Loudness, Music, Triggers, Rumble, Moves, Sticks, CameraIs, BestRide, LeanBy, Light, KeysOf, LevelIs, ClipIs, BoardIs, ZanyAre, RivalsAre, PicturesAre, Everything, OptionCount };
    static constexpr const char* optionNames[OptionCount] = {"Display", "Stance", "Sound", "Music", "Trigger strength", "Vibration", "Rider moves", "Sticks", "Camera", "Best run ghost", "Lean", "Light", "Key bindings", "Difficulty", "Clips", "Board", "Zany runs", "Boarder Cross rivals", "Photos", "Open everything"};
    static constexpr const char* optionGroups[] = {"Riding", "Graphics", "Sound", "Controls"};
    std::vector<int> optionsIn(int group) const {
        static const std::vector<int> all[] = {{LevelIs, StanceIs, LeanBy, BestRide, RivalsAre, BoardIs, ZanyAre, Everything}, {OnScreen, CameraIs, Light, ClipIs, PicturesAre, Moves}, {Loudness, Music}, {Sticks, Triggers, Rumble, KeysOf}};
        std::vector<int> open = all[group];
        if (!isOpen("menu.board")) open.erase(std::remove(open.begin(), open.end(), int(BoardIs)), open.end());
        if (!knowsOnes()) open.erase(std::remove(open.begin(), open.end(), int(Moves)), open.end());  // it would give away a surprise
        if (!canClip) open.erase(std::remove(open.begin(), open.end(), int(ClipIs)), open.end());
        if (!canPick) open.erase(std::remove(open.begin(), open.end(), int(PicturesAre)), open.end());
        return open;
    }
    // What the open part of the list holds: runs as in waysDown, lessons by number, or options.
    std::vector<int> inside(Screen of) const {
        if (of == Group) return optionsIn(group_[Group]);
        std::vector<int> all;
        if (of == Map) { for (const WayDown& w : waysDown()) if (tabFor(w) == group_[of]) all.push_back(w.item); }
        else for (int i = 0; i < int(board::Lessons::Count); ++i) if (tabOf(of, i) == group_[of]) all.push_back(i);
        return all;
    }
    std::vector<int> inside() const { return inside(screen_); }
    int insideAt(Screen of) const { const std::vector<int> all = inside(of); return all[size_t(std::max(0, std::min(int(all.size()) - 1, chosen_[of])))]; }
    // Opens the part that holds this one, and chooses it.
    void pick(Screen of, int i) {
        group_[of] = std::max(0, tabOf(of, i));
        const std::vector<int> all = inside(of);
        chosen_[of] = int(std::find(all.begin(), all.end(), i) - all.begin());
    }
    void turnTo(int tab) {
        const int n = int(tabsOf(screen_).size());
        const int from = group_[screen_], way = tab < from ? n - 1 : 1;
        for (group_[screen_] = tab = (tab + n) % n; inside().empty(); group_[screen_] = tab) tab = (tab + way) % n;  // a guest finds no levels there
        if (tab == from) return;
        chosen_[screen_] = 0;
        // The one last ridden, where it is in here.
        const int last = screen_ == Map ? here() : lesson_;
        if (last >= 0 && tabOf(screen_, last) == tab) pick(screen_, last);
        moved_ = 0;
        rows_.clear();
    }

    // The host's plan for another hill.
    static constexpr double hurry = 15;  // s after which the host is told that they can go without waiting
    bool planned() const { return together_ && !alone() && friends_.plan.course > 0; }
    std::string nextName() const {
        const int i = friends_.plan.mission;
        if (i < 0 || i >= board::Missions::count()) return levelOf(friends_.plan.course).name;
        return board::missions()[size_t(i)].story && missionStars(i) <= 0 ? "a new mission" : dotted(board::missions()[size_t(i)]);
    }
    std::string planWords() const {
        const FriendsView::Plan& p = friends_.plan;
        const std::string button = key("triangle", "Enter"), count = std::to_string(p.ready) + " of " + std::to_string(p.all) + " ready for " + nextName();
        if (friends_.guest()) return p.said ? count : (friends_.here.empty() ? std::string("The host") : friends_.here.front().name) + " picked " + nextName() + ". Ready? " + button;
        return count + (p.age > hurry ? ". " + button + " go now" : "");
    }
    // Where the title and the pause lead to. In company the host picks the hill, and nobody has lessons.
    void places(std::vector<std::string>& all) const {
        if (alone() || duo()) all.push_back("Campaign");
        if (alone() && isOpen("menu.lessons")) all.push_back("Lessons");
        if (alone() || !friends_.guest() || onMountain()) all.push_back("Trail map");
        if (alone() && isOpen("menu.missions")) all.push_back("Missions");
        if (together_) all.push_back("Friends");
        all.push_back("Settings");
    }
    // Where a reset can lead with friends on the hill: next to one of them, the last spot, or the top.
    enum { NobodyYet = -1, LastSpot = -2, Top = -3 };
    struct Back { std::string words; int64_t to; int color = -1; };
    std::vector<Back> backs() const {
        std::vector<Back> all;
        for (const auto& p : friends_.here) if (p.seen) all.push_back({"Next to " + p.name, int64_t(p.id), p.color});
        if (spot_) all.push_back({"Your last spot", LastSpot});
        all.push_back({"The top", Top});
        return all;
    }
    // What the reset button does. Alone it goes straight back, to the top or to the last spot. In company it
    // asks where to, and what was chosen last time is offered first.
    void askWhere(Commands& out, bool top) {
        const std::vector<Back> all = backs();
        if (alone() || mission_ >= 0 || all.front().color < 0) { (top ? out.restart : out.back) = true; return; }
        open(Where);
        int at = -1;
        for (size_t i = 0; i < all.size(); ++i) if (all[i].to == (top ? int64_t(Top) : backTo_)) at = int(i);
        if (at < 0) {  // the friend who is nearest
            double least = 1e9;
            for (size_t i = 0, k = 0; i < friends_.here.size(); ++i) {
                if (!friends_.here[i].seen) continue;
                const double away = board::length(friends_.here[i].head - at_);
                if (away < least) { least = away; at = int(k); }
                ++k;
            }
        }
        chosen_[Where] = at;
    }
    void goTo(const Back& back, Commands& out) {
        backTo_ = back.to;
        ready();
        riding_ = 4.5;  // the name of the hill is known by now
        if (back.to == Top) out.restart = true;
        else if (back.to == LastSpot) out.back = true;
        else { out.friends = Commands::GoTo; out.who = uint64_t(back.to); }
    }
    std::string updateWords() const {
        switch (update_.stage) {
        case board::Update::Fetching: return "Updating, " + std::to_string(update_.percent()) + "%";
        case board::Update::Fetched: return "Restart to update";
        case board::Update::Failed: return "Try the update again";
        default: return "Update the game";
        }
    }
    // Five digits, typed or turned one by one. They stay there for the next time.
    void enterCode(const MenuInput& in, uint32_t did, Commands& out) {
        static const char* const names[] = {"Zero", "One", "Two", "Three", "Four", "Five", "Six", "Seven", "Eight", "Nine"};
        const int last = int(code_.size()) - 1;
        for (const std::string& k : in.keys) {
            bool typed = false;
            for (int i = 0; i < 10; ++i) if (k == names[i] || k == std::string("NumPad") + names[i]) { code_[size_t(digit_)] = char('0' + i); digit_ = std::min(last, digit_ + 1); typed = true; }
            if (k == "BackSpace") { digit_ = std::max(0, digit_ - 1); typed = true; }
            if (!typed) did |= meaning(k);
        }
        if (did & Left) digit_ = std::max(0, digit_ - 1);
        if (did & Right) digit_ = std::min(last, digit_ + 1);
        char& c = code_[size_t(digit_)];
        if (did & Up) c = c == '9' ? '0' : char(c + 1);
        if (did & Down) c = c == '0' ? '9' : char(c - 1);
        if (in.click) for (size_t i = 0; i < digits_.size(); ++i) if (within(digits_[i], mouse_)) digit_ = int(i);
        if (did & (Circle | Options)) { goBack(); return; }
        if (!(did & Cross) && !(in.click && within(join_, mouse_))) return;
        out.friends = Commands::JoinCode;
        out.who = uint64_t(std::atoi(code_.c_str()));
        mission_ = -1;
        if (board::isOwn(board::CourseId(course_ - 1))) out.course = course_ = int(board::levels[0].id) + 1;  // nobody else has the file
        goBack();
    }
    void drawCode() {
        const double size = 130, apart = 150, x = c_.width / 2 - apart * 0.5 * double(code_.size());
        digits_.clear();
        c_.text(Body, "Ask whoever is hosting for their five digits.", c_.width / 2, 196, 23, ink, Align::Centre);
        for (size_t i = 0; i < code_.size(); ++i) {
            const double at = x + apart * (double(i) + 0.5);
            const bool on = int(i) == digit_;
            digits_.push_back({at - size / 2, 260, size, 180});
            sheet(at - size / 2, 260, size, 180, on ? 1 : 0.6);
            c_.text(ui::Title, std::string(1, code_[i]), at, 390, 120, on ? ink : wash, Align::Centre);
            if (on) c_.line(StrokeFull, {at - 44, 420}, {at + 44, 420}, 14, rust);
        }
        join_ = {c_.width / 2 - 110, 490, 220, 70};
        c_.line(StrokeFull, {c_.width / 2 - 90, 524}, {c_.width / 2 + 90, 524}, 60, ink);
        c_.text(ui::Title, "Join", c_.width / 2, 540, 44, paper, Align::Centre);
    }

    struct Choice { std::string words; int act = Commands::NoChange; uint64_t who = 0; };
    std::vector<Choice> company() const {
        std::vector<Choice> all;
        if (friends_.half == 2) {
            for (const auto& p : friends_.here) all.push_back({"Go to " + p.name, Commands::GoTo, p.id});
            if (friends_.canSwap) all.push_back({"Swap controllers", Commands::Swap});
            all.push_back({"End split screen", Commands::Unsplit});
            all.push_back({"Back"});
            return all;
        }
        const bool open = friends_.stage == FriendsView::Alone || friends_.homely;  // to friends from elsewhere
        const auto add = [&](const std::string& words, int act, const FriendsView::Person& p) { if (all.size() < 9) all.push_back({words + p.name, act, p.id}); };
        if (friends_.half == 0 && friends_.canSplit) all.push_back({pads_ ? "Split screen" : "Split screen (needs a controller)", Commands::Split});
        if (friends_.homely) for (const auto& p : friends_.here) add("Go to ", Commands::GoTo, p);
        if (open && friends_.ready) {
            for (const auto& p : friends_.asking) add("Join ", Commands::Join, p);
            all.push_back({"Ride with friends", Commands::Host});
            if (friends_.codes) all.push_back({"Join with a code", Commands::JoinCode});
        }
        if (friends_.stage == FriendsView::Joining) all.push_back({"Cancel", Commands::Leave});
        if (!open && friends_.stage != FriendsView::Joining) {
            for (const auto& p : friends_.here) add("Go to ", Commands::GoTo, p);
            for (const auto& p : friends_.around) add(p.asked ? "Invite again: " : "Invite ", Commands::Invite, p);
            all.push_back({"Ride solo", Commands::Leave});
        }
        if (friends_.half == 1) {
            if (friends_.canSwap && !friends_.waking) all.push_back({"Swap controllers", Commands::Swap});
            all.push_back({settings.stacked ? "Put halves side by side" : "Put halves top and bottom", Commands::Stack});
            all.push_back({"End split screen", Commands::Unsplit});
        }
        all.push_back({"Back"});
        return all;
    }

    void accept(int at, Commands& out) {
        const std::string words = choices()[size_t(at)];
        const auto lead = [&] {
            if (words == "Campaign" && parts().size() > 1) { open(Story); return; }
            if (words == "Campaign") { rideMission(campaign(), out); return; }  // nothing to choose from yet
            for (const auto& menu : board::Progress::menus()) if (words == menu.name) lookedAt(menu.key, out);
            open(words == "Lessons" ? Lessons : words == "Trail map" ? Map : words == "Missions" ? Errands : words == "Friends" ? Friends : Options_); };
        switch (screen_) {
        case Title:
            // Whichever way somebody new sets out, they are asked how much of it they want to do.
            if (update_.stage && words == updateWords()) { out.update = update_.stage != board::Update::Fetching; updating_ = true; break; }
            testing_ = words == "I already ride";
            if (words == "Start riding" || testing_ || words == "Pass to a friend") {
                if (met_) welcome();
                starting_ = true; open(Skill); chosen_[Skill] = testing_ ? board::Helper::Expert : board::Helper::Beginner;
                break;
            }
            if (!met_ && !picked_ && words != "Settings" && words != "Quit") { toward_ = at; starting_ = false; open(Skill); chosen_[Skill] = board::Helper::Beginner; break; }
            if (at == 0 || words.rfind("Ride ", 0) == 0) { if (lesson_ >= 0) rideLesson(lesson_, out); else rideCourse(course_, out); }
            else if (words == "Quit") out.quit = true;
            else lead();
            break;
        case Pause:
            if (at == 0) goBack();
            else if (at == 1) { ready(); out.restart = true; }
            else if (words.rfind("Difficulty: ", 0) == 0) askLevel();
            else if (words.rfind("Board: ", 0) == 0) { lookedAt("menu.board", out); openRack(); }
            else if (words == "Practice a spot" || words == "Change your spot") { lookedAt("menu.practice", out); pickSpot(out); }
            else if (words == "How to ride") { starting_ = false; open(How); }
            else if (words == "Stay on this run") { ready(); riding_ = 4.5; out.friends = Commands::Stay; }
            else if (planned() && words == (friends_.guest() ? "Ready for " + nextName() : "Go to " + nextName() + " now")) { ready(); riding_ = 4.5; out.friends = Commands::Agree; }
            else if (words == "Main menu") { under_.clear(); show(Title); leave(out); }
            else lead();
            break;
        case Code: break;  // enterCode
        case Friends: {
            const Choice c = company()[size_t(at)];
            if (c.act == Commands::Split && !pads_) break;  // one keyboard has too few keys for two
            if (c.act == Commands::NoChange) { goBack(); break; }
            if (c.act == Commands::JoinCode) { open(Code); digit_ = 0; break; }
            out.friends = c.act;
            out.who = c.who;
            if (c.act == Commands::GoTo) ready();
            if (c.act == Commands::Host || c.act == Commands::Join || c.act == Commands::Split) mission_ = -1;
            if (c.act == Commands::Host || c.act == Commands::Split) lesson_ = -1;  // nobody has lessons in company
            if (c.act == Commands::Split) { ready(); if (solo_ < 0) solo_ = settings.level; split_ = false; apart_ = 0; askLevel(); }  // there is time while the other half loads
            if ((c.act == Commands::Host || c.act == Commands::Join) && board::isOwn(board::CourseId(course_ - 1))) out.course = course_ = int(board::levels[0].id) + 1;  // nobody else has the file
            if (c.act == Commands::Stack) { settings.stacked = !settings.stacked; out.settingsChanged = true; row_ = company()[size_t(at)].words; }
            break;
        }
        case Map: {
            const int item = inside()[size_t(at)];
            for (const WayDown& w : waysDown()) if (w.item == item && w.lock != WayDown::Open) { if (const Way to = toward(askOf(keyOf(w))); leads(to)) take(to, out); return; }  // off to what opens it
            if (item < board::levelCount) { rideCourse(int(board::levels[item].id) + 1, out); break; }
            if (item >= ownItem) { if (const int id = board::firstOwn + item - ownItem; board::standing(board::CourseId(id))) rideCourse(id + 1, out); break; }
            const auto to = board::theMountain().drops()[size_t(item - board::levelCount)];
            if (midRide()) { ready(); out.restart = true; openRun(); }
            else if (!alone() && friends_.guest()) { goBack(); break; }  // the host has moved on to another hill
            else rideCourse(int(board::CourseId::Mountain) + 1, out);
            (level().id == board::CourseId::Mountain && mission_ < 0 ? drop_ : nextDrop_) = to;
            break;
        }
        case News:
            if (at == board::Trials::Count) goBack();
            else settings.trials.on[at] = !settings.trials.on[at];
            break;
        case Where: goTo(backs()[size_t(at)], out); break;
        case Skill:
            settings.level = at; out.settingsChanged = true;
            if (ask_ == Changing) { goBack(); break; }
            if (ask_ == Newcomer) { open(Stance); chosen_[Stance] = settings.goofy; break; }
            if (!starting_) { picked_ = true; under_.clear(); show(Title); accept(toward_, out); break; }
            open(Stance); chosen_[Stance] = settings.goofy; break;
        case Stance:
            settings.goofy = at == 1; out.settingsChanged = true;
            if (ask_ == Newcomer) {
                ask_ = Nobody; ready(); riding_ = 4.5;
                if (mission_ >= 0) openMission(); else out.restart = true;
                break;
            }
            if (starting_ && !testing_) { starting_ = false; rideMission(firstClass(), out); break; }  // Walt shows the rest
            open(How); break;
        case Rack: if (const int b = rack()[size_t(at)]; rides(b)) { settings.board = b; if (double& is = records_["open.board." + std::to_string(b)]; is == 1) is = 2; out.settingsChanged = true; goBack(); } break;
        case Ahead: if (at < int(ahead_.size())) { const Way to = ahead_[size_t(at)].to; take(to, out); } else goBack(); break;
        case How: if (starting_) { starting_ = false; take(wayTo(board::Progress::test), out); } else goBack(); break;
        case Errands: rideMission(errands()[size_t(at)], out); break;
        case Story: rideMission(parts()[size_t(at)], out); break;
        case Brief: ready(); riding_ = 4.5; break;
        case Lessons: rideLesson(inside()[size_t(at)], out); break;
        case Options_:
            if (words == "Back") goBack();
            else if (at >= int(std::size(optionGroups))) { open(News); chosen_[News] = firstRow_ = board::Trials::Ends; }  // on what is still being tried out
            else { group_[Group] = at; chosen_[Group] = 0; open(Group); }
            break;
        case Group:
            if (words == "Back") goBack();
            else if (inside()[size_t(at)] == KeysOf) open(Keys);
            else if (inside()[size_t(at)] == BoardIs) openRack();
            else change(at, 0, out);
            break;
        case Keys:
            if (at < bindable()) { waiting_ = at; refused_.clear(); }
            else if (at == bindable()) { const Settings fresh; for (int i = 0; i < actions; ++i) settings.keys[i] = fresh.keys[i]; out.settingsChanged = true; }
            else goBack();
            break;
        default: break;
        }
    }

    // way is -1 or 1, or 0 for a plain press, which goes round.
    void change(int at, int way, Commands& out) {
        if (screen_ == News && at < board::Trials::Count) settings.trials.on[at] = way == 0 ? !settings.trials.on[at] : way > 0;
        if (screen_ != Group || at >= int(inside().size())) return;
        const int option = inside()[size_t(at)];
        if (option == KeysOf) return;
        if (option == PicturesAre) { out.pickPictures = way == 0; return; }
        const auto slide = [&](double& v) {
            if (way == 0) v = v > 0.95 ? 0 : v + 0.25;
            else v += way * 0.1;
            v = std::max(0.0, std::min(1.0, std::round(v * 20) / 20));
        };
        if (option == OnScreen) settings.view = (settings.view + (way < 0 ? 2 : 1)) % Settings::ViewCount;
        if (option == StanceIs) settings.goofy = !settings.goofy;
        if (option == Loudness) slide(settings.volume);
        if (option == Music) slide(settings.music);
        if (option == Triggers) slide(settings.triggers);
        if (option == Rumble) slide(settings.rumble);
        if (option == Moves) settings.onTwos = !settings.onTwos;
        if (option == Sticks) settings.swapSticks = !settings.swapSticks;
        if (option == LevelIs) settings.level = (settings.level + (way < 0 ? int(board::Helper::LevelCount) - 1 : 1)) % board::Helper::LevelCount;
        if (option == BoardIs) do settings.board = (settings.board + (way < 0 ? int(board::Boards::Count) - 1 : 1)) % board::Boards::Count; while (!rides(settings.board));
        if (option == Everything) { settings.everything = !settings.everything; refresh(); opened_.clear(); }
        if (option == CameraIs) nextCamera(way < 0 ? -1 : 1);
        if (option == BestRide) settings.ghost = !settings.ghost;
        if (option == RivalsAre) settings.rivals = !settings.rivals;
        if (option == ZanyAre) settings.zany = !settings.zany;
        if (option == LeanBy) settings.screenLean = !settings.screenLean;
        if (option == Light) settings.light = (settings.light + (way < 0 ? board::lightLevelCount : 1)) % (board::lightLevelCount + 1);
        if (option == ClipIs) {
            constexpr int n = int(std::size(clipLengths));
            const int now = int(std::find(clipLengths, clipLengths + n, settings.clip) - clipLengths);
            settings.clip = clipLengths[(now + (way < 0 ? n - 1 : 1)) % n];
        }
        out.settingsChanged = true;
    }

    const char* leanName() const { return settings.screenLean ? "Where the stick points" : "Across the board"; }
    void nextCamera(int way) { constexpr int n = board::RideCamera::StyleCount; settings.camera = (settings.camera + n + way) % n; }

    void takeKey(const MenuInput& in, Commands& out) {
        if (in.pressed & (Circle | Options)) { waiting_ = -1; return; }
        if (in.keys.empty()) return;
        const std::string key = in.keys.front();
        if (key == "Escape") { waiting_ = -1; return; }
        for (const char* taken : {"BackSpace", "Enter", "Tab", "F", "P", "C", "V", "LeftMouseButton", "RightMouseButton"})
            if (key == taken) { refused_ = shown(key) + " is taken"; return; }
        for (std::string& other : settings.keys) if (other == key) other = settings.keys[waiting_];  // they swap
        settings.keys[waiting_] = key;
        waiting_ = -1;
        out.settingsChanged = true;
    }

    // ---------- the ride ----------

    // Where the story goes on: the first part of it that has not been done, or else the last.
    int campaign() const {
        int at = 0;
        for (int i = 0; i < board::Missions::count(); ++i) if (board::missions()[size_t(i)].story) { at = i; if (missionStars(i) <= 0) break; }
        return at;
    }
    // The missions that aren't part of the story.
    static std::vector<int> errands() {
        std::vector<int> all;
        for (int i = 0; i < board::Missions::count(); ++i) if (!board::missions()[size_t(i)].story) all.push_back(i);
        return all;
    }
    // The story as far as it may be shown, in its order: the parts that are done, and the one that comes next, if there is
    // one. That one is never named, nor said how many come after it.
    std::vector<int> parts() const {
        std::vector<int> all;
        const int next = campaign();
        for (int i = 0; i < board::Missions::count(); ++i) if (board::missions()[size_t(i)].story && (missionStars(i) > 0 || i == next)) all.push_back(i);
        return all;
    }
    // The mission after this one. The last part of the story leads nowhere yet, and the others go round.
    int onto() const {
        const bool story = missionNow().story;
        for (int i = mission_ + 1; i < board::Missions::count(); ++i) if (board::missions()[size_t(i)].story == story) return i;
        return story ? -1 : errands().front();
    }
    std::string leadsOn() const { return missionNow().story && missionStars(onto()) <= 0 ? " next: New mission" : " next: " + dotted(board::missions()[size_t(onto())]); }
    static const board::MissionView* mission(const RideView& r) { return r.mission && r.mission->active ? r.mission : nullptr; }
    static const board::MissionView* fated(const RideView& r) { return r.mission && (r.mission->active || r.mission->run) ? r.mission : nullptr; }  // also a run without a mission whose gaps end it: only for what is about being gone
    static const board::LessonView* lesson(const RideView& r) { return r.lesson && r.lesson->active ? r.lesson : nullptr; }

    void rideUpdate(const MenuInput& in, const RideView& ride, double dt, Commands& out) {
        if (!ride.state) return;
        const board::State& s = *ride.state;
        riding_ += dt;
        inkTime_ += dt;
        if (onMountain() && ride.state->fall == board::Fall::None && !ride.lifted && followRuns(s.pos, ride.time < 0.1, dt)) {
            out.settingsChanged = true;
            refresh();
            if (alone()) { lookAhead(); found_ = (opened_.empty() ? "You rode it top to bottom" : newsWords()) + ".  " + key("triangle", "Enter") + " what's next"; foundSince_ = -5; opened_.clear(); }  // there's no finish line to say it at
        }
        raceBoard_ = board() == board::Boards::Race || (raceBoard_ && ride.time >= 0.1);
        easiest_ = ride.time < 0.1 ? control() : std::min(easiest_, control());
        const board::LessonView* l = lesson(ride);
        const board::MissionView* m = mission(ride);
        const bool down = s.fall != board::Fall::None, lessonOver = l && (l->passed || l->failed), missionOver = m && (m->passed || m->failed);
        const bool over = lessonOver || missionOver || (!l && !m && ride.finish > 0);
        if (ride.time < 0.1 && !over) { falls_ = 0; lastFall_ = board::Fall::None; }
        if (down && fallen_ <= 0 && !l) { ++tumbles_; ++falls_; lastFall_ = s.fall; refresh(); }
        if ((down || over) && fallen_ <= 0 && ended_ <= 0) high_ = !down;
        fallen_ = down ? fallen_ + dt : 0;
        if (!down) {
            seen_ = s;
            edgeHad_ = std::max(edgeUnder(s), edgeHad_ * std::exp(-dt / 1.0));  // the most of it lately
            seenInput_ = ride.input;
            const double off = std::fabs(s.lean - s.balancedLean);
            if (s.strain > 0.05 && !s.airborne) reach_ += (std::max(0.08, std::min(1.0, off / s.strain)) - reach_) * (1 - std::exp(-dt / 0.12));
            const double now = std::min(1.3, s.strain);
            danger_ += (now - danger_) * (1 - std::exp(-dt / (now > danger_ ? 0.05 : 0.35)));
        } else danger_ *= std::exp(-dt / 0.4);
        if (over && ended_ <= 0) {
            if (l && l->failed) ++tumbles_;
            if (l && l->passed) {
                double& best = records_[std::string("star.") + l->title];
                if (l->stars > best) { best = l->stars; out.settingsChanged = true; }
            }
            if (m && m->passed) {
                double& best = records_[std::string("mission.") + m->mission->key];
                if (m->stars > best) { best = m->stars; out.settingsChanged = true; }
                if (reach(*m)) out.settingsChanged = true;
            }
            if (!l && !m) {
                double& best = records_["time." + timedNow()];
                bestBefore_ = best;
                newBest_ = ride.returns == 0 && (best <= 0 || ride.finish < best);
                if (newBest_) { best = ride.finish; out.settingsChanged = true; }
                if (!practicing() && finish(level().key)) out.settingsChanged = true;
                if (!practicing() && ride.returns == 0) out.settingsChanged = reach(ride) || out.settingsChanged;
            }
            if (!l && !m && racing(ride) && ride.returns == 0 && ride.riders->place(ride.finish) == 1) if (double& won = records_["win." + std::string(level().key)]; won <= 0) { won = 1; out.settingsChanged = true; }
            refresh();
            if (alone() && !practicing() && !(l && !lessonDone()) && !(m && (m->failed || m->mission->flows))) lookAhead();
        }
        ended_ = over ? ended_ + dt : 0;
        if (const board::MissionView* f = fated(ride); f && f->gone && f->spared) if (double& known = records_["gone." + std::to_string(f->ends)]; known <= 0) { known = 1; out.settingsChanged = true; }
        const bool gone = m && m->gone;
        if (m) { if (runScenes(*m, s, dt)) return; } else { radio_.stop(); wants_ = nullptr; }

        const board::Section* here = ride.course && !l && !m && !ride.lifted ? ride.course->sectionAt(s.pos.x) : nullptr;
        const int way = here ? ride.course->wayAt(s.pos.x, s.pos.y) : -1;
        const char* hint = way >= 0 ? ride.course->ways()[size_t(way)].hint : !here ? nullptr : here->steer && control() != board::Helper::Expert ? here->steer : here->hint;
        const std::string words = !hint || drop() ? "" : settings.swapSticks ? board::StickLean::swap(hint) : hint;
        if (way >= 0 && !down) {
            const board::Way& w = ride.course->ways()[size_t(way)];
            double& known = records_[std::string("way.") + level().key + "." + w.key];
            if (known <= 0) { known = 1; found_ = w.name; foundSince_ = 0; out.settingsChanged = true; refresh(); }
        }
        if (ride.found != came_) { came_ = found_ = ride.found; foundSince_ = 0; }
        foundSince_ += dt;
        if (onMountain() && !opened_.empty() && !finding()) { found_ = newsWords(); foundSince_ = 0; opened_.clear(); }  // there is no finish to say it at
        if (words != section_) { section_ = words; sectionSince_ = 0; }
        if (!named() && !finding()) sectionSince_ += dt;  // a hint waits its turn

        // The pictures from the way down, to look through while the rider comes to a stop. Everything else a button does at the end it still does.
        const bool album = browses(ride);
        if (album) {
            const int n = int(ride.photos->size()), turns = browse(in, dt);
            if (turns) photo_ = std::max(0, std::min(n - 1, photo_ + turns));
            if (std::fabs(photo_ - photoAt_) < 0.002) photoAt_ = photo_; else photoAt_ += (photo_ - photoAt_) * (1 - std::exp(-std::min(dt, 0.05) / 0.07));
            if (((in.pressed & Square) || has(in, "F")) && hangs((*ride.photos)[size_t(photo_)])) { out.savePhoto = (*ride.photos)[size_t(photo_)].slot; photoKept_ = photo_; }
        } else if (ended_ <= 0) { photo_ = 0; photoAt_ = 0; photoKept_ = -1; }

        // The ways on from here: left and right pick one, unless there are pictures to look through first.
        if (!ahead_.empty() && over && ended_ > 0.6 && !album && !l) {
            if (const int step = browse(in, dt)) { pickAhead(chosen_[Ahead] + step); }
            if (in.click) for (size_t i = 0; i < cards_.size(); ++i) if (within(cards_[i], mouse_)) { if (int(i) == chosen_[Ahead]) { const Way to = ahead_[i].to; take(to, out); return; } pickAhead(int(i)); }
        }
        // At an end the bottom button picks what is marked, as in every menu, and the top one rides the same again. Where there is nothing
        // to go on to, or that is only for giving up, again is what is marked. A jump over the line is not a press yet.
        bool confirm = ended_ > 1 && !due_ && ((in.pressed & Cross) || has(in, "SpaceBar"));
        bool onward = (in.pressed & Triangle) || has(in, "Enter");
        if (planned()) {  // then that is what the button is for
            if (onward && (friends_.guest() ? !friends_.plan.said : friends_.plan.age > hurry)) out.friends = Commands::Agree;
            onward = false;
        }
        const bool pressed = confirm, goes = over && goesOn(l, m);
        bool repeat = false;
        if (goes) {
            repeat = !due_ && ended_ > 0.4 && (in.pressed & Triangle) != 0;
            onward = confirm || has(in, "Enter");
            confirm = false;
        } else if (over && !planned() && !(l && stuck()) && !practicing()) {
            confirm = confirm || (!due_ && ended_ > 1 && (in.pressed & Triangle) != 0);
            onward = false;
        }
        // Pressed, the rider gets up where they lie. Held, it is back to the spot or the start.
        const bool press = (in.pressed & Circle) || has(in, settings.keys[int(Action::Restart)].c_str());
        const bool practice = practicing();
        bool retry = practice && press;  // on one spot there is nothing to wait for, up or down
        const bool sits = costly(ride) && !over;
        if (press && !practice) { holding_ = sits ? 0 : 1e-3; if (down && !s.rising && !gone) out.getUp = true; }
        else if (holding_ > 0) holding_ = gone && !over ? 0 : (in.held & Circle) || in.holding ? holding_ + dt : 0;
        const bool held = holding_ >= holdFor;
        if ((in.pressed & Cross) || has(in, settings.keys[int(Action::Jump)].c_str())) { jump_ = !down && reins() > 0.3 && !(over && pressed) && !ride.lifted; out.skip = ride.lifted; }
        else if (!(in.held & Cross) && !in.jumping) jump_ = false;
        if (held) holding_ = 0;
        bool again = repeat || (!sits && ((in.pressed & Up) || has(in, "BackSpace")));
        if (m && m->passed && m->mission->flows && alone() && onto() >= 0 && ended_ > 0.1 && !due_) { rideMission(onto(), out); return; }
        if (onMountain() && onward && !down && !ahead_.empty()) { open(Ahead); return; }
        if (over && ended_ > 0.4 && onward && !due_ && !ahead_.empty()) {
            if (album || l) { open(Ahead); return; }
            const Way to = ahead_[size_t(chosen_[Ahead])].to;
            take(to, out);
            return;
        }
        if (over && ended_ > 0.4 && onward && !due_) {
            if (m && m->passed && alone() && onto() >= 0) { rideMission(onto(), out); return; }
            if (!l && !m && !(together_ && friends_.guest())) { take(afterLevel(), out); return; }
            if (l && (l->passed || stuck())) { take(afterLesson(), out); return; }
        }
        if (!l && !m && !over && fallen_ > 0.7 && !s.rising && onward && leads(help(s.fall))) { take(help(s.fall), out); return; }
        if (over && (confirm || held)) (practice ? retry : again) = true;
        if (down && fallen_ > 0.7 && !s.rising && offersSpot(s.fall) && ((in.pressed & Down) || has(in, "Tab"))) { pickSpot(out); return; }
        if (m && m->failed && (gone ? m->gonePast : byItself(*m) && ended_ > 2.8) && alone() && !due_) again = true;  // caught, seen and read: off again from the top, without being asked
        if (again || held) { askWhere(out, again); if (screen_ != Ride) return; }
        else if (retry) out.back = tried_ = true;
        if (((in.pressed & Square) || has(in, "F")) && !ride.lifted && !m && !album && !costly(ride)) out.saveSpot = true;
        if (onMountain() && ((in.pressed & Down) || has(in, "Tab"))) { open(Map); return; }
        // Another camera, without leaving the ride.
        cameraSince_ += dt;
        const int turn = album || (over && !ahead_.empty()) ? 0 : (in.pressed & Right) || has(in, "C") ? 1 : in.pressed & Left ? -1 : 0;
        if (turn) { nextCamera(turn); cameraSince_ = 0; out.settingsChanged = true; }
        if (out.restart || out.back || down) jump_ = false;
        if (out.restart) { opened_.clear(); ahead_.clear(); goalNew_[0] = goalNew_[1] = goalNew_[2] = false; }
        if (out.restart || out.back) { fallen_ = ended_ = danger_ = edgeHad_ = 0; newBest_ = false; seen_ = board::State{}; section_.clear(); riding_ = std::max(riding_, 4.5); }  // the name is known by now, and a hint can come at once
    }

    // ---------- pictures from the way down ----------

    static bool hangs(const board::Photo& p) { return paintings().count(p.name()) > 0; }
    bool browses(const RideView& ride) const { return ended_ > 0 && ride.photos && !ride.photos->empty() && !lesson(ride) && !mission(ride) && !practicing(); }
    // One picture on or back, for a press, a key or a push of the stick.
    int browse(const MenuInput& in, double dt) {
        int way = (in.pressed & Right) || has(in, "Right") || has(in, "D") ? 1 : (in.pressed & Left) || has(in, "Left") || has(in, "A") ? -1 : 0;
        const int pushed = in.stickX > 0.55 ? 1 : in.stickX < -0.55 ? -1 : 0;
        if (pushed != pushed_) { pushed_ = pushed; pushedFor_ = -0.4; if (pushed && ended_ > 0.6) way = pushed; }  // one still held from riding isn't meant for this
        else if (pushed && (pushedFor_ += dt) > 0.22) { pushedFor_ = 0; way = pushed; }
        return way;
    }
    void drawAlbum(const RideView& ride, const std::string& head, const std::string& words) {
        photosUp_ = true;
        const auto& all = *ride.photos;
        const double show = rise(ended_, 0.5, 0.95);
        if (show <= 0) return;
        const double w = c_.width, h = 690, wide = std::min(w - 50, 1080.0), left = (w - wide) / 2, top = 15 + 20 * (1 - show), mid = w / 2, high = 486, middle = top + 90 + high / 2;
        written_.push_back({left, top, wide, h});
        sheet(left, top, wide, h, show);
        c_.text(ui::Title, head, mid, top + 44, 38, fade(ink, show), Align::Centre);
        rich(balanced(words, 18, wide - 80), mid, top + 73, 18, fade(wash, show), Align::Centre);
        // The one in the middle is large, and its neighbours look in from the sides, as far as the paper goes. The nearest is drawn last, on top.
        std::vector<int> order;
        for (int i = 0; i < int(all.size()); ++i) if (std::fabs(i - photoAt_) < 2.2) order.push_back(i);
        std::sort(order.begin(), order.end(), [&](int a, int b) { return std::fabs(a - photoAt_) > std::fabs(b - photoAt_); });
        for (int i : order) {
            const double off = i - photoAt_, far = std::min(1.0, std::fabs(off)), size = 1 - 0.42 * far, shape = all[size_t(i)].shape;
            double tall = high * size, across = tall * shape;
            if (const double room = (wide - 60) * size; across > room) { across = room; tall = across / shape; }
            const double x = mid + off * wide * 0.335 - across / 2, y = middle - tall / 2, clear = show * (1 - 0.45 * far) * (1 - rise(std::fabs(off), 1.2, 2));
            const double rim = 9 * size;
            c_.sprite(Solid, x - rim + 4, y - rim + 5, across + 2 * rim, tall + 2 * rim, fade(ink, 0.3 * clear));
            c_.sprite(Solid, x - rim, y - rim, across + 2 * rim, tall + 2 * rim, fade({0.985f, 0.975f, 0.95f, 1}, clear));
            if (!c_.painting(all[size_t(i)].name(), x, y, across, tall, clear)) c_.sprite(Solid, x, y, across, tall, fade(wash, 0.35 * clear));  // still being made
        }
        const bool kept = photoKept_ == photo_ && !ride.photoSaid.empty();
        const double under = top + 90 + high + 34;
        c_.text(Body, kept ? ride.photoSaid : all.size() > 1 ? std::to_string(photo_ + 1) + " of " + std::to_string(all.size()) : "Somebody got a picture of you", mid, under, 19, fade(kept ? rust : ink, show), Align::Centre);
        const std::string look = all.size() > 1 ? key("d-pad", "Left") + (pad_ ? "" : " " + key("", "Right")) + " look through    " : "";
        rich(layout(look + key("square", "F") + " save picture", 18, wide - 60), mid, under + 29, 18, fade(ink, show), Align::Centre);
        rich(layout(onward(), 17, wide - 60), mid, top + h - 20, 17, fade(wash, show), Align::Centre);
        photosUp_ = false;
    }
    bool photosUp_ = false;

    // ---------- practicing one spot ----------

    void pickSpot(Commands& out) { open(Spot); refusedFor_ = 0; out.practice = Commands::Pick; }
    // The card after a fall offers it, where nothing else needs the button or the room.
    bool offersSpot(board::Fall fall) const { return practicable_ && isOpen("menu.practice") && !practicing() && !onMountain() && !leads(help(fall)); }

    void placeSpot(const MenuInput& in, uint32_t did, const board::Course& course, double dt, Commands& out) {
        const auto pushed = [](double stick, double keys) { const double v = std::fabs(stick) > 0.2 ? (std::fabs(stick) - 0.2) / 0.8 : 0; return keys != 0 ? keys : std::min(1.0, v * v) * (stick < 0 ? -1 : 1); };
        practice_.move(course, -pushed(in.stickY, in.keysY), pushed(in.stickX, in.keysX), dt);
        const auto key = [&](uint32_t what, const char* a, const char* b = "") { return (did & what) || has(in, a) || has(in, b); };
        if (key(Up, "Up")) practice_.faster(1);
        if (key(Down, "Down")) practice_.faster(-1);
        if (key(Right, "Right")) practice_.turn(1);
        if (key(Left, "Left")) practice_.turn(-1);
        refusedFor_ = std::max(0.0, refusedFor_ - dt);
        out.practice = Commands::Place;
        if (since_ < 0.15) return;  // the press that led here
        if (key(Circle | Options, "Escape", "BackSpace")) { practice_.cancel(); goBack(); out.practice = Commands::Cancel; }
        else if (key(Cross, "Enter", "SpaceBar")) {
            if (!practice_.fits(course)) { refusedFor_ = 1.5; return; }
            practice_.begin();
            ready();
            riding_ = 4.5;  // they know which run this is
            tried_ = false;
            out.practice = Commands::Drop;
        }
    }
    void drawSpot(const RideView& ride) {
        const double w = std::min(c_.width - 60, 620.0), x = (c_.width - w) / 2, y = 22;
        const bool fits = ride.course && practice_.fits(*ride.course);
        const double rode = practice_.rodeAt();
        char speed[32], words[80] = "Pick a speed, then drop in.";
        std::snprintf(speed, sizeof speed, "%.0f km/h", practice_.speed() * 3.6);
        if (!fits) std::snprintf(words, sizeof words, "%s", refusedFor_ > 0 ? "No room to stand here. Move a little." : "Something's in the way here.");
        else if (rode >= 0) std::snprintf(words, sizeof words, "You came through here at %.0f km/h.", rode * 3.6);
        sheet(x, y, w, 100, rise(since_, 0, 0.25));
        c_.text(ui::Title, "Practice a spot", x + 34, y + 50, 40, ink);
        c_.text(ui::Title, speed, x + w - 34, y + 50, 40, rust, Align::Right);
        c_.text(Body, words, x + 34, y + 80, 20, fits ? wash : rust);
        strip(pad_ ? "[left stick] move    [d-pad] up/down speed, left/right aim    " + key("cross", "") + " drop in    " + key("circle", "") + " back"
                   : "[W] [A] [S] [D] move    [Up] [Down] speed    [Left] [Right] aim    [Enter] drop in    [Escape] back", c_.width / 2, 680, 18, c_.width - 90, rise(since_, 0, 0.25));
    }

    static constexpr double quiet = 2.2;  // s in which nobody has a word for what has just happened
    // Scenes on the way and at the end. True when one has just taken the screen.
    bool runScenes(const board::MissionView& m, const board::State& s, double dt) {
        const bool over = m.passed || m.failed;
        if (m.cover <= 0) bared_ = false;
        if (m.welcome && m.time < 0.1) if (const board::Scene* first = board::scenes().find(m.mission->key, board::Scene::Before); first && !heard(*first)) { ready(); tellNow(*first); return true; }
        if (m.time < 0.1 && (m.mission->outing || m.mission->avalanche.head > 0)) heard_.erase(std::remove_if(heard_.begin(), heard_.end(), [](const board::Scene* one) { return one->when == board::Scene::During; }), heard_.end());  // from the top, they tell it all again
        if (m.amid) {
            if (const board::Scene* one = board::scenes().find(m.mission->key, board::Scene::Amid); one && !heard(*one)) { tellNow(*one); return true; }
        } else heard_.erase(std::remove_if(heard_.begin(), heard_.end(), [](const board::Scene* one) { return one->when == board::Scene::Amid; }), heard_.end());
        if (m.time < 0.1) { from_ = s.pos; if (!m.chair) { radio_.stop(); wants_ = nullptr; } due_ = nullptr; }
        if (m.gone && !over) {  // nobody tells them to get up from that, now or once they are back
            for (const board::Scene& one : board::scenes().all) if (one.fell > 0 && one.fell <= m.falls && one.mission == m.mission->key && !heard(one)) heard_.push_back(&one);
            radio_.stop();
            wants_ = nullptr;
            return false;
        }
        if (!over) {
            due_ = nullptr;
            spoken_ = night_ = false;
            // What a teacher says belongs to the move that is on, and cuts off whatever is left of the last one.
            if (m.lesson != taught_) {
                taught_ = m.lesson;
                if (wants_ && !wants_->lesson.empty()) wants_ = nullptr;
                for (const board::Scene& one : board::scenes().all) if (!one.lesson.empty() && one.lesson == m.lesson && one.mission == m.mission->key && !heard(one)) { heard_.push_back(&one); say(one); }
            }
            for (const board::Scene& one : board::scenes().all)
                if (one.lesson.empty() && one.when == board::Scene::During && !m.busy && !radio_.on() && !wants_ && !heard(one) && one.mission == m.mission->key && (one.odd >= 0 ? size_t(one.odd) < m.odd.size() && m.odd[size_t(one.odd)] >= quiet : one.waiting > 0 ? m.waiting && m.waited >= one.waiting : one.fell > 0 ? m.falls >= one.fell : one.after >= 0 ? m.time >= one.after : std::hypot(s.pos.x - from_.x, s.pos.y - from_.y) >= one.at)) { heard_.push_back(&one); say(one); }
            if (seam()) shareTalk();
            radio_.update(dt);
            return false;
        }
        radio_.stop();
        wants_ = nullptr;
        const board::Scene* last = board::scenes().find(m.mission->key, m.passed ? board::Scene::After : board::Scene::Lost);
        due_ = last && !heard(*last) ? last : nullptr;
        if (!due_ || ended_ < (m.passed ? 0.35 : 1.4)) return false;  // a fall is seen to its end first
        tellNow(*due_);
        spoken_ = true;
        due_ = nullptr;
        ended_ = 0.01;
        return true;
    }

    // ---------- two players ----------
    static int numberOf(const board::Scene* s) { return s ? int(s - board::scenes().all.data()) + 1 : 0; }
    static bool toOne(const board::ScenePlayer& p) { return p.on() && !p.scene()->lesson.empty(); }
    // Both halves of a screen ride one mission, so what is said over the ride is said to both, in one box.
    bool seam() const { return duet.on && friends_.half > 0; }
    void say(const board::Scene& s) { if (seam()) wants_ = &s; else radio_.start(s); }
    // One of the halves has the word at a time. The first keeps it if both begin at once.
    void shareTalk() {
        const int theirs = duet.theirs.talk;
        if (!radio_.on() && !theirs) follows_ = 0;
        if (theirs && theirs != follows_ && size_t(theirs) <= board::scenes().all.size() && (friends_.half == 2 || !duet.mine.talk)) {
            const board::Scene& s = board::scenes().all[size_t(theirs) - 1];
            if (duet.mine.talk && radio_.on() && radio_.scene() != &s && !wants_) wants_ = radio_.scene();
            radio_.start(s);
            follows_ = theirs;
            if (s.lesson.empty() || s.lesson == taught_) { if (!heard(s)) heard_.push_back(&s); if (wants_ == &s) wants_ = nullptr; }
        }
        const bool own = radio_.on() && !follows_;
        if (wants_ && !theirs && (!radio_.on() || (own && !wants_->lesson.empty()))) { follows_ = 0; radio_.start(*wants_); wants_ = nullptr; }
    }
    // Both see a scene from its start to its end. Everything that goes on with it takes both.
    void tellTogether(const MenuInput& in, bool cross, bool circle, double dt) {
        board::Duet::Word& me = duet.mine;
        const board::Duet::Word& they = duet.theirs;
        const int id = me.scene = numberOf(tale_.scene());
        const bool there = they.scene == id;
        if (!joined_) {
            waited_ += dt;
            if (there && !they.alone) joined_ = true;
            else if (there || waited_ > board::Duet::patience) joined_ = me.alone = true;
            else return;
        } else if (!me.alone && !there) { tale_.stop(); return; }  // it is over for them, and so it is here
        tale_.update(dt);
        const int at = tale_.at();
        me.holds = (in.held & (Circle | Options)) || in.leaving || circle;
        skipping_ = me.holds && (me.alone || they.holds) ? skipping_ + dt : 0;
        if (skipping_ >= board::Duet::holdFor) { tale_.stop(); return; }
        if (!tale_.on()) return;
        if (friends_.half && !me.alone && they.read > at && !tale_.written()) tale_.press();  // they see the same picture
        if (cross) { if (tale_.saying() && !tale_.written()) { me.read = at + 1; tale_.press(); } else me.line = at + 1; }
        if (me.line > at && (me.alone || they.line > at)) tale_.press();
    }
    // What the other one has to know, and the way up in the chair, which is skipped like a scene.
    void tellPartner(const MenuInput& in, const RideView& ride, double dt, Commands& out) {
        board::Duet::Word& me = duet.mine;
        if (!duet.on) { me = {}; follows_ = 0; return; }
        const bool scene = screen_ == Telling && tale_.on(), riding = screen_ == Ride;
        if (!scene) {
            me.scene = me.line = me.read = 0;
            me.alone = me.holds = false;
            const board::MissionView* m = mission(ride);
            if (riding && m && m->chair && ride.lifted) {
                me.holds = (in.held & Cross) || in.jumping;
                skipping_ = me.holds && duet.theirs.holds && duet.theirs.idle ? skipping_ + dt : 0;
                const bool enough = skipping_ >= board::Duet::holdFor;
                out.skip = (enough || duet.theirs.skips) && skipped_ > 2;
                if (enough) me.skips = true;
                if (out.skip) skipped_ = 0;
            } else if (screen_ != Telling) skipping_ = 0;
        }
        skipped_ += dt;
        if (skipped_ > 1.5) me.skips = false;
        me.idle = scene ? !me.alone : riding && (ride.idle || due_);
        me.rides = riding;
        if (!riding && seam() && !scene) { radio_.stop(); wants_ = nullptr; follows_ = 0; }  // the other one goes on without a voice from behind a menu
        me.talk = seam() && riding && radio_.on() && !follows_ ? numberOf(radio_.scene()) : 0;
        me.same = follows_ && radio_.on() && radio_.scene()->lesson == taught_;
    }
public:
    // Whoever holds the button, for both to see.
    std::string holders() const { const int n = int(duet.mine.holds) + int(duet.theirs.holds); return n ? "    " + std::to_string(n) + " of 2" : ""; }
private:
    // A button for two: on a split screen the second player may have the keyboard.
    std::string bothKeys(const char* pad, const char* board) const { return friends_.half && !friends_.canSwap ? std::string("[") + pad + "] / [" + board + "]" : key(pad, board); }

    // A lesson that will not come can be left for later.
    bool stuck() const { return tumbles_ >= 3; }

    static double rise(double v, double from, double to) { const double t = std::max(0.0, std::min(1.0, (v - from) / (to - from))); return t * t * (3 - 2 * t); }

    // The level's name, or that of a place just found, has the sky to itself.
    bool named() const { return riding_ < 4.5; }
    bool finding() const { return !found_.empty() && foundSince_ < 4; }

    void drawRide(const RideView& ride) {
        if (!ride.state) return;
        const double w = c_.width;
        const board::LessonView* l = lesson(ride);
        const board::MissionView* m = mission(ride);
        const bool learning = settings.view == Settings::Learning, down = fallen_ > 0;
        if (settings.view != Settings::Nothing && !tale_.settling() && !opening() && !night_ && !(m && m->close > 0.2)) {
            if (!l && !ride.lifted) drawGuides(ride);
            drawNames(ride);
        }
        written_.clear();
        const bool carried = m && m->chair;  // from the chair straight into a scene, so there is no balance to show
        if (settings.view != Settings::Nothing && !carried && !night_) drawBleed(ride, learning);
        const board::MissionView* f = fated(ride);
        const bool slides = f && !f->failed && f->deadly > 0.3 && f->ends > 0 && length(ride.state->vel) > 1.5;  // maybe on the way to their end, so nobody says yet how to get up
        const bool chased = m && down && m->mission->avalanche.head > 0 && !m->warning.empty();  // the warning says to get up, and with which key
        const bool carded = !(f && (f->gone || f->failed)) && !slides && !chased && ((l && ended_ > 0 && (l->passed || fallen_ > 0.7 || !down)) || (!l && (fallen_ > 0.7 || ended_ > 0)));
        if (learning && !carried && !night_ && !opening() && !browses(ride)) drawGauge(ride, l, carded && !high_);

        // One line of words at a time, in the sky.
        if (m && ended_ <= 0) drawMission(*m, down);
        const bool fate = f && !m && !l && ended_ <= 0 && drawFate(*f);  // what it says about being gone stands where the run's own words would
        const bool race = raced(ride);
        if (race && ended_ <= 0 && settings.view != Settings::Nothing) drawClock(ride);
        const double lower = race ? 34 : 0;  // the words below the clock
        if (m && m->mission->credits && ride.course && ended_ <= 0 && !spoken_) {
            const auto now = board::Credits::at(ride.state->pos.x, ride.course->length);
            if (now.clear > 0) {
                const board::Credit& one = board::Credits::all()[size_t(now.card)];
                if (*one.what) c_.text(Body, one.what, w / 2, 168, 24, fade(ink, 0.8 * now.clear), Align::Centre);
                c_.text(ui::Title, one.who, w / 2, *one.what ? 226 : 210, *one.what ? 54 : 74, fade(ink, now.clear), Align::Centre);
                // The names of the others go round it.
                const double wide = std::max(Canvas::textWidth(ui::Title, one.who, *one.what ? 54 : 74), Canvas::textWidth(Body, one.what, 24)) + 40;
                written_.push_back({w / 2 - wide / 2, 136, wide, 116});
            }
        }
        if (!m && !fate && (!down || l) && ended_ <= 0 && !ride.lifted) {  // a lesson can go on talking to somebody who lies in the snow
            std::string words;
            double show = 1;
            if (l) words = *l->fix ? l->fix : learning ? l->say : l->brief;
            else if (named()) show = rise(riding_, 0.2, 0.7) * (1 - rise(riding_, 3.5, 4.5));
            else if (!section_.empty()) { words = section_; show = rise(sectionSince_, 0, 0.4) * (1 - rise(sectionSince_, 4.5, 5.5)); }
            if (settings.view == Settings::Nothing && !l) show = 0;
            if (finding()) c_.text(ui::Title, found_, w / 2, 96, 46, fade(rust, rise(foundSince_, 0, 0.4) * (1 - rise(foundSince_, 3.2, 4))), Align::Centre);
            else if (!l && named()) {
                const std::string name = drop() ? drop_.name : withDot(level().name, level().key);
                const double wide = Canvas::textWidth(ui::Title, name, 62);
                c_.text(ui::Title, name, w / 2, 96 + lower, 62, fade(ink, show), Align::Centre);
                if (show > 0.3) written_.push_back({w / 2 - wide / 2, 46 + lower, wide, 68});
            }
            else if (!words.empty() && show > 0) strip(words, w / 2, 62 + lower, 22, std::min(w - 80, 760.0), show * (l && l->good && !*l->fix && !learning ? 0.75 : 1));
            if (l && l->steps > 1) {
                for (int i = 0; i < l->steps; ++i) {
                    const double x = w / 2 + (i - (l->steps - 1) / 2.0) * 26;
                    c_.turned(Dot, {x, 26}, i <= l->step ? 13 : 8, i <= l->step ? 13 : 8, i, i < l->step ? rust : fade(ink, i == l->step ? 0.9 : 0.35));
                }
            }
            if (l && learning) {
                c_.line(StrokeThin, {w / 2 - 120, 122}, {w / 2 + 120, 122}, 10, fade(ink, 0.3));
                if (l->progress > 0.01) c_.line(StrokeFull, {w / 2 - 120, 122}, {w / 2 - 120 + 240 * l->progress, 122}, 12, rust, 0, 0.75);
            }
        }
        const double side = seam() && friends_.half == 1 && !friends_.stacked && !friends_.whole ? 200 : w - 200, remark = learning ? 560 : 650;  // clear of the rider, who stands low in the middle
        if (cameraSince_ < 2.5) strip(std::string("Camera: ") + board::RideCamera::nameOf(settings.camera), side, remark, 20, 320, 1 - rise(cameraSince_, 2, 2.5));
        else if (duet.on && m && m->chair && (ride.skip > 0 || duet.mine.holds || duet.theirs.holds)) strip("Both hold " + bothKeys("cross", settings.keys[int(Action::Jump)].c_str()) + " to skip" + holders(), side, remark, 20, 320, duet.mine.holds || duet.theirs.holds ? 1 : ride.skip);
        else if (ride.skip > 0) strip(key("cross", settings.keys[int(Action::Jump)].c_str()) + " skip to top", side, remark, 20, 320, ride.skip);
        else if (ride.noteStrength > 0 && !ride.note.empty() && !down) strip(note(ride), side, remark, 20, 320, ride.noteStrength);
        else if (practicing() && !tried_ && !down && ride.time < 5) strip(getUpKey() + " starts you over from here", side, remark, 20, 320, 1 - rise(ride.time, 4.4, 5));
        else if (together_ && friends_.newsStrength > 0 && !friends_.news.empty()) strip(friends_.news, side, remark, 20, 320, friends_.newsStrength);

        if (planned() && !tale_.settling()) strip(planWords(), side, remark - (learning ? 92 : 78), 20, 330, rise(friends_.plan.age, 0, 0.3));

        if (l && ended_ > 0 && (l->passed || !down || (fallen_ > 0.7 && !ride.state->rising))) drawLessonEnd(*l, ride);
        else if (m && ended_ > 0 && due_) {}  // its last scene comes first
        else if (m && m->gone) {}  // the ink has it, see drawBlack
        else if (m && ended_ > 0 && m->passed) drawMissionEnd(*m);
        else if (!l && !m && ended_ > 0) drawFinish(ride);  // also after a fall past the line, where the ride is over
        else if (!l && fallen_ > 0.7 && !ride.state->rising && !(m && (m->gone || m->failed)) && !slides && !chased) drawFall(ride);

        duet.mine.foot = 700 / 4;
        if (!radio_.saying()) return;
        if (seam() && duet.theirs.rides) {
            if (friends_.stacked && friends_.half == 1 && !friends_.whole) return;  // the lower half has it
            // Both halves draw all of it, each at its own side of the seam, and what is outside their picture is cut off.
            const bool middle = friends_.stacked || friends_.whole;
            double clear = 700;
            for (const Row& a : written_) if (a.y > 360 && (middle || (friends_.half == 1 ? a.x + a.w > w - 310 : a.x < 310))) clear = std::min(clear, a.y - 12);
            duet.mine.foot = int(std::max(400.0, clear) / 4);
            drawSpeech(radio_, true, 4.0 * (duet.theirs.foot && !middle ? std::min(duet.mine.foot, duet.theirs.foot) : duet.mine.foot), true);
            return;
        }
        // Last, to stand on top of a card that has the bottom of the picture.
        double foot = 700;
        for (const Row& a : written_) if (a.y > 360 && a.x < 24 + 118 + 14 + 330) foot = std::min(foot, a.y - 12);
        drawSpeech(radio_, true, foot + (700 - foot) * (1 - rise(fallen_, 0.8, 1.05)));
    }

    static Color dyeOf(int color) { const float* c = scarf::of(color).shown; return {c[0], c[1], c[2], 1}; }

    // A small name over every friend, over whatever stands between. Whoever is out of the picture has theirs at the
    // edge of it, with an arrow: below the rider for somebody behind.
    // One pull of the brush in the scarf's dye with the name written along it. Everybody's has its own
    // stroke and slant, always the same. The arrow, if any, points to somebody out of the picture.
    void brushedName(const std::string& name, const Row& r, double size, const Color& dye, double show, const double* arrow) {
        unsigned hand = 7;
        for (char letter : name) hand = hand * 31 + (unsigned char)letter;
        const Sprite dab = Sprite(DabA + hand % 3);
        const double slant = (hand / 3 % 2 ? 1 : -1) * (0.02 + 0.006 * double(hand / 6 % 8)), middle = r.x + r.w / 2;
        const auto drop = [&](double x) { return r.y + r.h / 2 + slant * (x - middle); };
        // The end of the stroke, where the bristles part, runs on past the name.
        c_.turned(dab, {middle + size * 0.35, drop(middle + size * 0.35)}, r.w + size * 1.5, r.h * 1.42, std::atan(slant), fade(dye, show));
        // Light letters, except on the light dyes.
        const Color letters = fade(0.21 * dye.r * dye.r + 0.72 * dye.g * dye.g + 0.07 * dye.b * dye.b > 0.24 ? ink : paper, show);
        double x = r.x + size;
        if (arrow) { c_.turned(Arrow, {x + size * 0.3, drop(x + size * 0.3)}, size * 1.1, size * 1.1, *arrow, letters); x += size; }
        c_.textTurned(Body, name, {x, drop(x) + size * 0.32}, size, std::atan(slant), letters);
    }

    // Over the blank sign at a junction on the mountain: the runs that lead on, one below the other, each with an arrow, its sign and its
    // name. They stand in the air there and grow as the rider comes, but are never too small to read.
    void drawGuides(const RideView& ride) {
        if (!ride.camera || !ride.state || !ride.course || !ride.course->mountain) return;
        using board::Vec3;
        const board::Mountain& m = *ride.course->mountain;
        const board::RideCamera& cam = *ride.camera;
        const Vec3 ahead = (cam.target - cam.eye) * (1 / std::max(1e-9, board::length(cam.target - cam.eye)));
        const Vec3 side = cross(Vec3{0, 0, 1}, ahead), right = side * (1 / std::max(1e-9, board::length(side))), up = cross(ahead, right);
        const double w = c_.width, big = 360 / std::tan(board::RideCamera::lens(cam.fov, w / 720) * 3.14159265 / 360);
        for (const board::Mountain::Guide& g : m.guides) {
            const Vec3 to = Vec3{g.x, g.y, g.z + 0.7} - cam.eye;
            const double z = dot(to, ahead), away = std::hypot(to.x, to.y);
            // From 150 m away until it is beside the rider, and only for those on the groomed snow above it, not in the woods.
            const double show = (1 - rise(away, 125, 150)) * rise(z, 5, 9) * rise(m.groomed(ride.state->pos.x, ride.state->pos.y), 0.05, 0.5);
            if (show < 0.02) continue;
            const double size = std::max(35.0, std::min(58.0, 1.4 * big / z)), h = size * 1.32;
            double wide = 0;
            for (const auto& o : g.runs) wide = std::max(wide, Canvas::textWidth(Body, m.trails[size_t(o.trail)].name, size));
            wide += size * 2.9;
            const double x = w / 2 + big * dot(to, right) / z, foot = 360 - big * dot(to, up) / z;
            if (x + wide / 2 < 0 || x - wide / 2 > w || foot < 0 || foot > 760) continue;
            const double left = std::max(12.0, std::min(w - 12 - wide, x - wide / 2)), top = std::max(12.0, foot - h * double(g.runs.size()));
            for (size_t i = 0; i < g.runs.size(); ++i) {
                const board::Trail& t = m.trails[size_t(g.runs[i].trail)];
                const double y = top + h * (double(i) + 0.5), long_ = Canvas::textWidth(Body, t.name, size) + size * 2.9;
                const Vec3 way{g.runs[i].fx, g.runs[i].fy, 0};
                c_.sprite(Strip, left - size * 0.35, y - h * 0.56, long_ + size * 0.7, h * 1.12, fade({0.945f, 0.915f, 0.855f, 1}, 0.86 * show));
                const double turn = std::atan2(-(way.x * ahead.x + way.y * ahead.y) / std::max(1e-6, std::hypot(ahead.x, ahead.y)), dot(way, right)), c = 0.4 * size * std::cos(turn), s = 0.4 * size * std::sin(turn);
                const Point at{left + size * 0.62, y};
                c_.line(StrokeBody, {at.x - c, at.y - s}, {at.x + 0.8 * c, at.y + 0.8 * s}, size * 0.24, fade(ink, show));
                c_.turned(Arrow, {at.x + 0.75 * c, at.y + 0.75 * s}, size * 0.9, size * 0.9, turn, fade(ink, show));
                ratingSign(board::Rating(int(ground().grade(m, g.runs[i].trail))), {left + size * 1.65, y}, size * 0.72, show);
                c_.text(Body, t.name, left + size * 2.3, y + size * 0.32, size, fade(ink, show));
            }
        }
    }

    void drawNames(const RideView& ride, bool outside = true) {
        const board::MissionView* m = mission(ride);
        std::vector<FriendsView::Person> cast;  // those in a mission wear their names like friends do
        if (m && !m->gone) for (const auto& p : m->people) if (p.shown) { FriendsView::Person who; who.name = p.name; who.color = p.scarf; who.seen = true; who.head = p.head; cast.push_back(who); }
        const bool race = !m && racing(ride) && settings.view != Settings::Nothing;
        if (race && ended_ <= 0) for (const board::Rival& r : ride.riders->race()) if (const auto* p = r.out ? nullptr : ride.riders->person(r.id)) {
            FriendsView::Person who;
            who.name = r.name; who.color = r.scarf; who.seen = true;
            who.head = p->sim.s.pos + p->sim.s.up * (p->doing == board::Riders::Doing::Fallen ? 1.3 : 1.9);
            cast.push_back(who);
        }
        if ((alone() && !m && !race) || !ride.camera) return;
        using board::Vec3;
        const board::RideCamera& cam = *ride.camera;
        const auto unit = [](const Vec3& v) { return v * (1 / std::max(1e-9, board::length(v))); };
        const Vec3 ahead = unit(cam.target - cam.eye), level = unit(cross(Vec3{0, 0, 1}, ahead)), above = cross(ahead, level);
        const double turn = cam.roll * 3.14159265 / 180, c = std::cos(turn), s = std::sin(turn);
        const Vec3 right = level * c - above * s, up = above * c + level * s;
        const double w = c_.width, big = 360 / std::tan(board::RideCamera::lens(cam.fov, w / 720) * 3.14159265 / 360);
        struct Plate { const FriendsView::Person* who; double away, x, y, arrow; bool out; };
        std::vector<Plate> all;
        for (const auto& p : m || race ? cast : friends_.here) {
            if (!p.seen || p.there < 0.05) continue;
            const Vec3 to = (ride.course ? ride.course->fold.seen(p.head) : p.head) - cam.eye;  // on land that folds they may be overhead
            const double x = dot(to, right), y = dot(to, up), z = dot(to, ahead);
            Plate a{&p, board::length(to), w / 2 + big * x / std::max(0.1, z), 360 - big * y / std::max(0.1, z), 0, false};
            if (z < 0.1 || a.x < 0 || a.x > w || a.y < 0 || a.y > 720) {
                if (!outside) continue;
                // Out along the line from the middle to the edge.
                const double dx = x, dy = z < 0.1 ? std::hypot(y, z) : -y, k = std::min((w / 2 - 30) / std::max(1e-6, std::fabs(dx)), 334 / std::max(1e-6, std::fabs(dy)));
                a.x = w / 2 + dx * k; a.y = 360 + dy * k; a.arrow = std::atan2(dy, dx); a.out = true;
            }
            all.push_back(a);
        }
        std::sort(all.begin(), all.end(), [](const Plate& a, const Plate& b) { return a.away < b.away; });
        std::vector<Row> taken = outside ? written_ : std::vector<Row>{};
        // The rider, from the board up to the waist: an arrow to somebody behind goes to one side of it.
        Row me{0, 0, 0, 0};
        if (ride.state) {
            const Vec3 to = ride.state->pos - cam.eye;
            const double z = dot(to, ahead), each = big / std::max(0.1, z), x = w / 2 + each * dot(to, right), y = 360 - each * dot(to, up);
            if (z > 0.1) me = {x - 0.5 * each, y - 0.9 * each, each, 1.2 * each};
        }
        for (const Plate& a : all) {
            const double size = 19 * std::max(0.74, std::min(1.0, 1.06 - a.away / 400)), h = size * 1.7, wide = Canvas::textWidth(Body, a.who->name, size) + size * (a.out ? 3 : 2);
            Row r{a.x - wide / 2, a.out ? a.y - h / 2 : a.y - h * 1.2 - 8, wide, h};  // the paint is a little taller than its row
            r.x = std::max(10.0, std::min(w - 10 - wide, r.x));
            r.y = std::max(10.0, std::min(710 - h, r.y));
            if (a.out && r.x < me.x + me.w && me.x < r.x + r.w && r.y < me.y + me.h && me.y < r.y + r.h) r.x = a.x < me.x + me.w / 2 ? me.x - wide : me.x + me.w;
            // The nearest keep their place and the rest go above them, or below once there is no room.
            const double start = r.y;
            double way = -1;
            for (size_t i = 0; i < taken.size(); ++i) {
                const Row& o = taken[i];
                if (r.x < o.x + o.w && o.x < r.x + r.w && r.y < o.y + o.h && o.y < r.y + r.h) { r.y = way > 0 ? o.y + o.h + 2 : o.y - h - 2; if (r.y < 8) { way = 1; r.y = start; } i = size_t(-1); }
            }
            taken.push_back(r);
            brushedName(a.who->name, r, size, dyeOf(a.who->color), a.who->there, a.out ? &a.arrow : nullptr);
        }
    }

    // Ink creeping in on the side the rider is about to go down. Late, and gone again after a save.
    void drawBleed(const RideView& ride, bool learning) {
        const double much = rise(danger_, learning ? 0.5 : 0.7, 1.15);
        if (much <= 0.01) return;
        const double way = seen_.lean < seen_.balancedLean ? -1 : 1, across = way * (ride.stick ? ride.stick->rightward(seen_) : seen_.travel), up = ride.stick ? way * ride.stick->upward(seen_) : 0;
        const double wide = 30 + 120 * much;
        const auto color = [&](double share) { return fade(seen_.catching ? rust : ink, much * (learning ? 0.85 : 0.6) * rise(std::fabs(share), 0.2, 0.7)); };
        if (across < 0) c_.sprite(Bleed, 0, -60, wide, 840, color(across));
        else c_.sprite(Bleed, c_.width - wide, -60, wide, 840, color(across), true);
        // With the board across the hill that side is the top or the bottom of the picture.
        if (std::fabs(up) > 0.2) c_.turned(Bleed, {c_.width / 2, up < 0 ? 720 - wide / 2 : wide / 2}, wide, c_.width + 120, up < 0 ? -1.5707963 : 1.5707963, color(up));
    }

    // The board from above, front end up, and how far along it the rider's weight has gone. At
    // either end it is lost. The feet have marks of their own beside it: the one pressed is heavy, and the lifted one fades.
    void drawForeAft(const Point& at) {
        const board::State& s = seen_;
        const double half = 46;
        const double weight = std::min(1.0, s.foreStrain) * ((s.pitch - s.upright) * s.travel < 0 ? -1 : 1), under = s.airborne ? 0 : board::noseWarning(s);
        const double lost = rise(s.foreStrain, 0.72, 1), front = std::max(under, weight > 0 ? lost : 0), back = weight < 0 ? lost : 0;
        c_.turned(Dot, at, 120, 190, 0, fade(paper, 0.3));
        c_.line(StrokeBody, {at.x, at.y - half - 10}, {at.x, at.y + half + 10}, 24, fade(wash, 0.35));
        for (const double end : {-1.0, 1.0}) {
            const double k = end < 0 ? front : back;
            c_.line(StrokeBody, {at.x - 15 - 4 * k, at.y + end * (half + 14)}, {at.x + 15 + 4 * k, at.y + end * (half + 14)}, 9 + 6 * k, mix(ink, rust, k));
        }
        if (trials().on[board::Trials::Feet]) for (const double which : {1.0, -1.0}) {
            const double down = which * s.feet * s.travel, y = at.y - which * half * 0.55;
            c_.line(StrokeBody, {at.x - 40, y}, {at.x - 14, y}, 13 + 9 * down, fade(ink, 0.55 + 0.45 * down));
        }
        if (!s.airborne) c_.turned(Dot, {at.x, at.y - weight * half}, 22, 22, 0, mix(ink, rust, std::max(front, back)));
        c_.text(Body, "Front", at.x + 28, at.y - half - 8, 17, under > 0.5 ? rust : wash);
        c_.text(Body, "Back", at.x + 28, at.y + half + 20, 17, wash);
    }

    // Black ink that runs in from all four edges, `much` from 0 to 1: a fall here ends the run (Gone.h), or the mission is about to fail some other way (Missions::nearing).
    // Nothing else in the game is black like that.
    // Past 1 it goes on until it has closed over everything, at 2.
    void drawEdges(double much) {
        if (much <= 0.01) return;
        const double w = c_.width, h = Canvas::height, close = std::max(0.0, much - 1), in = std::min(1.0, much), beat = 1 + 0.05 * std::sin(2.4 * inkTime_);
        const double wide = (105 * in + 150 * close) * beat, tall = (62 * in + 110 * close) * beat;
        const Color black = fade(dark, std::min(1.0, 1.4 * in));
        // As it closes, what it has passed is black right through.
        const double x = 0.30 * w * close, y = 0.30 * h * close;
        if (close > 0) { c_.sprite(Solid, 0, 0, x, h, black); c_.sprite(Solid, w - x, 0, x, h, black); c_.sprite(Solid, 0, 0, w, y, black); c_.sprite(Solid, 0, h - y, w, y, black); }
        c_.sprite(Bleed, 0, -60, wide, h + 120, black);
        c_.sprite(Bleed, w - wide, -60, wide, h + 120, black, true);
        c_.turned(Bleed, {w / 2, tall / 2}, tall, w + 120, 1.5707963, black);
        c_.turned(Bleed, {w / 2, h - tall / 2}, tall, w + 120, -1.5707963, black);
        // Blots that stand on the edge, bigger in the corners, each with a size and a place of its own.
        const double round = 2 * (w + h);
        constexpr int count = 46;
        for (int i = 0; i < count; ++i) {
            const double luck = std::fmod(0.618034 * i, 1.0), more = std::fmod(0.754878 * i + 0.3, 1.0);
            double t = (i + 0.6 * (luck - 0.5)) / count * round;
            Point at;
            if (t < w) at = {t, 0}; else if ((t -= w) < h) at = {w, t}; else if ((t -= h) < w) at = {w - t, h}; else at = {0, h - (t - w)};
            const double corner = rise(std::fabs(at.x - w / 2) / (w / 2) + std::fabs(at.y - h / 2) / (h / 2), 1.25, 2);
            const double size = (40 + 95 * more + 130 * corner) * in * beat + (380 + 260 * luck) * close;
            const Point to{at.x + (w / 2 - at.x) * 0.8 * close, at.y + (h / 2 - at.y) * 0.8 * close};
            c_.turned(Blot, to, size, size * (0.85 + 0.3 * luck), 6.28 * more, black);
        }
        if (close > 0.75) c_.sprite(Solid, 0, 0, w, h, fade(dark, rise(close, 0.75, 1)));
    }
    // Failed missions that begin again without being asked, for whoever plays alone.
    static bool byItself(const board::MissionView& m) { return m.setback == board::Setback::Caught || m.mission->avalanche.head > 0 || m.mission->follow.any(); }
    // The ink closes over somebody who is gone, or a mission that has failed, and says what became of them. Also over whoever an avalanche has.
    void drawBlack(const board::MissionView& m) {
        // A failed mission ends the same way. A last scene comes first, and a fall or the avalanche is seen for a moment.
        const double from = spoken_ ? 0.05 : m.setback == board::Setback::Caught ? 1.5 : m.setback == board::Setback::Fell ? 1.2 : 0.4;
        const double much = m.gone ? m.black : m.failed && !due_ ? rise(ended_, from, from + 0.55) : 0;
        if (much <= 0) return;
        drawEdges(1 + much);
        const double show = rise(much, 0.85, 1), x = c_.width / 2;
        c_.text(ui::Title, m.spared ? "Gone." : m.result.empty() ? "Gone." : m.result, x, 350, 50, fade(paper, show), Align::Centre);
        const bool soon = alone() && (m.gone || byItself(m));
        const std::string next = m.spared ? "This one's free. You get another go at it." : "Back to the top.";
        if (!soon && !m.gone && !spoken_ && *m.mission->lost) c_.text(Body, m.mission->lost, x, 290, 22, fade(paper, 0.8 * show), Align::Centre);
        rich(layout(soon || m.spared ? next : key("cross", "SpaceBar") + " again    " + key("options", "Escape") + " menu", 24, c_.width), x, 400, 24, fade(paper, 0.8 * show), Align::Centre);
    }

    // The body over the board, seen from behind, inside the fan of leans that would hold.
    void drawGauge(const RideView& ride, const board::LessonView* l, bool aside) {
        const double w = c_.width;
        const board::State& s = seen_;
        const double way = s.travel, limit = ride.tune ? ride.tune->fallAngle : 1.2;
        const Point foot{aside ? 170 : std::max(200.0, w / 4 - 40), aside ? 520.0 : 652.0};  // clear of the rider, and beside a card for a look at what went wrong
        const auto hold = [&](double v) { return std::max(-limit, std::min(limit, v)); };
        const double lean = hold(s.lean) * way, middle = hold(s.balancedLean) * way;
        const double from = hold(middle - reach_), to = hold(middle + reach_), over = rise(aside ? seen_.strain : danger_, 0.7, 0.95);
        c_.turned(Dot, {foot.x, foot.y - 58}, 330, 250, 0, fade(paper, 0.55));
        if (!s.airborne) {
            c_.arc(StrokeFull, foot, 112, from, to, 15, fade(wash, 0.55));
            for (double end : {from, to}) {
                const bool close = (end - middle) * (lean - middle) > 0;
                const double k = close ? over : 0;
                c_.line(StrokeBody, polar(foot, 100, end), polar(foot, 126 + 8 * k, end), 10 + 8 * k, mix(ink, rust, k * 1.4));
            }
            c_.turned(Dot, polar(foot, 112, middle), 10, 10, 0, ink);
        }
        c_.line(StrokeBody, foot, polar(foot, 104, lean), 30, mix(ink, rust, over));
        c_.turned(Dot, polar(foot, 112, lean), 22, 22, 0, mix(ink, rust, over));

        const double edge = s.edge * way, c = std::cos(edge) * 46, d = std::sin(edge) * 46;
        if (l && (l->edgeFrom != 0 || l->edgeTo != 0))
            for (double e : {l->edgeFrom * way, l->edgeTo * way}) {
                const double q = e > 0 ? 1 : -1;
                c_.line(StrokeThin, {foot.x + q * 50 * std::cos(e), foot.y + q * 50 * std::sin(e)}, {foot.x + q * 74 * std::cos(e), foot.y + q * 74 * std::sin(e)}, 14, rust);
            }
        // A skidding edge is a dry brush, a cutting one is full of ink.
        c_.line(StrokeFull, {foot.x - c, foot.y - d}, {foot.x + c, foot.y + d}, 17, fade(s.catching ? rust : ink, 1 - 0.85 * s.skid), 0.02, 0.8);
        if (s.skid > 0.05) c_.line(StrokeDry, {foot.x - c, foot.y - d}, {foot.x + c, foot.y + d}, 19, fade(ink, s.skid));
        drawForeAft({foot.x + 155, foot.y - 58});

        if (aside) return;
        const double y = 690, gap = 70, room = std::min(120.0, foot.x - 140);
        const auto side = [&](double q, double weight, const char* name) {
            const Point a{foot.x + q * gap, y};
            c_.line(StrokeThin, a, {a.x + q * room, y}, 12, fade(ink, 0.4));
            if (weight > 0.01) c_.line(StrokeFull, a, {a.x + q * room * weight, y}, 18, rust, 0, 0.75);
            const double wide = Canvas::textWidth(Body, name, 18), at = a.x + q * (room + 10);
            slip(q < 0 ? at - wide : at, y - 11, wide, 24);
            c_.text(Body, name, at, y + 6, 18, ink, q < 0 ? Align::Right : Align::Left);
            written_.push_back({q < 0 ? at - wide : at, y - 14, wide, 26});  // on half a screen a friend's name comes this low
        };
        side(-1, seenInput_.left, settings.goofy ? "Toes" : "Heels");
        side(1, seenInput_.right, settings.goofy ? "Heels" : "Toes");
        slip(w - 28 - 150, 620, 150, 80);  // as wide as the longest of the three, so it keeps still
        char t[64];
        std::snprintf(t, sizeof t, "%.0f km/h%s", board::length(s.vel) * 3.6, s.travel < 0 ? ", switch" : "");
        c_.text(Body, t, w - 28, 666, 20, ink, Align::Right);
        if (!raced(ride)) std::snprintf(t, sizeof t, "%.1f s", ride.finish > 0 ? ride.finish : ride.time); else *t = 0;  // the clock is up in the sky
        c_.text(Body, t, w - 28, 692, 20, ink, Align::Right);
        c_.text(Body, s.airborne ? "In the air" : board::noseWarning(s) > 0.5 ? "Nose diving" : s.skid > 0.5 ? "Skidding" : s.skid > 0.05 ? "Losing the edge" : std::fabs(s.pile) > 0.4 ? "Pushing snow" : std::fabs(s.edge) > 0.08 ? "Edge holding" : "Flat", w - 28, 640, 18, wash, Align::Right);
    }
    static Point polar(Point from, double r, double angle) { return {from.x + r * std::sin(angle), from.y - r * std::cos(angle)}; }

    // A result stands in the sky over a rider on their feet, who is low in the picture, and below one
    // who is down. Says where its top is.
    double card(const std::string& head, const std::string& words, const std::string& keys, double since, const Color& color = ink, double room = 0) {
        const double show = rise(since, 0, 0.35), w = std::min(c_.width - 80, 900.0), x = (c_.width - w) / 2;
        const auto lines = balanced(words, 21, w - 90);
        const double h = 112 + 28 * double(lines.size()) + room, y = high_ ? 24 - 14 * (1 - show) : 720 - h - 14 + 14 * (1 - show);
        if (show > 0.3) written_.push_back({x, y, w, h});
        sheet(x, y, w, h, show);
        c_.text(ui::Title, head, c_.width / 2, y + 50, 42, fade(color, show), Align::Centre);
        rich(lines, c_.width / 2, y + 82, 21, fade(ink, show), Align::Centre);
        rich(layout(keys, 17, w - 60), c_.width / 2, y + h - 22, 17, fade(wash, show), Align::Centre);
        roomAt_ = y + 88 + 28 * double(lines.size());
        return y;
    }
    double roomAt_ = 0;  // where the room that a card was asked to leave begins
    std::string key(const std::string& onPad, const char* onKeys) const {
        static const std::map<std::string, std::string> xbox = {{"cross", "A"}, {"circle", "B"}, {"square", "X"}, {"triangle", "Y"}, {"options", "Menu"}, {"create", "View"}},
            nintendo = {{"cross", "B"}, {"circle", "A"}, {"square", "Y"}, {"triangle", "X"}, {"options", "+"}, {"create", "-"}};  // by where they are
        const auto& names = nintendo_ ? nintendo : xbox;
        const auto other = names.find(onPad);
        return "[" + (!pad_ ? onKeys : (xbox_ || nintendo_) && other != names.end() ? other->second : onPad) + "]";
    }

    // Where going back would cost the whole ride: a race, whose time and place wouldn't count any more, and a mission, which begins again. So there
    // only the menu does it, and nobody by accident (Josh, 2027-01-02). A tap still gets them up.
    bool costly(const RideView& r) const { return raced(r) || mission(r); }
    // Saved spots say where going back leads.
    std::string retry(const RideView& ride) const { return (practicing() ? getUpKey() + " try again" : getUpKey() + " get up" + (costly(ride) ? "" : "    ") + (costly(ride) ? std::string() : ride.note.empty() ? "Hold " + getUpKey() + " to restart" : note(ride)) + (offersSpot(ride.state->fall) ? "    " + key("d-pad down", "Tab") + " practice this" : "")) + "    " + key("options", "Escape") + " menu"; }
    std::string clipKey() const { return key("create", settings.keys[int(Action::SaveClip)].c_str()); }
    std::string getUpKey() const { return key("circle", settings.keys[int(Action::Restart)].c_str()); }
    // The notes know only the key it is by default, and can be a moment behind when the player picks up a controller or puts it down.
    std::string note(const RideView& ride) const {
        std::string words = ride.note;
        if (practicing() && words.find("your spot") != std::string::npos) return getUpKey() + " to try again";
        if (costly(ride) && words.find("[push]") == std::string::npos && words.rfind("Hold [", 0) == 0) return "Stuck? " + key("options", "Escape") + " menu, then Restart";
        if (const size_t at = words.find("[push]"); at != std::string::npos) return words.replace(at, 6, !pad_ ? "[W]" : settings.swapSticks ? "[right stick] up" : "[left stick] up");
        const size_t from = words.find('['), to = words.find(']');
        return from == std::string::npos || to == std::string::npos ? words : words.replace(from, to + 1 - from, getUpKey());
    }

    // How much of the edge on the side being leaned to is in the snow.
    static double edgeUnder(const board::State& s) { return std::max(0.0, s.lean < 0 ? -s.edge : s.edge); }

    // What a newcomer gets wrong first: the lean and the feet not going together at all. The coach
    // would only say to lean less, which holds but never turns.
    std::string basics(board::Fall fall) const {
        if (control() != board::Helper::Expert) return "";
        if (fall != board::Fall::WashedOut && fall != board::Fall::OverEdged) return "";
        const double body = seenInput_.lean * seen_.travel, feet = seenInput_.right - seenInput_.left;
        const bool right = seen_.lean > 0, against = body * feet < 0 && std::fabs(body) > 0.12 && std::fabs(feet) > 0.12;
        const std::string side = right != settings.goofy ? "toes" : "heels", foot = "[" + footKey(right) + "]";
        if (against) return "You leaned one way but pressed the other. Lean and press the same side.";
        if (fall == board::Fall::WashedOut && edgeHad_ < 0.08) return "You leaned with no edge to hold you. Press your " + side + " " + foot + " as you lean, about as hard.";
        return "";
    }
    std::string handKey(bool right) const { return !pad_ ? settings.keys[int(right ? Action::HandRight : Action::HandLeft)] : nintendo_ ? right ? "R" : "L" : xbox_ ? right ? "RB" : "LB" : right ? "R1" : "L1"; }
    std::string footKey(bool right) const { return !pad_ ? right ? "L" : "J" : nintendo_ ? right ? "ZR" : "ZL" : xbox_ ? right ? "RT" : "LT" : right ? "R2" : "L2"; }
    std::string leanKeys() const { return !pad_ ? "[A] [D]" : settings.swapSticks ? "[right stick]" : "[left stick]"; }

    // For beginners what leans steers as well, so they are told the ones that come first.
    std::string twistKeys() const { return !pad_ ? control() == board::Helper::Beginner ? "[A] [D]" : "[Q] [E]" : settings.swapSticks || control() == board::Helper::Beginner ? "[left stick]" : "[right stick]"; }
    // Why they went down, in terms of what was theirs to do.
    const char* helpedFall(board::Fall fall, const char* words) const {
        const bool leans = control() == board::Helper::Medium;
        switch (fall) {
        case board::Fall::WashedOut: return leans ? "You leaned further than the turn could hold. Lean with the board." : "Lost your balance there. Ease into your turns when you're going fast.";
        case board::Fall::OverEdged: return leans ? "The board turned and you didn't lean with it. Lean into the turn." : "That came around too fast. Ease into your turns when you've got speed.";
        case board::Fall::CaughtEdge: return leans ? "Your weight was on the wrong side. Lean uphill when the board's sideways." : "The board got turned the wrong way. Slow down before it gets rough.";
        case board::Fall::Crumpled: return "That's a big drop. Slow down before you take it.";
        case board::Fall::OverNose: return leans ? words : "The nose sank in the pow. Carry some speed to stay on top.";
        default: return words;
        }
    }

    void drawFall(const RideView& ride) {
        const char *head = "Down", *words = "";
        switch (ride.state->fall) {
        case board::Fall::WashedOut: 
            head = "Washed out";
            words = edgeHad_ < 0.08 ? "You leaned with no edge to hold you."
                  : edgeUnder(seen_) < 0.6 * edgeHad_ || seen_.skid > 0.5 ? "Your edge let go while you were still leaning."
                  : "You leaned too far for the edge to hold.";
            break;
        case board::Fall::OverEdged: head = "Thrown over"; words = "The edge gripped harder than you were ready for."; break;
        case board::Fall::CaughtEdge: head = "Caught an edge"; words = "The downhill edge caught. Keep it lifted with the other edge."; break;
        case board::Fall::Crumpled: head = "Heavy landing"; words = ride.state->missed < 0 ? "You tapped jump too early. Tap it right as you touch down." : "Your legs couldn't soak up the drop."; break;
        case board::Fall::OverNose: head = "Went over the nose"; words = "The nose sank in the pow. Sit back to keep it up, and carry some speed."; break;
        case board::Fall::Collided: head = "Hit something"; words = "Trees, rocks, and box edges don't move."; break;
        default: break;
        }
        if (control() != board::Helper::Expert) words = helpedFall(ride.state->fall, words);
        if (ride.state->fall == board::Fall::Crumpled && ride.state->flipped > 0.8) head = "Missed the flip", words = "You weren't back over your board in time. Wind up less for small jumps, and lean against the flip to slow it.";
        const std::string plain = basics(ride.state->fall);
        const Way to = help(ride.state->fall);
        card(head, !plain.empty() && !ride.landed ? plain : ride.advice.empty() ? words : ride.advice, (leads(to) ? key("triangle", "Enter") + " learn: " + nameOf(to) + "    " : "") + retry(ride), fallen_ - 0.7);
    }
    // Riding a race, by its clock: not in a lesson or a mission, nor from a spot to practice.
    bool raced(const RideView& r) const { return r.course && r.course->startLine() > 0 && !lesson(r) && !mission(r) && !practicing() && !r.lifted; }
    // And with others in it.
    bool racing(const RideView& r) const { return raced(r) && r.riders && !r.riders->race().empty(); }
    static std::string placed(int place, size_t of) {
        static const char* const places[] = {"1st", "2nd", "3rd", "4th"};
        return std::string(places[std::max(0, std::min(3, place - 1))]) + " of " + std::to_string(of);
    }
    // How the race went, once they are down.
    static std::string outcome(const board::Riders& riders, double finish) {
        const int place = riders.place(finish);
        const board::Rival* first = nullptr;
        std::string lost;
        for (const board::Rival& r : riders.race()) {
            if (r.time > 0 && (!first || r.time < first->time)) first = &r;
            if (r.out) lost += (lost.empty() ? "" : " and ") + std::string(r.name);
        }
        if (!lost.empty()) lost += " didn't make it over the gaps. ";
        char by[48] = "";
        if (first) std::snprintf(by, sizeof by, place > 1 ? ", %.1f s behind %s" : ", %.1f s ahead of %s", std::fabs(finish - first->time), first->name);
        return (place == 1 ? "You won" : placed(place, riders.race().size() + 1)) + by + (place == 1 ? "! " : ". ") + lost;
    }
    // As at a real race: big, over the hill, for as long as it runs.
    void drawClock(const RideView& ride) {
        const bool waits = ride.time <= 0;
        strip(board::RideClock::told(ride.time) + (!waits && racing(ride) ? "    " + placed(ride.riders->place(0), ride.riders->race().size() + 1) : ""), c_.width / 2, 38, 30, 400, waits ? 0.55 : 1);
    }
    void drawFinish(const RideView& ride) {
        if (raced(ride)) {
            const double gap = ride.finish - bestBefore_;
            const std::string best = bestBefore_ > 0 ? board::RideClock::told(bestBefore_) : "";
            char by[32];
            std::snprintf(by, sizeof by, "%.2f s", std::fabs(gap));
            std::string words = raceBoard_ ? "Your first time here on the race board." : "Your first time on this course.";
            if (ride.returns > 0) words = "You went back to a saved spot, so it doesn't count. Ride it in one go to set a time.";
            else if (newBest_ && !best.empty()) words = std::string(raceBoard_ ? "Your best on the race board, " : "New personal best, ") + by + " faster than " + best + ".";
            else if (!best.empty()) words = gap < 0.005 ? "Level with your best." : std::string(by) + (raceBoard_ ? " behind your best on the race board, " : " behind your best, ") + best + ".";
            if (racing(ride)) words = outcome(*ride.riders, ride.finish) + words;
            drawResult(ride, board::RideClock::told(ride.finish), words);
            return;
        }
        const double best = record("time.", timedNow());
        char t[96];
        if (newBest_) std::snprintf(t, sizeof t, raceBoard_ ? "%.1f s, your best on the race board" : "%.1f s, new personal best", ride.finish);
        else if (best > 0) std::snprintf(t, sizeof t, raceBoard_ ? "%.1f s, best on the race board %.1f s" : "%.1f s, best %.1f s", ride.finish, best);
        else std::snprintf(t, sizeof t, "%.1f s. Ride top to bottom to set a time.", ride.finish);
        if (practicing()) std::snprintf(t, sizeof t, "%.1f s from your spot.", ride.finish);
        drawResult(ride, "Made it down", t);
    }
    void drawResult(const RideView& ride, const std::string& head, const std::string& words) {
        std::string said = words + testWords(ride);
        if (!opened_.empty()) { if (said.back() != '.') said += "."; said += " " + newsWords() + "."; }
        if (browses(ride)) {
            const std::string goal = goalWords();
            if (!goal.empty() && !said.empty() && said.back() != '.') said += ".";
            drawAlbum(ride, head, said + goal);
            return;
        }
        const bool goals = !practicing() && board::Progress::hasGoals(level().key);
        card(head, said, onward(), ended_, ink, (goals ? 34 : 0) + (ahead_.empty() ? 0 : 130));
        const double show = rise(ended_, 0.2, 0.55);
        if (goals) drawGoals(c_.width / 2, roomAt_ + 14, 20, level().key, ride.course ? ride.course->length : 0, show, false, true);
        drawAhead((c_.width - std::min(c_.width - 80, 900.0)) / 2 + 24, roomAt_ + (goals ? 36 : 4), std::min(c_.width - 80, 900.0) - 48, 112, show);
    }
    // What the buttons do at the end of a run.
    std::string onward() const {
        if (!ahead_.empty()) return ends(photosUp_ ? "what's next" : "go    " + sideKeys() + " choose");
        const std::string next = (afterLevel().lesson >= 0 ? "learn: " : "next: ") + withDot(nameOf(afterLevel()), keyOf(afterLevel()));
        if (practicing() && !planned()) return ends("", key("triangle", "Enter") + " " + next + "    ");
        return ends(goesOn(nullptr, nullptr) ? next : "");
    }
    // What the bottom button does, and then the top one. `other` is for where again comes first.
    std::string ends(const std::string& go, const std::string& other = "") const {
        return (go.empty() ? key("cross", "SpaceBar") + " again    " + other : key("cross", "Enter") + " " + go + "    " + key("triangle", "BackSpace") + " again    ") + key("options", "Escape") + " menu";
    }
    // Whether there is something to go on to from this end.
    bool goesOn(const board::LessonView* l, const board::MissionView* m) const {
        if (planned() || practicing()) return false;
        if (l) return l->passed;
        if (!ahead_.empty()) return true;
        return m ? m->passed && alone() && onto() >= 0 : !(together_ && friends_.guest());
    }
    // Words about being gone, for a moment. True while there are any.
    bool drawFate(const board::MissionView& m) {
        const double w = c_.width, y = m.run ? 104 : 66;  // below the clock of a race
        if (m.gone) return true;
        if (m.since < 6) { strip("That one was free. Next time you start over from the top.", w / 2, y, 25, w - 80, 1 - rise(m.since, 5.2, 6)); return true; }
        if (m.deadly <= 0.05 || m.ends <= 0 || taught(m.ends)) return false;
        strip(m.run && m.ends == board::Gone::Pit ? "Black ink is a gap with no way out. Jump at its lip!" : m.ends == board::Gone::Pit ? "See the black ink? Fall in here and there's no climbing out." : "See the black ink? Fall here and you drop right off the mountain.", w / 2, y, 25, w - 80, rise(m.deadly, 0.05, 0.4));
        return true;
    }
    // What it asks for, for as long as that takes to read, then only how it stands.
    void drawMission(const board::MissionView& m, bool down) {
        const double w = c_.width, first = 1 - rise(m.time, 5, 6);
        if (m.mission->school) { drawClass(m); return; }
        if (!m.mission->teaches.empty() && !m.brief.empty()) { drawMove(m); return; }
        if (m.air) { strip(m.air > 1 ? "That's it. Let go before you land." : "Grab your board: hold [" + handKey(false) + "] or [" + handKey(true) + "].", w / 2, 66, 26, w - 80, 1); return; }
        if (drawFate(m)) return;
        if (!m.status.empty()) strip(m.status, w / 2, 36, 21, w - 80, 1);
        if (!m.warning.empty()) strip((m.mission->avalanche.head > 0 && down ? getUpKey() + " " : "") + m.warning, w / 2, 84, 23, w - 80, 1);
        else if (first > 0) strip(m.mission->goal, w / 2, m.status.empty() ? 40 : 84, 22, std::min(w - 80, 760.0), first);
    }
    // What to do now with its button, or what is missing, and a dot for every move of the lesson.
    void drawClass(const board::MissionView& m) {
        if (m.chair) return;
        const double w = c_.width, much = m.moves;
        for (int i = 0; i < m.moves; ++i) {
            const bool now = i == m.learned, had = i < m.learned;
            c_.turned(Dot, {w / 2 + (i - (much - 1) / 2) * 26, 26}, now || had ? 13 : 8, now || had ? 13 : 8, i, had ? rust : fade(ink, now ? 0.9 : 0.35));
        }
        drawMove(m);
    }
    void drawMove(const board::MissionView& m) {
        const double w = c_.width;
        const std::string& words = m.warning.empty() ? m.brief : m.warning;
        if (words.empty()) return;
        strip(words, w / 2, 66, 24, std::min(w - 80, 860.0), 1);
        if (m.progress <= 0.01) return;
        c_.line(StrokeThin, {w / 2 - 120, 112}, {w / 2 + 120, 112}, 10, fade(ink, 0.3));
        c_.line(StrokeFull, {w / 2 - 120, 112}, {w / 2 - 120 + 240 * m.progress, 112}, 12, rust, 0, 0.75);
    }
    // Only for a mission that is passed. A failed one ends in drawBlack.
    void drawMissionEnd(const board::MissionView& m) {
        const board::Mission& it = *m.mission;
        const std::string said = spoken_ ? "" : it.after;
        const double top = card(it.outing || it.avalanche.head > 0 ? "That's the run" : "Nailed it", (said.empty() ? "" : "\"" + said + "\"  ") + m.result + (opened_.empty() ? "" : " " + newsWords() + "."),
            !ahead_.empty() ? onward() : ends(alone() && onto() >= 0 ? leadsOn().substr(1) : ""), ended_, rust, (it.story ? 34 : 0) + (ahead_.empty() ? 0 : 130));
        drawAhead((c_.width - std::min(c_.width - 80, 900.0)) / 2 + 24, roomAt_ + (it.story ? 36 : 4), std::min(c_.width - 80, 900.0) - 48, 112, rise(ended_, 0.2, 0.55));
        if (it.story) { drawGoals(c_.width / 2, roomAt_ + 14, 20, goalKey(it), 0, rise(ended_, 0.2, 0.55), false, true); return; }
        for (int i = 0; i < 3; ++i) {
            const double show = rise(ended_, 0.3 + 0.2 * i, 0.5 + 0.2 * i);
            c_.turned(i < m.stars ? Blot : Ring, {c_.width / 2 + 130 + i * 40, top + 38}, 34 * (1.5 - 0.5 * show), 34 * (1.5 - 0.5 * show), i * 1.3, fade(i < m.stars ? rust : wash, show));
        }
    }
    void drawLessonEnd(const board::LessonView& l, const RideView& ride) {
        std::string words = l.result + (opened_.empty() ? "" : " " + newsWords() + ".");
        const std::string plain = l.failed && ride.state->fall != board::Fall::None ? basics(ride.state->fall) : "";
        if (l.failed) { if (l.fault == board::Fault::HalfSpin) words += std::string(" ") + l.tip; else if (!plain.empty()) words = plain; else if (!ride.advice.empty()) words = ride.advice; else if (*l.tip) words += std::string(" ") + l.tip; }
        const std::string up = !l.passed && ride.state->fall != board::Fall::None ? getUpKey() + " get up    " : "";
        const double top = card(l.passed ? "You got it" : "Not yet", words, l.passed ? ends(ahead_.empty() ? "next: " + nameOf(afterLesson()) : "what's next") : up + ends("", stuck() ? key("triangle", "Enter") + " skip for now: " + nameOf(afterLesson()) + "    " : ""), l.passed ? ended_ : ended_ - 0.7, l.passed ? rust : ink);
        if (l.passed) for (int i = 0; i < 3; ++i) {
            const double show = rise(ended_, 0.3 + 0.2 * i, 0.5 + 0.2 * i);
            c_.turned(i < l.stars ? Blot : Ring, {c_.width / 2 + 130 + i * 40, top + 38}, 34 * (1.5 - 0.5 * show), 34 * (1.5 - 0.5 * show), i * 1.3, fade(i < l.stars ? rust : wash, show));
        }
    }

    // ---------- words with buttons in them ----------

    struct Piece { std::string words; bool button; double width; bool gap; };
    using Line = std::vector<Piece>;

    static std::string shown(const std::string& key) {
        static const std::map<std::string, std::string> names = {{"SpaceBar", "Space"}, {"Escape", "Esc"}, {"BackSpace", "Backspace"}, {"LeftShift", "Shift"}, {"RightShift", "Right shift"},
            {"LeftControl", "Ctrl"}, {"RightControl", "Right ctrl"}, {"Comma", ","}, {"Period", "."}, {"Semicolon", ";"}, {"Slash", "/"}, {"Apostrophe", "'"}, {"LeftBracket", "("}, {"RightBracket", ")"},
            {"One", "1"}, {"Two", "2"}, {"Three", "3"}, {"Four", "4"}, {"Five", "5"}, {"Six", "6"}, {"Seven", "7"}, {"Eight", "8"}, {"Nine", "9"}, {"Zero", "0"}};
        const auto n = names.find(key);
        return n == names.end() ? key : n->second;
    }
    // Lessons name the first keys; show the player's own.
    std::string own(const std::string& key) const {
        const Settings fresh;
        for (int i = 0; i < actions; ++i) if (key == fresh.keys[i]) return shown(settings.keys[i]);
        return shown(key);
    }
    static int icon(const std::string& k) {
        static const std::map<std::string, int> icons = {{"cross", PadCross}, {"circle", PadCircle}, {"square", PadSquare}, {"triangle", PadTriangle}, {"L2", PadL2}, {"R2", PadR2},
            {"left stick", PadStickL}, {"right stick", PadStickR}, {"options", PadOptions}, {"d-pad", PadDpad}, {"D-pad up", PadDpad}, {"Cross", PadCross}, {"Square", PadSquare}, {"Triangle", PadTriangle}, {"Circle", PadCircle}, {"Options", PadOptions}};
        const auto i = icons.find(k);
        return i == icons.end() ? -1 : i->second;
    }

    std::vector<Line> layout(const std::string& words, double size, double room) const {
        std::vector<Line> lines(1);
        double x = 0;
        const double space = Canvas::textWidth(Body, " ", size);
        size_t i = 0;
        bool gap = false;
        while (i < words.size()) {
            if (words[i] == ' ') { gap = true; ++i; if (i < words.size() && words[i] == ' ') { x += space; if (!lines.back().empty()) lines.back().back().width += space; } continue; }
            const bool button = words[i] == '[' && words.find(']', i) != std::string::npos;
            const size_t end = button ? words.find(']', i) : std::min({words.find(' ', i), words.find('[', i + 1), words.size()});
            Piece p{words.substr(i + (button ? 1 : 0), end - i - (button ? 1 : 0)), button, 0, gap && !lines.back().empty()};
            i = button ? end + 1 : end;
            gap = false;
            if (button) {
                const int which = icon(p.words);
                if (which < 0) p.words = pad_ ? p.words : own(p.words);
                p.width = which >= 0 ? size * 1.7 : std::max(size * 1.55, Canvas::textWidth(Body, p.words, size * 0.85) + size);
            } else p.width = Canvas::textWidth(Body, p.words, size);
            if (x + p.width + (p.gap ? space : 0) > room && p.gap) { lines.emplace_back(); x = 0; p.gap = false; }
            x += p.width + (p.gap ? space : 0);
            lines.back().push_back(p);
        }
        return lines;
    }
    // Lines of about the same length, so no word is left alone on the last one.
    std::vector<Line> balanced(const std::string& words, double size, double room) const {
        std::vector<Line> best = layout(words, size, room);
        for (double less = 0.9; best.size() > 1 && less > 0.45; less -= 0.1) {
            std::vector<Line> tighter = layout(words, size, room * less);
            if (tighter.size() > best.size()) break;
            best = std::move(tighter);
        }
        return best;
    }
    static double widthOf(const Line& line, double size) {
        double w = 0;
        for (const Piece& p : line) w += p.width + (p.gap ? Canvas::textWidth(Body, " ", size) : 0);
        return w;
    }
    // y is the baseline of the first line.
    void rich(const std::vector<Line>& lines, double x, double y, double size, const Color& color, Align align = Align::Left) {
        for (const Line& line : lines) {
            double at = x - (align == Align::Left ? 0 : widthOf(line, size) * (align == Align::Centre ? 0.5 : 1));
            for (const Piece& p : line) {
                if (p.gap) at += Canvas::textWidth(Body, " ", size);
                const int which = p.button ? icon(p.words) : -1;
                const double middle = y - size * 0.35, tall = size * 1.6;
                if (which >= 0) {
                    const Rect& r = sprites[which];
                    const double wide = std::min(size * 1.7, tall * r.w / r.h);
                    c_.sprite(Sprite(which), at + (size * 1.7 - wide) / 2, middle - tall / 2, wide, tall, color);
                } else if (p.button) {
                    const double wide = std::max(size * 1.55, Canvas::textWidth(Body, p.words, size * 0.85) + size);
                    c_.sprite(wide > size * 2 ? KeyWide : KeyCap, at, middle - tall / 2, wide, tall, color);
                    c_.text(Body, p.words, at + wide / 2, y - size * 0.06, size * 0.85, color, Align::Centre);
                } else c_.text(Body, p.words, at, y, size, color);
                at += p.width;
            }
            y += size * 1.45;
        }
    }

    void sheet(double x, double y, double w, double h, double show = 1) {
        c_.sprite(Panel, x + 4, y + 5, w, h, fade(ink, 0.28 * show));
        c_.sprite(Panel, x, y, w, h, fade({0.945f, 0.915f, 0.855f, 1}, 0.97 * show));
    }
    // Paper behind words that stand right on the picture, because dark branches sweep past there between trees.
    void slip(double x, double y, double w, double h) { c_.sprite(Strip, x - 18, y - 5, w + 36, h + 10, fade({0.945f, 0.915f, 0.855f, 1}, 0.8)); }
    // Words on a torn strip, centred on x, y.
    void strip(const std::string& words, double x, double y, double size, double room, double show) {
        const auto lines = balanced(words, size, room);
        double w = 0;
        for (const Line& line : lines) w = std::max(w, widthOf(line, size));
        const double h = size * 1.45 * double(lines.size());
        if (show > 0.3) written_.push_back({x - w / 2 - 24, y - h / 2 - 8, w + 48, h + 16});
        c_.sprite(Strip, x - w / 2 - 34, y - h / 2 - 12, w + 68, h + 24, fade({0.945f, 0.915f, 0.855f, 1}, 0.8 * show));
        rich(lines, x, y - h / 2 + size * 1.07, size, fade(ink, show), Align::Centre);
    }

    // ---------- menus ----------

    static bool within(const Row& r, Point p) { return p.x >= r.x && p.x < r.x + r.w && p.y >= r.y && p.y < r.y + r.h; }
    int rowUnder(Point p) const {
        for (size_t i = 0; i < rows_.size(); ++i) if (within(rows_[i], p)) return int(i);
        return -1;
    }

    // The choices down the left, the chosen one on a fresh stroke of ink.
    void list(const std::vector<std::string>& words, double x, double y, double pitch, double size, double wide, int room = 99, const std::vector<bool>& faint = {}) {
        // No more than `room` of them are seen at once, and the chosen one is always among them.
        const int n = int(words.size()), chosen = chosen_[screen_], first = n <= room ? 0 : firstRow_ = std::max(chosen - room + 1, std::min(chosen, std::min(n - room, firstRow_)));
        if (first > 0) c_.text(Body, "more above", x, y - pitch, 15, wash);
        if (first + room < n) c_.text(Body, "more below", x, y + pitch * room - pitch * 0.25, 15, wash);
        for (size_t i = 0; i < words.size(); ++i) {
            const int seat = int(i) - first;
            if (seat < 0 || seat >= room) { rows_.push_back({0, 0, 0, 0}); continue; }
            const bool on = int(i) == chosen;
            const double in = rise(since_, 0.02 * seat, 0.02 * seat + 0.2), base = y + pitch * seat;
            rows_.push_back({x - 24, base - pitch * 0.72, wide + 24, pitch});
            if (on) {
                const double drawn = rise(moved_, 0, 0.16), long_ = std::min(wide, Canvas::textWidth(ui::Title, words[i], size) + 90);
                c_.line(StrokeFull, {x - 30, base - size * 0.27}, {x - 30 + long_ * std::max(0.1, drawn), base - size * 0.27}, size * 1.35, fade(ink, in), 0, std::max(0.1, drawn));
            }
            c_.text(ui::Title, words[i], x - 12 * (1 - in), base, size, fade(on ? paper : ink, in * (!on && i < faint.size() && faint[i] ? 0.5 : 1)));
        }
    }

    void backdrop(double cover) {
        c_.sprite(Solid, 0, 0, c_.width, 720, fade(paper, cover));
    }
    void heading(const std::string& words) {
        c_.text(ui::Title, words, 70, 84, 60, ink);
        c_.line(StrokeFull, {70, 104}, {70 + std::min(1.0, since_ / 0.25) * 300, 104}, 14, rust, 0, std::min(1.0, since_ / 0.25));
    }
    void footer(const std::string& words) { rich(layout(words, 17, c_.width - 100), 70, 697, 17, wash); }

    void drawMenu(const RideView& ride) {
        const std::vector<std::string> words = shown(choices());
        const std::string choose = key("cross", "Enter") + " select    ", back = key("circle", "Escape") + " back";
        const std::string sides = pad_ ? key("d-pad", "") : "[Left] [Right]";
        const double w = c_.width;
        switch (screen_) {
        case Film:
            c_.text(Body, pad_ ? "Any button skips" : "Any key skips", w / 2, 690, 18, fade(wash, rise(since_, 0.8, 1.4) * (1 - rise(since_, 4.5, 5.5))), Align::Centre);
            break;
        case Notice: drawNotice(); break;
        case Title:
            // Paper on the left, the hill on the right.
            c_.turned(Shade, {320, 360}, 720, 640, -1.5707963, fade(paper, 0.96));
            if (!c_.painting("title", 56, 24, 560, 206, rise(since_, 0, 0.5), Align::Left)) {
                c_.text(ui::Title, gameName, 80, 142, 132, ink);
                c_.line(StrokeFull, {84, 178}, {84 + 1.04 * Canvas::textWidth(ui::Title, gameName, 132) * rise(since_, 0.1, 0.6), 178}, 24, rust, 0, std::max(0.05, rise(since_, 0.1, 0.6)));
            }
            list(words, 100, 300, std::min(58.0, 352.0 / double(words.size() - 1)), 39, 480);  // eight of them still end above the footer
            drawFresh(words);
            if (words[0] == "Start riding" && chosen_[Title] < 2) strip(chosen_[Title] ? "Straight to the test run. Get down with three falls or less and everything up to black opens" : "Walt takes you through the basics, and then it's all yours", std::max(900.0, c_.width - 300), 600, 21, 480, 1);
            if (update_.stage) strip(update_.stage == board::Update::Fetching ? "Getting the new version. You can ride while you wait" : update_.stage == board::Update::Fetched ? "The new version is ready" : update_.stage == board::Update::Failed ? "The update didn't come through" : "A new version is out", std::max(900.0, c_.width - 300), 70, 21, 480, 1);
            footer(choose + (pad_ ? "" : "    [Up] [Down] move"));
            break;
        case Pause:
            c_.turned(Shade, {300, 360}, 720, 600, -1.5707963, fade(paper, 0.96));
            heading("Paused");
            c_.text(Body, mission_ >= 0 ? dotted(missionNow()) : lesson_ >= 0 ? board::Lessons::titleOf(lesson_) : withDot(level().name, level().key), 72, 142, 20, wash);
            list(words, 100, 222, std::min(58.0, 440.0 / double(words.size())), 40, 420);
            drawFresh(words);
            if (lost_) strip("Lost your controller. Turn it back on and it's yours again", c_.width < 1000 ? c_.width / 2 : c_.width - 330, c_.width < 1000 ? 640 : 300, 23, 560, 1);
            if (ride.live != RideView::Off) {
                const double x = std::max(860.0, c_.width - 380);
                if (ride.live == RideView::Listens && !ride.talk.empty()) strip(ride.talk, x, 560, 23, 520, 1);
                strip(ride.live == RideView::Listens ? "Hold " + key("triangle", "T") + " and say what to change" : ride.live == RideView::BuiltIn ? "This run is built in. Only levels from files can change here" : "Nobody is listening. Start the game with Talk.bat", x, 650, 19, 560, 0.9);
            }
            footer(choose + key("circle", "Escape") + " resume" + (canClip && settings.clip > 0 ? "    " + clipKey() + " save the last " + std::to_string(settings.clip) + " seconds" : ""));
            break;
        case Code: backdrop(0.9); heading("Join with a code"); drawCode(); footer(pad_ ? key("d-pad", "") + " change    " + choose + back : "[0] to [9] type    [Enter] join    [Escape] back"); break;
        case Friends: backdrop(0.9); heading("Friends"); drawFriends(words); footer(choose + back); break;
        case Map: backdrop(1); drawMap(words); { const bool shut = lockOf(insideAt(Map)) != WayDown::Open; rich(layout(key("cross", "Enter") + (shut ? " go earn it   " : isOpen("menu.board") ? " go   " : " drop in   ") + (shut || !isOpen("menu.board") ? "" : key("square", "B") + " board   ") + back, 16, 300), 42, 697, 16, wash); } break;
        case Where: {
            // A small sheet at the side, with the hill and everybody's names still there.
            drawNames(ride, false);
            const double pitch = std::min(46.0, 380.0 / double(words.size())), tall = 92 + pitch * double(words.size()), y = 360 - tall / 2;
            sheet(56, y, 400, tall);
            c_.text(ui::Title, "Restart", 92, y + 54, 40, ink);
            list(words, 118, y + 104, pitch, pitch * 0.72, 300);
            const auto all = backs();
            for (size_t i = 0; i < all.size(); ++i) if (all[i].color >= 0) c_.turned(Dot, {84, y + 104 + pitch * double(i) - pitch * 0.2}, 15, 15, double(i), dyeOf(all[i].color));
            footer(choose + key("circle", "Escape") + " stay here");
            break;
        }
        case Skill: backdrop(0.9); heading((ask_ == Nobody ? "How" : friends_.half == 2 ? "Player 2, how" : "Player 1, how") + std::string(" much do you want to do?")); list(words, 100, 222, 64, 44, 330); drawSkill(); footer(choose + back); break;
        case Stance: backdrop(0.9); heading("Which foot goes forward?"); list(words, 100, 222, 64, 44, 330); drawStance(); footer(choose + back); break;
        case Rack: backdrop(0.9); heading("Pick your board"); { std::vector<bool> shut; for (int i : rack()) shut.push_back(!rides(i)); list(words, 100, 222, 64, 44, 330, 99, shut); } drawRack(); footer(choose + back); break;
        case Ahead: backdrop(0.9); heading("What's next?"); rows_ = drawAhead(70, 230, c_.width - 140, 260, rise(since_, 0, 0.3)); footer(choose + sides + " choose    " + back); break;
        case How: backdrop(0.9); heading("How to ride"); drawHow(); list(words, 100, 640, 58, 40, 330); footer(choose + back); break;
        case Lessons: backdrop(0.9); heading("Lessons"); drawTabs(); drawLessons(words); footer(choose + sides + " difficulty    " + back); break;
        case Errands: backdrop(0.9); heading("Missions"); drawMissions(words, errands()); footer(choose + back); break;
        case Story: backdrop(0.9); heading("Campaign"); drawMissions(words, parts()); footer(choose + back); break;
        case Brief: drawBrief(missionNow()); break;
        case Spot: drawSpot(ride); break;
        case Telling: drawScene(); break;
        case News: backdrop(0.9); heading("New features"); drawNews(words); footer(choose + back); break;
        case Options_: backdrop(0.9); heading("Settings"); drawSettings(words); footer(choose + back); break;
        case Group: backdrop(0.9); heading(optionGroups[group_[Group]]); drawOptions(words); footer(key("d-pad", "Left") + (pad_ ? "" : " [Right]") + " adjust    " + back); break;
        case Keys: backdrop(0.9); heading("Key bindings"); drawKeys(words); footer(waiting_ >= 0 ? "Press a new key, or [Escape] to keep it" : choose + back); break;
        default: break;
        }
    }

    // Trees for the drawings of the mountain, read once.
    void survey() {
        if (!woods_.empty()) return;
        constexpr double side = board::Mountain::halfWidth, end = board::Mountain::length;
        const board::Mountain& m = board::theMountain();
        for (int i = 0; 40 + 110 * i < end; ++i) for (int j = 0; -side + 60 + 130 * j < side; ++j) {
            const Point at{40 + 110.0 * i, -side + 60 + 130.0 * j + (i % 2) * 60};
            if (m.treesIn(board::Mountain::treeSquare(at.x), board::Mountain::treeSquare(at.y)).size() > 3) woods_.push_back(at);
        }
    }

    using Grade = board::TrailMap::Grade;
    static Color gradeColor(Grade g) { return g == Grade::Easy ? Color{0.10f, 0.44f, 0.22f, 1} : g == Grade::Middling ? Color{0.08f, 0.33f, 0.64f, 1} : ink; }
    // The signs of a resort: a green circle, a blue square, one black diamond or two. x, y is the middle.
    void gradeSign(Grade g, Point at, double size, const Color& color, double turn = 0) {
        if (g == Grade::Easy) c_.turned(Dot, at, size * 1.25, size * 1.25, turn, color);
        else if (g == Grade::Middling) c_.turned(Solid, at, size * 0.92, size * 0.92, turn, color);
        else for (double off : g == Grade::Hard ? std::vector<double>{0} : std::vector<double>{-0.52, 0.52}) c_.turned(Solid, {at.x + off * size * std::cos(turn), at.y + off * size * std::sin(turn)}, size * 0.78, size * 0.78, turn + 0.7854, color);
    }

    // The part of a path from `a` to `b` along it, in the path's own units.
    static std::vector<Point> partOf(const std::vector<Point>& path, double a, double b) {
        std::vector<Point> out;
        double gone = 0;
        for (size_t i = 1; i < path.size(); ++i) {
            const Point &p = path[i - 1], &q = path[i];
            const double d = std::hypot(q.x - p.x, q.y - p.y);
            const auto on = [&](double s) { const double t = d > 0 ? (s - gone) / d : 0; return Point{p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t}; };
            if (out.empty() && gone + d >= a) out.push_back(on(a));
            if (!out.empty() && gone + d >= b) { out.push_back(on(b)); return out; }
            if (!out.empty()) out.push_back(q);
            gone += d;
        }
        return out;
    }
    // Words with a rim of paper round them, for writing on the painting.
    void rimmed(Face face, const std::string& words, double x, double y, double size, const Color& color, Align align = Align::Centre) {
        const double r = std::max(1.3, size * 0.085);
        for (int i = 0; i < 8; ++i) c_.text(face, words, x + r * std::cos(i * 0.7854), y + r * std::sin(i * 0.7854), size, fade({0.965f, 0.945f, 0.90f, 1}, 0.8), align);
        c_.text(face, words, x, y, size, color, align);
    }

    // How many are found, as two lines of words.
    void drawFound(double x, double y, double size) {
        int all[2] = {}, have[2] = {};
        for (const board::Place& p : board::theMountain().places) { ++all[p.trail < 0]; have[p.trail < 0] += p.found; }
        c_.text(Body, std::to_string(have[0]) + " of " + std::to_string(all[0]) + " lines found", x, y, size, wash);
        c_.text(Body, std::to_string(have[1]) + " of " + std::to_string(all[1]) + " places found", x, y + size * 1.4, size, wash);
    }

    // The run on the painting that is pointed at, or -1.
    int runUnder(Point p) const {
        int best = -1;
        double least = 9;
        for (const Drawn& run : runs_) for (size_t i = 0; i < run.path.size(); ++i) {
            const Point &a = run.path[i ? i - 1 : 0], &b = run.path[i];
            const double dx = b.x - a.x, dy = b.y - a.y, l = dx * dx + dy * dy, t = l > 0 ? std::max(0.0, std::min(1.0, ((p.x - a.x) * dx + (p.y - a.y) * dy) / l)) : 0;
            const double away = std::hypot(p.x - a.x - t * dx, p.y - a.y - t * dy) - (run.path.size() < 2 ? 2 : 0);  // a lone start wins from a run it lies on
            if (away < least) { least = away; best = run.item; }
        }
        return best;
    }

    // The trail map, where every run is picked: how hard it is across the top, the runs of that kind down the left, and
    // the mountain painted from the front as at a resort (core/TrailMap.h) with the chosen one lit up. Its top is at the
    // top, so what is to the rider's right lies on the left. Lines and places show once they are found. Until then
    // there is only how many are left.
    void drawMap(const std::vector<std::string>& words) {
        const board::Mountain& m = board::theMountain();
        using Map_ = board::TrailMap;
        const Map_& map = ground();
        const std::vector<WayDown> all = everyWay();
        const int chosen = insideAt(Map);
        const double k = std::min(1.0, (c_.width - 280) / Map_::width), x0 = c_.width - Map_::width * k, y0 = (720 - Map_::height * k) / 2, right = c_.width;
        const auto on = [&](const Map_::Spot& p) { return Point{x0 + p.x * k, y0 + p.y * k}; };
        const auto at = [&](double x, double y) { return on(map.at(x, y)); };
        const auto within = [](double v, double most) { return std::max(-most, std::min(most, v)); };
        const auto person = [&](const board::Vec3& p) { return at(std::max(0.0, std::min(board::Mountain::length, p.x)), within(p.y, board::Mountain::halfWidth)); };

        if (!c_.painting("map", x0, y0, Map_::width * k, Map_::height * k)) {  // without the painting, its woods as single trees
            survey();
            for (const Point& tree : woods_) { const Point p = at(tree.x, tree.y); c_.sprite(Tree, p.x - 5 * k, p.y - 14 * k, 10 * k, 15 * k, fade(ink, 0.4)); }
        }
        // Lifts are straight and red, as everywhere.
        for (const board::Lift& l : m.lifts) {
            const Point a = at(l.bx, l.by + Map_::liftAside), b = at(l.tx, l.ty + Map_::liftAside);
            c_.line(StrokeThin, a, b, 15 * k, fade({0.965f, 0.945f, 0.90f, 1}, 0.85));
            c_.turned(Solid, {(a.x + b.x) / 2, (a.y + b.y) / 2}, std::hypot(b.x - a.x, b.y - a.y), 1.9 * k, std::atan2(b.y - a.y, b.x - a.x), rust);
            for (const Point& p : {a, b}) { c_.turned(Dot, p, 10 * k, 10 * k, 0, paper); c_.turned(Dot, p, 7.5 * k, 7.5 * k, 0, rust); }
        }

        // Every way down in the colour of how hard it is. Those of the open part stand out, and the chosen one most.
        struct Stretch { const WayDown* way; std::vector<Point> path; bool wide, here, chosen; WayDown::Lock lock = WayDown::Open; };
        std::vector<Stretch> lines;
        std::vector<std::pair<const WayDown*, Point>> starts;  // where the way itself is not told
        const auto drops = m.drops();
        for (const WayDown& way : all) {
            if (way.item >= ownItem) continue;
            Stretch line{&way, {}, false, tabFor(way) == group_[Map] && way.lock != WayDown::Veiled, way.item == chosen, way.lock};
            if (way.item < board::levelCount) for (const Map_::Spot& p : Map_::site(board::levels[way.item].id)) line.path.push_back(on(p));
            else {
                const auto& drop = drops[size_t(way.item - board::levelCount)];
                if (way.rating == board::Rating::Open) {
                    if (way.lock == WayDown::Veiled) continue;
                    const auto p = drop.trail < 0 ? board::Trail::Point{0, 0} : m.trails[size_t(drop.trail)].points[size_t(drop.point)];
                    starts.push_back({&way, at(p.x, p.y)});
                    continue;
                }
                const auto& points = m.trails[size_t(drop.trail)].points;
                line.wide = m.trails[size_t(drop.trail)].groomed;
                for (size_t p = 0; p < points.size(); p += 50) line.path.push_back(at(points[p].x, points[p].y));
                if (!points.empty()) line.path.push_back(at(points.back().x, points.back().y));
            }
            if (!line.path.empty()) lines.push_back(std::move(line));
        }
        if (m.trails.size() && m.trails[0].groomed) {  // the run from the top is no start of its own
            Stretch line{nullptr, {}, true, tabFor(Map, board::Rating(int(map.grade(m, 0)))) == group_[Map] && isOpen("mountain"), chosen == board::levelCount, isOpen("mountain") ? WayDown::Open : WayDown::Veiled};
            for (size_t p = 0; p < m.trails[0].points.size(); p += 50) line.path.push_back(at(m.trails[0].points[p].x, m.trails[0].points[p].y));
            lines.push_back(std::move(line));
        }
        std::stable_sort(lines.begin(), lines.end(), [](const Stretch& a, const Stretch& b) { return a.here + 2 * a.chosen < b.here + 2 * b.chosen; });
        runs_.clear();
        for (const Stretch& line : lines) {
            if (line.lock == WayDown::Veiled) { c_.stroke(StrokeThin, line.path, (line.wide ? 15 : 10) * k, fade({0.985f, 0.97f, 0.935f, 1}, 0.5)); continue; }  // painted, and not lit yet
            const bool small = line.way && line.way->item < board::levelCount;
            const board::Rating rating = line.way ? line.way->rating : board::Rating(int(map.grade(m, 0)));
            const double strength = (line.chosen ? 1 : line.here ? 0.95 : 0.55) * (line.lock == WayDown::Teased && !line.chosen ? 0.6 : 1);
            std::vector<Point> path = line.path;
            if (line.chosen && moved_ < 0.4) {  // the chosen one runs down the mountain
                double whole = 0;
                for (size_t i = 1; i < path.size(); ++i) whole += std::hypot(path[i].x - path[i - 1].x, path[i].y - path[i - 1].y);
                path = partOf(line.path, 0, whole * std::max(0.05, rise(moved_, 0, 0.4)));
            }
            if (line.chosen) c_.stroke(StrokeThin, path, (small ? 27 : 34) * k, fade(paper, 0.9));
            if (line.chosen) c_.stroke(StrokeThin, path, (small ? 19 : 25) * k, rust);  // twice, because one stroke is dry in places
            c_.stroke(StrokeThin, path, (line.chosen ? (small ? 21 : 27) : line.wide ? 24 : 17) * k, fade(line.chosen ? rust : Color{0.985f, 0.97f, 0.935f, 1}, strength * 0.95));
            c_.stroke(StrokeThin, path, (line.wide ? 12 : 8) * k, fade(line.chosen ? paper : ratingColor(rating), strength));
            runs_.push_back({line.way ? line.way->item : board::levelCount, line.path});
        }

        // Names go where there is room. One without room keeps only its line or its dot.
        std::vector<Row> taken;
        const auto touches = [&](const Row& r) { return std::any_of(taken.begin(), taken.end(), [&](const Row& o) { return r.x < o.x + o.w && o.x < r.x + r.w && r.y < o.y + o.h && o.y < r.y + r.h; }); };
        const double sky = 74;  // the tabs lie above this
        // Writes along a path on a ribbon, `off` to its side, at the first of these shares of its length with room.
        const auto along = [&](const std::string& name, const board::Rating* rating, const std::vector<Point>& path, double size, double off, const Color& ribbon, const Color& color, const std::vector<double>& shares) {
            double whole = 0;
            for (size_t i = 1; i < path.size(); ++i) whole += std::hypot(path[i].x - path[i - 1].x, path[i].y - path[i - 1].y);
            const double sign = rating ? size * (*rating == board::Rating::DoubleBlack || *rating == board::Rating::Park ? 1.7 : 1.15) : 0, need = Canvas::textWidth(Body, name, size) + sign + size * 0.7;
            if (path.size() < 2) return false;
            for (double share : shares) for (double side : {1.0, -1.0}) {
                // A short path has its name on the straight on through its middle.
                std::vector<Point> way = whole > need + 2 ? partOf(path, share * (whole - need), share * (whole - need) + need) : path;
                if (way.size() < 2) continue;
                const Point a = way.front(), b = way.back(), mid{(a.x + b.x) / 2, (a.y + b.y) / 2};
                double ux = b.x - a.x, uy = b.y - a.y, l = std::max(1e-6, std::hypot(ux, uy));
                ux /= l; uy /= l;
                if (ux < 0) { ux = -ux; uy = -uy; }  // read from left to right
                double bulge = 0;  // clear of the bends on that side
                if (off > 0) for (const Point& p : way) bulge = std::max(bulge, ((p.x - a.x) * -uy + (p.y - a.y) * ux) * side);
                const Point c{mid.x - uy * (off + bulge) * side, mid.y + ux * (off + bulge) * side};
                std::vector<Row> spots;
                const int n = std::max(2, int(need / size));
                bool free = true;
                for (int i = 0; i <= n; ++i) {
                    const double s = (double(i) / n - 0.5) * need;
                    const Row r{c.x + ux * s - size * 0.6, c.y + uy * s - size * 0.6, size * 1.2, size * 1.2};
                    free = free && !touches(r) && r.x > x0 + 8 && r.x + r.w < right - 4 && r.y > sky && r.y + r.h < 692;
                    spots.push_back(r);
                }
                if (!free) continue;
                taken.insert(taken.end(), spots.begin(), spots.end());
                const double angle = std::atan2(uy, ux);
                c_.turned(Solid, c, need, size * 1.28, angle, ribbon);
                const double from = -need / 2 + size * 0.35;
                if (rating) ratingSign(*rating, {c.x + ux * (from + sign * 0.42), c.y + uy * (from + sign * 0.42)}, size * 0.72, color, angle);
                c_.textTurned(Body, name, {c.x + ux * (from + sign) - uy * size * 0.35, c.y + uy * (from + sign) + ux * size * 0.35}, size, angle, color);
                return true;
            }
            return false;
        };

        // Where rides can start without a line, and the rider, keep their spots free of names.
        const Point you = person(seen_.pos);
        const bool riding = midRide();
        for (const auto& s : starts) { const double r = s.first->item == chosen ? 15 : 5; taken.push_back({s.second.x - r, s.second.y - r, 2 * r, 2 * r}); }
        if (riding) taken.push_back({you.x - 9, you.y - 9, 46, 18});

        // The larger names first, then the chosen one, then the rest of this part, and the others where there is room.
        const auto label = [&](const Stretch& line) {
            if (line.lock == WayDown::Veiled) return;
            const board::Rating rating = line.way ? line.way->rating : board::Rating(int(map.grade(m, 0)));
            const Color ribbon = line.chosen ? rust : fade({0.975f, 0.955f, 0.915f, 1}, line.here ? 0.95 : 0.88);
            const bool named = along(line.way && line.way->item != board::levelCount ? withDot(line.way->name, keyOf(*line.way)) : m.trails[0].name, &rating, line.path, (line.chosen ? 17 : line.here ? 14 : 13) * k, (line.chosen ? 19 : line.wide ? 15 : 12) * k, ribbon, line.chosen ? paper : fade(ratingColor(rating), line.here ? 1 : 0.92), {0.5, 0.3, 0.7, 0.12, 0.88});
            if (line.chosen && !named) rimmed(Body, line.way ? withDot(line.way->name, keyOf(*line.way)) : m.trails[0].name, line.path.front().x, line.path.front().y - 8 * k, 17 * k, rust);  // it always has its name
        };
        const double fall = m.bare(0, 0) - m.bare(board::Mountain::length, 0);
        const auto title = [&](const std::string& name, Point p, double size, bool lit, const std::string& below = "") {
            const double w = Canvas::textWidth(ui::Title, name, size);
            taken.push_back({p.x - w / 2, p.y - size * 0.75, w, size});
            rimmed(ui::Title, name, p.x, p.y, size, lit ? rust : ink);
            if (!below.empty()) rimmed(Body, below, p.x, p.y + 15 * k, 12.5 * k, ink);
        };
        const Point top = at(0, 0);
        const std::string chosenName = words.empty() ? "" : words[size_t(std::max(0, std::min(int(words.size()) - 1, chosen_[Map])))];
        title("The top", {top.x, top.y - 34 * k}, 27 * k, chosen == board::levelCount, std::to_string(int(fall + 0.5)) + " m above base");
        for (const Map_::Country& c : Map_::countries()) title(c.name, at(c.x, c.y), (c.name == chosenName ? 38 : 31) * k, c.name == chosenName);
        for (const Stretch& line : lines) if (line.chosen) label(line);
        for (const Stretch& line : lines) if (line.here && !line.chosen) label(line);
        for (size_t i = 0; i < m.lifts.size(); ++i) {
            const Point a = at(m.lifts[i].bx, m.lifts[i].by + Map_::liftAside), b = at(m.lifts[i].tx, m.lifts[i].ty + Map_::liftAside);
            along("Lift " + std::to_string(i + 1), nullptr, {a, b}, 11 * k, 0, rust, {0.97f, 0.95f, 0.90f, 1}, {0.5, 0.35, 0.65, 0.2, 0.8});
        }
        for (const board::Place& p : m.places) if (p.trail < 0 && p.found) { const Point q = at(p.x, p.y); taken.push_back({q.x - 5, q.y - 5, 10, 10}); }
        for (const Stretch& line : lines) if (!line.here && !line.chosen) label(line);
        for (const board::Place& p : m.places) if (p.trail < 0 && p.found) {
            const Point q = at(p.x, p.y);
            c_.turned(Dot, q, 11 * k, 11 * k, 0, paper);
            c_.turned(Dot, q, 7.5 * k, 7.5 * k, 0, ink);
            const double size = 12 * k, long_ = Canvas::textWidth(Body, p.name, size);
            for (const Point& off : {Point{8, 4}, Point{-8 - long_, 4}, Point{-long_ / 2, 17}, Point{-long_ / 2, -9}}) {
                const Row r{q.x + off.x, q.y + off.y - size, long_, size * 1.25};
                if (r.x < x0 + 8 || r.x + r.w > right - 4 || touches(r)) continue;
                taken.push_back(r);
                c_.sprite(Solid, r.x - 2, r.y + 1, r.w + 4, r.h, fade({0.975f, 0.955f, 0.915f, 1}, 0.92));
                c_.text(Body, p.name, r.x, r.y + size, size, ink);
                break;
            }
        }
        for (const auto& s : starts) {
            const Point& p = s.second;
            runs_.push_back({s.first->item, {p}});
            if (s.first->item != chosen) { c_.turned(Dot, p, 12 * k, 12 * k, 0, paper); c_.turned(Dot, p, 8.5 * k, 8.5 * k, 0, rust); continue; }
            c_.turned(Dot, p, 34 * k, 34 * k, 0, fade(paper, 0.85));
            c_.turned(Ring, p, 34 * k, 34 * k, 0, rust);
            c_.turned(Dot, p, 13 * k, 13 * k, 0, rust);
        }

        // How hard, across the top, on a strip of paper over the sky.
        c_.sprite(Solid, 0, 0, right, 60, fade(paper, 0.94));
        drawTabs(42, 28);

        // The runs of that kind down the left.
        const double pitch = 31, first = 104;
        const int room = 8;  // leaves the words below clear of the footer, also under a level's painting
        std::vector<bool> faint;
        for (int item : inside()) faint.push_back(lockOf(item) != WayDown::Open);
        list(words, 66, first, pitch, 25, 225, room, faint);
        const long left = std::count_if(all.begin(), all.end(), [](const WayDown& w) { return w.lock != WayDown::Open; });
        if (left > 0) strip(std::to_string(left) + (left == 1 ? " more run to open" : " more runs to open"), right - 130, 86, 17, 240, 1);
        for (size_t i = 0, seat = rows_.size() - words.size(); i < words.size(); ++i) {
            const Row& r = rows_[seat + i];
            const auto way = std::find_if(all.begin(), all.end(), [&](const WayDown& w) { return w.item == inside()[i]; });
            if (r.w <= 0 || way == all.end()) continue;
            ratingSign(way->rating, {51, r.y + pitch * 0.45}, 12, int(i) == chosen_[Map] ? paper : ratingColor(way->rating));
            if (way->lock != WayDown::Open) { c_.turned(Ring, {21, r.y + pitch * 0.45}, 17, 17, 0.7, wash); continue; }
            const Mark mark = markOf(keyOf(*way));
            if (mark == Finished && !Progress::hasGoals(keyOf(*way))) c_.sprite(Tick, 10, r.y + 3, 23, 23, rust);  // the others have a dot
            else if (mark == Changed) c_.turned(Blot, {21, r.y + pitch * 0.45}, 22, 22, 0.7, rust);  // as beside a new part of the story
        }
        Mark mark = Unfinished;
        std::string chosenKey, earn;
        for (const WayDown& w : all) if (w.item == chosen) { chosenKey = keyOf(w); mark = markOf(chosenKey); if (w.lock != WayDown::Open) earn = "Opens when you " + Progress::words(askOf(chosenKey), progress()) + "."; }
        // And what the chosen one is.
        double y = first + pitch * room + 22;
        c_.line(StrokeThin, {40, y - 18}, {236, y - 18}, 7, fade(wash, 0.7));
        const bool level_ = chosen <= board::levelCount;
        const board::OwnLevel* own = chosen >= ownItem ? board::ownLevels()[size_t(chosen - ownItem)].get() : nullptr;
        std::string teaches, note, far, trails;
        double best = 0, raced = 0;  // and on the race board
        if (own && !own->good()) {
            teaches = "Can't be ridden yet";
            note = own->wrong.front() + (own->wrong.size() > 1 ? " And " + std::to_string(own->wrong.size() - 1) + " more, see the report beside the file." : "");
        } else if (level_ || own) {
            const board::Level& l = own ? own->level : chosen < board::levelCount ? board::levels[chosen] : board::levelOf(board::CourseId::Mountain);
            if (c_.painting(l.key, 36, y - 8, 226, 84, rise(moved_, 0, 0.35))) y += 90;
            teaches = l.teaches;
            note = l.note;
            best = record("time.", timed(l, settings.level));
            raced = record("time.", raceTime(timed(l, settings.level)));
            if (!map_ || map_->id != l.id || (own && mapMade_ != l.remade)) map_ = std::make_unique<board::Course>(l.id);
            mapMade_ = l.remade;
            if (own && !own->by.empty()) teaches += ", by " + own->by;
            far = std::to_string(int(map_->length + 0.5)) + " m";
            if (!map_->ways().empty()) {
                int known = 0;
                for (const board::Way& way : map_->ways()) known += record("way.", std::string(l.key) + "." + way.key) > 0;
                trails = std::to_string(known) + " of " + std::to_string(map_->ways().size()) + " side trails found";
            }
        } else {
            const auto& drop = drops[size_t(chosen - board::levelCount)];
            const auto way = std::find_if(all.begin(), all.end(), [&](const WayDown& w) { return w.item == chosen; });
            const bool told = way != all.end() && way->rating != board::Rating::Open, wide = m.trails[size_t(drop.trail)].groomed;
            teaches = !told ? "Part of The Mountain" : wide ? "Groomed run, The Mountain" : "Line you found, The Mountain";
            note = !told ? "Drop in here and find your own way down." : wide ? "Wide and combed. Ride it to the end, or duck into the trees." : "Follow the tracks between the trees.";
            if (told && !m.trails[size_t(drop.trail)].points.empty()) far = std::to_string(int(m.trails[size_t(drop.trail)].points.size() / 10 * 10)) + " m";
        }
        if (chosenKey == Progress::test && !settings.everything && alone() && record("goal.", "test") <= 0) note = "The test run. Get down with three falls or less and everything up to black opens.";
        if (!earn.empty()) note = earn;
        c_.paragraph(Body, teaches, 42, y + 12, 17, 222, rust);
        y += 12 + 24 * double(Canvas::wrap(Body, teaches, 17, 222).size());
        c_.paragraph(Body, note, 42, y, 16, 222, ink);
        y += 6 + 22 * double(Canvas::wrap(Body, note, 16, 222).size());
        char t[48];
        if (best > 0 && map_ && map_->startLine() > 0) std::snprintf(t, sizeof t, "Best %s", board::RideClock::told(best).c_str());
        else std::snprintf(t, sizeof t, best > 0 ? "Best %.1f s" : mark == Unfinished ? "Not finished yet" : mark == Changed ? "No new time yet" : "No time yet", best);
        if (chosen < board::levelCount || (own && own->good())) far += std::string(", ") + t;
        if (own) trails = !own->good() ? "" : own->verdict.empty() ? "Test riders are out on it now" : own->verdict;
        if (!earn.empty()) far = trails = "";
        else if (mark == Changed) { c_.text(Body, "Changed since you finished it", 42, y, 16, rust); y += 22; }
        if (earn.empty() && Progress::hasGoals(chosenKey)) { drawGoals(50, y + 1, 16, chosenKey, map_ ? map_->length : 0, 1, true); y += 68; }
        if (earn.empty() && map_ && (level_ || own) && isOpen("menu.board") && !(own && !own->good())) {  // what to think of before picking a board
            const std::string asks = asksOf(own ? own->level : chosen < board::levelCount ? board::levels[chosen] : board::levelOf(board::CourseId::Mountain));
            c_.paragraph(Body, asks, 42, y, 16, 222, wash);
            y += 6 + 22 * double(Canvas::wrap(Body, asks, 16, 222).size());
        }
        c_.text(Body, far, 42, y, 16, wash);
        if (raced > 0 && earn.empty()) {
            std::snprintf(t, sizeof t, "%.1f s", raced);
            c_.text(Body, "On the race board " + (map_ && map_->startLine() > 0 ? board::RideClock::told(raced) : std::string(t)), 42, y += 21, 16, wash);
        }
        if (!trails.empty()) c_.text(Body, trails, 42, y + 22, 16, wash);
        if (chosen >= board::levelCount && !own && group_[Map] == tabFor(Map, board::Rating::Open)) drawFound(42, y + (far.empty() ? 0 : 24), 16);

        if (riding) {
            c_.turned(Dot, you, 18, 18, 0, paper);
            c_.turned(Dot, you, 13, 13, 0, alone() ? ink : dyeOf(friends_.color));
            rimmed(Body, "you", you.x + 11, you.y + 5, 15, ink, Align::Left);
        }
        if (!alone() && onMountain()) {
            std::vector<Row> names = {{you.x - 9, you.y - 9, 50, 18}};
            for (const auto& p : friends_.here) {
                if (!p.seen) continue;
                const Point q = person(p.head);
                Row r{q.x + 11, q.y - 9, Canvas::textWidth(Body, p.name, 15) + 16, 18};
                if (r.x + r.w > right - 4) r.x = q.x - 9 - r.w;
                for (size_t i = 0; i < names.size(); ++i) if (const Row& o = names[i]; r.x < o.x + o.w && o.x < r.x + r.w && r.y < o.y + o.h && o.y < r.y + r.h) { r.y = o.y + o.h; i = size_t(-1); }  // friends together stand in a list
                names.push_back(r);
                c_.turned(Dot, q, 18, 18, 0, paper);
                c_.turned(Dot, q, 13, 13, 0, dyeOf(p.color));
                c_.sprite(Solid, r.x - 2, r.y, r.w, r.h, fade(paper, 0.85));
                c_.turned(Dot, {r.x + 5, r.y + 9}, 9, 9, 0, dyeOf(p.color));  // those of friends close together hide each other
                c_.text(Body, p.name, r.x + 12, r.y + 14, 15, ink);
            }
        }
    }

    // Before the title: what the game is best played with, and what the two hands do on it.
    void drawNotice() {
        backdrop(1);
        const double x = c_.width / 2, y = 318, k = 1.75, show = rise(since_, 0.3, 0.9);
        c_.text(ui::Title, "Best with a controller", x, 122, 64, fade(ink, show), Align::Centre);
        static const Point half[] = {{0, -38}, {30, -38}, {56, -46}, {80, -38}, {97, -8}, {110, 34}, {108, 62}, {92, 70}, {73, 54}, {52, 28}, {22, 23}, {0, 23}};
        std::vector<Point> corners(std::begin(half), std::end(half)), outline;
        for (int i = int(std::size(half)) - 2; i > 0; --i) corners.push_back({-half[i].x, half[i].y});
        const int n = int(corners.size());
        for (int i = 0; i <= n * 6; ++i) {  // a smooth line through the corners and round to the first
            const Point &a = corners[size_t((i / 6 + n - 1) % n)], &b = corners[size_t(i / 6 % n)], &c = corners[size_t((i / 6 + 1) % n)], &d = corners[size_t((i / 6 + 2) % n)];
            const double t = i % 6 / 6.0;
            const auto mid = [&](double p, double q, double r, double s) { return 0.5 * (2 * q + (r - p) * t + (2 * p - 5 * q + 4 * r - s) * t * t + (3 * q - p - 3 * r + s) * t * t * t); };
            outline.push_back({x + k * mid(a.x, b.x, c.x, d.x), y + k * mid(a.y, b.y, c.y, d.y)});
        }
        c_.stroke(StrokeThin, outline, 20, fade(ink, show));
        for (const double side : {-1.0, 1.0}) {
            c_.line(StrokeBody, {x + side * k * 44, y - k * 57}, {x + side * k * 80, y - k * 54}, 24, fade(rust, show));
            c_.turned(Ring, {x + side * k * 31, y + k * 3}, 46, 46, side, fade((side > 0) == settings.swapSticks ? rust : ink, show));
            for (int i = 0; i < 4; ++i) c_.turned(Dot, {x + side * k * 65 + 15 * std::sin(i * 1.5708), y - k * 14 - 15 * std::cos(i * 1.5708)}, 10, 10, i, fade(ink, show));
        }
        const double lean = settings.swapSticks ? 1 : -1;  // the side of the stick that leans
        c_.turned(Dot, {x + lean * k * 31, y + k * 3}, 20, 20, 0, fade(rust, show));
        c_.text(Body, "Your balance", x + lean * 230, y + 12, 22, fade(rust, show), lean < 0 ? Align::Right : Align::Left);
        c_.text(Body, "Turning the board", x - lean * 230, y + 12, 22, fade(ink, show), lean < 0 ? Align::Left : Align::Right);
        c_.text(Body, "Your heels and toes", x + 200, y - k * 50, 22, fade(rust, show));
        rich(balanced("It's all small, smooth shifts in weight, and a controller's sticks and triggers are made for that. The keyboard works too, but it's a lot harder.", 23, 800), x, 540, 23, fade(ink, show), Align::Centre);
        rich(layout(pad_ || pads_ ? "Controller connected. Press any button." : "Plug one in and press a button, or hit any key to continue.", 18, c_.width - 80), x, 672, 18, fade(wash, show), Align::Centre);
    }

    static const char* aboutLevel(int level) {
        static const char* all[] = {"You just steer. Leaning and edges happen on their own. Watch out for trees and big drops.", "You steer and lean, side to side and forward and back. Your edges happen on their own, so you won't catch one, but you still have to stay balanced.", "It's all yours: steering, leaning, and both edges."};
        return all[level];
    }
    void drawSkill() {
        const int at = chosen_[Skill];
        const double x = 470, w = c_.width - 530, y = 170;
        static const char* parts[] = {"Steering", "Leaning", "Edges"};
        sheet(x, y, w, 380);
        c_.text(ui::Title, board::Helper::nameOf(at), x + 44, y + 72, 52, ink);
        c_.paragraph(Body, aboutLevel(at), x + 46, y + 118, 22, w - 90, ink);
        for (int i = 0; i < 3; ++i) {
            const double line = y + 238 + 46 * i;
            c_.turned(i <= at ? Blot : Ring, {x + 62, line - 8}, 32, 32, i * 1.3, i <= at ? rust : fade(wash, 0.6));
            c_.text(Body, parts[i], x + 96, line, 23, ink);
            c_.text(Body, i <= at ? "You" : "Automatic", x + w - 44, line, 21, i <= at ? rust : wash, Align::Right);
        }
        c_.paragraph(Body, ask_ == Nobody ? "You can change this any time in Settings." : "Each player picks their own. You can change yours any time from the pause menu.", 100, 620, 19, c_.width - 200, wash);
    }

    // The board that is marked, from above with the first one's outline over it, and what it is good at.
    void drawRack() {
        const std::vector<int> shelf = rack();
        const int picked = shelf[size_t(std::max(0, std::min(int(shelf.size()) - 1, chosen_[Rack])))];
        const board::Deck& b = board::Boards::at(picked);
        const double x = 470, w = c_.width - 530, y = 140, cx = x + w - 120, cy = y + 218, show = rise(moved_, 0, 0.3);
        sheet(x, y, w, 430);
        c_.text(ui::Title, b.name, x + 44, y + 70, 48, ink);
        const double below = c_.paragraph(Body, b.about, x + 46, y + 112, 21, w - 280, ink);
        // What Look/decks.hlsl paints on it, in short: streaks, drops, a stripe, bare ends with a band, or a chequered tail and arrows.
        const auto painted = [&](double along, double wide, double top, double tall) {  // along: m from the middle toward the nose
            const Color bare = fade(paper, show);
            const double out = std::fabs(along);
            const int which = picked;
            if (which == board::Boards::AllMountain) for (const double streak : {-0.72, -0.4, 0.05, 0.3, 0.66}) c_.sprite(Solid, cx + streak * wide - 1.5, top, 3 + 2 * streak, tall, fade(paper, 0.45 * show));
            if (which == board::Boards::Soft) c_.sprite(Solid, cx - wide + 3, top, std::max(0.0, 2 * wide - 6), tall, bare);
            if (which == board::Boards::Stiff) c_.sprite(Solid, cx - std::min(wide, 15.0), top, 2 * std::min(wide, 15.0), tall, bare);
            if (which == board::Boards::Wide && out > 0.44 && std::fabs(out - 0.575) > 0.028) c_.sprite(Solid, cx - wide + 3, top, std::max(0.0, 2 * wide - 6), tall, bare);
            if (which == board::Boards::Race && along < -0.33) {
                const int row = int(std::floor((top - cy) / 13));
                for (int i = -5; i < 5; ++i) {
                    const double from = std::max(-wide + 3, 13.0 * i), to = std::min(wide - 3, 13.0 * (i + 1));
                    if ((i + row) % 2 == 0 && to > from) c_.sprite(Solid, cx + from, top, to - from, tall, bare);
                }
            }
            if (which == board::Boards::Race && along > 0.36)
                for (double off = -wide + 3; off < wide - 3; off += 3) if (std::fmod(500 - (top - cy) + 0.9 * std::fabs(off), 26.0) > 13) c_.sprite(Solid, cx + off, top, 3, tall, bare);
        };
        const auto deck = [&](const board::Deck& d, Color color, bool filled) {
            // Larger than life: a real one differs by a finger's width.
            const board::Deck& first = board::Boards::at(0);
            const double waist = 46 * (1 + 3 * (d.halfWidth / first.halfWidth - 1)), deep = 9 * (1 + 2.5 * (first.sidecut / d.sidecut - 1)), half = 160 * board::Boards::at(0).halfWidth / d.halfWidth * d.base, ahead = half + 3 * 160 / 0.785 * d.setback, behind = half - 3 * 160 / 0.785 * d.setback;
            constexpr double slice = 2;
            for (double at = -ahead; at < behind; at += slice) {
                const bool nose = at + slice / 2 < 0;
                const double out = std::fabs(at + slice / 2) / (nose ? ahead : behind), blunt = nose ? 2 : 2 / d.tail;  // a flat tail is cut off square
                const double tip = out > 0.76 ? std::sqrt(std::max(0.0, 1 - std::pow((out - 0.76) / 0.24, blunt))) : 1;
                const double wide = (waist + deep * std::min(1.0, std::pow(out / 0.76, 2))) * tip;
                if (filled) c_.sprite(Solid, cx - wide, cy + at, 2 * wide, slice, color);
                if (filled) painted((nose ? 0.785 : -0.785) * out, wide, cy + at, slice);
                else for (const double way : {-1.0, 1.0}) c_.sprite(Solid, cx + way * wide - 1.5, cy + at, 3, slice, color);
            }
        };
        deck(b, fade(ink, 0.3 + 0.6 * show), true);
        if (picked != board::Boards::AllMountain) deck(board::Boards::at(0), rust, false);
        if (picked == board::Boards::Soft)
            for (const double end : {-1.0, 1.0})
                for (int i = 0; i < 5; ++i) c_.turned(Blot, {cx + (i % 2 ? 1 : -1) * (6.0 + 4 * i) * 0.9, cy + end * (92 + 12 * i)}, 14 + 4 * i, 14 + 4 * i, i * 1.3 + end, fade(ink, 0.9 * show));
        // Where the feet go.
        const Color feet = picked == board::Boards::Soft ? fade(ink, 0.7) : fade(paper, 0.8);
        for (const double end : {-1.0, 1.0}) c_.line(StrokeBody, {cx - 26, cy + 58 * end}, {cx + 26, cy + 58 * end}, 20, picked == board::Boards::Stiff ? fade(wash, 0.9) : feet);
        // Read off the ride itself, so that they can't promise what it doesn't do. How far an edge slides before it digs in is worth less than it looks: the soft board gets away with about a tenth more.
        board::Tuning is, was;
        board::Boards::fit(is, b);
        const struct { const char* name; double than; } marks[] = {
            {"Quick to turn", was.sidecut / is.sidecut * was.yawTime / is.yawTime * was.edgeTime / is.edgeTime},
            {"Speed", std::pow(is.slides, -0.6)},
            {"Edge hold at speed", is.edgeGrip * (1 + is.calm) / was.edgeGrip},
            {"Forgiving", std::pow(is.catchDigs / was.catchDigs, 0.4) * is.balance / was.balance},
            {"Floats in powder", is.bearing / was.bearing}};
        double line = std::max(below + 24, y + 246);
        for (const auto& m : marks) {
            const int dots = std::max(1, std::min(5, 3 + int(std::lround(std::log(m.than) / 0.17))));
            c_.text(Body, m.name, x + 46, line, 21, ink);
            for (int i = 0; i < 5; ++i) c_.turned(i < dots ? Blot : Ring, {x + 250 + 30 * i, line - 7}, 22, 22, i * 1.3, i < dots ? rust : fade(wash, 0.6));
            line += 36;
        }
        if (!rides(picked)) { strip("Yours when you " + Progress::words(Progress::boards()[size_t(picked)], progress()), x + w / 2, y + 458, 21, w - 60, 1); }
        else if (lesson_ < 0 && !under_.empty() && (under_.back() == Pause || under_.back() == Map)) {  // what it's about to be ridden on
            const int item = under_.back() == Map ? insideAt(Map) : here();
            const board::Level& l = item >= ownItem ? board::ownLevels()[size_t(item - ownItem)]->level : item < board::levelCount ? board::levels[item] : board::levelOf(board::CourseId::Mountain);
            strip(std::string(l.name) + ": " + asksOf(l), x + w / 2, y + 458, 19, w - 40, 1);
        }
        c_.paragraph(Body, "Swap any time from the pause menu, then ride the same bit again to feel the difference. Lessons always use the all-mountain.", 100, 650, 19, c_.width - 200, wash);
    }

    // The board from above, riding up the page, with the feet the way they are chosen.
    void drawStance() {
        const bool goofy = chosen_[Stance] == 1;
        const double x = 470, w = c_.width - 530, cx = x + w / 2, cy = 322, show = rise(moved_, 0, 0.3);
        sheet(x, 140, w, 440);
        c_.text(ui::Title, goofy ? "Goofy" : "Regular", x + 40, 198, w > 500 ? 44 : 34, ink);
        // The board, pointed at both ends, and an arrow for where it goes.
        for (const double end : {-1.0, 1.0}) c_.line(StrokeBody, {cx, cy + 128 * end}, {cx, cy - 5 * end}, 78, fade(wash, 0.5));
        c_.line(StrokeFull, {cx + 104, cy - 20}, {cx + 104, cy - 92}, 9, wash);
        c_.turned(Arrow, {cx + 104, cy - 100}, 26, 26, -1.5707963, wash);
        c_.text(Body, "Downhill", cx + 122, cy - 58, 18, wash);
        // Feet lie across it, toes to the side the rider faces.
        const double face = goofy ? -1 : 1;
        for (const double end : {-1.0, 1.0}) {
            const Color color = end < 0 ? rust : ink;
            const double y = cy + 58 * end, tilt = -8 * end;
            c_.line(StrokeBody, {cx - face * 34, y - tilt * 0.5}, {cx + face * 38 * std::max(0.2, show), y + tilt * 0.5}, 27, color);
            const bool leftFoot = (end < 0) != goofy;
            c_.text(Body, leftFoot ? "Left" : "Right", cx - 66, y + 7 + 26 * end, 20, color, Align::Right);
        }
        const auto side = [&](bool right) {
            const std::string words = right != goofy ? "Toes" : "Heels";
            rich(layout(control() == board::Helper::Expert ? words + " [" + footKey(right) + "]" : words, 21, 200), cx + (right ? 92 : -92), cy + 12, 21, ink, right ? Align::Left : Align::Right);
        };
        side(false); side(true);
        c_.paragraph(Body, "Not sure? Picture sliding on ice. Which foot goes first? Most people ride left foot forward. You can change it later.", x + 42, 496, 19, w - 84, wash);
    }

    // The one idea everything rests on: a lean and an edge hold each other up. Seen from behind.
    void drawHow() {
        const double w = c_.width - 140, each = w / 3, foot = 356;
        sheet(70, 140, w, 422);
        const double t = std::fmod(since_, 4.5), go = rise(t, 0.4, 1.6) * (1 - rise(t, 3.9, 4.4)), lost = rise(t, 1.5, 2.4) * (1 - rise(t, 3.9, 4.4));
        const std::string feet = "[" + footKey(false) + "] [" + footKey(true) + "]";
        struct Panel { std::string keys, does; const char* end; double lean, edge, gone; };
        const std::vector<Panel> ways = control() == board::Helper::Beginner ? std::vector<Panel>{
            {twistKeys(), "Steer", "A little is a smooth turn. Your lean and edges follow along.", 0.45, 0.4, 0},
            {twistKeys(), "Brake", "Hold it all the way to swing the board across the slope and stop.", 0.25, 0.6, 0},
            {"Let go", "Let it run", "The board points downhill and picks up speed. Mind the trees.", 0, 0, 0}}
        : control() == board::Helper::Medium ? std::vector<Panel>{
            {twistKeys(), "Steer", "without leaning, and it throws you.", 0, 0.4, -1.0},
            {leanKeys(), "Lean", "without turning, and you tip over.", 0.45, 0, 0.75},
            {pad_ ? twistKeys() + " + " + leanKeys() : "[E] + [D]", "Both, together", "That's a turn. Lean into it as the board comes around. Your edges follow.", 0.5, 0.4, 0}}
        : std::vector<Panel>{
            {leanKeys(), "Lean", "without an edge, and you wash out.", 0.45, 0, 0.75},
            {feet, "Set an edge", "on its own, and it throws you.", 0, 0.4, -1.0},
            {(pad_ ? leanKeys() : "[D]") + " + [" + footKey(true) + "]", "Both, together", settings.screenLean ? "That's a turn. To stop, twist the board across the slope and lean uphill." : "with matching pressure. That's a turn.", 0.5, 0.4, 0}};
        for (int i = 0; i < 3; ++i) {
            const Panel& way = ways[size_t(i)];
            const double x = 70 + each * (i + 0.5), lean = way.lean * go + way.gone * lost, edge = way.edge * go;
            const Color color = i == 2 ? rust : mix(ink, wash, lost * 0.7);
            if (i) c_.line(StrokeThin, {70 + each * i, 180}, {70 + each * i, 520}, 8, fade(ink, 0.25));
            const Point at{x, foot};
            c_.line(StrokeFull, {x - 62 * std::cos(edge), foot - 62 * std::sin(edge)}, {x + 62 * std::cos(edge), foot + 62 * std::sin(edge)}, 18, ink, 0.02, 0.8);
            c_.line(StrokeBody, polar(at, 8, lean), polar(at, 116, lean), 34, color);
            c_.turned(Dot, polar(at, 140, lean), 34, 34, 0, color);
            rich(layout(way.keys, 22, each - 40), x, 426, 22, ink, Align::Centre);
            c_.text(ui::Title, way.does, x, 468, 32, i == 2 ? rust : ink, Align::Centre);
            c_.paragraph(Body, way.end, x, 496, 18, each - 30, wash, Align::Centre);
        }
        const std::string left = settings.goofy ? "Toes" : "Heels", right = settings.goofy ? "Heels" : "Toes";
        const std::string rest = std::string(trials().on[board::Trials::Pump] ? "Hold to jump, tap to pump " : "Jump ") + key("cross", settings.keys[int(Action::Jump)].c_str()) + "    Get up " + getUpKey();
        const std::string mine = control() == board::Helper::Beginner ? (pad_ ? "Either stick steers    " : "") : control() == board::Helper::Medium ? (!pad_ ? "Lean forward or back [W] [S]    Front or back foot [I] [K]    " : "Lean forward or back " + leanKeys() + "    Press a foot " + twistKeys() + ", up or down    ")
            : left + " [" + footKey(false) + "]    " + right + " [" + footKey(true) + "]    Twist the board " + twistKeys() + (!pad_ ? "    Front or back foot [I] [K]" : ", up or down presses a foot") + "    ";
        rich(layout(mine + rest, 19, w), c_.width / 2, 590, 19, ink, Align::Centre);
        if (trials().on[board::Trials::Holds]) {
            const bool simple = control() == board::Helper::Beginner;
            rich(layout("To ride switch, " + (pad_ ? "hold " + twistKeys() + " to the side until you're sliding sideways, then roll it around to the bottom" : std::string("hold ") + (simple ? "[D]" : "[E]") + " until you're sliding sideways, add " + (simple ? "[S]" : "[K]") + ", then let go of " + (simple ? "[D]" : "[E]")), 19, w), c_.width / 2, 644, 19, ink, Align::Centre);
        }
        if (control() != board::Helper::Beginner && trials().on[board::Trials::Whips])
            rich(layout("To scrub speed in quick turns, " + (pad_ ? "roll " + twistKeys() + " over the top from side to side, and swap edges while the tail's up" : std::string("hold [I] and go back and forth between [Q] and [E], swapping edges while the tail's up")), 19, w), c_.width / 2, 671, 19, ink, Align::Centre);
        rich(layout("Your hands [" + handKey(false) + "] [" + handKey(true) + "]    Drag the low one in a carve, or grab the board in the air", 19, w), c_.width / 2, 617, 19, ink, Align::Centre);
    }

    // The run from the side, and from above with the start on the left.
    Commands decide(const MenuInput& in, const RideView& ride, double dt) {
        Commands out;
        together_ = ride.friends != nullptr;
        if (together_) friends_ = *ride.friends;
        rejoin(std::min(dt, 0.05));
        spot_ = ride.spot;
        if (ride.state) at_ = ride.state->pos;
        update_ = ride.update ? *ride.update : board::Update();
        if (update_.stage == board::Update::Failed) updating_ = false;
        if (updating_ && update_.stage == board::Update::Fetched && screen_ == Title) { updating_ = false; out.update = true; return out; }  // never in the middle of a ride
        practicable_ = alone() && lesson_ < 0 && mission_ < 0 && ride.course && !ride.lifted && board::Practice::possible(*ride.course);
        clock_ += dt; since_ += dt; moved_ += dt; 
        veil_ = std::max(0.0, veil_ - std::min(dt, 0.05));  // the frame that built a hill was a long one
        if (veil_ <= 0) loading_ = 0;
        if (screen_ != Film) { film_ = std::max(0.0, film_ - dt / 1.2); filmSound_ = std::max(0.0, filmSound_ - dt / 2.5); }
        const bool lostPad = pad_ && !in.hasPad;
        if (in.pressed || std::fabs(in.stickX) > 0.25 || std::fabs(in.stickY) > 0.25 || in.trigger > 0.1) pad_ = true;
        if (!in.keys.empty() || !in.hasPad) pad_ = false;
        xbox_ = in.xbox;
        nintendo_ = in.nintendo;
        lost_ = !in.hasPad && (lost_ || lostPad);
        pads_ = in.hasPad;
        MenuInput steady = in;
        if (screen_ == Spot) steady.stickX = steady.stickY = 0;  // there it moves the start, and is no direction pad
        uint32_t did = in.pressed | repeats(steady, dt);
        const bool pulled = in.trigger > 0.5 && !pulled_;
        pulled_ = in.trigger > 0.5;
        // Only a mouse that moves chooses, not one left lying where a menu comes up.
        const bool stirred = mouseAt_.x >= 0 && std::hypot(in.mouseX - mouseAt_.x, in.mouseY - mouseAt_.y) > 0.5;
        mouseAt_ = {in.mouseX, in.mouseY};
        mouse_ = in.mouseX < 0 ? Point{in.mouseX, in.mouseY} : Point{in.mouseX / shrink_, (in.mouseY - 360 * (1 - shrink_)) / shrink_};
        if (screen_ == Film) {
            // Its last moments are empty paper, so the title comes up over them. A film that never starts is passed over.
            stalled_ = in.filmLeft < 0 ? stalled_ + dt : 0;
            const bool skipped = since_ > 0.3 && (in.pressed || !in.keys.empty() || in.click || pulled);
            if (skipped || stalled_ > 4 || (in.filmLeft >= 0 && in.filmLeft < 1.4)) show(Title);
            return out;
        }
        if (screen_ == Title && !greeted_) {
            greeted_ = true;
            if (!told_ || !in.hasPad) show(Notice);
        }
        if (film_ > 0.5) return out;  // a second press meant for the film chooses nothing
        if (screen_ == Notice) {
            // The first time it waits to be read. After that it goes by itself, at once if a gamepad turns up.
            const bool read = since_ > 0.5 && (in.pressed || !in.keys.empty() || in.click || pulled);
            if (read || (told_ && (in.hasPad || since_ > 6))) { told_ = out.settingsChanged = true; show(Title); veil_ = 0.6; }
            return out;
        }
        if (screen_ == Ride) tale_.update(dt);  // the picture goes back to the ride
        else if (screen_ != Telling && screen_ != Pause) tale_.forget();
        if (screen_ == Telling) {
            if (veil_ > 0.2 || !tale_.on()) { if (!tale_.on()) show(Ride); return out; }
            const auto key = [&](uint32_t what) { return (in.pressed & what) || std::any_of(in.keys.begin(), in.keys.end(), [&](const std::string& k) { return (meaning(k) & what) != 0; }); };
            const bool first = tale_.scene()->when == board::Scene::Before;
            if (const board::MissionView* m = mission(ride)) tale_.cue = m->cue;
            if (duet.on) tellTogether(in, since_ > 0.25 && (key(Cross) || (in.click && !friends_.half) || pulled), since_ > 0.25 && key(Circle), dt);
            else tale_.update(dt);
            if (duet.on) {}
            else if (since_ > 0.25 && (key(Circle) || (in.pressed & Options))) tale_.stop();
            else if (since_ > 0.25 && (key(Cross) || in.click || pulled)) tale_.press();
            if (!tale_.on()) { if (first) { ready(); riding_ = 4.5; } else show(Ride); }  // and after the last one comes the card
            return out;
        }
        if (screen_ == Ride) {
            const bool pauses = lostPad || (in.pressed & Options) || has(in, "Escape") || has(in, "P");
            if (opening_.on()) {
                if (veil_ < 0.35) opening_.update(dt);
                if (opening_.away() && since_ > 0.25 && ((in.pressed & (Cross | Circle)) || has(in, "Enter") || has(in, "SpaceBar") || in.click)) opening_.press();
                if (opening_.away()) { riding_ += dt; if (pauses) open(Pause); return out; }
            }
            if (ride.state && !ride.lifted) practice_.note(*ride.state, dt);
            rideUpdate(in, ride, dt, out);
            if (out.practice == Commands::Pick) { practice_.open(*ride.course, *ride.state); return out; }
            if (screen_ == Ride && pauses) open(Pause);
            return out;
        }
        if (screen_ == Spot) {
            if (ride.course) placeSpot(in, did, *ride.course, dt, out);
            return out;
        }
        if (waiting_ >= 0) { takeKey(in, out); return out; }
        if (screen_ == Code) { enterCode(in, did, out); return out; }
        for (const std::string& k : in.keys) did |= meaning(k);
        if (screen_ == Map && ((in.pressed & Square) || has(in, "B")) && isOpen("menu.board") && lockOf(insideAt(Map)) == WayDown::Open) { lookedAt("menu.board", out); openRack(); return out; }
        if (screen_ == Ahead) did = (did & ~uint32_t(Left | Right)) | (did & Left ? uint32_t(Up) : 0u) | (did & Right ? uint32_t(Down) : 0u);  // they stand side by side
        const std::vector<std::string> rows = choices();
        const int n = int(rows.size());
        int& at = chosen_[screen_];
        if (screen_ == Friends || screen_ == Where) {  // people come and go, and the choice stays on the same one
            const auto same = std::find(rows.begin(), rows.end(), row_);
            at = int(row_.empty() ? at : same != rows.end() ? same - rows.begin() : n - 1);  // one that has gone gives way to Back
        }
        at = std::max(0, std::min(n - 1, at));
        const int before = at;
        if (did & Up) at = (at + n - 1) % n;
        if (did & Down) at = (at + 1) % n;
        if (tabbed(screen_)) {
            int tab = did & Left ? group_[screen_] - 1 : did & Right ? group_[screen_] + 1 : group_[screen_];
            if (in.click) for (size_t i = 0; i < tabs_.size(); ++i) if (within(tabs_[i], mouse_)) tab = int(i);
            if (tab != group_[screen_]) { turnTo(tab); return out; }
        }
        if (const int run = screen_ == Map && (stirred || in.click) ? runUnder(mouse_) : -1; run >= 0) {  // pointing at one on the painting
            const bool chosen = run == insideAt(Map);
            if (chosen && in.click) { accept(at, out); return out; }
            if (!chosen && (in.click || tabOf(Map, run) == group_[Map])) { pick(Map, run); moved_ = 0; return out; }
        }
        const int under = rowUnder(mouse_);
        if (under >= 0 && under < n && (stirred || in.click)) at = under;
        if (at != before) moved_ = 0;
        row_ = rows[size_t(at)];
        if (did & (Left | Right)) change(at, did & Right ? 1 : -1, out);
        if ((did & Cross) || (in.click && under >= 0)) { accept(at, out); if (out.practice == Commands::Pick) practice_.open(*ride.course, *ride.state); }
        else if (did & (Circle | Options)) goBack();
        return out;
    }

    static Color ratingColor(board::Rating rating) { return rating == board::Rating::Yours ? rust : rating == board::Rating::Whitebox ? wash : rating == board::Rating::Race || rating == board::Rating::Skills ? ink : rating == board::Rating::Park ? Color{0.86f, 0.45f, 0.08f, 1} : rating == board::Rating::Open ? Color{0.40f, 0.25f, 0.50f, 1} : gradeColor(Grade(int(rating))); }
    void ratingSign(board::Rating rating, Point at, double size, double strength = 1, double turn = 0) { ratingSign(rating, at, size, fade(ratingColor(rating), strength), turn); }
    void ratingSign(board::Rating rating, Point at, double size, const Color& color, double turn = 0) {
        if (rating == board::Rating::Park) c_.turned(Dot, at, size * 1.75, size * 1.05, turn, color);  // resorts mark their parks with an orange oval
        else if (rating == board::Rating::Yours) c_.turned(Ring, at, size * 1.2, size * 1.2, turn, color);
        else if (rating == board::Rating::Whitebox) c_.turned(Solid, at, size * 1.1, size * 1.1, turn, color);
        else if (rating == board::Rating::Open) c_.turned(Tree, at, size, size * 1.5, turn, color);
        else if (rating == board::Rating::Race) for (int i = 0; i < 9; i += 2) c_.sprite(Solid, at.x + (i % 3 - 1.5) * size * 0.42, at.y + (i / 3 - 1.5) * size * 0.42, size * 0.42, size * 0.42, color);  // a chequered flag
        else if (rating == board::Rating::Skills) for (int i = -1; i < 2; ++i) c_.sprite(Solid, at.x + (i * 0.3 - 0.21) * size, at.y + (i * 0.42 - 0.13) * size, size * 0.42, size * 0.26, color);  // steps down
        else gradeSign(Grade(int(rating)), at, rating == board::Rating::DoubleBlack ? size * 0.85 : size, color, turn);
    }

    // The parts of a long list, side by side under the heading.
    void drawTabs(double x = 76, double y = 146) {
        const std::vector<Tab>& tabs = tabsOf(screen_);
        tabs_.clear();
        double all = 0;
        std::vector<bool> filled(tabs.size(), screen_ != Map);  // a part without a run that has a name isn't told of
        int shown_ = 0;
        if (screen_ == Map) for (const WayDown& w : waysDown()) filled[size_t(tabFor(w))] = true;
        for (size_t i = 0; i < tabs.size(); ++i) if (filled[i]) { all += Canvas::textWidth(ui::Title, tabs[i].name, 32) + 38; ++shown_; }
        const double apart = std::min(46.0, (c_.width - 40 - x - all) / double(std::max(1, shown_ - 1)));  // closer together where they are many
        for (size_t i = 0; i < tabs.size(); ++i) {
            if (!filled[i]) { tabs_.push_back({0, 0, 0, 0}); continue; }
            const bool on = int(i) == group_[screen_];
            const double wide = Canvas::textWidth(ui::Title, tabs[i].name, 32);
            ratingSign(tabs[i].rating, {x + 14, y}, 20, on ? 1 : 0.55);
            c_.text(ui::Title, tabs[i].name, x + 38, y + 11, 32, on ? ink : fade(wash, 0.75));
            if (on) c_.line(StrokeThin, {x, y + 25}, {x + 44 + wide, y + 25}, 15, ink);
            tabs_.push_back({x - 12, y - 22, wide + 62, 52});
            x += wide + 38 + apart;
        }
    }

    // A level's painting over everything while it is built.
    void drawLoading(double strength) {
        if (!board::standing(board::CourseId(loading_ - 1))) return;
        const board::Level* l = &levelOf(loading_);
        c_.sprite(Solid, 0, 0, c_.width, 720, fade(paper, strength));
        const bool painted = c_.painting(l->key, 60, 50, c_.width - 120, 470, strength);
        const double y = painted ? 610 : 370;
        c_.text(ui::Title, l->name, c_.width / 2, y, 64, fade(ink, strength), Align::Centre);
        c_.text(Body, l->teaches, c_.width / 2, y + 42, 22, fade(rust, strength), Align::Centre);
    }

    void drawLessons(const std::vector<std::string>& words) {
        const std::vector<int> all = inside(Lessons);
        const int at = insideAt(Lessons);
        const double pitch = std::min(56.0, 440.0 / double(words.size()));
        list(words, 100, 246, pitch, pitch * 0.7, 330);
        for (size_t i = 0; i < all.size(); ++i) if (stars(all[i]) > 0) c_.sprite(Tick, 36, 246 + pitch * double(i) - pitch * 0.56, pitch * 0.68, pitch * 0.68, rust);
        const double x = 470, y = 200, w = c_.width - 530;
        sheet(x, y, w, 300);
        c_.text(ui::Title, board::Lessons::titleOf(at), x + 44, y + 76, 52, ink);
        c_.line(StrokeThin, {x + 44, y + 98}, {x + 44 + 300 * rise(moved_, 0, 0.3), y + 98}, 14, ink);
        c_.paragraph(Body, board::Lessons::teaches(at), x + 46, y + 142, 23, w - 90, ink);
        for (int i = 0; i < 3; ++i) c_.turned(i < stars(at) ? Blot : Ring, {x + 66 + i * 54, y + 244}, 44, 44, i * 1.3, i < stars(at) ? rust : fade(wash, 0.6));
        c_.text(Body, stars(at) == 0 ? "Not passed yet" : stars(at) == 3 ? "Smooth and steady" : "Passed. Smoother riding earns more.", x + 220, y + 251, 19, wash);
        if (settings.level != board::Helper::Expert) c_.paragraph(Body, "Lessons run on Expert controls: you steer, lean, and set your own edges.", x + 46, y + 336, 19, w - 90, wash);
    }

    void drawMissions(const std::vector<std::string>& words, const std::vector<int>& which) {
        const int at = which[size_t(std::max(0, std::min(int(which.size()) - 1, chosen_[screen_])))];
        const board::Mission& m = board::missions()[size_t(at)];
        const double pitch = std::min(58.0, 460.0 / double(words.size()));
        list(words, 100, 196, pitch, pitch * 0.68, 360);
        for (size_t i = 0; i < words.size(); ++i) if (screen_ == Story && missionStars(which[i]) <= 0) c_.turned(Blot, {53, 196 + pitch * double(i) - pitch * 0.2}, 30, 30, 0.7, rust);
        for (size_t i = 0; i < words.size(); ++i) if (screen_ != Story && missionStars(which[i]) > 0) c_.sprite(Tick, 36, 196 + pitch * double(i) - pitch * 0.56, pitch * 0.68, pitch * 0.68, rust);
        const double x = 470, y = 150, w = c_.width - 530;
        if (screen_ == Story && missionStars(at) <= 0) {  // what's ahead is not given away
            sheet(x, y, w, 180);
            c_.text(ui::Title, "New mission", x + 44, y + 76, 52, ink);
            c_.paragraph(Body, "You haven't ridden this one yet. We won't spoil it.", x + 46, y + 124, 23, w - 90, ink);
            return;
        }
        sheet(x, y, w, 400);
        const std::string title = dotted(m);
        c_.text(ui::Title, title, x + 44, y + 76, 52, ink);
        ratingSign(m.rating, {x + 44 + Canvas::textWidth(ui::Title, title, 52) + 36, y + 60}, 21);
        c_.text(Body, std::string(m.kind) + ", " + levelOf(int(m.course) + 1).name, x + 46, y + 108, 20, rust);
        c_.paragraph(Body, m.goal, x + 46, y + 154, 23, w - 90, ink);
        c_.paragraph(Body, std::string(m.who) + ": \"" + m.before + "\"", x + 46, y + 214, 20, w - 90, wash);
        if (m.story) { drawGoals(x + 56, y + 362, 19, goalKey(m), 0, 1); return; }
        for (int i = 0; i < 3; ++i) c_.turned(i < missionStars(at) ? Blot : Ring, {x + 66 + i * 54, y + 356}, 44, 44, i * 1.3, i < missionStars(at) ? rust : fade(wash, 0.6));
    }
    // Who asks, and what for. Low, so that whoever waits at the start is seen over it.
    void drawBrief(const board::Mission& m) {
        const double show = rise(since_, 0.1, 0.5), w = std::min(c_.width - 80, 860.0), x = (c_.width - w) / 2;
        const auto lines = balanced(m.before, 23, w - 110);
        const double h = 206 + 31 * double(lines.size()), y = 720 - h - 20;
        sheet(x, y, w, h, show);
        c_.text(ui::Title, dotted(m), c_.width / 2, y + 62, 54, fade(ink, show), Align::Centre);
        c_.text(Body, m.who, c_.width / 2, y + 96, 19, fade(rust, show), Align::Centre);
        rich(lines, c_.width / 2, y + 138, 23, fade(ink, show), Align::Centre);
        rich(layout(m.goal, 20, w - 60), c_.width / 2, y + h - 58, 20, fade(rust, show), Align::Centre);
        rich(layout(key("cross", "Enter") + " drop in    " + key("circle", "Escape") + " missions", 17, w - 60), c_.width / 2, y + h - 22, 17, fade(wash, show), Align::Centre);
    }

    // Somebody's words, with their face beside them. `small` is for a ride: in the corner, clear of the rider, and it goes by itself.
    void drawSpeech(const board::ScenePlayer& p, bool small, double foot = 690, bool across = false) {
        const board::Scene::Beat& b = *p.saying();
        const board::Speaker* who = board::scenes().speaker(b.who);
        if (!who) return;
        const bool right = p.onRight() && !small;
        const Talk t = across ? seamTalk : talk(small, c_.width);
        const double in = rise(p.here(), 0, 0.22), face = t.face, size = t.size, wide = t.wide;
        const auto lines = across ? seamLines(b.words) : speechLines(b.words, small, c_.width);
        double tall = across ? 118 : small ? 104 : 172;
        if (c_.width < upright) tall = std::max(tall, (small ? 31 : 48) + size * (small ? 1.35 : 1.5) + size * 1.36 * double(lines.size() - 1) + (small ? 18 : 44));  // a narrow box grows with what is said
        const double all = face + 14 + wide, left = across ? (friends_.stacked || friends_.whole ? c_.width / 2 : friends_.half == 1 ? c_.width : 0) - all / 2 : small ? 24 : (c_.width - all) / 2, slide = (1 - in) * (right ? 40 : -40);
        const double fx = (right ? left + wide + 14 : left) + slide, fy = foot - face, bx = right ? left : left + face + 14, by = foot - tall;
        const Color name = who->scarf >= 0 ? dyeOf(who->scarf) : ink;
        sheet(bx, by, wide, tall, in);
        sheet(fx, fy, face, face, in);
        const double nod = p.mouthOpen() ? -1.5 : 0, pad = face * 0.05;
        const bool open = p.mouthOpen();
        const auto hang = [&](const std::string& painting) { return c_.painting(painting, fx + pad, fy + pad + nod, face - 2 * pad, face - 2 * pad, in, Align::Centre, right); };
        if (!hang(who->face(b.mood, open)) && !hang(who->face(b.mood, false)) && !hang(who->face("", open)) && !hang(who->face("", false))) {
            // Nobody has painted them yet.
            c_.turned(Blot, {fx + face / 2, fy + face / 2 + nod}, face * 0.86, face * 0.86, 0.4, fade(name, in));
            const std::string initial = b.who.substr(0, 1);
            c_.text(ui::Title, initial, fx + face / 2, fy + face * 0.64 + nod, face * 0.46, fade(paper, in), Align::Centre);
        }
        const double tx = bx + (small ? 20 : 34), top = by + (small ? 31 : 48);
        c_.text(ui::Title, b.who, tx, top, small ? 25 : 38, fade(name, in));
        // A lesson that only one of the two is having.
        if (across && toOne(p) && !(follows_ ? duet.mine.same : duet.theirs.same)) c_.text(Body, std::string("to Player ") + ((follows_ > 0) == (friends_.half == 1) ? "2" : "1"), tx + Canvas::textWidth(ui::Title, b.who, 25) + 12, top, 17, fade(wash, in));
        // Broken into lines as a whole, so that no word jumps to the next line while it is being written.
        size_t left_ = p.letters();
        double y = top + size * (small ? 1.35 : 1.5);
        for (const std::string& line : lines) {
            const size_t n = std::min(left_, line.size());
            c_.text(Body, line.substr(0, n), tx, y, size, fade(ink, in));
            left_ -= n;
            if (left_ > 0) --left_;  // the space at its end
            y += size * 1.36;
        }
        if (small) { written_.push_back({left, fy, all, face}); return; }
        if (duet.on && !duet.mine.alone) {
            const int done = int(duet.mine.line > p.at()) + int(duet.theirs.line > p.at());
            if (p.written()) rich(layout(bothKeys("cross", "Enter") + (done ? "    " + std::to_string(done) + " of 2" : ""), 17, 260), bx + wide - 30, by + tall - 20 + 2 * std::sin(clock_ * 5), 17, wash, Align::Right);
        } else if (p.written()) rich(layout(key("cross", "Enter") + (p.last() && p.scene()->when == board::Scene::Before ? " drop in" : ""), 17, 200), bx + wide - 30, by + tall - 20 + 2 * std::sin(clock_ * 5), 17, wash, Align::Right);
    }
public:
    // How the words of a scene fall into lines. More than speechRoom() of them don't fit, which tests/test_scenes.cpp checks.
    static std::vector<std::string> speechLines(const std::string& words, bool small, double width = 1280) { const Talk t = talk(small, width); return Canvas::wrap(Body, words, t.size, t.wide - (small ? 38 : 68)); }
    static std::vector<std::string> seamLines(const std::string& words) { return Canvas::wrap(Body, words, seamTalk.size, seamTalk.wide - 38); }
    static int speechRoom(bool small) { return small ? 2 : 3; }
private:
    // The box and the face beside it. Half a screen has less room, so there both are smaller and closer to its edges.
    // A window that stands on end, as a film for a phone has it, has least of all.
    struct Talk { double face, size, wide; };
    static constexpr Talk seamTalk{130, 22, 480};  // across both halves of a screen
    static constexpr double upright = 500;
    static Talk talk(bool small, double width) { if (width < upright) return small ? Talk{88, 17, width - 2 * 24 - 88 - 14} : Talk{92, 18, width - 2 * 20 - 92 - 14}; return small ? Talk{118, 18, 330} : width < 1000 ? Talk{130, 20, width - 2 * 20 - 130 - 14} : Talk{206, 25, std::min(width - 2 * 48 - 206 - 14, 800.0)}; }
    void drawScene() {
        const double in = rise(since_, 0, 0.4), w = c_.width;
        if (tale_.cover() > 0 && !tale_.black()) c_.sprite(Solid, 0, 0, w, 720, fade(paper, tale_.cover()));
        // Two torn edges of paper say that this is not for riding.
        c_.sprite(Solid, 0, -8, w, 44 * in, paper);
        c_.sprite(Strip, -40, 44 * in - 30, w + 80, 36, paper);
        if (tale_.titleStrength() > 0) {
            const double show = tale_.titleStrength(), full = Canvas::textWidth(ui::Title, tale_.title(), 84), size = 84 * std::min(1.0, w * 0.88 / full), wide = full * size / 84;
            c_.text(ui::Title, tale_.title(), w / 2, 190, size, fade(ink, show), Align::Centre);
            c_.line(StrokeFull, {w / 2 - wide * 0.52, 216}, {w / 2 - wide * 0.52 + 1.04 * wide * show, 216}, 18, fade(rust, show), 0, std::max(0.05, show));
        }
        if (tale_.saying() && !waiting()) drawSpeech(tale_, false);
        if (duet.on && !duet.mine.alone) {
            const std::string other = friends_.half == 1 ? "Player 2" : friends_.half == 2 ? "Player 1" : friends_.here.empty() ? "your friend" : friends_.here[0].name;
            if (waiting() && waited_ > 0.7) c_.text(Body, "Waiting for " + other, w / 2, 640, 22, fade(ink, 0.9 * in), Align::Centre);
            else if (joined_) rich(layout("Both hold " + bothKeys("circle", "Escape") + " to skip" + holders(), 15, 420), w - 40, 25, 15, fade(duet.mine.holds || duet.theirs.holds ? rust : wash, 0.9 * in), Align::Right);
        } else rich(layout((duet.on ? "Hold " : "") + key("circle", "Escape") + (duet.on ? " to skip" : " skip"), 15, 200), w - 40, 25, 15, fade(wash, 0.9 * in), Align::Right);
        if (tale_.cover() > 0 && tale_.black()) c_.sprite(Solid, 0, 0, w, 720, fade(dark, tale_.cover()));
    }

    void drawFriends(const std::vector<std::string>& words) {
        list(words, 100, 172, 47, 36, 400);
        const FriendsView& f = friends_;
        const double x = 600, w = c_.width - x - 60;
        const bool in = f.stage == FriendsView::Hosting || f.stage == FriendsView::Joined;
        const bool whole = f.half == 0 || !(f.homely || f.half == 2);  // or nobody but the two on this screen
        const std::string state = !whole ? "Split screen" : !f.ready && !in ? "Can't connect yet" : f.stage == FriendsView::Joining ? "Waiting for an answer" : f.stage == FriendsView::Hosting ? "Your hill is open" : f.stage == FriendsView::Joined ? "Riding together" : "Riding solo";
        const std::string about = f.waking ? "The other half is loading. Go ahead and ride, it'll show up when it's ready." : !whole ? "You two share the same hill and snow. " + std::string(f.half == 2 ? "Player 1 picks the hill." : "You pick the hill.") : !f.ready && !in ? "" : f.stage == FriendsView::Joining ? "Give it a few seconds." : f.stage == FriendsView::Hosting ? (f.code.empty() ? "Only friends you invite can join." : "Friends can join with this code, or you can invite them.") + std::string(" You pick the hill. If you leave, someone else takes over as host.")
            : f.stage == FriendsView::Joined ? "The host picks the hill. You all leave tracks in the same snow." : "Invite friends to ride, or join someone's session. You all share the same hill and snow.";
        sheet(x, 140, w, 420);
        c_.text(ui::Title, state, x + 40, 206, 44, ink);
        double y = c_.paragraph(Body, about, x + 42, 246, 21, w - 84, ink) + 14;
        if (in && whole && !f.code.empty()) { c_.text(Body, "Code", x + 42, y + 22, 21, wash); c_.text(ui::Title, f.code, x + 104, y + 30, 54, rust); y += 62; }
        if (in) { c_.turned(Dot, {x + 50, y - 6}, 15, 15, 0, dyeOf(f.color)); c_.text(Body, std::string("You, in the ") + scarf::of(f.color).name + " scarf", x + 70, y, 23, ink); y += 34; }
        if (in) for (const auto& p : f.here) { c_.turned(Dot, {x + 50, y - 6}, 15, 15, 0, dyeOf(p.color)); c_.text(Body, p.name, x + 70, y, 23, ink); y += 34; }
        if (in && f.here.empty()) c_.text(Body, "Nobody's shown up yet.", x + 42, y, 21, wash);
        if (!f.hint.empty()) c_.paragraph(Body, f.hint, x + 42, 516 - 27 * double(Canvas::wrap(Body, f.hint, 19, w - 84).size() - 1), 19, w - 84, wash);
        if (!f.news.empty() && f.newsStrength > 0) c_.text(Body, f.news, x + 42, 600, 20, fade(rust, f.newsStrength));
    }

    // How an option stands, in words. Those with a bar say how much.
    std::string standing(int option) const {
        static const char* views[] = {"Calm", "Learning", "Nothing"};
        const auto much = [](double v) { return v > 0.01 ? std::to_string(int(std::lround(v * 100))) : std::string("Off"); };
        switch (option) {
        case OnScreen: return views[settings.view];
        case StanceIs: return settings.goofy ? "Goofy" : "Regular";
        case Loudness: return much(settings.volume);
        case Music: return much(settings.music);
        case Triggers: return much(settings.triggers);
        case Rumble: return much(settings.rumble);
        case Moves: return settings.onTwos ? "On twos" : "On ones";
        case Sticks: return settings.swapSticks ? "Left for feet, right to lean" : "Left to lean, right for feet";
        case CameraIs: return board::RideCamera::nameOf(settings.camera);
        case BestRide: return settings.ghost ? "Rides ahead of you" : "Off";
        case RivalsAre: return settings.rivals ? "Three race you" : "Ride alone";
        case LevelIs: return board::Helper::nameOf(settings.level);
        case BoardIs: return board::Boards::at(board()).name;
        case Everything: return settings.everything ? "On" : "Earn it as you ride";
        case ZanyAre: return settings.zany ? "Open now" : "After the story";
        case LeanBy: return leanName();
        case PicturesAre: return settings.pictures.empty() ? "No folder yet" : "In " + folderName(settings.pictures);
        case ClipIs: return settings.clip > 0 ? "Last " + std::to_string(settings.clip) + " seconds" : "Off";
        case Light: return settings.light > 0 ? board::lightLevels[lightLevel()].name : std::string("Auto (") + board::lightLevels[lightLevel()].name + ")";
        default: return "";
        }
    }

    // The parts of the settings, and what the chosen one holds.
    void drawSettings(const std::vector<std::string>& words) {
        list(words, 100, 210, 62, 44, 300);
        const int at = chosen_[Options_];
        const double x = 470, y = 150, w = c_.width - 530;
        if (words[size_t(at)] == "Back") return;
        if (at >= int(std::size(optionGroups))) {
            const double pitch = std::min(42.0, 440.0 / double(board::Trials::Count));  // the sheet ends above the footer
            sheet(x, y, w, 62 + pitch * double(board::Trials::Count));
            for (int i = 0; i < board::Trials::Count; ++i) {
                const double line = y + 32 + pitch * (i + 0.62);
                c_.text(ui::Title, board::Trials::about(i).name, x + 44, line, pitch * 0.72, ink);
                c_.text(Body, settings.trials.on[i] ? "On" : "Off", x + w - 44, line - 1, pitch * 0.52, settings.trials.on[i] ? wash : rust, Align::Right);
            }
            return;
        }
        const std::vector<int> all = optionsIn(at);
        sheet(x, y, w, 70 + 54 * double(all.size()));
        for (size_t i = 0; i < all.size(); ++i) {
            const double line = y + 66 + 54 * double(i);
            c_.text(ui::Title, optionNames[all[i]], x + 44, line, 32, ink);
            c_.text(Body, standing(all[i]), x + w - 44, line - 2, 21, wash, Align::Right);
        }
    }

    void drawOptions(const std::vector<std::string>& words) {
        static const char* about[] = {
            "", "Your front foot. Goofy puts the toes on the left.", "Everything you hear.", "It fades down when you need to hear your edge.", "How hard the PS5 triggers fight back.", "Controller rumble.",
            "On ones, everybody moves smoothly. On twos, they hold each pose for a beat.", "Which stick leans and which stick twists.", "", "A ghost of your best run. Follow it or just ride.", "", "", "Set up your own keys.", "", "", "", "Runs where the mountain does things it shouldn't. They open once you finish the story, or right now if you can't wait. Look under Freeride.", "Dot is new to this, Cal is decent, and Vee is really fast. Changes the next time you start a race.", "", "Every run, board and menu, right now. Turn it off and what you've earned stays open."};
        static const char* seen[] = {"A few tips during lessons. Watch the rider and listen to the snow for the rest.", "Shows your balance, edge, and weighting as you ride, to see how it all works.", "Just you and the hill. Lessons will still give you pointers."};
        const double top = 210, pitch = std::min(62.0, 312.0 / double(std::max<size_t>(1, words.size() - 1)));  // the last row ends above what is said of it
        list(words, 100, top, pitch, 42, 330);
        const std::vector<int> all = inside();
        const double x = 500;
        for (size_t i = 0; i < all.size(); ++i) {
            const double line = top + pitch * double(i) - 5;
            const double* bar = all[i] == Loudness ? &settings.volume : all[i] == Music ? &settings.music : all[i] == Triggers ? &settings.triggers : all[i] == Rumble ? &settings.rumble : nullptr;
            if (!bar) { c_.text(Body, standing(all[i]), x, line, 25, ink); continue; }
            c_.line(StrokeThin, {x, line - 8}, {x + 260, line - 8}, 14, fade(ink, 0.4));
            if (*bar > 0.01) c_.line(StrokeFull, {x, line - 8}, {x + 260 * *bar, line - 8}, 24, ink, 0, 0.75);
            c_.text(Body, standing(all[i]), x + 284, line, 21, wash);
        }
        if (chosen_[Group] >= int(all.size())) return;
        const int at = all[size_t(chosen_[Group])];
        const std::string leaning = std::string(settings.screenLean ? "Lean where the stick points on screen. To stop, pull back." : "Left and right lean across the board, no matter which way it points.");
        const std::string lighting = std::string("Longer, sharper shadows. ") + (canTime ? "Auto adjusts between runs based on how fast your graphics are." : "In a browser, Auto is always Simple.");
        const std::string clip = settings.clip > 0 ? "Something good just happened? Press " + (!pad_ ? shown(settings.keys[int(Action::SaveClip)]) : std::string(nintendo_ ? "-" : xbox_ ? "View" : "Create")) + " and it's saved as a video. Look in Videos, Heelside, Clips."
            : "Nothing gets recorded. Turn it on to save your best moments as videos.";
        const std::string pictures = settings.pictures.empty() ? "Photographers on some runs take your picture. Pick the folder you want to keep them in, or wait until you save your first one."
            : "The folder your photos get saved in. Pick another one whenever you like.";
        c_.paragraph(Body, at == ClipIs ? clip : at == PicturesAre ? pictures : at == LevelIs ? aboutLevel(settings.level) + std::string(settings.level == board::Helper::Expert ? "" : " Lessons still give you all of it.") : at == BoardIs ? board::Boards::at(settings.board).about + std::string(" Lessons always use the all-mountain.") : at == LeanBy ? leaning : at == Light ? lighting : at == OnScreen ? seen[settings.view] : at == CameraIs ? board::RideCamera::aboutOf(settings.camera) + std::string(" Switch this while riding with ") + (pad_ ? "left or right on the d-pad." : "C.") : about[at], 100, 590, 22, c_.width - 200, wash);
    }

    void drawNews(const std::vector<std::string>& words) {
        constexpr double pitch = 26;
        constexpr int room = 13;  // the last row ends above what is said of it
        list(words, 100, 190, pitch, 24, 420, room);
        for (int i = std::max(0, firstRow_); i < std::min(int(board::Trials::Count), firstRow_ + room); ++i)
            c_.text(Body, settings.trials.on[i] ? "On" : "Off, like before", 600, 190 + pitch * (i - firstRow_) - 4, 20, settings.trials.on[i] ? ink : rust);
        const int at = chosen_[News];
        std::string said = at < board::Trials::Count ? settings.trials.on[at] ? board::Trials::about(at).on : board::Trials::about(at).off : "";
        if (settings.swapSticks) said = board::StickLean::swap(said);
        c_.paragraph(Body, said, 100, 572, 22, c_.width - 200, ink);
        c_.paragraph(Body, std::string("Something feel off? Switch one off and lap the same section. Except for the jump one, they reset when you restart the game."), 100, 652, 19, c_.width - 200, wash);
    }

    void drawKeys(const std::vector<std::string>& words) {
        constexpr double pitch = 30.5;
        list(words, 100, 172, pitch, 27, 330);
        for (int i = 0; i < bindable(); ++i) {
            const double y = 172 + pitch * i - 4;
            if (waiting_ == i) c_.text(Body, refused_.empty() ? "Press a key" : refused_, 480, y, 22, rust);
            else {
                const std::string name = shown(settings.keys[i]);
                const double wide = std::max(38.0, Canvas::textWidth(Body, name, 21) + 24);
                c_.sprite(wide > 50 ? KeyWide : KeyCap, 480, y - 24, wide, 34, ink);
                c_.text(Body, name, 480 + wide / 2, y - 1, 19, ink, Align::Centre);
            }
        }
        const std::string left = settings.goofy ? "Your toes" : "Your heels", right = settings.goofy ? "Your heels" : "Your toes";
        c_.text(Body, left, 740, 172 + pitch * 2 - 4, 20, wash);
        c_.text(Body, right, 740, 172 + pitch * 3 - 4, 20, wash);
    }
};

}  // namespace ui
