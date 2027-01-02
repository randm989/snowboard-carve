// Levels that players make: plain files of numbers (JSON) that fill in the same Layout as the game's own levels, so that they
// need no build. What may stand in one is described for players in Levels/HOW-TO-MAKE-A-LEVEL.md; keep the two alike.
//
// A file can come from a stranger. It holds numbers and words and nothing that runs, every number has a range, and how much
// there may be of everything is limited. Whatever is wrong is said in words, with the line, and as much of it at once as can be
// found, because it is often a language model that has to put it right.
//
// Places are given as `x`, metres down the hill from the start, and `off`, metres to the right of the middle of the run there.
// Angles are in degrees. Everything is laid out for a straight run first and `winding` moves it all, as in Layout::wander.
// Standard C++17, no engine dependency.
#pragma once
#include "Courses.h"
#include "Json.h"
#include <cstdio>
#include <memory>
#include <set>
#if !defined(__wasm__) && !defined(WITH_ENGINE)
#include <filesystem>
#include <fstream>
#include <iterator>
#endif

namespace board {

class LevelFile {
public:
    static constexpr int format = 1;
    static constexpr size_t biggest = 512 * 1024;  // bytes

    // A level's name in the saves. Letters that the menus can't show go in as a number, so that two such files stay two levels.
    static std::string keyOf(const std::string& stem) {
        unsigned strange = 0;
        for (char c : stem) if (c < 0 || c == 127) strange = strange * 31 + (unsigned char)(c);
        return "own-" + slug(stem) + (strange ? "-" + std::to_string(strange) : "");
    }

    // Reads one, for a file called `stem`. It is always given back, with what is wrong in it.
    static std::shared_ptr<OwnLevel> read(const std::string& stem, const std::string& text) {
        auto own = std::make_shared<OwnLevel>();
        own->key = keyOf(stem);
        own->title = stem.substr(0, 40);
        for (char& c : own->title) if (c < 32 || c > 126) c = '-';
        Json all;
        if (text.size() > biggest) own->wrong.push_back("the file is larger than " + std::to_string(biggest / 1024) + " KB");
        else if (const std::string wrong = Json::read(text, all); !wrong.empty()) own->wrong.push_back(wrong);
        else LevelFile(*own).level(all);
        return own;
    }

