// Levels that players make (core/LevelFile.h): one of the game's own comes out the same from a file, what is wrong with a file is
// said in words, no file however broken can do harm, and the example that comes with the game can be ridden.
//   test_own_levels                 all of it
//   test_own_levels <file.json>     what the game would write beside that level
#include "LevelCheck.h"
#include "LevelFile.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>
using namespace board;

static int failed = 0;
#define CHECK(ok, ...) do { const bool good_ = (ok); failed += !good_; std::printf("%s  ", good_ ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static std::string load(const std::string& path) { std::ifstream f(path); std::stringstream s; s << f.rdbuf(); return s.str(); }
static std::string wrongs(const std::string& text) { std::string all; const auto own = LevelFile::read("x", text); for (const std::string& w : own->wrong) all += w + "\n"; return all; }
static bool says(const std::string& text, const char* what) {
    const std::string all = wrongs(text);
    const bool ok = all.find(what) != std::string::npos;
    if (!ok) std::printf("      said: %s\n", all.c_str());
    return ok;
}

static void same() {
    const CourseId id = LevelFile::give("wire again", load("BoardSim/tests/levels/high-wire.json"));
    CHECK(standing(id) && std::string(levelOf(id).key) == "own-wire-again" && levelOf(id).rating == Rating::Blue, "High Wire is read from a file%s", ownLevel(id)->good() ? "" : (": " + ownLevel(id)->wrong[0]).c_str());
    const Course a(CourseId::HighWire, levels_::highWire(), 1), b(id);  // as the code has it: the file that is ridden may have moved on
    double most = 0;
    int n = 0, off = 0;
    for (double x = 0; x < a.length; x += 3.7) for (double side : {-0.6, 0.0, 0.6}) {
        const double y = a.trackCentre(x) + side * a.trackHalf(x);
        if (a.bitAt(x, y) != 0) continue;  // the file leaves its small things out
        const double d = std::fabs(a.bare(x, y) - b.bare(x, y));
        most = std::max(most, d);
        ++n; off += d > 0.01;
    }
    CHECK(off * 100 < n, "its snow lies within a centimetre of the built-in one at %d of %d spots, and within %.2f m at all", n - off, n, most);
    CHECK(a.length == b.length && a.halfWidth == b.halfWidth && a.brinks().size() == b.brinks().size() && a.notches().size() == b.notches().size(), "and it is as long, as wide and has the same edges and gaps");
}

// The game's own runs that are files: each is there, can be read, and is still the run that saves and the trail map know.
static void runs() {
    for (const auto& [id, name] : {std::pair{CourseId::Ricochet, "ricochet"}, {CourseId::HighWire, "high-wire"}, {CourseId::BoarderCross, "boarder-cross"}, {CourseId::TreeRun, "tree-run"}, {CourseId::Blasting, "blasting"}}) {
        const OwnLevel* file = fileLevel(id);
        const Level& l = levelOf(id);
        const Level* listed = nullptr;
        for (const Level& each : levels) if (each.id == id) listed = &each;
        CHECK(file && file->good() && l.file && l.id == id && std::string(l.key) == name && l.name == listed->name && l.remade == listed->remade && l.race == listed->race && l.rating == listed->rating, "%s is ridden from its file, and is still itself%s", name, file && !file->good() ? (": " + file->wrong[0]).c_str() : "");
        std::vector<std::string> was, now;  // found trails are saved by their keys
        for (const Way& w : listed->made().ways) was.push_back(w.key);
        for (const Way& w : l.layout().ways) now.push_back(w.key);
        for (const std::string& key : was) CHECK(std::find(now.begin(), now.end(), key) != now.end(), "%s still has the trail %s", name, key.c_str());
    }
    const size_t own = ownLevels().size();
    const std::string text = load("Levels/tree-run.json");
    const double length = levelOf(CourseId::TreeRun).layout().length;
    std::string longer = text;
    longer.replace(longer.find("\"length\": 376"), 13, "\"length\": 400");
    CHECK(LevelFile::give("tree-run", longer) == CourseId::TreeRun && Course(CourseId::TreeRun).length == 400, "a change to the file changes the run");
    CHECK(LevelFile::give("tree-run", longer.substr(0, longer.size() / 2)) == CourseId::TreeRun && !fileLevel(CourseId::TreeRun)->good() && standing(CourseId::TreeRun) && Course(CourseId::TreeRun).length == 400, "half a file leaves it as it was, and says what is wrong");
    CHECK(LevelFile::give("tree-run", text) == CourseId::TreeRun && Course(CourseId::TreeRun).length == length && ownLevels().size() == own, "and none of it is listed as a level of the player's");
    CHECK(says("{\"format\": 1, \"name\": \"A\", \"length\": 400, \"replaces\": \"nothing\"}", "the key of one of the game's own runs"), "a run that there isn't");
}

