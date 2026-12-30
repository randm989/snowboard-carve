// Checks every scene in data/scenes: that it can be read, that its words fit their box, that its people exist, and that the
// camera sees who it looks at, clear of trees and out of the snow. Then plays them, and tries mistakes a writer would make.
// Run from the repository root.
//   test_scenes                 all of it
//   test_scenes <key>           that mission's scenes line by line, with how long each takes and what the camera sees
#include "../core/GameUi.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++failed; std::printf("%s  ", ok_ ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static std::string textOf(const std::filesystem::path& p) { std::ifstream f(p, std::ios::binary); std::ostringstream all; all << f.rdbuf(); return all.str(); }

// The mission as it stands before the ride. For the scenes at its end the rider is put beside whoever they came to, or at the end.
struct Set {
    Missions missions;
    std::unique_ptr<Course> course;
    std::unique_ptr<Riders> riders;
    BoardSim me;
    Set(const std::string& key, Scene::When when, int seat = -1) {  // seat: of two players
        for (const Mission& m : board::missions()) if (key == m.key) missions.play(m);
        missions.duo = seat >= 0;
        missions.seat = std::max(0, seat);
        missions.stand(when);
        LessonStart from = missions.start();
        course = std::make_unique<Course>(from.course);
        Ground g = course->sample(from.x, from.y);
        me.reset(g.point, onPlane(from.heading, g.normal), from.speed);
        riders = std::make_unique<Riders>(*course);
        riders->reset(me.s, true);
        missions.begin(*riders, *course, me.s);
        if (when == Scene::After && missions.mission().meet >= 0) {
            const Vec3 at = riders->person(missions.idOf(missions.mission().meet))->sim.s.pos;
            g = course->sample(at.x - 3, at.y + 1);
            me.reset(g.point, onPlane(from.heading, g.normal), 6);
        }
    }
    ui::RideView view() { ui::RideView v; v.state = &me.s; v.course = course.get(); v.mission = &missions.view(); return v; }
};

// What is wrong with the picture at this moment, or nothing.
static std::string seen(const ScenePlayer::View& v, const Scene::Camera& c, const ScenePlayer::Stage& stage, const RideCamera& trees) {
    const ScenePlayer::Figure* who = &stage.figures[0];
    for (const auto& f : stage.figures) if (f.name == c.on) who = &f;
    if (v.eye.z < stage.course->height(v.eye.x, v.eye.y) + 0.3) return "the camera is in the snow";
    if (c.ahead != 0 || c.side != 0) return "";  // looks at a place, not at somebody
    const Vec3 body = who->pos + Vec3{0, 0, 1.1};
    if (stage.course->mountain ? !stage.course->clear(v.eye.x, v.eye.y, 0.6) : trees.blocked(v.eye, v.eye + Vec3{0.01, 0, 0}, *stage.course) > 0.1) return "the camera is in a tree";
    if (trees.blocked(v.eye, body, *stage.course) > 0.5) return "a tree is in front of " + c.on;
    for (double k = 0.1; k < 0.95; k += 0.05) { const Vec3 p = v.eye + (body - v.eye) * k; if (p.z < stage.course->height(p.x, p.y)) return "the ground is in front of " + c.on; }
    return "";
}

