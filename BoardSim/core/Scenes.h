// Scenes: people talking, in text boxes with their faces beside them, while a camera shows the hill. A scene is written as
// plain text in data/scenes and needs no code; how is in data/scenes/README.md. Standard C++17, no engine dependency.
//
// This reads the text and says what is on the screen at each moment. core/GameUi.h starts the scenes and draws them, and
// core/Missions.h brings the people who only stand there. The host reads the files into scenes(), once, before the first ride.
#pragma once
#include "Poses.h"
#include "Scarves.h"
#include "missions/List.h"
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <vector>

namespace board {

// Somebody who can speak: a line of cast.txt.
struct Speaker {
    std::string name;
    int scarf = -1;                  // from Scarves.h
    double pitch = 1;                // of the small sound their letters make
    std::vector<std::string> moods;  // faces there are besides the plain one
    // The painting of a face, as in ui::paintings(). `open` is the same one with the mouth open.
    std::string face(const std::string& mood, bool open) const {
        std::string all = "face-";
        for (const char c : name) all += std::isalnum(static_cast<unsigned char>(c)) ? char(std::tolower(static_cast<unsigned char>(c))) : '-';
        return all + (mood.empty() ? "" : "-" + mood) + (open ? "-open" : "");
    }
};

struct Scene {
    enum When { Before, During, After, Lost, Amid };  // Amid: halfway, where a mission stops the ride for it
    static const char* nameOf(When w) { static const char* const all[] = {"before", "during", "after", "lost", "amid"}; return all[w]; }

    // Where it is seen from, all of it relative to somebody.
    struct Camera {
        std::string on = "rider";
        double around = 0, up = 12, away = 5;  // degrees from behind them, degrees above, m
        double ahead = 0, side = 0;            // m from them to what is looked at instead, along their way and to the right
        double aim = 1.2;                      // m above the snow there
        double x = 0, y = 0.2;                 // where in the picture that is, -1 to 1, right and up. The words are along the bottom
        double fov = 40, roll = 0;             // from top to bottom, and degrees
    };
    struct Beat {
        enum What { Say, Wait, Shot, Move, Title, Fade, Act, Pose, People } what = Say;
        int line = 0;
        std::string who, mood, words;
        double seconds = 0;
        double to = 0;  // for Fade: how much paper lies over the picture
        // The name of the recording of these words, made by Sound/make_voices.py. Other words or another mood have another one.
        std::string clip() const {
            uint32_t h = 2166136261u;
            for (const char c : who + "|" + mood + "|" + words) h = (h ^ uint8_t(c)) * 16777619u;
            char hex[9];
            std::snprintf(hex, sizeof hex, "%08x", unsigned(h));
            std::string name = "say_";
            for (const char c : who) name += char(std::tolower(static_cast<unsigned char>(c)));
            return name + "_" + hex;
        }
        // For Pose: `who` jumps into the one called `words`, or back to what they would pick themselves if that is empty.
        std::string look;       // and looks at this one: somebody, "spot", or "self", their own right hand
        double turn = 0;        // deg to their left that all of them is turned, without a board
        bool held = true;       // for People: they hold poses from here on, or move as they do on the hill
        bool black = false;  // or black, which stays when the scene is over
        int cue = 0;    // for Wait: until the mission has got this far, `seconds` at the most (MissionView::cue)
        Camera camera;
    };
    // Stands or sits by the start, only to be seen.
    struct Person { std::string name; double ahead = 4, side = 2; bool sits = false; int line = 0; };

    std::string mission;
    When when = Before;
    int line = 0;
    double after = -1, at = -1;  // During: s since the start, or m from it
    int odd = -1;                // the moment is a while after this one of Mission::odd
    int waiting = 0, fell = 0;   // or, on an outing, the time they wait for the player that this is, or the fall
    bool live = false;           // Before, Amid or After: the hill goes on moving meanwhile, and the mission has the ride
    // It ends in the dark, and what follows starts there.
    bool dark() const { bool is = false; for (const Beat& b : beats) if (b.what == Beat::Fade) is = b.black && b.to > 0.5; return is; }
    std::string lesson;          // or, in a class, once that move comes up (School.h)
    std::vector<Beat> beats;
    std::vector<Person> people;
};

class SceneBook {
public:
    std::vector<Speaker> cast;
    std::vector<Scene> all;

    // A line that somebody has recorded: how long it is, and for each twelfth of a second whether the mouth is open.
    struct Recording { double seconds = 0; std::string mouth; };
    std::map<std::string, Recording> recorded;  // by Beat::clip(). A line that isn't here is only written, with a small sound for its letters

    std::vector<std::string> written;           // missions whose scenes are only written, whatever is recorded: `voices off` in their file