static void words() {
    const std::string head = "{\"format\": 1, \"name\": \"A\",\n\"length\": 400,\n", tail = "}";
    CHECK(wrongs(head + tail).empty(), "a name and a length are enough for a level");
    CHECK(wrongs(head + "// a comment, and a comma too many\n\"trees\": [[50, 4], [60, -4],], " + tail).empty(), "comments and spare commas are forgiven");
    CHECK(says(head + "\"ptich\": 9" + tail, "line 3: there is no \"ptich\". Do you mean \"pitch\"?"), "a slip in a name is found");
    CHECK(says(head + "\"pitch\": 90" + tail, "\"pitch\" is 90. It has to be from -15 to 50"), "a number out of range is found");
    CHECK(says(head + "\"pitch\": \"steep\"" + tail, "should be a number, or a list"), "and one that is none");
    CHECK(says(head + "\"boxes\": [{\"x\": 50}, {\"off\": 3}]" + tail, "boxes 2 needs \"x\""), "and one that is missing");
    CHECK(says(head + "\"gaps\": [{\"x\": 200}]" + tail, "no jump over it"), "a gap without a jump");
    CHECK(says(head + "\"dynamite\": [{\"x\": 200}, {\"x\": 205}]" + tail, "same snow"), "blasts too close together");
    CHECK(says(head + "\"winding\": {\"path\": [[100, 0], [120, 90]]}" + tail, "more across the hill than down"), "a swing that is too wide");
    const std::string bends = "\"route\": {\"legs\": [[80, 45, 60], [180, -45, 90], [300, 0, 70]]}";
    CHECK(wrongs(head + bends + ", \"jumps\": [{\"x\": 240, \"width\": 6}], \"sideTrails\": [{\"name\": \"B\", \"from\": 80, \"to\": 300, \"through\": []}]" + tail).empty(), "a level along a route, with a jump and a short cut");
    CHECK(says(head + "\"route\": {\"legs\": [[80, 60, 12]]}" + tail, "sharp corner"), "a route with a sharp corner");
    CHECK(says(head + "\"route\": {\"legs\": [[80, 45, 60], [100, 0, 60]]}" + tail, "before the one above it has ended"), "bends that run into each other");
    CHECK(says(head + bends + ", \"gaps\": [{\"x\": 130}]" + tail, "straight down"), "a gap where the route goes across the hill");
    {
        const Course c(LevelFile::give("route", head + bends + tail));
        double most = 0;
        for (double x = 1; x < c.length; x += 1) most = std::max(most, std::fabs(std::atan(c.trackCentre(x) - c.trackCentre(x - 1)) * 57.3));
        CHECK(c.length < 370 && c.length > 280 && most > 40 && most < 50, "a route of 400 m that turns 45 degrees off goes %.0f m down the hill, and %.0f degrees off at the most", c.length, most);
        LevelFile::takeAway("route");
    }
    CHECK(says("{\"format\": 2, \"name\": \"A\", \"length\": 400}", "format 1"), "a format of the future");
    CHECK(says("{\"format\": 1,\n\"name\": \"A\"\n\"length\": 400}", "line 3: expected a ','"), "a comma that is missing");
    CHECK(says("", "ends too early"), "an empty file");
    CHECK(says(std::string(100000, '['), "too many brackets"), "a file of nothing but brackets");
    CHECK(says(head + "\"note\": \"\xF0\x9F\x8F\x82\"" + tail, "can't draw"), "a letter that the game doesn't have");
    CHECK(wrongs(head + "\"note\": \"It\xE2\x80\x99s fun \xE2\x80\x94 really\"" + tail).empty(), "the quotes that language models like are fine");
    const std::string many = wrongs(head + "\"pitch\": 90, \"width\": 1, \"boxes\": [{}], \"rating\": \"red\"" + tail);
    CHECK(std::count(many.begin(), many.end(), '\n') >= 4, "all of it is said at once");

    const CourseId id = LevelFile::give("again", head + tail);
    const Course before(id);
    const CourseId now = LevelFile::give("Again", head + "\"pitch\": 90" + tail);
    CHECK(now == id && !standing(id) && Course(id).length == Course(levels[0].id).length, "a file that is broken by a change can't be ridden any more");
    CHECK(LevelFile::give("again", head + "\"pitch\": 12" + tail) == id && standing(id) && Course(id).pitchAt(100) > before.pitchAt(100), "and one that is put right can, under the same number");
    LevelFile::takeAway("again");
    CHECK(!standing(id), "nor can one whose file is gone");
}