static void tell(const Scene& scene, bool aloud) {
    Set set(scene.mission, scene.when);
    const ui::RideView ride = set.view();
    const ScenePlayer::Stage stage = ui::GameUi::stageOf(ride);
    RideCamera watch;
    watch.restart(set.me.s, set.me.s.heading, *set.course);
    ScenePlayer p;
    p.start(scene);
    const std::string name = scene.mission + " " + Scene::nameOf(scene.when);
    if (aloud) std::printf("\n%s\n", name.c_str());
    double time = 0;
    const Scene::Beat* was = nullptr;
    std::string wrong;
    while (p.on() && time < 300) {
        p.update(1.0 / 60);
        time += 1.0 / 60;
        if (!p.on()) break;
        const auto v = p.through({watch.eye, watch.target, watch.overhead, watch.fov, watch.roll}, stage);
        const Scene::Beat* now = p.saying();
        const Scene::Camera* camera = nullptr;
        for (const Scene::Beat& b : scene.beats) { if (&b == now) break; if (b.what == Scene::Beat::Shot || b.what == Scene::Beat::Move) camera = &b.camera; }
        if (now && now != was && aloud) std::printf("  %5.1f s  line %-3d %s%s: %s\n", time, now->line, now->who.c_str(), now->mood.empty() ? "" : (" (" + now->mood + ")").c_str(), now->words.c_str());
        was = now;
        if (now && camera && wrong.empty()) if (const std::string bad = seen(v, *camera, stage, watch); !bad.empty()) wrong = "line " + std::to_string(now->line) + ": " + bad;
        if (p.saying() && p.written() && scene.when != Scene::During && p.since() > 2) p.press();  // somebody who reads
    }
    CHECK(!p.on(), "%s comes to its end, in %.0f s", name.c_str(), time);
    CHECK(wrong.empty(), "%s can be seen %s", name.c_str(), wrong.c_str());
    for (const Scene::Beat& b : scene.beats) if (b.what == Scene::Beat::Say) {
        const bool small = scene.when == Scene::During;
        int lines = 0;
        for (double width : {1280.0, 800.0, 640.0}) lines = std::max(lines, int(ui::GameUi::speechLines(b.words, small, width).size()));  // also on half a screen
        if (small) lines = std::max(lines, int(ui::GameUi::seamLines(b.words).size()));  // and across both halves
        const int room = ui::GameUi::speechRoom(small);
        if (lines > room) CHECK(false, "%s, line %d: %d lines, and there is room for %d. Make two of it", name.c_str(), b.line, lines, room);
    }
}

// Skips a scene at each of its lines and lets the ride begin, hands off, to see how the camera gets back behind the rider.
// With `two` another player stands in the partner's place and sets off as well.
static void hand(const Scene& scene, bool aloud, bool two = false, bool goofy = false) {
    int lines = 0;
    for (const Scene::Beat& b : scene.beats) lines += b.what == Scene::Beat::Say;
    for (int at = 1; at <= lines + 1; ++at) {  // one past the last is reading all of it
        Set set(scene.mission, scene.when, two ? 0 : -1), other(scene.mission, scene.when, two ? 1 : -1);
        ui::FriendsView friends;
        if (two) friends.here.push_back({1, "Player 2"});
        const auto placed = [&] { ui::RideView v = set.view(); if (two) { friends.here[0].seen = true; friends.here[0].head = other.me.s.pos + Vec3{0, 0, ui::GameUi::headUp}; v.friends = &friends; } return v; };
        Snow snow;
        snow.reset(set.me.s.pos);
        RideCamera watch;
        watch.restart(set.me.s, set.me.s.heading, *set.course);
        ScenePlayer p;
        p.goofy = watch.goofy = goofy;
        p.start(scene);
        const auto look = [&] { return p.through({watch.eye, watch.target, watch.overhead, watch.fov, watch.roll}, ui::GameUi::stageOf(placed())); };
        ScenePlayer::View v = look();
        const Scene::Beat* was = nullptr;
        for (int said = 0, i = 0; p.on() && i < 60 * 300; ++i) {
            p.update(1.0 / 60);
            if (!p.on()) break;
            v = look();
            if (p.saying() != was) { was = p.saying(); said += was != nullptr; }
            if (said == at && p.here() > 0.5) p.stop();
            else if (p.saying() && p.written() && p.since() > 1) p.press();
        }
        const std::string name = scene.mission + (goofy ? ", goofy," : "") + (at > lines ? " read to its end" : " skipped at line " + std::to_string(at));
        CHECK(p.reins() < 0.01, "%s: the rider sets off alone", name.c_str());
        double close = 99, jump = 0, time = 0, tree = 0, owed = 0;
        for (; p.settling() && time < 5; time += 1.0 / 60) {
            for (owed += 2 * p.pace(); owed >= 1; owed -= 1) {
                const Ground g = set.course->sample(set.me.s.pos.x, set.me.s.pos.y);
                set.missions.prepare(set.me.tune, set.me.s);
                set.me.step({}, g, *set.course, set.missions.slow() / 120);
                set.riders->step(set.me.s, set.me.tune, g, snow, 1.0 / 120);
                set.missions.update(set.me.s, *set.riders, *set.course, 1.0 / 120);
                if (two) other.me.step({}, other.course->sample(other.me.s.pos.x, other.me.s.pos.y), *other.course, 1.0 / 120);
            }
            watch.update(set.me.s, set.me.s.pos, set.me.s.pos + Vec3{0, 0, 0.9}, *set.course, 1.0 / 60);
            p.update(1.0 / 60);
            const ScenePlayer::View next = look();
            jump = std::max(jump, length(next.eye - v.eye));
            v = next;
            for (const auto& f : ui::GameUi::stageOf(placed()).figures) close = std::min(close, length(v.eye - f.pos - Vec3{0, 0, 1}));
            if (two) close = std::min(close, length(v.eye - other.me.s.pos - Vec3{0, 0, 1}));
            if (!set.course->mountain) tree = std::max(tree, watch.blocked(v.eye, v.eye + Vec3{0.01, 0, 0}, *set.course));
        }
        if (aloud) std::printf(two ? "  %s, two players: %.1f s, nobody nearer than %.1f m, at most %.2f m a frame, handed over at %.1f m/s\n" : "  %s: %.1f s, nobody nearer than %.1f m, at most %.2f m a frame, handed over at %.1f m/s\n", name.c_str(), time, close, jump, length(set.me.s.vel));
        const double held = p.reins();
        p.update(1);
        CHECK(held < 0.5 && p.reins() == 1 && set.me.s.fall == Fall::None && length(set.me.s.vel) > 1, "%s: and is handed over moving, at %.1f m/s", name.c_str(), length(set.me.s.vel));
        CHECK(close > 1.2 && tree < 0.5, "%s: the camera comes round clear of everybody (%.1f m)", name.c_str(), close);
        CHECK(length(v.eye - watch.eye) < 0.3, "%s: and ends where the ride has it", name.c_str());
    }
}