    void clear() { cast.clear(); all.clear(); recorded.clear(); written.clear(); }
    bool aloud(const std::string& mission) const { return std::find(written.begin(), written.end(), mission) == written.end(); }
    // data/private/spoken.txt, which Sound/make_voices.py writes: a name, its seconds and its mouth on each line. The host takes out what it can't play.
    void readSpoken(const std::string& text) {
        for (size_t from = 0; from < text.size();) {
            const size_t to = std::min(text.find('\n', from), text.size());
            char name[96] = "", mouth[512] = "";
            double seconds = 0;
            if (std::sscanf(text.substr(from, to - from).c_str(), "%95s %lf %511s", name, &seconds, mouth) == 3 && seconds > 0) recorded[name] = {seconds, mouth};
            from = to + 1;
        }
    }
    const Speaker* speaker(const std::string& name) const { for (const Speaker& s : cast) if (s.name == name) return &s; return nullptr; }
    const Scene* find(const std::string& mission, Scene::When when) const { for (const Scene& s : all) if (s.when == when && s.mission == mission) return &s; return nullptr; }

    // Both return what is wrong, by line, or nothing. What was right before that line is kept. The cast has to come first.
    std::string readCast(const std::string& text) {
        return eachLine(text, [&](const std::string& row) -> std::string {
            Words w(row);
            if (!w.wrong.empty()) return w.wrong;
            Speaker s;
            s.name = w.first;
            std::string scarfName, moods;
            w.text("scarf", scarfName); w.text("moods", moods); w.value("pitch", s.pitch);
            for (int i = 0; i < scarf::dyes; ++i) if (scarfName == scarf::of(i).name) s.scarf = i;
            if (!scarfName.empty() && s.scarf < 0) return "no such scarf: " + scarfName;
            for (size_t from = 0; from < moods.size();) { const size_t to = std::min(moods.find(',', from), moods.size()); s.moods.push_back(moods.substr(from, to - from)); from = to + 1; }
            if (s.pitch < 0.5 || s.pitch > 2) return "pitch is 0.5 to 2";
            if (speaker(s.name)) return s.name + " is there twice";
            if (const std::string wrong = w.left(); !wrong.empty()) return wrong;
            cast.push_back(s);
            return "";
        });
    }
    // The scenes of one mission, whose key is the name of the file.
    std::string read(const std::string& mission, const std::string& text) {
        const Mission* m = nullptr;
        for (const Mission& one : missions()) if (mission == one.key) m = &one;
        if (!m) return "no mission has the key " + mission;
        bool begun = false;
        written.erase(std::remove(written.begin(), written.end(), mission), written.end());
        std::string wrong = eachLine(text, [&](const std::string& row) -> std::string {
            Words w(row);
            if (w.first == "scene") {
                if (!w.wrong.empty()) return w.wrong;
                Scene s;
                s.mission = mission; s.line = line_;
                int is = -1;
                for (int i = 0; i <= Scene::Amid; ++i) if (w.second == Scene::nameOf(Scene::When(i))) is = i;
                if (is < 0) return "scene is followed by before, during, amid, after or lost";
                s.when = Scene::When(is);
                w.value("after", s.after); w.value("at", s.at); w.text("lesson", s.lesson);
                double waiting = 0, fell = 0;
                std::string live, odd;
                w.text("odd", odd);
                for (size_t i = 0; i < m->odd.size(); ++i) if (odd == m->odd[i]) s.odd = int(i);
                if (!odd.empty() && s.odd < 0) return "nothing called " + odd + " happens in this mission";
                w.value("waiting", waiting); w.value("fell", fell); w.text("live", live);
                s.waiting = int(waiting); s.fell = int(fell);
                if (s.waiting < 0 || s.fell < 0) return "waiting and fell count from 1";
                if (!live.empty() && (live != "yes" || s.when == Scene::During || s.when == Scene::Lost || (m->acts.empty() && m->cues.empty()))) return "live=yes is for scene before, amid or after, of a mission with acts or cues";
                s.live = !live.empty();
                const int moments = (s.after >= 0) + (s.at >= 0) + !s.lesson.empty() + (s.waiting > 0) + (s.fell > 0) + (s.odd >= 0);
                if (moments != (s.when == Scene::During ? 1 : 0)) return "only scene during takes a moment, after= seconds or at= metres from the start, or lesson= in a class, waiting= or fell= on an outing, or odd= after what happens there, and it needs one of them";
                if ((s.waiting > 0 || s.fell > 0) && !m->outing) return "waiting and fell are for an outing";
                if (!s.lesson.empty() && !m->school && m->teaches.empty() && !(m->lift > 0 && s.lesson == "chair")) return "nothing is taught in this mission";
                if (s.when != Scene::During && find(mission, s.when)) return "there is already a scene " + w.second;
                all.push_back(s);
                begun = true;
                return w.left();
            }
            if (row == "voices off") {
                if (begun) return "voices off goes above the first scene";
                written.push_back(mission);
                return "";
            }
            if (!begun) return "start with: scene before";
            return beat(w, row, *m, all.back());
        });
        if (wrong.empty() && !begun) wrong = "there is no scene in it";
        for (const Scene& s : all) if (wrong.empty() && s.mission == mission && std::none_of(s.beats.begin(), s.beats.end(), [](const Scene::Beat& b) { return b.what == Scene::Beat::Say || b.what == Scene::Beat::Wait; })) wrong = "line " + std::to_string(s.line) + ": nothing in this scene takes any time";
        if (!wrong.empty()) all.erase(std::remove_if(all.begin(), all.end(), [&](const Scene& s) { return s.mission == mission; }), all.end());  // half a scene is worse than none
        return wrong;
    }

private:
    int line_ = 0;