    // Reads one into the list of levels and gives its number back. One of the same name takes the place of the old one.
    static CourseId give(const std::string& stem, const std::string& text) {
        std::shared_ptr<OwnLevel> own = read(stem, text);
        static std::vector<std::shared_ptr<OwnLevel>> before;  // a course that still stands has its words from there
        for (auto at = runFiles().begin(); at != runFiles().end();) {  // it was the file of one of the game's own runs
            const std::shared_ptr<OwnLevel> was = at->second.newest;
            if (was->key != own->key) { ++at; continue; }
            if (own->replaces < 0 && !own->wrong.empty()) own->replaces = at->first;  // and still is, though it can't be read right now
            if (own->replaces == at->first) break;
            before.push_back(was); before.push_back(at->second.ridden);
            at = runFiles().erase(at);
        }
        if (own->replaces < 0 && !own->wrong.empty()) {  // one that can't be read at all may still say whose file it is
            size_t at = text.find("\"replaces\"");
            if (at != std::string::npos) at = text.find('"', at + 10);
            if (at != std::string::npos) own->replaces = ownRun(text.substr(at + 1, text.find('"', at + 1) - at - 1));
        }
        if (own->replaces >= 0) {
            for (auto& o : ownLevels()) if (o->key == own->key) o->gone = true;
            const CourseId run = CourseId(own->replaces);
            for (const Level& l : levels) if (l.id == run) own->level = l;  // all that lists and saves know of it stays as it is
            own->level.file = &own->layout;
            RunFile& at = runFiles()[own->replaces];
            before.push_back(at.newest); before.push_back(at.ridden);
            at.newest = own;
            ++at.saves;
            if (own->good()) at.ridden = own;
            return run;
        }
        unsigned print = 2166136261u;  // best times start over when the file has changed
        for (char c : text) print = (print ^ (unsigned char)(c)) * 16777619u;
        auto& all = ownLevels();
        size_t at = 0;
        while (at < all.size() && all[at]->key != own->key) ++at;
        const CourseId id = CourseId(firstOwn + int(at));
        Level& l = own->level;
        l.id = id;
        l.key = own->key.c_str();
        l.name = own->title.c_str();
        l.teaches = own->teaches.c_str();
        l.note = own->note.c_str();
        l.remade = int(print & 0x3fffffff) + 1;
        l.file = &own->layout;
        if (at == all.size()) all.push_back(own);
        else { before.push_back(all[at]); all[at] = own; }
        return id;
    }
    // A 3D model beside the levels, by the name of its file. The levels that use it have to be given again after that. No text, and it is gone.
    static void giveModel(const std::string& name, const std::string* text) { if (text) modelFiles()[lower(name)] = ModelFile::read(*text); else modelFiles().erase(lower(name)); }
    static void takeAway(const std::string& stem) { for (auto& own : ownLevels()) if (own->key == keyOf(stem)) own->gone = true; for (auto& [id, run] : runFiles()) if (run.newest->key == keyOf(stem)) run.newest->gone = true; }
#if !defined(__wasm__) && !defined(WITH_ENGINE)
    // For tests and tools, which have no host to do it: the game's own runs as they are ridden, from the folder they are started in.
    static bool readRuns(const std::string& folder = "Levels") {
        std::error_code no;
        for (const auto& f : std::filesystem::directory_iterator(folder, no)) {
            if (f.path().extension() != ".json") continue;
            std::ifstream in(f.path(), std::ios::binary);
            const std::string text{std::istreambuf_iterator<char>(in), {}};
            if (text.find("\"replaces\"") == std::string::npos) continue;
            const CourseId id = give(f.path().stem().string(), text);
            if (const OwnLevel* own = fileLevel(id)) for (const std::string& w : own->wrong) std::fprintf(stderr, "%s: %s\n", f.path().string().c_str(), w.c_str());
        }
        if (no) std::fprintf(stderr, "No %s folder here, so some of the game's runs are older than the ones that are ridden. Start this at the top of the repository.\n", folder.c_str());
        return !no;
    }
#endif

private:
    // The number of the game's run that a file can be for, by its key, or -1.
    static int ownRun(const std::string& key) { for (const Level& l : levels) if (key == l.key && l.id != CourseId::Mountain) return int(l.id); return -1; }
    static constexpr double none = -1e300;  // stands for a number that has to be given
    static double tangent(double degrees) { return std::tan(degrees / 57.29577951308232); }
    static std::string lower(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32); return s; }
    static std::string slug(const std::string& name) {
        std::string s;
        for (char c : name) { if (c >= 'A' && c <= 'Z') c = char(c + 32); if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) s += c; else if (!s.empty() && s.back() != '-') s += '-'; }
        return s.substr(0, 60);
    }
    static std::string say(double v) { char t[40]; std::snprintf(t, sizeof t, "%.10g", v); return t; }

    OwnLevel& own_;
    Layout& l_;
    double most_ = 0;  // m to each side that anything may stand
    double end_ = 0;   // m from the start to the finish, as the file measures it: along its route, if it has one
    std::unique_ptr<Road> road_;
    bool laid_ = false;  // on that route
    double banks_ = 0, dig_ = 0, share_ = 0, pinch_ = 1;
    double walls_ = 0, wider_ = 0, easier_ = 0;
    Curve wallsLeft_ = 1.0, wallsRight_ = 1.0;
    bool raceDay_ = false;
    std::vector<Road::Leg> legs_;  // of the route
    std::vector<Way> cuts_;  // trails that go their own way from one place of the route to another, across the bends between
    explicit LevelFile(OwnLevel& own) : own_(own), l_(own.layout) {}

    void fail(int line, const std::string& what) {
        if (own_.wrong.size() == 20) own_.wrong.push_back("and more. Put these right first");
        if (own_.wrong.size() < 20) own_.wrong.push_back("line " + std::to_string(line) + ": " + what);
    }
    bool fine() const { return own_.wrong.empty(); }
    const char* keep(const std::string& words) { own_.words.push_back(words); return own_.words.back().c_str(); }

    // How many letters one word is from another.
    static size_t apart(const std::string& a, const std::string& b) {
        std::vector<size_t> row(b.size() + 1);
        for (size_t j = 0; j <= b.size(); ++j) row[j] = j;
        for (size_t i = 1; i <= a.size(); ++i) {
            size_t corner = row[0];
            row[0] = i;
            for (size_t j = 1; j <= b.size(); ++j) { const size_t up = row[j]; row[j] = std::min({up + 1, row[j - 1] + 1, corner + (a[i - 1] != b[j - 1])}); corner = up; }
        }
        return row[b.size()];
    }

    // One table of the file. It keeps account of what was asked for, and `done` says so of everything else in it, or a slip in a
    // name would go unnoticed.
    struct Part {
        LevelFile& f;
        const Json& j;
        std::string name;
        std::set<std::string> known;

        const Json* get(const char* key, Json::Kind kind) {
            known.insert(key);
            const Json* v = j.find(key);
            if (v && v->kind != kind) { f.fail(v->line, at(key) + " should be " + kindOf(kind) + ", not " + v->kindName()); return nullptr; }
            return v;
        }
        static const char* kindOf(Json::Kind kind) { Json k; k.kind = kind; return k.kindName(); }
        std::string at(const char* key) const { return name.empty() ? std::string("\"") + key + "\"" : name + ": \"" + key + "\""; }
        bool has(const char* key) { known.insert(key); return j.find(key) != nullptr; }

        double number(const char* key, double without, double least, double most) {
            const Json* v = get(key, Json::Number);
            if (!v) { if (without == none && !j.find(key)) f.fail(j.line, (name.empty() ? "the level" : name) + " needs \"" + key + "\""); return without == none ? least : without; }
            return f.within(*v, at(key), v->number, least, most);
        }
        int whole(const char* key, int without, int least, int most) {
            const double v = number(key, without, least, most);
            if (v != std::floor(v)) f.fail(j.line, at(key) + " has to be a whole number");
            return int(v);
        }
        bool flag(const char* key, bool without) { const Json* v = get(key, Json::Flag); return v ? v->flag : without; }
        double x(const char* key = "x", double without = none) { return number(key, without, 0, f.end_ + 60); }
        double off(const char* key = "off", double without = 0) {
            const Json* v = j.find(key);
            if (v && v->kind == Json::Number && std::fabs(v->number) > f.most_) { known.insert(key); f.fail(v->line, at(key) + " is " + say(v->number) + ", but the hill ends " + say(std::floor(f.most_)) + " m from the middle. Give the level a larger \"side\", up to 150, or keep closer"); return 0; }
            return number(key, without, -f.most_, f.most_);
        }

        // A number, or one that changes down the hill: [[x, value], ...].
        Curve curve(const char* key, const Curve& without, double least, double most, double times = 1, bool slope = false) {
            known.insert(key);
            const Json* v = j.find(key);
            if (!v) return without;
            const auto turned = [&](double n) { return (slope ? tangent(n) : n) * times; };
            if (v->kind == Json::Number) return turned(f.within(*v, at(key), v->number, least, most));
            std::vector<Curve::Key> keys = f.pairs(*v, at(key), least, most);
            for (Curve::Key& k : keys) k.value = turned(k.value);
            return keys.empty() ? without : Curve(keys);
        }
        // [number, number, ...], or none.
        std::vector<double> numbers(const char* key, double least, double most) {
            std::vector<double> all;
            const Json* v = get(key, Json::List);
            if (!v) return all;
            if (v->list.size() < 2 || v->list.size() > 12) f.fail(v->line, at(key) + " needs 2 to 12 numbers");
            for (const Json& one : v->list) { if (one.kind != Json::Number) { f.fail(one.line, at(key) + " should hold only numbers"); break; } all.push_back(f.within(one, at(key), one.number, least, most)); }
            return all;
        }
        std::string words(const char* key, size_t most, const char* without = "") {
            const Json* v = get(key, Json::Text);
            if (!v) { if (!without && !j.find(key)) f.fail(j.line, (name.empty() ? "the level" : name) + " needs \"" + key + "\""); return without ? without : ""; }
            std::string s = plain(v->text);
            for (char c : s) if (c < 32 || c > 126) { f.fail(v->line, at(key) + " has a letter in it that the game can't draw. Plain English letters only"); return ""; }
            if (s.size() > most) f.fail(v->line, at(key) + " is " + std::to_string(s.size()) + " letters long. There is room for " + std::to_string(most));
            return s.substr(0, most);
        }
        // Which of these words it is.
        int pick(const char* key, const std::vector<const char*>& of, int without) {
            const Json* v = get(key, Json::Text);
            if (!v) { if (without < 0 && !j.find(key)) f.fail(j.line, name + " needs \"" + key + "\""); return std::max(0, without); }
            std::string all;
            for (size_t i = 0; i < of.size(); ++i) { if (v->text == of[i]) return int(i); all += (i ? ", " : "") + std::string(of[i]); }
            f.fail(v->line, at(key) + " can't be \"" + v->text.substr(0, 30) + "\". It is one of: " + all);
            return 0;
        }
        Surface snow(const char* key, const Surface& without) {
            if (!has(key)) return without;
            static const Surface all[] = {surfaces::groomed, surfaces::powder, surfaces::medium, surfaces::deep, surfaces::chopped, surfaces::ice(), surfaces::untouched, surfaces::churned};
            return all[pick(key, {"groomed", "powder", "medium", "deep", "chopped", "ice", "untouched", "churned"}, 0)];
        }
        void done() {
            for (const Json& one : j.table) {
                if (known.count(one.key)) continue;
                std::string what = (name.empty() ? "there is no" : name + " has no") + std::string(" \"") + one.key.substr(0, 40) + "\"";
                size_t least = 1 + one.key.size() / 3;
                std::string like;
                for (const std::string& k : known) if (const size_t d = apart(k, one.key); d < least || (d == least && (like.empty() || k.size() == one.key.size()))) { least = d; like = k; }
                f.fail(one.line, what + (like.empty() ? " here" : ". Do you mean \"" + like + "\"?"));
            }
        }
    };
    void bent(Part& p, double x, double y, double len, double wide, double bar, double high) {
        std::vector<double> heights = p.numbers("heights", 0.1, 3);
        l_.bent(x, y, len, wide, bar, p.numbers("swings", -12, 12), heights.empty() ? std::vector<double>{high} : heights, p.number("jumpGap", 0, 0, 8), p.number("speed", 17, 4, 40), p.number("aims", 0, -4, 4));
    }

    static std::string plain(const std::string& s) {  // what a language model likes to write, in letters that the game has
        static const std::pair<const char*, const char*> all[] = {{"\xE2\x80\x98", "'"}, {"\xE2\x80\x99", "'"}, {"\xE2\x80\x9C", "\""}, {"\xE2\x80\x9D", "\""}, {"\xE2\x80\x93", "-"}, {"\xE2\x80\x94", "-"}, {"\xE2\x80\xA6", "..."}, {"\xC3\xA9", "e"}};
        std::string to = s;
        for (const auto& [from, into] : all) for (size_t p; (p = to.find(from)) != std::string::npos;) to.replace(p, std::char_traits<char>::length(from), into);
        return to;
    }
    double within(const Json& v, const std::string& name, double n, double least, double most) {
        if (n >= least && n <= most) return n;
        fail(v.line, name + " is " + say(n) + ". It has to be from " + say(least) + " to " + say(most));
        return n < least ? least : most;
    }
    std::vector<Curve::Key> pairs(const Json& v, const std::string& name, double least, double most) {
        std::vector<Curve::Key> keys;
        if (v.kind != Json::List || v.list.empty()) { fail(v.line, name + " should be a number, or a list of places like [[0, 8], [120, 14]]"); return keys; }
        if (v.list.size() > 300) { fail(v.line, name + " has more than 300 places"); return keys; }
        for (const Json& p : v.list) {
            if (p.kind != Json::List || p.list.size() != 2 || p.list[0].kind != Json::Number || p.list[1].kind != Json::Number) { fail(p.line, name + ": each place is [metres down the hill, value]"); return {}; }
            const double x = within(p.list[0], name + ", metres down the hill,", p.list[0].number, 0, end_ + 400);
            const double n = within(p.list[1], name + " at " + say(x) + " m", p.list[1].number, least, most);
            if (!keys.empty() && x < keys.back().x + 0.01) { fail(p.line, name + ": the places have to go down the hill, and " + say(x) + " m comes after " + say(keys.back().x) + " m"); return {}; }
            keys.push_back({x, n});
        }
        return keys;
    }
    // Calls `each` with every table in a list.
    template <class Each> void every(Part& all, const char* key, size_t most, const Each& each) {
        const Json* v = all.get(key, Json::List);
        if (!v) return;
        if (v->list.size() > most) { fail(v->line, all.at(key) + " has " + std::to_string(v->list.size()) + " in it. There is room for " + std::to_string(most)); return; }
        for (size_t i = 0; i < v->list.size(); ++i) {
            const std::string name = std::string(key) + " " + std::to_string(i + 1);
            if (v->list[i].kind != Json::Table) { fail(v->list[i].line, name + " should be a table { }"); continue; }
            Part p{*this, v->list[i], name, {}};
            each(p);
            p.done();
        }
    }
    // The same for one that is there once or not at all.
    template <class One> void one(Part& all, const char* key, const One& each) {
        if (const Json* v = all.get(key, Json::Table)) { Part p{*this, *v, key, {}}; each(p); p.done(); }
    }
    // And for a list of places, which can be written short: [x, off] or {"x": .., "off": ..}.
    template <class Each> void places(Part& all, const char* key, size_t most, const Each& each) {
        const Json* v = all.get(key, Json::List);
        if (!v) return;
        if (v->list.size() > most) { fail(v->line, all.at(key) + " has " + std::to_string(v->list.size()) + " in it. There is room for " + std::to_string(most)); return; }
        for (const Json& p : v->list) {
            if (p.kind != Json::List || p.list.size() != 2 || p.list[0].kind != Json::Number || p.list[1].kind != Json::Number) { fail(p.line, std::string("\"") + key + "\": each is [metres down the hill, metres to the right of the middle]"); return; }
            const double x = within(p.list[0], std::string("\"") + key + "\", metres down the hill,", p.list[0].number, 0, end_ + 60);
            each(x, within(p.list[1], std::string("\"") + key + "\" at " + say(x) + " m", p.list[1].number, -most_, most_));
        }
    }
    double mid(double x) const { return l_.line(x); }
    // Where a place of the file lies on the hill, once the run lies as it will.
    Layout::Spot spot(double x, double off) const { return laid_ ? Layout::spotOn(*road_, x, off) : Layout::Spot{x, mid(x) + off}; }
    // For what can only point straight down the hill.
    bool straight(Part& p, double x, double most = 12) {
        if (!road_ || std::fabs(road_->heads(x)) * 57.29578 <= most) return true;
        fail(p.j.line, p.name + " can only point straight down the hill, and at " + say(x) + " m the route heads " + say(std::round(road_->heads(x) * 57.29578)) + " degrees to the side. Put it where the route heads within " + say(most) + " degrees of straight down");
        return false;
    }
    double heads(double x) const { return std::atan((l_.line(x + 2) - l_.line(x - 2)) / 4); }

    // The middle of a way beside the run, given as places beside it, from where it parts to where it is back.
    Curve beside(Part& p, double from, double to) {
        std::vector<Curve::Key> keys;
        p.known.insert("path");
        if (const Json* v = p.j.find("path")) keys = pairs(*v, p.at("path"), -most_, most_);
        else fail(p.j.line, p.name + " needs \"path\"");
        for (Curve::Key& k : keys) k.value += mid(k.x);
        if (keys.empty() || keys.front().x > from + 1) keys.insert(keys.begin(), {from, mid(from)});
        if (keys.back().x < to - 1) keys.push_back({to, mid(to)});
        return keys;
    }
    Layout::Weave weave(Part& p) {
        Layout::Weave w;
        w.every = p.curve("every", 14.0, 9, 40);
        w.sharp = p.curve("sharp", 0.1, 0.02, 0.14);
        w.hopEvery = p.number("hops", 34, 0, 300);
        w.room = p.number("room", 2.4, 1.8, 6);
        w.seed = unsigned(p.whole("luck", 1, 0, 100000));
        w.chaos = p.number("chaos", 0.6, 0, 1);
        return w;
    }

    // A tree run told turn by turn: [which way it heads after it, the metres it takes], and in a third place what goes up and down there.
    void treeTurns(Part& p) {
        const double from = p.x("from"), room = p.number("room", 2.2, 1.8, 6);
        const int luck = p.whole("luck", 1, 0, 100000);
        l_.tread = p.number("floor", 2, 0.8, 4) / 2;
        if (const Json* v = p.get("exits", Json::List)) for (const Json& e : v->list) { if (e.kind != Json::Number || v->list.size() > 8) { fail(e.line, p.at("exits") + " is a list of up to 8 places, metres down the hill"); break; } exits_.push_back(within(e, p.at("exits"), e.number, from, end_ - 30)); }
        exitsTo_ = p.words("exitsTo", 28);
        std::vector<Layout::Bend> bends;
        const Json* v = p.get("turns", Json::List);
        if (!v || v->list.empty() || v->list.size() > 80) { fail(p.j.line, "treeRun: \"turns\" is a list of 1 to 80 turns: [[degrees off straight down, metres of track], ...]"); return; }
        for (const Json& t : v->list) {
            if (t.kind != Json::List || t.list.size() < 2 || t.list.size() > 3 || t.list[0].kind != Json::Number || t.list[1].kind != Json::Number || (t.list.size() == 3 && t.list[2].kind != Json::Table)) { fail(t.line, "treeRun: each turn is [degrees off straight down, metres of track], and {\"kind\", \"at\", \"size\"} in a third place for a jump on it"); return; }
            Layout::Bend b{within(t.list[0], "treeRun: where it heads after a turn", t.list[0].number, -65, 65), within(t.list[1], "treeRun: the length of a turn", t.list[1].number, 2, 200)};
            if (const double was = bends.empty() ? 0 : bends.back().to; std::fabs(b.to - was) / 57.3 / b.length > 0.14) fail(t.line, "treeRun: the turn from " + say(was) + " to " + say(b.to) + " degrees is too sharp. Let it take at least " + say(std::ceil(std::fabs(b.to - was) / 57.3 / 0.14)) + " m");
            if (t.list.size() == 3) {
                Part q{*this, t.list[2], "treeRun turns", {}};
                b.bump.kind = Piece::Kind(q.pick("kind", {"hop", "kicker", "drop", "gap", "table", "step up", "dip", "humps"}, 0));
                b.bump.at = q.number("at", 0, 0, b.length); b.bump.size = q.number("size", 1, 0.2, 1.5);
                q.done();
            }
            bends.push_back(b);
        }
        if (!fine()) return;
        std::vector<Piece> unused;
        if (const double end = Layout::trackOf(from, l_.line(from), bends, 1, unused).back().x; end > end_ - 12) { fail(p.j.line, "treeRun ends at " + say(std::round(end)) + " m, and it has to end 12 m before the finish"); return; }
        const Layout::Laid track = l_.treeTurns(from, l_.line(from), bends, room, unsigned(luck), l_.pieces);
        l_.line = track.line;
        l_.half = track.wide;
        l_.carved = {{std::max(0.0, from - 12), 0}, {from + 2, 1}};
        l_.kicker = p.flag("kicker", true) ? track.end - 2 : 0;
    }
    std::vector<double> exits_;
    std::string exitsTo_;

    void level(const Json& file) {
        if (file.kind != Json::Table) { fail(file.line, "a level is one table: it begins with { and ends with }"); return; }
        Part all{*this, file, "", {}};
        if (all.whole("format", -1, -1, 1000000) != format) {
            fail(file.line, all.has("format") ? "this level is of a format that this game doesn't know. It knows format " + std::to_string(format) : "the level needs \"format\": " + std::to_string(format));
            return;
        }
        own_.title = all.words("name", 28, nullptr);
        if (own_.title.empty() && fine()) fail(file.line, "the level needs a name with something in it");
        own_.by = all.words("author", 28);
        own_.teaches = all.words("about", 30, "A level of your own");
        own_.note = all.words("note", 110);
        static const Rating ratings[] = {Rating::Green, Rating::Blue, Rating::Black, Rating::DoubleBlack, Rating::Park, Rating::Open};
        own_.level.rating = ratings[all.pick("rating", {"green", "blue", "black", "double black", "park", "freeride"}, 1)];
        own_.whitebox = all.flag("whitebox", false);
        if (all.has("replaces")) {
            const std::string run = all.words("replaces", 40);
            own_.replaces = ownRun(run);
            if (own_.replaces < 0) fail(file.line, "\"replaces\" has to be the key of one of the game's own runs, and \"" + run + "\" is none");
        }
        own_.light = all.has("light") ? all.pick("light", {"morning", "midday", "evening", "snowfall", "low sun"}, 0) : -1;
        own_.people = all.has("people") ? all.whole("people", 5, 0, 40) : -1;

        l_.length = all.number("length", none, 100, 5000);
        if (!all.has("length")) return;  // nearly everything else is measured against it
        end_ = l_.length;
        lay(all);
        l_.fatal = all.flag("fatal", false);
        if (l_.fatal && l_.notches.empty() && fine()) fail(file.line, "\"fatal\" is for a run with \"gaps\": whoever falls into one starts again at the top");
        all.done();
        if (fine()) lookOver(file.line);
    }

    void lay(Part& all) {
        most_ = 150;
        one(all, "route", [&](Part& p) {
            const Json* v = p.get("legs", Json::List);
            const double first = p.number("start", 0, -65, 65);
            banks_ = tangent(p.number("banks", 28, 0, 50)); dig_ = p.number("dig", 0.9, 0, 1); share_ = p.number("bankShare", 0, 0, 0.9); pinch_ = p.number("pinch", 1, 0.5, 1);
            walls_ = tangent(p.number("walls", 0, 0, 50)); l_.shelf = p.number("shelf", 0, 0, 60); wider_ = p.number("wider", 0, 0, 20) / 2; easier_ = p.number("easier", 0, 0, 12);
            wallsLeft_ = p.curve("wallsLeft", 1.0, 0, 1); wallsRight_ = p.curve("wallsRight", 1.0, 0, 1);
            if (walls_ > 0 && banks_ > 0) fail(p.j.line, "route has \"banks\" or \"walls\" outside its bends, not both. With \"walls\" set \"banks\" to 0");
            const double steady = p.flag("steady", false) ? 0.24 : 0;
            if (!v || v->list.empty() || v->list.size() > 80) { fail(p.j.line, "route needs \"legs\", a list of 1 to 80 bends: [[metres along the run, degrees off straight down, metres the bend takes], ...]"); return; }
            std::vector<Road::Leg> legs{{0, first}};
            double last = 0;
            for (const Json& b : v->list) {
                if (b.kind != Json::List || b.list.size() < 3 || b.list.size() > 4 || (b.list.size() == 4 && b.list[3].kind != Json::Number) || b.list[0].kind != Json::Number || b.list[1].kind != Json::Number || b.list[2].kind != Json::Number) { fail(b.line, "route: each bend is [metres along the run, degrees off straight down, metres the bend takes]"); return; }
                const double at = within(b.list[0], "route: the middle of a bend", b.list[0].number, 0, end_), to = within(b.list[1], "route: where it heads after a bend", b.list[1].number, -65, 65), over = within(b.list[2], "route: the length of a bend", b.list[2].number, 10, 600);
                const double ramp = b.list.size() > 3 ? within(b.list[3], "route: the share of a bend in which it gets tight", b.list[3].number, 0.06, 0.5) : steady;
                if (at - over / 2 < last - 16) { fail(b.line, "route: the bend at " + say(at) + " m begins before the one above it has ended"); return; }
                const double tight = over / ((ramp > 0 ? 1 / (1 - ramp) : 1.5) * std::max(1e-6, std::fabs(to - legs.back().heading) / 57.29578));
                if (tight < 14) fail(b.line, "route: the bend at " + say(at) + " m is a sharp corner, " + say(std::round(tight)) + " m round. Let it take at least " + say(std::ceil(over * 14 / tight)) + " m");
                last = at + over / 2;
                legs.push_back({at, to, over, ramp});
            }
            for (const char* no : {"winding", "treeRun", "treeTrails", "islands", "pillows", "spines", "pipes", "quarterPipes", "spineJumps", "rockBeds", "dynamite", "fallingTrees", "leans", "walls", "waves", "corkscrews", "folds", "models"}) if (all.has(no)) fail(p.j.line, std::string("a level with a \"route\" can't have \"") + no + "\" yet");
            if (fine()) { road_ = std::make_unique<Road>(legs, end_); legs_ = legs; }
        });
        // The hill.
        l_.pitch = all.curve("pitch", 10.0, -15, 50);
        l_.line = all.curve("line", 0.0, -100, 100);
        l_.half = all.curve("width", 26.0 / 2, 2, 160, 0.5);
        const bool banked = all.has("bankLeft") || all.has("bankRight");
        l_.flat = all.curve("flat", 0.0, 0, 160, 0.5);
        if (banked && !all.has("flat")) l_.flat = scaled(l_.half, 0.5);
        l_.bankLeft = all.curve("bankLeft", 0.0, -20, 65, 1, true);
        l_.bankRight = all.curve("bankRight", 0.0, -20, 65, 1, true);
        if (road_) shapeBends();
        l_.shoulder = all.number("shoulder", 12, 1, 60);
        l_.tilt = all.curve("tilt", 0.0, -15, 15, 1, true);
        l_.heaped = all.curve("heap", 0.0, -20, 20);
        l_.chop = all.curve("chop", 0.0, 0, 0.3);
        l_.woods = all.curve("woods", 0.7, 0, 1);
        l_.glades = all.curve("glades", 0.0, 0, 0.6);
        l_.rocks = all.curve("rocks", 0.0, 0, 0.3);
        l_.snow = all.snow("snow", surfaces::groomed);
        if (all.has("snowBeside")) { l_.beside = all.snow("snowBeside", surfaces::powder); l_.besides = all.number("snowBesideShare", 1, 0, 1); }
        l_.seed = unsigned(all.whole("luck", 11, 0, 1000000));
        l_.treeless = all.flag("treeless", false);
        l_.remote = all.flag("remote", false);
        l_.marked = all.flag("poles", false);
        one(all, "race", [&](Part& p) { const double at = p.number("start", 5, 1, 60), t = at - std::floor(at); l_.startLine = road_ ? road_->x(std::floor(at)) * (1 - t) + road_->x(std::floor(at) + 1) * t : at; own_.level.race = true; raceDay_ = p.flag("raceDay", false); if (raceDay_ && !road_) fail(p.j.line, "\"raceDay\" needs a \"route\", whose bends the flags and people stand at"); });
        own_.level.skills = all.flag("skills", false);
        if (own_.level.skills && own_.level.race && fine()) fail(all.j.line, "a run is a \"race\" or a \"skills\" run, not both");
        every(all, "restarts", 60, [&](Part& p) { const double x = p.x(); if (!l_.restarts.empty() && x <= l_.restarts.back().x) { fail(p.j.line, p.name + " has to come after the one before it"); return; } l_.restarts.push_back({road_ ? road_->x(x) : x, p.number("speed", 9, 1, 25)}); });
        l_.wild = {8, 0.3, 0.3, double(l_.seed % 97) / 7, true, 0};
        one(all, "ground", [&](Part& p) { l_.wild = {p.number("woodsEdge", 8, 0, 20), p.number("across", 0.3, 0, 1.5), p.number("along", 0.3, 0, 1.5), p.number("luck", l_.wild.luck, 0, 1000), p.flag("clumps", true), p.number("benches", 0, 0, 1)}; });
        double most = 0;
        for (double x = 0; x <= l_.length; x += 4) most = std::max(most, std::fabs(mid(x)) + l_.half(x));
        l_.side = all.number("side", std::min(150.0, std::max(45.0, most + 20)), 20, 150);
        most_ = l_.side + most;

        one(all, "treeRun", [&](Part& p) {  // the run itself is one
            if (p.has("turns")) { treeTurns(p); return; }
            const double from = p.x("from"), to = p.x("to"), lip = p.number("kicker", 0, 0, l_.length);
            const Layout::Weave w = weave(p);
            if (to < from + 60) { fail(p.j.line, "treeRun has to be at least 60 m long"); return; }
            if (lip > 0 && (lip < to + 12 || lip > to + 60)) { fail(p.j.line, "the \"kicker\" of treeRun has to be 12 to 60 m after \"to\""); return; }
            const Curve open = l_.half;
            l_.line = l_.treeRun(l_.line, from, to, w, l_.pieces);
            l_.carved = {{std::max(0.0, from - 18), 0}, {from - 2, 1}};
            l_.kicker = lip;
            std::vector<Curve::Key> keys;
            const auto ease = [](double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); };
            for (double x = 0; x <= l_.length + 60; x += 4) { const double in = ease((x - from + 16) / 20) * (1 - ease((x - to) / 34)); keys.push_back({x, open(x) + (2.6 - open(x)) * in}); }
            l_.half = Curve::through(keys);
        });
        l_.startY = mid(0) + all.off("startOff");

        // What is part of the snow.
        every(all, "islands", 30, [&](Part& p) { const double x = p.x(); const int side = p.pick("side", {"left", "right"}, -1) ? 1 : -1; l_.islands.push_back({x, side, p.number("length", 60, 15, 200), p.number("width", 14, 4, 40), p.number("gap", 9, 4, 30)}); });
        every(all, "rollers", 30, [&](Part& p) { const double x = p.x(); const int count = p.whole("count", 3, 1, 40); const double each = p.number("spacing", 14, 5, 80); l_.rollers.push_back({x, count, each, p.number("height", 0.6, 0.05, each / 8)}); });
        every(all, "snowPatches", 60, [&](Part& p) { double a, b, y0, y1; box(p, a, b, y0, y1); const Surface s = p.snow("snow", surfaces::powder); if (!p.has("snow")) fail(p.j.line, p.name + " needs \"snow\""); l_.patches.push_back({a, b, y0, y1, s, p.number("amount", 1, 0, 1), p.number("blend", 8, 0.5, 60)}); if (p.flag("follows", false)) { Patch& q = l_.patches.back(); const double m = mid((a + b) / 2); q.y0 -= m; q.y1 -= m; q.bends = true; } });
        every(all, "mounds", 200, [&](Part& p) { const double x = p.x(), y = mid(x) + p.off(), length = p.number("length", 14, 3, 200), width = p.number("width", 9, 2, 100); l_.mounds.push_back({x, y, length, width, p.number("height", 0.8, -12, 12)}); });
        every(all, "moguls", 10, [&](Part& p) { double a, b, y0, y1; box(p, a, b, y0, y1); const double along = p.number("along", 8, 4, 30), across = p.number("across", 4.4, 2.5, 18), height = p.number("height", 0.45, 0.1, 2.5); l_.moguls.push_back({a, b, y0, y1, along, across, height, p.number("powder", 0, 0, 0.5)}); });
        every(all, "pillows", 60, [&](Part& p) { const double x = p.x(), y = mid(x) + p.off(); l_.pillows.push_back({x, y, p.number("height", 1.9, 0.5, 3.5), p.number("length", 5.5, 2.5, 14), p.number("width", 5.6, 1.6, 14) / 2, p.number("snow", 1.3, 0.2, 2), p.number("luck", 1.7 * double(l_.pillows.size()), 0, 1000)}); });
        every(all, "spines", 60, [&](Part& p) {
            Rib r{p.x("from"), p.x("to"), 0};
            if (r.x1 < r.x0 + 12) { fail(p.j.line, p.name + " has to be at least 12 m long"); return; }
            r.y0 = mid(r.x0) + p.off();
            r.height = p.number("height", 2, 0.2, 5); r.left = p.number("left", 8, 2, 25); r.right = p.number("right", 8, 2, 25);
            r.lean = p.number("lean", 0, -0.5, 0.5); r.bow = p.number("bow", 0, -10, 10); r.luck = p.number("luck", double(l_.ribs.size()), 0, 1000);
            l_.ribs.push_back(r);
        });
        every(all, "cliffs", 30, [&](Part& p) { const double x = p.x(); straight(p, x); const double y0 = mid(x) + p.off("left", none), y1 = mid(x) + p.off("right", none); if (y1 < y0 + 4) { fail(p.j.line, p.name + ": \"right\" has to be at least 4 more than \"left\""); return; } const double height = p.number("height", 1.2, 0.3, 4); l_.cliff(x, y0, y1, height, p.number("runUp", 13, 6, 40)); });
        every(all, "drops", 60, [&](Part& p) {  // an open edge beside the run
            Brink b{p.x("from"), 0, 0, p.x("to"), p.pick("side", {"left", "right"}, -1) ? 1 : -1, p.number("off", 2.5, 0.5, 30), p.number("depth", none, 0.5, 90)};
            const bool lost = p.flag("lost", b.deep > 6);
            if (const double least = lost ? 24 : 60; b.x1 < b.x0 + least) { fail(p.j.line, p.name + " has to be at least " + say(least) + " m long"); return; }
            b.full = p.number("fullFrom", b.x0 + 0.2 * (b.x1 - b.x0), b.x0 + 5, b.x1 - 10); b.last = p.number("fullTo", b.x1 - 0.3 * (b.x1 - b.x0), b.x0 + 6, b.x1 - 5);
            if (b.last <= b.full) fail(p.j.line, p.name + ": \"fullTo\" has to come after \"fullFrom\"");
            b.face = p.number("face", 8, 3, 80); b.lost = lost;
            if (b.deep > 6 && b.cliff() && !b.lost) fail(p.j.line, p.name + ": nobody gets back up from " + say(b.deep) + " m down a cliff, so \"lost\" has to be true. Or make \"face\" wider");
            l_.brinks.push_back(b);
        });
        every(all, "gaps", 24, [&](Part& p) { const double x = p.x(); straight(p, x); const double gap = p.number("gap", 2.5, 0.5, 14), deep = p.number("depth", 14, 3, 40); Notch n{x, gap, deep, p.number("past", 22, 4, 60)}; if (p.has("bridge")) { n.bridge = p.off("bridge", none); n.broad = p.number("bridgeWidth", 5, 2, 30) / 2; } l_.notches.push_back(n); });

        // What is ridden on purpose.
        every(all, "jumps", 40, [&](Part& p) {
            const double x = p.x(), y = mid(x) + p.off(), wide = p.number("width", 8, 2, 60), run = p.number("runUp", 8, 3, 40), high = p.number("height", 0.8, 0.1, 4);
            if (high > run / 4) fail(p.j.line, p.name + ": a run up of " + say(run) + " m is too short for " + say(high) + " m. It has to be at least four times as long as it is high");
            Rise r{run, high, p.number("crest", 0.4, 0.1, 30), tangent(p.number("landing", 15, 4, 80)), p.number("foot", 2.5, 0.1, 20), p.number("gap", 0, 0, 20), p.number("scoop", 0, 0, 2)};
            r.second = p.number("second", 0, 0, 5); r.notch = p.number("notch", 0, 0, 1);
            if (r.second > 0 && r.gap < 4) fail(p.j.line, p.name + ": \"second\" is how high the far side stands, so \"gap\" has to say how far away that is, 4 m or more");
            l_.flowJump(x, y, wide, r, p.flag("poles", true));
            l_.jumps.back().side = p.number("sides", 3, 1, 15);
            l_.jumps.back().yaw = p.number("turn", 0, -60, 60) / 57.29577951308232;
            one(p, "drop", [&](Part& q) {
                const Layout::Drop d{q.number("from", 11, 0, 40), q.number("full", 22, 2, 60), q.number("steep", 32, 10, 42), q.number("to", 40, 5, 90), q.number("base", 8, 0, 20), run + 5, q.number("after", 0, 0, 80)};
                if (d.full < d.from + 2 || d.to < d.full + 2) fail(q.j.line, p.name + ": in \"drop\", \"from\", \"full\" and \"to\" are m past the lip, each at least 2 more than the one before");
                else l_.fallAway(x, d);
            });
        });
        every(all, "tabletops", 60, [&](Part& p) {
            const double x = p.x(), y = mid(x) + p.off(), run = p.number("runUp", 12, 4, 40), high = p.number("height", 2, 0.4, 5), deck = p.number("deck", 7, 1, 40), landing = p.number("landing", 18, 5, 90), wide = p.number("width", 7, 2, 30);
            straight(p, x); straight(p, x + deck + landing);
            if (x < run + 5) { fail(p.j.line, p.name + " stands too close to the start for its run up"); return; }
            if (high > run / 2.5) fail(p.j.line, p.name + ": a run up of " + say(run) + " m is too short for " + say(high) + " m");
            l_.tabletop(x - run, x, deck, landing, y, wide, high);
            l_.tables.back().side = p.number("sideLeft", 6, 2, 25);
            l_.tables.back().right = p.number("sideRight", 6, 2, 25);
            for (double at : {x - 0.3, x + deck + 0.3}) l_.paintAcross(at, y, wide / 2 - 0.4);  // or its end runs down the side
        });
        every(all, "kickers", 40, [&](Part& p) { const double x = p.x(); straight(p, x); const double y = mid(x) + p.off(), run = p.number("runUp", 5, 2, 20), high = p.number("height", 0.6, 0.1, 3); if (high > run / 2.5) fail(p.j.line, p.name + ": a run up of " + say(run) + " m is too short for " + say(high) + " m"); l_.jump(x, y, run, high, p.number("width", 4, 1.5, 30)); });
        every(all, "boxes", 40, [&](Part& p) {
            straight(p, p.x(), 6);
            const double x = p.x(), y = mid(x) + p.off(), len = p.number("length", 9, 2, 60), wide = p.number("width", 3, 0.4, 10), high = p.number("height", 0.2, 0.1, 1.5);
            if (p.has("swings") || p.has("heights") || p.has("aims")) { bent(p, x, y, len, wide, 0, high); return; }
            if (p.has("jumpGap")) l_.jumpToBox(x, y, 6 + 4 * high, high + 0.1, p.number("jumpGap", 2, 0.5, 8), len, wide, high); else l_.box(x, y, len, wide, high);
        });
        every(all, "rails", 40, [&](Part& p) { straight(p, p.x(), 6); const double x = p.x(), y = mid(x) + p.off(), len = p.number("length", 10, 2, 60), high = p.number("height", 0.35, 0.1, 1.2), bar = p.number("bar", 0.4, 0.1, 1); if (p.has("swings") || p.has("heights") || p.has("aims")) { bent(p, x, y, len, 0, bar, high); return; } l_.rail(x, y, len, high, bar, p.number("jumpGap", 0, 0, 4)); });
        every(all, "rockBeds", 20, [&](Part& p) { double a, b, y0, y1; box(p, a, b, y0, y1); if (b - a > 40) fail(p.j.line, p.name + " is longer than 40 m"); else l_.rockBed(a, b, y0, y1); });
        every(all, "pipes", 5, [&](Part& p) {
            Pipe q{p.x("from"), p.number("to", none, 0, l_.length + 120), 0, p.number("floor", 3.2, 1, 12), p.number("radius", 6, 2, 15), p.number("steep", 70, 20, 85) / 57.29577951308232, p.number("grow", 25, 5, 100), p.number("sink", 30, 5, 100), p.number("deck", 5, 1, 20)};
            if (q.x1 < q.x0 + q.grow + q.sink) { fail(p.j.line, p.name + " is too short: \"grow\" and \"sink\" have to fit between \"from\" and \"to\""); return; }
            q.y = mid(q.x0) + p.off();
            l_.pipes.push_back(q);
        });
        const auto quarter = [&](Part& p, int faces) {
            Quarter q{p.x("from"), p.x("to"), 0, faces, p.number("height", faces ? 2.4 : 1.8, 0.5, 6), p.number("steep", faces ? 55 : 38, 20, 80) / 57.29577951308232};
            q.deck = p.number("deck", faces ? 3 : 0.6, 0.2, 20);
            q.lean = p.number("lean", 0, -1, 1); q.grow = p.number("grow", 14, 5, 60); q.sink = p.number("sink", 16, 5, 60);
            if (q.x1 < q.x0 + q.grow + q.sink) { fail(p.j.line, p.name + " is too short: \"grow\" and \"sink\" have to fit between \"from\" and \"to\""); return; }
            q.y = mid((q.x0 + q.x1) / 2) + p.off();
            l_.quarters.push_back(q);
        };
        every(all, "quarterPipes", 40, [&](Part& p) { const int side = p.pick("side", {"left", "right"}, -1) ? -1 : 1; quarter(p, side); });
        every(all, "spineJumps", 40, [&](Part& p) { quarter(p, 0); });

        // Trees, rocks and painted lines.
        places(all, "trees", 1500, [&](double x, double off) { l_.tree(x, mid(x) + off); });
        places(all, "oldTrees", 300, [&](double x, double off) { l_.tree(x, mid(x) + off); l_.features.back().grown = true; });
        every(all, "boulders", 200, [&](Part& p) { const double x = p.x(), y = mid(x) + p.off("off", none); l_.boulder(x, y, p.number("size", 1.2, 0.4, 5)); });
        every(all, "lines", 200, [&](Part& p) {
            std::vector<Vec3> through;
            const double wide = p.number("width", 0.3, 0.1, 2);
            places(p, "points", 60, [&](double x, double off) { through.push_back({x, mid(x) + off, 0}); });
            if (through.size() < 2) { fail(p.j.line, p.name + " needs at least two \"points\", [[x, off], [x, off]]"); return; }
            // Between them it keeps its place on the run, so it follows the bends.
            std::vector<Vec3> bent;
            for (size_t i = 0; i + 1 < through.size(); ++i) {
                const Vec3 &a = through[i], &b = through[i + 1];
                const int n = std::max(1, int(std::ceil(std::fabs(b.x - a.x) / 2)));
                for (int k = i ? 1 : 0; k <= n; ++k) { const double x = a.x + (b.x - a.x) * k / n, off = a.y - mid(a.x) + (b.y - mid(b.x) - a.y + mid(a.x)) * k / n; bent.push_back({x, mid(x) + off, 0}); }
            }
            l_.paint(std::move(bent), wide);
        });
        places(all, "markers", 300, [&](double x, double off) { l_.paint({{x - 1, mid(x) + off, 0}, {x + 1, mid(x) + off, 0}}, 0.4); });
        if (const Json* v = all.get("gates", Json::List)) {
            if (v->list.size() > 100) fail(v->line, "\"gates\" has more than 100 in it");
            else for (const Json& g : v->list) if (g.kind != Json::Number) { fail(g.line, "\"gates\" is a list of metres down the hill"); break; } else l_.gate(within(g, "\"gates\"", g.number, 0, end_));
        }

        // Ground that moves.
        every(all, "dynamite", 40, [&](Part& p) { const double x = p.x(), y = mid(x) + p.off(), r = p.number("radius", 5.5, 2, 12); Charge c{x, y, r, p.number("depth", 0.6, 0, 2.5)};
            c.ramp = p.number("wave", 0, 0, 2); c.across = std::max(1.0, p.number("width", 2 * r, 4, 40) / (2 * r)); c.pit = p.number("hole", 0, 0, 10);
            if (p.has("through")) { c.through = p.x("through"); if (c.through < x + 2 || c.through > x + 30) fail(p.j.line, p.name + ": \"through\" is where the hole that it blows comes out of the wall, 2 to 30 m further down"); }
            l_.charges.push_back(c); });
        every(all, "bursts", 12, [&](Part& p) { const double at = p.x(), off = p.off(); if (road_) straight(p, at); const Layout::Spot on = road_ ? Layout::spotOn(*road_, at, off) : Layout::Spot{at, mid(at) + off}; Charge c{on.x, on.y, p.number("radius", 5.5, 2, 12), p.number("depth", 0.6, 0.1, 3)}; c.hangs = true; c.ramp = p.number("wave", 0, 0, 2); c.across = std::max(1.0, p.number("width", 2 * c.radius, 4, 40) / (2 * c.radius)); c.pit = p.number("hole", 0, 0, 10); l_.charges.push_back(c); });
        every(all, "fallingTrees", 12, [&](Part& p) { const double x = p.x(), off = p.off("off", none); l_.snaps.push_back({x, mid(x) + off, off > 0 ? -1.0 : 1.0, p.number("shake", 0.9, 0.3, 3), p.number("falls", 0.35, 0.15, 2)}); });
        every(all, "leans", 10, [&](Part& p) { const double a = p.x("from"), b = p.x("to"); if (a < 140) fail(p.j.line, p.name + ": \"from\" has to be at least 140, so that it is seen coming"); else if (b < a + 60) fail(p.j.line, p.name + " has to be at least 60 m long"); else l_.leans(a, b, p.number("degrees", none, -14, 14)); });
        every(all, "walls", 10, [&](Part& p) { const double a = p.x("from"), b = p.x("to"); const int side = p.pick("side", {"left", "right"}, -1) ? 1 : -1; if (a < 140) fail(p.j.line, p.name + ": \"from\" has to be at least 140, so that it is seen coming"); else if (b < a + 60) fail(p.j.line, p.name + " has to be at least 60 m long"); else l_.walls(a, b, side); });
        every(all, "waves", 10, [&](Part& p) { const double a = p.x(), each = p.number("length", 38, 15, 90); const int count = p.whole("count", 3, 1, 12); if (a < 140) fail(p.j.line, p.name + ": \"x\" has to be at least 140, so that they are seen coming"); else l_.waves(a, count, each, p.number("height", 2, 0.2, each / 10)); });
        every(all, "corkscrews", 3, [&](Part& p) { const double a = p.x("from"), b = p.x("to"); const int turns = p.whole("turns", 1, 1, 2); if (a < 340) fail(p.j.line, p.name + ": \"from\" has to be at least 340, so that it is seen coming"); else if (b < a + 200 * turns) fail(p.j.line, p.name + " needs at least 200 m for each turn"); else l_.corkscrew(a, b, turns); });
        every(all, "folds", 5, [&](Part& p) {
            Fold f{p.x("begins"), p.x("settles")};
            if (f.to < f.from + 60) { fail(p.j.line, p.name + ": \"settles\" has to be at least 60 m after \"begins\""); return; }
            const auto bend = [&](const char* key, double furthest) {
                const Curve c = p.curve(key, 0.0, -furthest, furthest);
                if (const Json* v = p.j.find(key); v && fine() && (v->kind != Json::List || v->list[0].list[0].number < f.to || v->list[0].list[1].number != 0)) fail(v->line, p.at(key) + " has to begin with 0, at a place after \"settles\"");
                return c;
            };
            f.turn = bend("turn", 360); f.rise = bend("rise", 360); f.bank = bend("bank", 720); f.curl = bend("curl", 360);
            f.view = p.curve("view", 0.0, 0, 30); f.rights = p.flag("skyUpright", false); f.heavy = p.flag("heavy", false);
            l_.folds.push_back(f);
        });

        // Other ways down.
        every(all, "tubes", 3, [&](Part& p) {  // a path of snow through the hill or the air, round as a pipe
            Path t;
            const double x = p.x();
            t.from = {x, mid(x) + p.off(), p.number("up", 0, -20, 20)};
            t.length = p.number("length", none, 20, 400);
            t.pitch = p.curve("pitch", 8.0, -40, 60); t.turn = p.curve("turn", 0.0, -90, 90);
            t.flat = p.curve("floor", 8.0, 1, 30, 0.5); t.radius = p.curve("radius", 4.0, 2, 15);
            t.left = p.curve("left", 180.0, 0, 180); t.right = p.curve("right", 180.0, 0, 180);
            l_.paths.push_back(t);
        });
        every(all, "sideTrails", 12, [&](Part& p) {
            const std::string name = p.words("name", 28, nullptr), hint = p.words("hint", 90);
            const double from = p.x("from"), to = p.x("to");
            if (to < from + 60) { fail(p.j.line, p.name + " has to be at least 60 m long"); return; }
            const bool cut = road_ && p.has("through");
            const std::string key = p.words("key", 28);
            const bool straight_ = p.flag("fromHill", false);
            Curve path = 0.0;
            if (straight_) { p.known.insert("path"); if (const Json* v = p.j.find("path")) path = pairs(*v, p.at("path"), -most_, most_); else fail(p.j.line, p.name + " needs \"path\""); }
            else if (!cut) path = beside(p, from, to);
            const Curve half = p.curve("width", 7.0, 3, 80, 0.5);
            const Surface snow = p.snow("snow", surfaces::groomed);
            Way w{keep(key.empty() ? slug(name) : key), keep(name), keep(hint), from, to, path, half, snow, false, 0, p.flag("sign", true)};
            if (!cut) { l_.ways.push_back(w); return; }
            // It leaves the run the way that goes, straightens out down the hill, and crosses the run at every place in between that is named.
            std::vector<Curve::Key> mid, wide;
            const auto via = [&](double at, double off = 0) { const Layout::Spot on = Layout::spotOn(*road_, at, off); if (mid.empty() || on.x > mid.back().x + 3) { mid.push_back({on.x, on.y}); wide.push_back({on.x, half(at)}); } };
            via(from); via(from + 6);
            if (const Json* v = p.get("through", Json::List)) for (const Json& t : v->list) {
                const bool pair = t.kind == Json::List && t.list.size() == 2 && t.list[0].kind == Json::Number && t.list[1].kind == Json::Number;
                if (!pair && t.kind != Json::Number) { fail(t.line, p.at("through") + " is a list of places: metres along the route, or [metres along the route, metres to the right of it]"); return; }
                via(within(pair ? t.list[0] : t, p.at("through"), pair ? t.list[0].number : t.number, from + 10, to - 10), pair ? within(t.list[1], p.at("through"), t.list[1].number, -120, 120) : 0);
            }
            via(to - 6); via(to);
            w.line = Curve::through(mid);
            for (Curve::Key& k : wide) k.value *= std::sqrt(1 + std::pow((w.line(k.x + 1) - w.line(k.x - 1)) / 2, 2));
            w.half = Curve::through(wide);
            w.x0 = mid.front().x; w.x1 = mid.back().x;
            cuts_.push_back(w);
        });
        if (!exits_.empty()) {
            const auto way = std::find_if(l_.ways.begin(), l_.ways.end(), [&](const Way& w) { return exitsTo_ == w.name; });
            if (way == l_.ways.end()) fail(all.j.line, "treeRun: \"exitsTo\" has to be the name of one of the \"sideTrails\"");
            else { const Curve to = way->line, wide = way->half; for (double x : exits_) if (fine()) l_.cutBack(l_.line, to, Curve(std::min(8.0, wide((way->x0 + way->x1) / 2))), x); }
        }
        every(all, "treeTrails", 6, [&](Part& p) {
            const std::string name = p.words("name", 28, nullptr), hint = p.words("hint", 90);
            const double from = p.x("from"), to = p.x("to"), in = p.x("woodsFrom"), out = p.x("woodsTo"), lip = p.x("kicker");
            const Layout::Weave w = weave(p);
            if (!(from + 20 <= in && in + 60 <= out && out + 12 <= lip && lip <= to)) { fail(p.j.line, p.name + ": the places have to come in this order: from, woodsFrom (20 m later), woodsTo (60 m later), kicker (12 m later), to"); return; }
            const Curve path = beside(p, from, to);
            std::vector<double> exits;
            if (const Json* v = p.get("exits", Json::List)) { if (v->list.size() > 8) fail(v->line, p.at("exits") + " has more than 8 in it"); else for (const Json& e : v->list) if (e.kind != Json::Number) { fail(e.line, p.at("exits") + " is a list of metres down the hill"); break; } else exits.push_back(within(e, p.at("exits"), e.number, in, out - 30)); }
            if (!fine()) return;
            l_.treeWay(keep(slug(name)), keep(name), keep(hint), from, to, path, in, out, lip, w);
            const Curve line = l_.ways.back().line;
            for (double e : exits) l_.cutBack(line, l_.line, l_.half, e);
        });

        every(all, "hints", 40, [&](Part& p) { const double x = p.x(); const std::string name = p.words("name", 28), hint = p.words("hint", 110, nullptr), steer = p.words("steer", 110); l_.sections.push_back({x, keep(name), keep(hint), steer.empty() ? nullptr : keep(steer)}); });
        std::stable_sort(l_.sections.begin(), l_.sections.end(), [](const Section& a, const Section& b) { return a.x < b.x; });

        // The whole of it goes on its winding way. Everything after this is placed on the run as it then lies.
        one(all, "winding", [&](Part& p) {
            const Curve way = p.curve("path", 0.0, -120, 120);
            if (!p.has("path")) fail(p.j.line, "winding needs \"path\"");
            const double dig = p.number("dig", 0.7, 0, 1), hold = p.number("hold", 1, 0, 1);
            for (double x = 0; x < l_.length && fine(); x += 4) if (std::fabs(way(x + 2) - way(x - 2)) / 4 > 1.2) fail(p.j.line, "winding: the run goes more across the hill than down it at about " + say(x) + " m. Make that swing smaller, or longer");
            if (fine()) l_.wander(way, dig, hold);
        });
        if (road_ && fine()) { l_.follow(*road_, dig_, banks_, share_, pinch_); laid_ = true; for (double s = 0; s <= end_; s += 0.5) while (double(own_.alongs.size()) <= road_->x(s)) own_.alongs.push_back(s); for (const Way& w : cuts_) { l_.ways.push_back(w); l_.lower(w); } }
        double wide = 0;
        for (double x = 0; x <= l_.length; x += 4) wide = std::max(wide, std::fabs(mid(x)));
        most_ = l_.side + wide;

        every(all, "rivers", 3, [&](Part& p) {
            const Json* v = p.get("path", Json::List);
            if (!v || v->list.size() < 3 || v->list.size() > 120) { fail(p.j.line, p.name + " needs a \"path\" of 3 to 120 places"); return; }
            std::vector<RiverNode> nodes;
            for (const Json& n : v->list) {
                if (n.kind != Json::Table) { fail(n.line, p.name + ": each place on its path is a table { }"); return; }
                Part q{*this, n, p.name + " path", {}};
                const double at = q.x(); const Layout::Spot on = spot(at, q.off("off", none)); const double x = on.x, y = on.y;
                nodes.push_back({x, y, q.number("width", 9, 2, 40) / 2, q.number("bank", 2.4, 1, 30), q.number("depth", 1.4, 0.3, 4)});
                q.done();
                if (nodes.size() > 1 && std::hypot(nodes.back().x - nodes[nodes.size() - 2].x, nodes.back().y - nodes[nodes.size() - 2].y) < 1) { fail(n.line, p.name + ": two places on its path lie less than a metre apart"); return; }
            }
            l_.rivers.push_back(nodes);
        });
        every(all, "crossings", 6, [&](Part& p) {
            const std::string name = p.words("name", 28, nullptr), hint = p.words("hint", 90), key = p.words("key", 28);
            const double from = p.x("from"), to = p.x("to"), across = p.number("width", 14, 6, 60);
            const Json* v = p.j.find("path");
            p.known.insert("path");
            if (to < from + 60 || !v) { fail(p.j.line, p.name + " needs a \"path\", and has to be at least 60 m long"); return; }
            std::vector<Curve::Key> through = pairs(*v, p.at("path"), -most_, most_);
            const double x0 = spot(from, 0).x, x1 = spot(to, 0).x;
            double last = x0;
            for (Curve::Key& k : through) {
                if (k.x <= from || k.x >= to) { fail(v->line, p.at("path") + " has to lie between \"from\" and \"to\""); return; }
                const Layout::Spot on = spot(k.x, k.value);
                if (on.x < last + 2 || on.x > x1 - 2) { fail(v->line, p.at("path") + " goes back up the hill at " + say(k.x) + " m. Leave that place out, or take it closer to the run"); return; }
                last = on.x;
                k = {on.x, on.y};
            }
            const Surface snow = p.snow("snow", surfaces::groomed);
            l_.crossing(keep(key.empty() ? slug(name) : key), keep(name), keep(hint), x0, x1, through, across / 2).snow = snow;
            if (p.flag("bigTrees", false)) l_.mouth();
        });
        if (raceDay_ && fine()) raceDay();
        if (all.flag("planks", false) && fine()) { if (road_) planks(); else fail(all.j.line, "\"planks\" needs a \"route\", whose bends they stand at"); }
        every(all, "sights", 200, [&](Part& p) {
            const int kind = p.pick("kind", {"balloon", "paraglider", "icefall", "gondola", "mine", "trestle", "rock arch", "elk", "water wheel", "bent birches", "parking lot", "snow gun", "buoy", "lighthouse", "plank wall", "bobsled", "street lamp", "traffic lights", "snowed-in car", "row house", "goat", "black ice", "cottage", "snowman", "flag", "judges", "crowd", "start arch"}, -1);
            const double x = p.x(), off = p.off("off", none), turn = p.number("turn", 0, -360, 360) / 57.29577951308232;
            const bool arch = kind == Sight::Arch || kind == Sight::Bent;
            const Layout::Spot on = spot(x, off);
            l_.sights.push_back({Sight::Kind(kind < Sight::OldTree ? kind : kind + 1), on.x, on.y - mid(on.x), arch || laid_ ? heads(on.x) + turn : turn, p.number("size", 1, 0.4, 3), p.number("up", 0, 0, 120)});
            Sight& s = l_.sights.back();
            s.tilt = p.number("tilt", 0, -45, 45) / 57.29577951308232;
            if (kind == 21) { s.up = 0.04; if (!p.has("tilt")) s.tilt = -std::atan(l_.pitch(on.x) / 57.3 * std::cos(heads(on.x))); }  // it lies flat on the snow
        });
        // Pieces shaped in a modelling program. Not in the guide until all that a rider can meet works on them; see README, "Pieces from 3D models".
        size_t faces = 0;
        every(all, "models", 40, [&](Part& p) {
            PlacedModel m;
            m.file = lower(p.words("file", 60, nullptr));
            m.x = p.x();
            m.y = mid(m.x) + p.off();
            m.up = p.number("up", 0, -60, 120);
            m.turn = heads(m.x) + p.number("turn", 0, -360, 360) / 57.29577951308232;
            m.tilt = p.number("tilt", 0, -90, 90) / 57.29577951308232;
            m.size = p.number("size", 1, 0.001, 1000);
            m.zUp = p.pick("axes", {"y up", "z up"}, 0) == 1;
            if (m.file.empty()) return;
            own_.uses.push_back(m.file);
            const auto found = modelFiles().find(m.file);
            if (found == modelFiles().end()) { fail(p.j.line, p.name + ": there is no \"" + m.file + "\" beside the level. It has to be an .obj file in the same folder"); return; }
            m.shape = found->second;
            for (const std::string& w : m.shape->wrong) fail(p.j.line, p.name + ": " + m.file + " " + w);
            if (!m.shape->wrong.empty()) return;
            if ((faces += m.shape->skin.size() + m.shape->cut.size()) > ModelFile::most) { fail(p.j.line, p.name + ": all models of a level together may have " + std::to_string(ModelFile::most) + " triangles, and this one goes past that"); return; }
            Meshes here;
            here.add(m, 0);
            double out = 0;
            for (const Meshes::Tri& t : here.skin()) for (const Vec3* v : {&t.a, &t.b, &t.c}) out = std::max({out, -60 - v->x, v->x - l_.length - 100, std::fabs(v->y) - most_ - 40, std::fabs(v->z) - 300});
            if (out > 0) { fail(p.j.line, p.name + ": it reaches " + say(std::ceil(out)) + " m past the end of the hill. Is its \"size\" right? One of its units is a metre"); return; }
            l_.models.push_back(std::move(m));
        });
        every(all, "tunnels", 12, [&](Part& p) { const double x = p.x(); if (x < 40) fail(p.j.line, p.name + " needs 40 m of hill above it"); else { const Layout::Spot on = spot(x, p.off()); l_.tunnel(on.x, on.y - mid(on.x)); } });
        if (const Json* v = all.get("pitchOvers", Json::List)) for (const Json& g : v->list) {
            if (g.kind != Json::Number || v->list.size() > 40) { fail(g.line, "\"pitchOvers\" is a list of up to 40 numbers, metres down the hill"); break; }
            l_.pitchOver(spot(within(g, "\"pitchOvers\"", g.number, 20, end_ - 20), 0).x);
        }
        every(all, "hedges", 12, [&](Part& p) { const double a = spot(p.x("from"), 0).x, b = spot(p.x("to"), 0).x; l_.hem(a, std::min(b, l_.length), p.number("apart", 3.6, 2, 20)); });
        every(all, "features", 200, [&](Part& p) {
            constexpr int kinds[] = {Bit::Rock, Bit::Log, Bit::Lip, Bit::Knuckle, Bit::Hip, Bit::Hump, Bit::Rolls, Bit::Beam, Bit::Ledge, Bit::Spine, Bit::Bowl, Bit::Pillows, Bit::Stump};
            const int kind = kinds[std::max(0, p.pick("kind", {"rock", "log", "lip", "knuckle", "bank", "hump", "rolls", "beam", "ledge", "spine", "bowl", "pillows", "stump"}, -1))];
            const int form = p.pick("sort", Bit::forms(kind), 0);
            const double at = p.x(), off = p.off(); const Layout::Spot on = laid_ ? spot(at, off) : Layout::Spot{at, mid(at) + off / std::cos(heads(at))}; const double x = on.x, way = laid_ ? road_->heads(at) : heads(at), high = p.number("height", kind == Bit::Rolls ? 0.25 : 0.5, 0.1, 1.5), half = p.number("width", kind == Bit::Beam || kind == Bit::Stump ? 0.8 : 4, 0.4, 40) / 2;
            l_.bits.push_back({Bit::Kind(kind), x, on.y, high, half, way + p.number("turn", 0, -90, 90) / 57.29577951308232, p.has("taller") ? (p.pick("taller", {"left", "right"}, 1) ? 1 : -1) : off < 0 ? -1 : 1, form});
        });
        one(all, "scatter", [&](Part& p) {  // last, for it keeps clear of all the rest
            const double a = spot(p.x("from", 45), 0).x, b = spot(p.x("to", std::max(45.0, end_ - 40)), 0).x, each = p.number("every", 60, 25, 400);
            const unsigned luck = unsigned(p.whole("luck", 1, 0, 100000));
            if (fine()) l_.breakUp(a, std::min(b, l_.length), each, luck);
        });
    }

    // A real bend, and not one that only straightens the run out again.
    bool swings(size_t i) const { return i > 0 && std::fabs(legs_[i].heading) >= 5; }
    // What the route does to the hill in its bends, on top of what the curves say: a wall outside, more room, and an easier pitch on the way in. It goes
    // with the bends, so moving one moves all of it.
    void shapeBends() {
        if (walls_ <= 0 && wider_ <= 0 && easier_ <= 0) return;
        std::vector<Curve::Key> pitch, half, left, right;
        for (double s = 0; s <= end_; s += 2) {
            const double turns = (road_->heads(s + 10) - road_->heads(s - 10)) / 20, bend = std::min(1.0, std::fabs(turns) / 0.035);
            const double over = road_->over(s), widened = banks_ > 0 || share_ > 0 ? 0 : std::min(1.0, std::fabs(road_->heads(s + over) - road_->heads(s - over)) / (2 * over) / 0.030);  // Layout::follow does this much by itself
            double calm = 0;
            for (size_t i = 1; i < legs_.size(); ++i) if (swings(i)) { const double t = std::max(0.0, 1 - std::fabs(s - legs_[i].from + 15) / 45); calm = std::max(calm, t * t * (3 - 2 * t)); }
            pitch.push_back({s, l_.pitch(s) - easier_ * calm});
            half.push_back({s, (l_.half(s) + wider_ * bend) / (1 + 0.15 * widened)});
            left.push_back({s, l_.bankLeft(s) + (turns > 0 ? walls_ * bend * wallsLeft_(s) : 0)});
            right.push_back({s, l_.bankRight(s) + (turns < 0 ? walls_ * bend * wallsRight_(s) : 0)});
        }
        l_.pitch = Curve::through(pitch); l_.half = Curve::through(half); l_.bankLeft = Curve::through(left); l_.bankRight = Curve::through(right);
    }
    // What a race has on the day: black edges, an arch over the start, flags on the inside of every bend and beside every lip, people along the walls.
    // All of it goes by the route and the jumps, so it moves when those are changed.
    void raceDay() {
        const Road& road = *road_;
        for (int side : {-1, 1}) {
            std::vector<Vec3> edge;
            for (double s = 14; s <= road.length() - 1; s += 2) { const Layout::Spot at = spot(s, side * (l_.half(road.x(s)) - 0.4)); edge.push_back({at.x, at.y, 0}); }
            l_.paint(edge, 0.3, 13);
        }
        const auto half = [&](double s) { return l_.half(road.x(s)); };
        const auto put = [&](Sight::Kind kind, double s, double off, double yaw = 0, double scale = 1) { const Layout::Spot at = spot(s, off); l_.sights.push_back({kind, at.x, at.y - mid(at.x), road.heads(s) + yaw, scale}); };
        const auto flag = [&](double s, double off, double scale = 1.25) { put(Sight::Feather, s, off, off < 0 ? 3.14159265358979 : 0, scale); };
        double start = 0;
        while (road.x(start) < l_.startLine - 0.01) start += 0.5;
        put(Sight::StartArch, start, 0, 0, 1.6);
        for (int side : {-1, 1}) l_.sights.push_back({Sight::Feather, l_.length, side * (l_.half(l_.length) + 0.5), 0.5 * road.heads(road.length()) + (side < 0 ? 3.14159265358979 : 0), 1.6});
        for (size_t i = 1; i < legs_.size(); ++i) {
            const double at = legs_[i].from, by = road.heads(at + 9) - road.heads(at - 9);
            if (std::fabs(by) < 0.1) continue;
            const int in = by > 0 ? 1 : -1;
            for (double s : {at - 16, at + 16}) flag(s, in * (half(s) + 1.5));
            for (double s = at - 17; s < at + 18; s += 8.8) put(Sight::Crowd, s, -in * (half(s) + 6.5), in > 0 ? 1.5708 : -1.5708);
        }
        const auto along = [&](double x) { double s = 0; while (s < road.length() && road.x(s) < x - 0.01) s += 0.5; return s; };
        const auto across = [&](double s, double out, double wide) { const Layout::Spot at = spot(s, 0); l_.paintAcross(at.x, at.y, out, road.heads(s), wide); };
        double last = -1;
        for (const FlowJump& j : l_.jumps) {
            const double s = along(j.lip), out = 0.7 * j.half;
            for (double at : {s, s + j.shape.gap}) { for (int side : {-1, 1}) flag(at, side * (j.half + 0.5)); if (j.shape.gap <= 0) break; }
            if (j.shape.gap <= 0) { across(s - 0.7, out, 0.6); continue; }
            across(s - 0.3, out, 0.3); across(s + j.shape.gap + 0.2, out, 0.45);  // the lip, and where the landing begins
            last = s;
        }
        for (const Rollers& r : l_.rollers) for (int i = 0; i < r.count; ++i) across(along(r.x0) + r.spacing * (i + 0.5) - 1.5, 2.5, 0.3);  // where to tap jump: short, so that they stay apart when seen from behind
        if (last < 0 || last + 40 > road.length()) return;
        put(Sight::Judges, last + 30, 21, -1.5708);
        for (double s = last + 18; s < last + 38; s += 8.8) put(Sight::Crowd, s, -20, 1.5708);
    }
    // Old planks along the top of the wall outside each bend, and a gap here and there where they have gone.
    void planks() {
        int piece = 0;
        for (size_t i = 1; i < legs_.size(); ++i) if (swings(i)) for (double s = legs_[i].from - 24; s < legs_[i].from + 26; s += 5) {
            const double turns = (road_->heads(s + 10) - road_->heads(s - 10)) / 20, x = road_->x(s);
            if (std::fabs(turns) < 0.012 || ++piece % 6 == 0) continue;
            const int side = turns > 0 ? -1 : 1;
            const double off = side * (l_.half(x) + 2.6);
            if (std::any_of(l_.ways.begin(), l_.ways.end(), [&](const Way& w) { return x > w.x0 && x < w.x1 && std::fabs(w.line(x) - mid(x) - off) < w.half(x) + 3; })) continue;  // broken through
            l_.sights.push_back({Sight::Boards, x, off, road_->heads(s) + (side < 0 ? 3.14159265358979 : 0), 1, 0, side * -0.2});
        }
    }

    static Curve scaled(const Curve& of, double by) { std::vector<Curve::Key> keys; for (double x = 0; x <= 5400; x += 8) keys.push_back({x, by * of(x)}); return Curve::through(keys); }
    // A piece of the hill: from .. to down it, left .. right across.
    void box(Part& p, double& a, double& b, double& y0, double& y1) {
        a = p.number("from", none, -60, end_ + 60);  // from above the start, where riders stand
        b = p.number("to", none, 0, end_ + 400);
        const double m = mid((a + b) / 2);
        y0 = m + p.off("left", none);
        y1 = m + p.off("right", none);
        if (b <= a + 1 || y1 <= y0 + 1) { fail(p.j.line, p.name + ": \"to\" has to come after \"from\", and \"right\" after \"left\""); b = a + 2; y1 = y0 + 2; }
    }

    // What no single number shows.
    void lookOver(int line) {
        if (l_.length * 2 * l_.side > 1.1e6) fail(line, "the level is " + say(l_.length) + " m long and " + say(std::round(2 * l_.side)) + " m wide with its woods, which is too much to draw. Make it shorter, or \"side\" smaller");
        for (double x = 0; x < l_.length; x += 4) if (std::fabs(mid(x + 2) - mid(x - 2)) / 4 > (road_ ? 2.3 : 1.6)) { fail(line, "the run goes far more across the hill than down it at about " + say(x) + " m. Make \"line\" swing less there, or over a longer way"); break; }
        double fall = 0;
        for (double x = 0; x < l_.length; x += 4) fall += 4 * tangent(l_.pitch(x));
        if (fall < 0.05 * l_.length) fail(line, "the hill hardly goes down: " + say(std::round(fall)) + " m over " + say(l_.length) + " m. A bunny hill has a \"pitch\" of about 8");
        for (size_t i = 0; i < l_.charges.size(); ++i) for (size_t k = 0; k < i; ++k) {
            const Charge &a = l_.charges[i], &b = l_.charges[k];
            if (std::fabs(a.x - b.x) < a.reach() + b.reach() && std::fabs(a.y - b.y) < a.reach() + b.reach()) fail(line, "two blasts reach the same snow, at " + say(b.x) + " and " + say(a.x) + " m. Put them further apart");
        }
        for (const Notch& n : l_.notches) if (std::none_of(l_.jumps.begin(), l_.jumps.end(), [&](const FlowJump& j) { return std::fabs(j.lip - n.x) < 0.6; }) && std::none_of(l_.features.begin(), l_.features.end(), [&](const Feature& f) { return (f.kind == Feature::Box || f.kind == Feature::Rail) && f.x0 < n.x && f.x1 > n.x + n.gap; })) fail(line, "the gap at " + say(n.x) + " m has no jump over it. Put one in \"jumps\" with the same \"x\", or lead one of the \"rails\" or \"boxes\" over it from edge to edge");
        const auto apartFrom = [&](auto& list, const char* what, const auto& from, const auto& to) {
            for (size_t i = 0; i < list.size(); ++i) for (size_t k = 0; k < i; ++k) if (from(list[i]) < to(list[k]) && from(list[k]) < to(list[i])) fail(line, std::string("two ") + what + " are at work at the same time, between " + say(std::max(from(list[i]), from(list[k]))) + " and " + say(std::min(to(list[i]), to(list[k]))) + " m. Put one after the other");
        };
        apartFrom(l_.folds, "folds or corkscrews", [](const Fold& f) { return f.from; }, [](const Fold& f) { return f.to; });
        for (size_t i = 0; i < l_.heaves.size(); ++i) for (size_t k = 0; k < i; ++k) for (double x = 0; x < l_.length; x += 2) if (stirs(l_.heaves[i], x) && stirs(l_.heaves[k], x)) { fail(line, "two leans, walls or waves lie at the same place, at about " + say(x) + " m"); break; }
    }
    static bool stirs(const Heave& h, double x) { return std::fabs(h.up(x)) > 1e-6 || std::fabs(h.lean(x)) > 1e-6 || std::fabs(h.wall(x)) > 1e-6; }
};

#if !defined(__wasm__) && !defined(WITH_ENGINE)
inline const bool runsRead = LevelFile::readRuns();
#endif

}  // namespace board