// The same scene with a regular and with a goofy player, who has to show as much of their face. And nobody sees them turn round:
// they change only where the picture goes elsewhere at once. `skip`: the line it is skipped at, or 0.
static void stands(const Scene& scene, int skip = 0) {
    std::vector<double> shows[2];  // how far they look at the camera in each picture of them, -1 to 1
    int turns = 0, seenTurns = 0, own = 0;
    for (const bool goofy : {false, true}) {
        Set set(scene.mission, scene.when);
        set.missions.school.goofy = goofy;
        Snow snow;
        snow.reset(set.me.s.pos);
        ScenePlayer p;
        p.goofy = goofy;
        p.start(scene);
        rider::Animator me;
        Vec3 eye;
        bool was = goofy;
        CourseId hill = set.missions.start().course;
        int cut = 0, said = 0;
        const Scene::Beat* now = nullptr;
        for (int i = 0; i < 60 * 200 && (p.on() || p.settling()); ++i) {
            set.missions.act = p.on() ? p.act() : "";
            p.cue = set.missions.view().cue;
            if (!p.on() || scene.live) for (int k = 0; k < 2; ++k) {
                const Ground g = set.course->sample(set.me.s.pos.x, set.me.s.pos.y);
                set.missions.prepare(set.me.tune, set.me.s);
                set.me.step(set.missions.plays() ? set.missions.play(set.me.s, *set.course, 1.0 / 120) : Input{}, g, *set.course, set.missions.slow() / 120);
                set.riders->step(set.me.s, set.me.tune, g, snow, 1.0 / 120);
                set.missions.update(set.me.s, *set.riders, *set.course, 1.0 / 120);
            }
            p.update(1.0 / 60);
            if (p.saying() != now) { now = p.saying(); said += now != nullptr; }
            if (skip && said == skip && p.on()) p.stop();
            else if (p.saying() && p.written()) p.press();
            me.goofy = goofy;
            set.missions.hold(p.on() ? &p : nullptr, *set.riders, me, set.me.s, false);
            const Vec3 before = eye;
            const ScenePlayer::View v = p.through({set.me.s.pos + Vec3{-5, 0, 3}, set.me.s.pos + Vec3{0, 0, 1}}, ui::GameUi::stageOf(set.view()));
            eye = v.eye;
            const CourseId on = set.missions.start().course;  // `act moved` changes everything in the picture at once
            if (i > 0 && me.goofy != was) { ++turns; seenTurns += length(eye - before) < 0.5 && on == hill; }
            hill = on;
            was = me.goofy;
            if (!p.on()) { own += me.goofy != goofy && scene.when == Scene::Before; continue; }
            if (p.cuts() == cut) continue;
            cut = p.cuts();
            const Vec3 chest = cross(set.me.s.up, set.me.s.heading) * (me.goofy ? -1 : 1), way = eye - set.me.s.pos;
            const bool there = length(v.target - set.me.s.pos) < 2.5 && me.panel.on && set.me.s.fall == Fall::None && !set.missions.afoot();
            shows[goofy].push_back(there ? dot(chest, way) / std::hypot(way.x, way.y) : 9);
        }
        set.me.s.vel = set.me.s.heading * 3;
        me.goofy = goofy;
        set.missions.hold(nullptr, *set.riders, me, set.me.s, false);
        own += me.goofy != goofy;
    }
    const std::string name = scene.mission + (scene.when == Scene::Before ? " before" : " after") + (skip ? " skipped" : "");
    int pictures = 0;
    double worst = 9;
    for (size_t i = 0; i < std::min(shows[0].size(), shows[1].size()); ++i) if (shows[0][i] < 2 && shows[1][i] < 2) { ++pictures; worst = std::min(worst, shows[1][i] - shows[0][i]); }
    CHECK(worst > -0.3, "%s: a goofy player shows their face as a regular one does, in %d pictures (%.2f)", name.c_str(), pictures, pictures ? worst : 0.0);
    CHECK(seenTurns == 0 && own == 0, "%s: and is never seen turning round (%d changes), goofy again in the ride", name.c_str(), turns);
}