    // A word or two, then name=value. "Quotes" hold words together.
    struct Words {
        std::string first, second, wrong;
        std::map<std::string, std::string> with;
        explicit Words(const std::string& row) {
            std::vector<std::string> parts;
            std::string part;
            bool quoted = false, any = false;
            for (const char c : row + " ") {
                if (c == '"') { quoted = !quoted; any = true; }
                else if (c == ' ' && !quoted) { if (any || !part.empty()) parts.push_back(part); part.clear(); any = false; }
                else part += c;
            }
            if (quoted) wrong = "a quote is left open";
            for (const std::string& p : parts) {
                const size_t is = p.find('=');
                if (is != std::string::npos && is > 0) with[p.substr(0, is)] = p.substr(is + 1);
                else if (first.empty()) first = p;
                else if (second.empty()) second = p;
                else if (wrong.empty()) wrong = "'" + p + "' should be name=value";
            }
        }
        void text(const char* name, std::string& to) { const auto f = with.find(name); if (f != with.end()) { to = f->second; with.erase(f); } }
        void value(const char* name, double& to) {
            const auto f = with.find(name);
            if (f == with.end()) return;
            to = number(f->second);
            with.erase(f);
        }
        double number(const std::string& v) {
            char* end = nullptr;
            const double got = std::strtod(v.c_str(), &end);
            if (v.empty() || *end || !std::isfinite(got)) { wrong = "'" + v + "' is no number"; return 0; }
            return got;
        }
        std::string left() const { return !wrong.empty() ? wrong : with.empty() ? "" : first + " has no " + with.begin()->first; }
    };

    template <class F> std::string eachLine(const std::string& text, F use) {
        line_ = 0;
        for (size_t start = 0; start < text.size();) {  // no streams: the browser page has none
            const size_t end = std::min(text.find('\n', start), text.size());
            std::string row = text.substr(start, end - start);
            start = end + 1;
            ++line_;
            for (char& c : row) if (c == '\r' || c == '\t') c = ' ';
            const size_t from = row.find_first_not_of(' ');
            if (from == std::string::npos || row[from] == '#') continue;
            row = row.substr(from, row.find_last_not_of(' ') + 1 - from);
            std::string wrong;
            for (const char c : row) if (c < 32 || c > 126) wrong = "the game's letters are plain ones only: no curly quotes, long dashes or accents";
            if (wrong.empty()) wrong = use(row);
            if (!wrong.empty()) return "line " + std::to_string(line_) + ": " + wrong;
        }
        return "";
    }