// Files broken at random: a number changed, something cut out, doubled or swapped. Each is either refused or makes a hill that can be
// stood on. Run it with -fsanitize=address,undefined after a change to LevelFile.h.
static void broken(int tries, unsigned s = 5) {
    std::vector<std::string> from = {load("Levels/sawmill.json"), load("BoardSim/tests/levels/high-wire.json"), load("BoardSim/tests/levels/everything.json"), load("Levels/ricochet.json"), load("Levels/tree-run.json"), load("Levels/blasting.json")};

    const auto luck = [&](size_t n) { s = s * 1664525u + 1013904223u; return size_t(s >> 8) % std::max<size_t>(1, n); };
    static const char* const numbers[] = {"0", "-1", "1e9", "-1e9", "1e-9", "0.5", "3", "40", "139", "399", "12", "1e400", "-0"};
    int refused = 0, ridden = 0, bad = 0;
    double slowest = 0;
    for (int i = 0; i < tries; ++i) {
        std::string t = from[size_t(i) % from.size()];
        for (size_t k = 0, n = 1 + luck(3); k < n; ++k) {
            const size_t at = luck(t.size());
            size_t a = t.find_first_of("0123456789", at);
            if (luck(8) > 0 && a != std::string::npos) { size_t b = t.find_first_not_of("0123456789.", a); if (b == std::string::npos) b = t.size(); const double was = std::atof(t.c_str() + a); t.replace(a, b - a, luck(4) ? std::to_string(was * (0.5 + 0.1 * double(luck(12)))) : numbers[luck(std::size(numbers))]); }
            else if (luck(2)) t.erase(at, 1 + luck(12));
            else t.insert(at, t.substr(luck(t.size()), 1 + luck(30)));
        }
        const auto own = LevelFile::read("broken", t);
        if (!own->wrong.empty()) { ++refused; continue; }
        const auto began = std::chrono::steady_clock::now();
        const Course c(CourseId(firstOwn), own->layout, 1);
        BoardSim b;
        const Ground at = c.start();
        b.reset(at.point, onPlane({1, 0, 0}, at.normal), 3);
        Pilot pilot(c, skills::intermediate, unsigned(i));
        bool whole = true;
        for (int step = 0; step < 1200 && b.s.fall == Fall::None && whole; ++step) { b.step(pilot(b.s, 1.0 / 120), c.sample(b.s.pos.x, b.s.pos.y), c, 1.0 / 120); whole = std::isfinite(b.s.pos.x + b.s.pos.y + b.s.pos.z); }
        for (double x = 0; x < c.length + 50 && whole; x += 9) for (double y : {-40.0, 0.0, 3.0, 40.0}) { const Ground g = c.sample(x, y); whole = whole && std::isfinite(g.point.z + g.normal.x + g.normal.z); }
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        slowest = std::max(slowest, took);
        ++ridden;
        if (!whole) { ++bad; std::ofstream("BoardSim/build/broken.json") << t; }
    }
    CHECK(bad == 0 && ridden > tries / 20 && refused > tries / 20, "of %d files broken at random %d are refused and %d can be ridden, %d of them with holes in the hill; the slowest took %.1f s", tries, refused, ridden, bad, slowest);
}

int main(int argc, char** argv) {
    if (argc > 1 && std::isdigit(argv[1][0])) { broken(std::atoi(argv[1]), argc > 2 ? unsigned(std::atoi(argv[2])) : 5); return failed; }  // <how many> <luck>: only the broken files
    if (argc > 1) {
        const std::string text = load(argv[1]);
        if (text.empty()) { std::printf("Can't read %s\n", argv[1]); return 2; }
        const CourseId id = LevelFile::give("level", text);
        std::printf("%s", LevelCheck::of(*fileLevel(id)).report.c_str());
        return !fileLevel(id)->good();
    }
    same();
    runs();
    words();
    const CourseId all = LevelFile::give("everything", load("BoardSim/tests/levels/everything.json"));
    CHECK(standing(all), "a level with one of everything is read%s", standing(all) ? "" : (": " + ownLevel(all)->wrong[0]).c_str());
    if (standing(all)) { const Course c(all); CHECK(c.ways().size() == 3 && c.charges().size() == 2 && c.pieces().size() > 0 && !c.fold.empty() && !c.rivers().empty() && c.brinks().size() == 1, "and has it all"); }
    const CourseId id = LevelFile::give("sawmill", load("Levels/sawmill.json"));
    const LevelCheck c = LevelCheck::of(*ownLevel(id));
    CHECK(standing(id) && c.verdict == "Test riders get down it", "the example can be ridden: %s", c.verdict.c_str());
    if (!standing(id)) std::printf("%s", c.report.c_str());
    broken(240);
    std::printf("\n%d failed\n", failed);
    return failed != 0;
}