static std::string mistake(const std::string& text) { SceneBook b; b.readCast("Rook moods=grin\nIsa"); return b.read("loser-buys", text); }

int main(int argc, char** argv) {
    const std::string mountain = textOf("BoardSim/data/mountain.bin");  // the mountain goes on reading from this
    theMountain().load(reinterpret_cast<const uint8_t*>(mountain.data()), mountain.size());
    CHECK(!theMountain().trails.empty(), "the mountain is there");
    const std::filesystem::path folder = "BoardSim/data/scenes";
    std::string wrong = scenes().readCast(textOf(folder / "cast.txt"));
    CHECK(wrong.empty(), "cast.txt can be read %s", wrong.c_str());
    for (const auto& f : std::filesystem::directory_iterator(folder)) if (f.path().extension() == ".scene") {
        wrong = scenes().read(f.path().stem().string(), textOf(f.path()));
        CHECK(wrong.empty(), "%s can be read %s", f.path().filename().string().c_str(), wrong.c_str());
    }
    for (const Scene& s : scenes().all) if (argc < 2 || s.mission == argv[1]) { tell(s, argc > 1); if (s.when == Scene::Before) { hand(s, true); hand(s, true, true); hand(s, false, false, true); stands(s, 2); } if (s.when == Scene::Before || s.when == Scene::After) stands(s); if (s.when == Scene::After) stands(s, 2); }
    if (argc > 1) return failed != 0;

    CHECK(mistake("scene before\nRook (grin): Hi.").empty(), "a short scene is fine");
    for (const auto& [text, says] : std::map<std::string, std::string>{
             {"Rook: Hi.", "line 1: start with"}, {"scene before\nRok: Hi.", "line 2: Rok is not"}, {"scene before\nRook (sad): Hi.", "no face for sad"},
             {"scene before\nRook: Hi \xe2\x80\x94 you.", "plain ones only"}, {"scene before\nshot on=Joey\nRook: Hi.", "nobody here"}, {"scene before\nshot arround=3\nRook: Hi.", "no arround"},
             {"scene during\nRook: Hi.", "needs one of them"}, {"scene during after=3\nshot\nRook: Hi.", "has the camera"}, {"scene before\ntitle Hi", "takes any time"},
             {"scene before\nperson Isa ahead=5 side=0\nRook: Hi.", "in the mission already"}, {"scene before\nperson Ana ahead=5 side=0\nRook: Hi.", "run into them"}, {"scene before\nwait soon\nRook: Hi.", "is no number"}, {"scene before\nRook Hi.", "neither somebody"},
             {"scene before\npose Rook is=flying\nRook: Hi.", "no pose flying"}, {"scene before\npose Rok is=hips\nRook: Hi.", "nobody here"}, {"scene before\npeople still\nRook: Hi.", "held or move"}, {"scene during after=3\npose Rook is=hips\nRook: Hi.", "during a ride"}}) {
        const std::string got = mistake(text);
        CHECK(got.find(says) != std::string::npos, "a mistake is explained: %s", got.c_str());
    }

    // Through the menus, as the game does it.
    SceneBook kept = scenes();
    scenes() = {};
    scenes().readCast("Rook\nIsa\nAna");
    CHECK(scenes().read("loser-buys", "scene before\nperson Ana ahead=6 side=5\nshot on=Ana\nRook: One.\nIsa: Two, two.\nscene during after=1\nIsa: Go.\nscene lost\nshot on=Ana\nRook: Three.").empty(), "the tried scene can be read");
    Set set("loser-buys", Scene::Before);
    ui::GameUi menu;
    const auto step = [&](int frames, uint32_t pressed = 0) { for (int i = 0; i < frames; ++i) { ui::MenuInput in; in.hasPad = true; in.pressed = i ? 0 : pressed; menu.update(in, set.view(), 1.0 / 60); menu.draw(set.view(), 16.0 / 9); } };
    int number = 0;
    for (int i = 0; i < Missions::count(); ++i) if (std::strcmp(board::missions()[size_t(i)].key, "loser-buys") == 0) number = i;
    menu.startMission(number);
    step(20);
    CHECK(menu.telling() && menu.paused(), "a mission with a scene begins with it");
    CHECK(set.missions.view().people.size() == 4 && ui::GameUi::stageOf(set.view()).figures.size() == 5, "who the scene brings is there");
    step(60);
    CHECK(menu.scene() == "Rook: One.", "it says the first line (%s)", menu.scene().c_str());
    step(1, ui::Cross); step(3); step(1, ui::Cross);
    CHECK(menu.scene() == "Isa: Two, two.", "one press shows all of a line (%s)", menu.scene().c_str());
    step(1, ui::Cross);
    CHECK(!menu.telling() && !menu.paused(), "after the last line the ride begins");
    const ScenePlayer::View game{{0, 0, 5}, {5, 0, 4}, {0, 0, 1}, 60, 0};
    ScenePlayer brief;
    brief.start(*scenes().find("loser-buys", Scene::Lost));
    brief.update(1.0 / 60); brief.through(game, ui::GameUi::stageOf(set.view()));
    CHECK(!brief.settling(), "a scene that is on has its own camera");
    brief.stop();
    CHECK(brief.settling(), "names wait while the picture goes back to the ride");
    brief.update(1);
    CHECK(!brief.settling(), "and only as long as that takes");
    const auto leave = [&](const Vec3& to) {  // where the picture is just after a skip, with the game's camera there
        const auto stage = ui::GameUi::stageOf(set.view());
        const ScenePlayer::View there{to, to + Vec3{1, 0, 0}, {0, 0, 1}, 60, 0};
        brief.start(*scenes().find("loser-buys", Scene::Lost));
        brief.update(1.0 / 60);
        const Vec3 eye = brief.through(there, stage).eye;
        brief.stop();
        brief.update(1.0 / 60);
        return std::make_pair(length(brief.through(there, stage).eye - eye), length(brief.through(there, stage).eye - to));
    };
    const auto stage = ui::GameUi::stageOf(set.view());
    const auto ana = std::find_if(stage.figures.begin(), stage.figures.end(), [](const auto& f) { return f.name == "Ana"; });
    brief.start(*scenes().find("loser-buys", Scene::Lost));
    brief.update(1.0 / 60);
    const Vec3 eye = brief.through(game, stage).eye, chest = ana->pos + Vec3{0, 0, 1};
    CHECK(leave(eye + (eye - chest) * 0.5).first < 0.1, "with a clear way back the picture glides");
    CHECK(leave(chest + (chest - eye) * 0.5).second < 1e-9, "with somebody in the way it cuts");
    step(90);
    CHECK(length(menu.through(game, set.view()).eye - game.eye) < 1e-6, "and the picture is the ride's own again");
    Snow snow;
    snow.reset(set.me.s.pos);
    const auto pass = [&](double seconds) { for (int i = 0; i < int(seconds * 60); ++i) { for (int k = 0; k < 2; ++k) set.missions.update(set.me.s, *set.riders, *set.course, 1.0 / 120); step(1); } };
    pass(1.6);
    CHECK(menu.scene().rfind("Isa: G", 0) == 0 && !menu.paused(), "words on the way don't stop the ride (%s)", menu.scene().c_str());
    pass(4);
    CHECK(menu.scene().empty(), "and go by themselves");
    set.me.s.pos.x -= 1;
    for (int i = 0; i < 120 * 240 && set.missions.running(); ++i) { set.riders->step(set.me.s, set.me.tune, set.course->sample(0, 0), snow, 1.0 / 120); set.missions.update(set.me.s, *set.riders, *set.course, 1.0 / 120); }
    CHECK(set.missions.view().failed, "somebody who stands still loses");
    step(100);
    CHECK(menu.telling(), "the last scene comes before the card");
    step(1, ui::Circle);
    CHECK(!menu.telling() && !menu.paused(), "one press skips it");
    step(200);
    CHECK(!menu.telling(), "and it does not come again");

    // With recordings: the words keep up with the voice, the letters are quiet, and the next line waits for its end.
    {
        CHECK(scenes().find("loser-buys", Scene::During)->beats.at(0).clip() == "say_isa_7af17534", "a recording is found by the name make_voices.py gives it (%s)", scenes().find("loser-buys", Scene::During)->beats.at(0).clip().c_str());
        CHECK(scenes().read("loser-buys", "scene during after=2\nRook (x): No.").size() > 0, "a mood nobody has is still a mistake");
        Scene two;
        two.when = Scene::During;
        Scene::Beat first, second;
        first.who = "Rook"; first.words = "Well, look at that. A long line, said slowly.";
        second.who = "Isa"; second.words = "Yes.";
        two.beats = {first, second};
        scenes().readSpoken(first.clip() + " 6.00 " + std::string(36, '1') + std::string(36, '0') + "\nnonsense\n");
        CHECK(scenes().recorded.size() == 1, "what can't be read of the recordings is left out");
        ScenePlayer p;
        p.start(two);
        const int serial = p.spoken();
        CHECK(p.clip() == first.clip() && p.aloud(), "the first line is heard");
        double written = 0, next = 0, blips = 0, open = 0, shut = 0;
        for (int i = 1; i < 1200 && p.on(); ++i) {
            p.update(1.0 / 60);
            const double t = i / 60.0;
            if (p.saying() && p.saying()->who == "Rook") { blips += p.blip() > 0; (t < 2.9 ? open : shut) += p.mouthOpen() && (t < 2.9 || t > 3.1); if (p.written() && written == 0) written = t; }
            else if (next == 0) { next = t; CHECK(p.clip().empty() && p.spoken() != serial && !p.aloud(), "a line without a recording stops the last one"); }
        }
        CHECK(written > 4.9 && written < 6.1, "the words are written as they are said, by %.1f s of 6", written);
        CHECK(next > 6.1 && next < 6.6, "the next line comes when it has been said, at %.1f s", next);
        CHECK(blips == 0 && open > 100 && shut == 0, "the mouth follows the voice");
        p.start(two);
        const int before = p.spoken();
        p.stop();
        CHECK(p.clip().empty() && p.spoken() != before, "a scene that is left falls silent");
        two.mission = "loser-buys";
        const std::string silent = "voices off\nscene during after=2\nRook: No.";
        CHECK(scenes().read("loser-buys", silent).empty() && !scenes().aloud("loser-buys"), "voices off is read");
        p.start(two);
        CHECK(p.on() && p.clip().empty() && !p.aloud(), "and then nobody is heard, whatever is recorded");
        p.stop();
        CHECK(scenes().read("loser-buys", "scene lost\nvoices off").size() > 0 && scenes().aloud("loser-buys"), "it goes above the first scene, and without it they are heard again");
    }
    scenes() = kept;

    std::printf(failed ? "%d failed\n" : "All good\n", failed);
    return failed != 0;
}