    std::string beat(Words& w, const std::string& row, const Mission& m, Scene& scene) {
        using Beat = Scene::Beat;
        Beat b;
        b.line = line_;
        const bool held = scene.when != Scene::During;
        if (w.first == "person") {
            if (scene.when != Scene::Before) return "people can only be brought in scene before. They stay for the whole mission";
            Scene::Person p;
            p.name = w.second; p.line = line_;
            std::string does = "stands";
            w.value("ahead", p.ahead); w.value("side", p.side); w.text("does", does);
            if (p.name.empty()) return "person needs a name";
            if (does != "stands" && does != "sits") return "does is stands or sits";
            p.sits = does == "sits";
            for (const Cast& c : m.cast) if (p.name == c.name) return p.name + " is in the mission already";
            for (const Scene::Person& o : scene.people) if (o.name == p.name) return p.name + " is there twice";
            if (p.ahead > -1 && std::fabs(p.side) < 1.5) return "the rider would run into them. Put them 1.5 m or more to one side";
            scene.people.push_back(p);
            return w.left();
        }
        if (w.first == "shot" || w.first == "move") {
            if (!held) return "the player has the camera during a ride";
            b.what = w.first == "shot" ? Beat::Shot : Beat::Move;
            for (const Beat& before : scene.beats) if (before.what == Beat::Shot || before.what == Beat::Move) b.camera = before.camera;
            if (b.what == Beat::Shot) b.camera = {};
            else if (std::none_of(scene.beats.begin(), scene.beats.end(), [](const Beat& o) { return o.what == Beat::Shot; })) return "move needs a shot before it";
            Scene::Camera& c = b.camera;
            b.seconds = 3;
            if (b.what == Beat::Move) w.value("over", b.seconds);
            w.text("on", c.on);
            w.value("around", c.around); w.value("up", c.up); w.value("away", c.away); w.value("ahead", c.ahead); w.value("side", c.side);
            w.value("aim", c.aim); w.value("x", c.x); w.value("y", c.y); w.value("fov", c.fov); w.value("roll", c.roll);
            bool known = c.on == "rider" || ((c.on == "spot" || c.on == "holder") && scene.live);
            for (const Cast& o : m.cast) known |= c.on == o.name;
            for (const Scene& s : all) if (s.mission == scene.mission) for (const Scene::Person& p : s.people) known |= c.on == p.name;
            if (!known) return "nobody here is called " + c.on;
            if (c.fov < 5 || c.fov > 110 || c.away < 0.5 || std::fabs(c.up) > 85 || b.seconds <= 0) return "fov is 5 to 110, away at least 0.5, up -85 to 85, over above 0";
            if (!w.second.empty()) return "'" + w.second + "' should be name=value";
        } else if (w.first == "wait") {
            b.what = Beat::Wait;
            for (size_t i = 0; i < m.cues.size(); ++i) if (w.second == m.cues[i]) b.cue = int(i) + 1;
            if (b.cue && !scene.live) return "wait " + w.second + " is for a live scene";
            b.seconds = b.cue ? 12 : w.number(w.second);
            if (w.wrong.empty() && (b.seconds <= 0 || b.seconds > 20)) return "wait up to 20 s";
        } else if (w.first == "fade") {
            if (!held) return "nothing may cover the ride";
            b.what = Beat::Fade;
            b.seconds = 1;
            w.value("over", b.seconds);
            if (w.second != "out" && w.second != "in" && w.second != "black") return "fade is followed by out, in or black";
            b.black = w.second == "black";
            b.to = w.second != "in";
            if (b.seconds <= 0) return "over is above 0";
        } else if (w.first == "act") {
            if (!scene.live) return "act is for a live scene";
            b.what = Beat::Act;
            b.words = w.second;
            if (std::none_of(m.acts.begin(), m.acts.end(), [&](const char* one) { return b.words == one; })) return "this mission can't do that: " + b.words;
        } else if (w.first == "people") {
            if (!held) return "nobody holds a pose during a ride";
            b.what = Beat::People;
            if (w.second != "held" && w.second != "move") return "people is followed by held or move";
            b.held = w.second == "held";
        } else if (w.first == "pose") {
            if (!held) return "nobody holds a pose during a ride";
            b.what = Beat::Pose;
            b.who = w.second;
            w.text("is", b.words); w.text("look", b.look); w.value("turn", b.turn);
            const auto known = [&](const std::string& name) {
                bool is = name == "rider";
                for (const Cast& o : m.cast) is |= name == o.name;
                for (const Scene& s : all) if (s.mission == scene.mission) for (const Scene::Person& p : s.people) is |= name == p.name;
                return is;
            };
            if (!known(b.who)) return "nobody here is called " + b.who;
            if (!b.look.empty() && b.look != "self" && !(b.look == "spot" && scene.live) && !known(b.look)) return "nobody here is called " + b.look;
            if (!b.words.empty() && !rider::poseCalled(b.words)) return "there is no pose " + b.words + ". They are in core/Poses.h";
        } else if (w.first == "title") {
            if (!held) return "a title would cover the ride";
            b.what = Beat::Title;
            b.words = row.substr(std::min(row.size(), size_t(6)));
            b.seconds = 3.5;
            if (b.words.empty()) return "title needs words";
            scene.beats.push_back(b);
            return "";
        } else {
            // Name (mood): words
            const size_t colon = row.find(':'), open = row.find('(');
            if (colon == std::string::npos) return "neither somebody speaking, as in \"Name: words\", nor one of scene, person, shot, move, wait, act, pose, people, fade and title";
            const bool moody = open < colon;
            b.who = row.substr(0, moody ? open : colon);
            while (!b.who.empty() && b.who.back() == ' ') b.who.pop_back();
            if (moody) {
                const size_t close = row.find(')', open);
                if (close == std::string::npos || close > colon) return "a bracket is left open";
                b.mood = row.substr(open + 1, close - open - 1);
            }
            const Speaker* s = speaker(b.who);
            if (!s) return b.who + " is not in cast.txt";
            if (!b.mood.empty() && std::find(s->moods.begin(), s->moods.end(), b.mood) == s->moods.end()) return b.who + " has no face for " + b.mood;
            const size_t from = row.find_first_not_of(' ', colon + 1);
            if (from == std::string::npos) return b.who + " says nothing";
            b.words = row.substr(from);
            scene.beats.push_back(b);
            return "";
        }
        if (const std::string wrong = w.left(); !wrong.empty()) return wrong;
        scene.beats.push_back(b);
        return "";
    }
};
// What the host has read.
inline SceneBook& scenes() { static SceneBook book; return book; }

// Runs one scene. Words and waits take their time; everything else happens along with what follows it.
class ScenePlayer {
public:
    struct View { Vec3 eye, target, overhead{0, 0, 1}; double fov = 50, roll = 0; };
    // Who is on the hill: the rider first.
    struct Figure { std::string name; Vec3 pos, vel, faces; double tall = 1; };  // `faces`: the way their chest looks, if shots go by that. `tall`: against a grown-up
    struct Stage { const Course* course = nullptr; std::vector<Figure> figures; };

    double letterRate = 44;  // letters a second
    double gaps = 0.13;      // s at a comma, and three times that at the end of a sentence

    // Shots are set up for somebody who rides regular, so a goofy player stands regular in them (Missions::hold). The last shot
    // before a ride, or of a scene that stopped them on the move, has them in their own stance already, and the camera on their other side: nobody turns round while it swings in behind.
    bool goofy = false;
    // `speed`: how fast they are, as somebody who stands there at the end just stays.
    bool leaves(double speed) const { return leaves_ && (scene_->when == Scene::Before || speed > 0.8); }
    int cuts() const { return cuts_; }  // how often the picture has gone elsewhere at once

    void start(const Scene& scene) {
        stop();
        leaves_ = false;
        cuts_ = 0;
        scene_ = &scene;
        act_.clear();
        poses_.clear();
        turns_ = 0;
        answered_.clear();
        posed_ = true;
        held_ = scene.when != Scene::During;
        leaving_ = 0;
        go();
    }
    void stop() { if (scene_ && (seen_ || scene_->when == Scene::Before)) { rides_ = scene_->when == Scene::Before; leaving_ = span_ = rides_ ? handFor : leaveFor; back_ = false; turns_round_ = goofy && rides_ && !leaves_ && seen_; if (goofy && scene_->when == Scene::After && !scene_->live && !leaves_) seen_ = false;  gone_ = 0; } scene_ = nullptr; at_ = 0; clock_ = titleFor_ = letters_ = rest_ = 0; shot_ = false; cover_ = coverTo_ = 0; black_ = false; title_.clear(); who_.clear(); side_.clear(); blip_ = 0; hush(); }
    // The picture is the game's at once: the ride it was going back to is gone.
    void forget() { leaving_ = 0; rides_ = false; seen_ = false; }
    bool on() const { return scene_ != nullptr; }
    // The last thing that a live scene has asked the mission to do.
    const std::string& act() const { return act_; }
    // How somebody holds themselves now. `change` counts on whenever they jump into the next pose: when they say something, when somebody
    // else begins to speak, for who listens, and when the scene asks for it.
    struct Held { std::string pose, look, mood; double turn = 0; bool speaks = false; int times = 0, change = 0; };
    bool posed() const { return on() && held_ && posed_; }
    const std::string& speaker() const { return who_; }
    const std::string& answered() const { return answered_; }  // who spoke before them
    Held poseOf(const std::string& name) const {
        const auto found = poses_.find(name);
        Held h = found != poses_.end() ? found->second : Held{};
        h.speaks = name == who_ && saying();
        h.change = h.change * 1000 + turns_;
        return h;
    }
    int cue = 0;             // how far the mission is with what a live scene shows
    const Scene* scene() const { return scene_; }
    int at() const { return int(at_); }  // which of its beats is on

    // The player wants to go on: first the rest of the words, then what comes next.
    void press() {
        if (!on()) return;
        const Scene::Beat& b = now();
        if (b.what == Scene::Beat::Say && !written()) { letters_ = double(b.words.size()); return; }
        if (b.what == Scene::Beat::Wait && scene_->live) return;  // the hill can't be hurried
        next();
    }

    void update(double dt) {
        leaving_ = std::max(0.0, leaving_ - dt);
        gone_ += dt;
        blip_ = 0;
        if (!on()) return;
        clock_ += dt; ever_ += dt; titleAge_ += dt; moveAge_ += dt;
        cover_ += std::max(-dt / coverOver_, std::min(dt / coverOver_, coverTo_ - cover_));
        const Scene::Beat& b = now();
        if (b.what == Scene::Beat::Wait) { if (clock_ >= b.seconds || (b.cue && cue >= b.cue)) next(); return; }
        if (!written()) {
            rest_ -= dt;
            if (rest_ > 0) return;
            const size_t before = size_t(letters_);
            letters_ = std::min(double(b.words.size()), letters_ + rate_ * dt);
            for (size_t i = before; i < size_t(letters_); ++i) {
                const char c = b.words[i];
                if (!voice_ && std::isalnum(static_cast<unsigned char>(c)) && ++sounded_ % 3 == 1) blip_ = pitch_ * (0.94 + 0.02 * (std::tolower(static_cast<unsigned char>(c)) % 7));
                const bool ends = i + 1 < b.words.size() && b.words[i + 1] == ' ';
                if (ends && (c == ',' || c == '.' || c == '!' || c == '?')) { rest_ = gap_ * (c == ',' ? 1 : 3); letters_ = double(i + 1); break; }
            }
            if (written()) done_ = clock_;
        } else if (!held_ && (voice_ ? clock_ > voice_->seconds + (last() ? 1.2 : 0.25) : clock_ - done_ > 1.1 + 0.028 * double(b.words.size()))) next();
    }

    // ---------- what is on the screen ----------
    const Scene::Beat* saying() const { return on() && now().what == Scene::Beat::Say ? &now() : nullptr; }
    size_t letters() const { return size_t(letters_); }
    bool written() const { return !on() || size_t(letters_) >= now().words.size(); }
    bool last() const { return on() && nextOf(at_ + 1) >= scene_->beats.size(); }
    bool mouthOpen() const { if (voice_) { const size_t i = size_t(clock_ * 12); return i < voice_->mouth.size() && voice_->mouth[i] == '1'; } return saying() && !written() && rest_ <= 0 && std::fmod(clock_, 0.24) < 0.13; }
    double since() const { return clock_; }              // s that this line has been up
    double here() const { return ever_ - cameAt_; }      // s that this person has been the one who speaks
    bool onRight() const { return saying() && side_.count(now().who) && side_.at(now().who); }
    const std::string& title() const { return title_; }
    double titleStrength() const { return title_.empty() ? 0 : ease(titleAge_ / 0.5) * (1 - ease((titleAge_ - titleFor_ + 0.6) / 0.6)); }
    double cover() const { return cover_; }
    bool black() const { return black_; }                // and whether that is black, not paper
    double blip() const { return blip_; }                // the pitch of a letter's sound to play in this frame, or 0

    // The recording to be heard now, or nothing. When `spoken` changes, whatever plays has to stop and this one starts.
    const std::string& clip() const { return clip_; }
    int spoken() const { return spoken_; }
    bool aloud() const { return voice_ && clock_ < voice_->seconds; }

    // The picture is still on its way back to the game's own camera, so nothing placed by that one lines up yet.
    bool settling() const { return !on() && seen_ && leaving_ > 0; }
    // How much of the player's hands the rider gets, 0 to 1. After a scene that leads into the ride the rider sets off alone
    // while the camera comes round behind, and is handed over moving. Bit by bit, or a key still held would throw them at once.
    double reins() const { return on() || !rides_ ? 1 : ease((gone_ - 1.6) / 1.1); }
    // How fast the hill's time goes meanwhile, 0 to 1. Missions start at speed, and from a still picture that would be a jolt.
    double pace() const { return on() || !rides_ || leaving_ <= 0 ? 1 : 0.05 + 0.95 * ease(1 - leaving_ / span_); }
    // What the hill is seen through: `game` is the game's own camera, which has the picture until the first shot and again
    // after the scene: round the rider if the ride begins, else gliding back if it is near.
    View through(const View& game, const Stage& stage) {
        if (!on() || !held_ || !shot_ || stage.figures.empty() || !stage.course) {
            if (on()) return game;
            if (rides_ && leaving_ > 0 && seen_ && !stage.figures.empty() && stage.course) return swing(game, stage);
            if (leaving_ <= 0 || !seen_ || length(was_.eye - game.eye) > 25) { seen_ = false; return game; }
            // Straight back, unless that leads through somebody. Then it cuts, and that is settled at the start.
            if (!back_) for (const Figure& f : stage.figures) if (passes(was_.eye, game.eye, f.pos + Vec3{0, 0, 1}) < 1.5) { seen_ = false; return game; }
            back_ = true;
            return between(was_, game, ease(1 - leaving_ / span_));
        }
        const double k = moving_ > 0 ? ease(moveAge_ / moving_) : 1;
        const bool other = goofy && leaves(length(stage.figures[0].vel));
        const auto seen = [&](Scene::Camera c) {
            if (other && c.on == "rider") c.around = -(90 + c.around / 2);  // nearer to straight on, or whoever is beside them fills the picture
            return look(c, stage);
        };
        was_ = k >= 1 ? seen(to_) : between(seen(from_), seen(to_), k);
        const double low = stage.course->height(was_.eye.x, was_.eye.y) + 0.35;
        if (stage.course->paths.empty() && was_.eye.z < low) was_.eye.z = low;
        seen_ = true;
        back_ = false;
        return was_;
    }

private:
    static constexpr double leaveFor = 0.9, handFor = 2.0;
    const Scene* scene_ = nullptr;
    bool held_ = true, shot_ = false, seen_ = false, back_ = false, rides_ = false;
    bool leaves_ = false, turns_round_ = false;  // it is the last shot before they ride (on), and it was skipped before that one
    int cuts_ = 0;
    double span_ = leaveFor, gone_ = 0;  // how long the way back takes, and s since it began
    struct Round { double turn = 0, wide = 0, high = 0; };  // from the rider: the direction, how far off, how high
    Round start_;
    Vec3 aimed_;             // what was looked at, from the rider
    double turned_ = 0, over_ = 0;  // how far round it goes, and how much it rises on the way
    size_t at_ = 0;
    double clock_ = 0, ever_ = 0, letters_ = 0, rest_ = 0, done_ = 0, cameAt_ = 0, blip_ = 0, pitch_ = 1, leaving_ = 0;
    int sounded_ = 0, spoken_ = 0;
    std::string clip_;
    const SceneBook::Recording* voice_ = nullptr;
    double rate_ = 44, gap_ = 0.13;  // letterRate and gaps, or what keeps the words with the voice
    bool black_ = false;
    std::string title_, who_, answered_, act_;
    double titleAge_ = 0, titleFor_ = 0, cover_ = 0, coverTo_ = 0, coverOver_ = 1;
    std::map<std::string, Held> poses_;
    int turns_ = 0;          // how often somebody else began to speak, or the picture went elsewhere
    bool posed_ = true;
    std::map<std::string, bool> side_;  // which side each has: the first on the left, the second on the right
    Scene::Camera from_, to_;
    double moving_ = 0, moveAge_ = 0;
    View was_;

    static double ease(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
    static bool takesTime(const Scene::Beat& b) { return b.what == Scene::Beat::Say || b.what == Scene::Beat::Wait; }
    const Scene::Beat& now() const { return scene_->beats[at_]; }
    size_t nextOf(size_t i) const { while (i < scene_->beats.size() && !takesTime(scene_->beats[i])) ++i; return i; }
    void next() { ++at_; go(); }
    void hush() { if (!clip_.empty()) ++spoken_; clip_.clear(); voice_ = nullptr; }
    void talk(const Scene::Beat& b) {
        rate_ = letterRate; gap_ = gaps;
        const auto found = scenes().recorded.find(b.clip());
        if (found == scenes().recorded.end() || !scenes().aloud(scene_->mission)) return;
        voice_ = &found->second;
        clip_ = found->first;
        ++spoken_;
        double stops = 0;
        for (size_t i = 0; i + 1 < b.words.size(); ++i) if (b.words[i + 1] == ' ') stops += b.words[i] == ',' ? 1 : b.words[i] == '.' || b.words[i] == '!' || b.words[i] == '?' ? 3 : 0;
        const double time = 0.92 * voice_->seconds;
        if (stops > 0) gap_ = std::min(gaps, 0.35 * time / stops);
        rate_ = double(b.words.size()) / std::max(0.2, time - gap_ * stops);
    }
    // Does what takes no time, up to the next that does.
    void go() {
        for (; at_ < scene_->beats.size() && !takesTime(now()); ++at_) {
            const Scene::Beat& b = now();
            if (b.what == Scene::Beat::Title) { title_ = b.words; titleAge_ = 0; titleFor_ = b.seconds; }
            else if (b.what == Scene::Beat::Act) act_ = b.words;
            else if (b.what == Scene::Beat::People) posed_ = b.held;
            else if (b.what == Scene::Beat::Pose) { Held& h = poses_[b.who]; h.pose = b.words; h.look = b.look; h.turn = b.turn; ++h.change; }
            else if (b.what == Scene::Beat::Fade) { coverTo_ = b.to; coverOver_ = b.seconds; if (b.to > 0.5) black_ = b.black; if (at_ == 0 && b.to < 0.5) cover_ = 1; }
            else { from_ = to_; to_ = b.camera; moving_ = b.what == Scene::Beat::Move ? b.seconds : 0; moveAge_ = 0; shot_ = true;
                if (b.what == Scene::Beat::Shot) {
                    ++cuts_;
                    leaves_ = (scene_->when == Scene::Before || (scene_->when == Scene::After && !scene_->live)) && std::none_of(scene_->beats.begin() + long(at_) + 1, scene_->beats.end(), [](const Scene::Beat& later) { return later.what == Scene::Beat::Shot; });
                }
            }
        }
        if (at_ >= scene_->beats.size()) { stop(); return; }
        clock_ = letters_ = rest_ = done_ = 0;
        sounded_ = 0;
        hush();
        if (now().what != Scene::Beat::Say) return;
        const std::string& name = now().who;
        if (name != who_) {
            if (!side_.count(name)) { const auto other = side_.find(who_); side_[name] = other != side_.end() && !other->second; }
            else if (const auto other = side_.find(who_); other != side_.end()) side_[name] = !other->second;  // whoever answers faces who they answer
            answered_ = who_;
            who_ = name;
            cameAt_ = ever_;
            ++turns_;
        }
        Held& h = poses_[name];
        h.mood = now().mood;
        if (h.pose.empty()) { ++h.times; ++h.change; }
        const Speaker* s = scenes().speaker(name);
        pitch_ = s ? s->pitch : 1;
        talk(now());
    }
    static Round round(const Vec3& d) { return {std::atan2(d.y, d.x), std::hypot(d.x, d.y), d.z}; }
    static double wrapped(double a) { return std::remainder(a, 6.283185307179586); }
    Vec3 around(const Round& end, double turned, double over, double k) const {
        const double a = start_.turn + turned * k, r = start_.wide + (end.wide - start_.wide) * k;
        return {std::cos(a) * r, std::sin(a) * r, start_.high + (end.high - start_.high) * k + over * 4 * k * (1 - k)};
    }
    // Round the rider and in behind, whichever way is clear of everybody, over their heads if need be.
    View swing(const View& game, const Stage& stage) {
        const Vec3 rider = stage.figures[0].pos + Vec3{0, 0, 1};
        const Round end = round(game.eye - rider);
        if (!back_) {
            back_ = true;
            const auto plan = [&](const View& from) {
                start_ = round(from.eye - rider); aimed_ = from.target - rider;
                const double way = wrapped(end.turn - start_.turn);
                for (const double room : {3.0, 2.4, 1.6}) for (const double over : {0.0, 1.0, 2.0, 3.0}) for (const double turned : {way, way - std::copysign(6.283185307179586, way)}) {
                    bool clear = std::fabs(turned) < 4.7;
                    for (double k = 0; k <= 1 && clear; k += 0.04) {
                        const Vec3 eye = rider + around(end, turned, over, k);
                        for (const Figure& f : stage.figures) {
                            const Vec3 head = f.pos + Vec3{0, 0, 1};
                            // A shot may stand a little nearer to somebody than that already. Then it is enough that the way leads off from them.
                            const double least = f.name == "rider" ? 1.6 : room > 1.6 ? room : std::max(1.2, std::min(room, length(from.eye - head) - 0.01));
                            clear &= length(eye - head) > least;
                        }
                        if (stage.course->mountain) clear &= stage.course->clear(eye.x, eye.y, 0.6);
                    }
                    if (clear) { turned_ = turned; over_ = over; return true; }
                }
                return false;
            };
            // From too far off, with no clear way, or when they stand the other way round from now on, it cuts to the rider's face and comes round from there.
            Scene::Camera face;
            face.around = goofy ? -165 : 150; face.up = 8;
            if (turns_round_ || length(was_.eye - rider) > 25 || !plan(was_)) {
                was_ = look(face, stage);
                if (!plan(was_)) { seen_ = false; return game; }
            }
        }
        const double k = ease(1 - leaving_ / span_);
        View v = between(was_, game, k);
        // The end moves with the ride, so the turn is measured to where it is now.
        v.eye = rider + around(end, turned_ + wrapped(end.turn - start_.turn - turned_), over_, k);
        if (stage.course->paths.empty()) v.eye.z = std::max(v.eye.z, stage.course->height(v.eye.x, v.eye.y) + 0.5 * std::min(1.0, 8 * (1 - k)));
        v.target = rider + aimed_ * ((1 - k) * (1 - k)) + (game.target - rider) * (k * k);
        return v;
    }
    // How near the straight way from one place to another comes to a third.
    static double passes(const Vec3& from, const Vec3& to, const Vec3& by) {
        const Vec3 way = to - from;
        const double k = std::max(0.0, std::min(1.0, dot(by - from, way) / std::max(1e-9, dot(way, way))));
        return length(from + way * k - by);
    }
    static View between(const View& a, const View& b, double k) {
        const auto mid = [k](const Vec3& p, const Vec3& q) { return p + (q - p) * k; };
        return {mid(a.eye, b.eye), mid(a.target, b.target), mid(a.overhead, b.overhead), a.fov + (b.fov - a.fov) * k, a.roll + (b.roll - a.roll) * k};
    }
    // Nobody stands in the picture between the camera and what it looks at. `wide`: half the picture, at 1 m.
    static bool free(const Vec3& eye, const Vec3& aim, double wide, const Stage& stage) {
        const Vec3 way{aim.x - eye.x, aim.y - eye.y, 0}, ahead = way * (1 / std::max(1e-6, length(way)));
        for (const Figure& f : stage.figures) {
            if (std::hypot(f.pos.x - aim.x, f.pos.y - aim.y) < 1) continue;  // it is them
            const double x = f.pos.x - eye.x, y = f.pos.y - eye.y, on = x * ahead.x + y * ahead.y, off = std::fabs(x * ahead.y - y * ahead.x);
            if (on > -0.5 && on < length(way) && off < 0.5 + wide * std::max(0.0, on)) return false;
        }
        return true;
    }
    static View look(const Scene::Camera& c, const Stage& stage) {
        const Figure* who = &stage.figures[0];
        for (const Figure& f : stage.figures) if (f.name == c.on) who = &f;
        const Course& hill = *stage.course;
        // Their way, or down the hill for somebody who stands still. Or how they stand, where that matters.
        const bool stands = length(who->faces) > 0.1;
        Vec3 on = stands ? Vec3{who->faces.x, who->faces.y, 0} : Vec3{who->vel.x, who->vel.y, 0};
        if (!stands && length(on) < 1) { const Vec3 n = hill.sample(who->pos.x, who->pos.y).normal; on = {n.x, n.y, 0}; }
        on = length(on) < 0.02 ? Vec3{1, 0, 0} : on * (1 / length(on));
        const Vec3 right{-on.y, on.x, 0}, up{0, 0, 1};
        Vec3 aim = who->pos + on * c.ahead + right * c.side;
        if ((c.ahead != 0 || c.side != 0) && hill.paths.empty()) aim.z = hill.height(aim.x, aim.y);
        aim.z += c.aim * who->tall;
        constexpr double degree = 57.29577951308232;
        const double b = c.up / degree;
        double away = c.away, lens = std::tan(c.fov / 2 / degree);
        const auto from = [&](double a, double far) { return aim + ((right * std::sin(a) - on * std::cos(a)) * std::cos(b) + up * std::sin(b)) * far; };
        View v;
        v.eye = from(c.around / degree, away);
        // Whoever stands beside them may be in the way, so it goes round until the view is free, or comes in past them.
        bool found = !stands;
        for (const double in : {1.0, 0.75, 0.5, 0.4}) for (const double more : {0.0, -10.0, 10.0, -20.0, 20.0, -30.0, 30.0, -40.0, 40.0}) {
            if (found) break;
            const Vec3 eye = from((c.around + more) / degree, c.away * in);
            const double wider = lens * std::min(1.4, 1 / in);  // they stay about as big in the picture
            if (!free(eye, aim, wider * 16 / 9, stage)) continue;
            found = true;
            away = c.away * in;
            lens = wider;
            v.eye = eye;
        }
        const Vec3 ahead = (aim - v.eye) * (1 / away), across = cross(up, ahead) * (1 / std::max(1e-6, length(cross(up, ahead)))), over = cross(ahead, across);
        v.target = v.eye + (ahead - across * (c.x * lens * 16 / 9) - over * (c.y * lens)) * away;
        v.fov = 2 * std::atan(lens) * degree;
        v.roll = c.roll;
        return v;
    }
};

}  // namespace board
