// The levels as plain functions of position, shared by the browser page and Unreal.
// x runs downhill and y to the right, in metres. Each level's numbers are in levels/.
#pragma once
#include "Fold.h"
#include "Gem.h"
#include "Layout.h"
#include "Lift.h"
#include "Moments.h"
#include "Mountain.h"
#include "Paths.h"
#include "PhotoSpots.h"
#include "Thicket.h"
#include "levels/Blasting.h"
#include "levels/BoarderCross.h"
#include "levels/BunnyHill.h"
#include "levels/CatTrack.h"
#include "levels/DeepWoods.h"
#include "levels/EasyStreet.h"
#include "levels/FallingLeaf.h"
#include "levels/Folding.h"
#include "levels/FrozenRiver.h"
#include "levels/GoatPath.h"
#include "levels/Gully.h"
#include "levels/HighWire.h"
#include "levels/HomeRun.h"
#include "levels/Impossible.h"
#include "levels/KennysRun.h"
#include "levels/Keyhole.h"
#include "levels/Knuckles.h"
#include "levels/LongCarve.h"
#include "levels/LongWay.h"
#include "levels/LostLine.h"
#include "levels/MineRoad.h"
#include "levels/NightTrail.h"
#include "levels/OldTracks.h"
#include "levels/OnceMore.h"
#include "levels/OpenMountain.h"
#include "levels/Park.h"
#include "levels/BigPark.h"
#include "levels/BigParkTwo.h"
#include "levels/ParkAvenue.h"
#include "levels/Powder.h"
#include "levels/Lopsided.h"
#include "levels/Restless.h"
#include "levels/Groundswell.h"
#include "levels/Ricochet.h"
#include "levels/Runout.h"
#include "levels/Sidewinder.h"
#include "Slide.h"
#include "levels/Spines.h"
#include "levels/TopToBottom.h"
#include "levels/TreeRun.h"
#include "levels/ValleyRoad.h"
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>

namespace board {

// Numbers other files rely on: add new ones at the end.
enum class CourseId { BunnyHill, Park, TreeRun, BoarderCross, FallingLeaf, LongCarve, CatTrack, Gully, Frost, Wall, TopToBottom, Mountain, Powder, BigPark, Impossible, Blasting = 15, Folding = 16, LongWay = 17, Sidewinder = 18, GoatPath = 19, Knuckles = 20, Keyhole = 21, LostLine = 22, Runout = 23, Restless = 25, FrozenRiver = 26, Spines = 27, HighWire = 28, BigParkTwo = 29, ParkAvenue = 30, MineRoad = 31, Ricochet = 32, EasyStreet = 33, OldTracks = 34, ValleyRoad = 35, DeepWoods = 36, Groundswell = 37, Lopsided = 38, OnceMore = 39, NightTrail = 40, HomeRun = 41, KennysRun = 42 };

// How hard a level or a lesson is, by the signs of a resort. The first four are TrailMap::Grade; steepness says little
// about the last two.
enum class Rating { Green, Blue, Black, DoubleBlack, Park, Open, Yours, Whitebox, Race, Skills };  // the last four are only for parts of a list: the player's own, OwnLevel::whitebox, Level::race and Level::skills
inline constexpr int firstOwn = 1000;  // levels that players made have the numbers from here on, see ownLevels

struct Level {
    CourseId id;
    const char* key;      // never changes, for saved progress
    const char* name;
    const char* teaches;  // a few words
    const char* note;     // one sentence for a menu
    Layout (*made)();
    Rating rating;
    bool story = false;   // only ridden in its mission: no menu names it, so that nothing is given away
    int remade = 0;       // count up when its shape changes so much that old best times mean nothing
    bool race = false;     // a boarder cross: listed with the others of its kind, whatever its sign, and timed from Layout::startLine to the finish
    const Layout* file = nullptr;  // of one that was read from a file, in place of `made`
    bool skills = false;   // an obstacle course on one narrow lane: listed with the others of its kind, whatever its sign
    Layout layout() const { return file ? *file : made(); }
};

// In the order a new rider should meet them.
inline constexpr Level levels[] = {
    {CourseId::BunnyHill, "bunny-hill", "Bunny Hill", "Gliding and a first edge", "A mellow slope to get your feet under you.", levels_::bunnyHill, Rating::Green},
    {CourseId::MineRoad, "mine-road", "The Mine Road", "Hairpins and quiet feet", "An old road, shallow and narrow, back and forth across the hill. Little kickers all along its uphill side.", levels_::mineRoad, Rating::Green},
    {CourseId::Sidewinder, "sidewinder", "Sidewinder", "Staying loose", "Long and easy, and never straight. Cliffs up top, coils in the middle, a wide face to finish.", levels_::sidewinder, Rating::Green},
    {CourseId::LostLine, "lost-line", "The Lost Line", "Staying together", "A tight line through old trees.", levels_::lostLine, Rating::Blue, true},
    {CourseId::Ricochet, "ricochet", "Ricochet", "Turning on time", "An old bobsled track. High walls on every bend, ice on the straights, and one long horseshoe.", levels_::ricochet, Rating::Blue, false, 3},
    {CourseId::FrozenRiver, "frozen-river", "Cold Feet", "Flat on ice, straight off lips", "A frozen river snakes back and forth across the run. Ride over the ice, or send it off a kicker.", levels_::frozenRiver, Rating::Blue, false, 3},
    {CourseId::Gully, "gully", "The Gully", "Riding the banks", "A ravine with a half-frozen creek in it. Swing from bank to bank, and cross where the snow does.", levels_::gully, Rating::Blue, false, 2},
    {CourseId::BoarderCross, "boarder-cross", "Boarder Cross", "Timing", "A boardercross track: banked turns that run into each other, jumps, hard drops, and rollers to pump.", levels_::boarderCross, Rating::Blue, false, 9, true},
    {CourseId::HighWire, "high-wire", "High Wire", "Holding a line", "Easy turns along the top of a ridge. A cliff on the left, open mountain on the right, and two gaps to jump.", levels_::highWire, Rating::Blue},
    {CourseId::TreeRun, "tree-run", "Tree Run", "Looking ahead", "Off the run, into the trees. Seven big banked turns and a kicker back out.", levels_::treeRun, Rating::Blue, false, 3},
    {CourseId::DeepWoods, "bottomless", "Bottomless", "Steep trees in deep snow", "A steep face, bottomless snow and tight trees. Rocks, a cliff band and pillows, and none of it groomed.", levels_::deepWoods, Rating::Black},
    {CourseId::Park, "park", "The Backyards", "Flat bases and landings", "Down through the neighbors' backyards. Boxes on the left, jumps on the right, and a wall to ride on each side below.", levels_::park, Rating::Park, false, 4},
    {CourseId::BigParkTwo, "big-park-two", "Big Park, Crossed", "Carving from jump to jump", "Contest day, crowd and all. Jumps to carve between, quarter pipes, spine jumps, rails, a hip and a pipe. The easy lane starts on the left.", levels_::bigParkTwo, Rating::Park, false, 1},
    {CourseId::ParkAvenue, "park-avenue", "Park Avenue", "Keeping a line going", "A street that somebody began and never finished, right across the mountain and back. Gaps at the crossings, a tunnel, and two pipes side by side.", levels_::parkAvenue, Rating::Park, false, 1},
    {CourseId::TopToBottom, "top-to-bottom", "Top to Bottom", "All of it", "Opening week. The snow guns are still running, and nobody has pushed out the piles.", levels_::topToBottom, Rating::Blue, false, 2},
    {CourseId::GoatPath, "goat-path", "Goat Path", "Picking a line", "The way the goats come down the crag. Narrow, never groomed, and there's a goat by every cliff to show you the way around.", levels_::goatPath, Rating::Black, false, 2},
    {CourseId::KennysRun, "kennys-run", "Kenny's Run", "Sending it", "Roll up to Kenny's Cliff nice and slow, and send it. Or take the chute on either side. Then powder, then trees.", levels_::kennysRun, Rating::Black},
    {CourseId::Knuckles, "knuckles", "Knuckles", "Riding moguls", "Two steep fields of moguls right under the chairlift. Everybody's watching.", levels_::knuckles, Rating::Black, false, 2},
    {CourseId::Keyhole, "keyhole", "The Keyhole", "Commitment", "A very steep face, a chute barely wider than your board is long, and a crack you have to jump.", levels_::keyhole, Rating::DoubleBlack, false, 1},
    {CourseId::Spines, "spines", "The Spines", "Carving over spines", "High above the trees. Ribs of deep snow run down a steep face, and you bounce from side to side. There's a crack to jump at the bottom.", levels_::spines, Rating::DoubleBlack, false, 1},
    {CourseId::LongWay, "long-way", "The Long Way Down", "Finding a rhythm", "Miles of turns down the valley where the elk spend the winter, with side trails to duck into. You won't see it all in one lap.", levels_::longWay, Rating::Blue, false, 3},
    {CourseId::Mountain, "mountain", "The Mountain", "Finding your own lines", "A valley, a powder bowl and a forest of giants. Follow the tracks into the trees.", levels_::openMountain, Rating::Open},
    {CourseId::Impossible, "impossible", "The Impossible", "Where the physics breaks", "Snow that hangs in the air, dives under the hill, stands on end and folds over itself.", levels_::impossible, Rating::Open},
    {CourseId::Blasting, "blasting", "Fire in the Hole", "Riding fresh craters", "Dynamite goes off right in front of you. Ride the craters, then the hole it blows in the wall.", levels_::blasting, Rating::Blue, false, 1},
    {CourseId::Folding, "folding", "The Fold", "Trusting the snow", "The mountain stands up and folds over on itself. Then you ride the ceiling.", levels_::folding, Rating::Open},
    {CourseId::Lopsided, "lopsided", "Lopsided", "Turning on walls of snow", "Nothing's quite level up here, and it gets worse as you go.", levels_::lopsided, Rating::Open},
    {CourseId::Groundswell, "groundswell", "Groundswell", "Reading what's coming", "A quiet run through the woods, until the snow starts rolling like the sea.", levels_::groundswell, Rating::Open},
    {CourseId::EasyStreet, "easy-street", "Easy Street", "Nothing to it", "A long blue that winds down the big mountain, with something in the way at every bend.", levels_::easyStreet, Rating::Blue, true},
    {CourseId::Runout, "runout", "The Runout", "Not looking back", "Bowl, gully, trees and one last face, with no reason to stop.", levels_::runout, Rating::Black, true},
    {CourseId::OnceMore, "once-more", "One More", "Letting it run", "A plain run through old woods that nobody has built anything on.", levels_::onceMore, Rating::Black, true},
    {CourseId::ValleyRoad, "valley-road", "The Valley Road", "Committing", "The long way off the mountain.", levels_::valleyRoad, Rating::Black, true},
    {CourseId::NightTrail, "night-trail", "The Track", "Not letting go", "One track, down through the trees in the dark.", levels_::nightTrail, Rating::DoubleBlack, true},
    {CourseId::HomeRun, "home-run", "The Way Down", "Nothing in particular", "A wide, easy run to the lift.", levels_::homeRun, Rating::Green, true},
};
// Runs that made way for others: no menu shows them and nobody comes across them, but they can still be built by number, and tests
// ride them. To bring one back, move its line up into the list, and see test_mountain for how many runs the game may have.
inline constexpr Level resting[] = {
    {CourseId::FallingLeaf, "falling-leaf", "Falling Leaf", "Side-slipping", "Short steps with breaks in between. Side-slip down to where the snow opens up.", levels_::fallingLeaf, Rating::Green},
    {CourseId::LongCarve, "long-carve", "Long Carve", "Linking turns", "Even turns that slowly tighten. Lean first, then let the edge follow.", levels_::longCarve, Rating::Green},
    {CourseId::CatTrack, "cat-track", "Cat Track", "Quiet feet", "A narrow cat track that leans one way, then the other. Hold a light uphill edge.", levels_::catTrack, Rating::Blue},
    {CourseId::Powder, "powder", "Soft Landings", "Soft landings, sitting back", "Drops into soft snow, then pow deep enough to bury the nose.", levels_::powder, Rating::Blue},
    {CourseId::Restless, "restless", "Restless Ground", "Staying loose when it moves", "The run leans, swells and bursts ahead of you, and then it rolls right over.", levels_::restless, Rating::Open},
    {CourseId::BigPark, "big-park", "Big Park", "Air, and landing it", "Three jumps with sloped landings, two jumps onto a box, and a pipe to finish.", levels_::bigPark, Rating::Park, false, 2},
    {CourseId::OldTracks, "old-tracks", "First Chair", "Reading the snow", "Steep, tight and untouched, but for one track.", levels_::oldTracks, Rating::Black, true},
};
// The runs on which the impossible happens for its own sake. They use what the story keeps for itself, so no menu names them before that is
// over, or before Settings says so.
inline constexpr bool isZany(CourseId id) { return id == CourseId::Groundswell || id == CourseId::Lopsided; }
inline constexpr int levelCount = int(sizeof(levels) / sizeof(levels[0]));
// One more than the highest number in use. Numbers may have gaps, so check one against this and not levelCount.
inline constexpr int courseCount = [] { int most = 0; for (const Level& l : levels) most = int(l.id) + 1 > most ? int(l.id) + 1 : most; return most; }();

// Levels that players made. LevelFile.h fills this from files, on the main thread, and nothing else changes it. One keeps its
// number for as long as the game runs, also when its file is read again, and what was read before is kept: a course that
// still stands has its words from there.
struct OwnLevel {
    std::string key, title, by, teaches, note;  // the key is "own-" and the name of the file
    std::vector<std::string> wrong;   // what is wrong with the file. With any, it can't be ridden
    std::deque<std::string> words;    // what `layout` points into
    Layout layout;
    Level level{};
    int light = -1, people = -1;      // of `daylights`, and how many others are on the hill. Below 0 is as the game likes
    std::string verdict;              // what the scripted riders made of it, once they are down
    std::vector<std::string> uses;    // the 3D models it asks for, by the names of their files
    // Only the structure of a run so far, to be ridden and judged before anybody gives it a theme, scenery or fine tuning. They have a part of the
    // run list for themselves. They are files, so that one can be changed while somebody rides it.
    bool whitebox = false;
    bool gone = false;                // its file is
    std::vector<double> alongs;       // for a run laid out along a route: how far along it each metre down the hill lies
    double told(double x) const { return alongs.empty() ? x : alongs[size_t(std::max(0.0, std::min(double(alongs.size() - 1), x + 0.5)))]; }  // a place down the hill, as its file counts it
    bool good() const { return wrong.empty() && !gone; }
    int replaces = -1;                // the CourseId of the game's own run that this is the file of, or -1: see RunFile
};
inline std::vector<std::shared_ptr<OwnLevel>>& ownLevels() {
    static std::vector<std::shared_ptr<OwnLevel>> all;
    return all;
}
// The 3D models that lie beside them, by the name of the file in small letters. The same thread fills it.
inline std::map<std::string, std::shared_ptr<const ModelFile>>& modelFiles() {
    static std::map<std::string, std::shared_ptr<const ModelFile>> all;
    return all;
}
// The game's own runs that are files too, so that they can be changed while somebody rides them. Such a file says "replaces": and the run's key. The run
// keeps its number, key, name and place in every list, so saves, missions and the trail map know it as before, and only its shape comes from the file.
// LevelFile.h fills this. What levels/*.h has for such a run is only ridden when its file is missing or broken from the start.
struct RunFile {
    std::shared_ptr<OwnLevel> ridden, newest;  // the last one that could be read, and the last one that was saved
    int saves = 0;                             // how often it has been read
};
inline std::map<int, RunFile>& runFiles() {
    static std::map<int, RunFile> all;
    return all;
}
inline bool isOwn(CourseId id) { return int(id) >= firstOwn; }
inline const OwnLevel* ownLevel(CourseId id) {
    const size_t i = size_t(int(id) - firstOwn);
    return isOwn(id) && i < ownLevels().size() ? ownLevels()[i].get() : nullptr;
}
// Every level that is a file, as it was saved last: the player's own, and the game's runs.
inline std::vector<std::shared_ptr<OwnLevel>> fileLevels() {
    std::vector<std::shared_ptr<OwnLevel>> all = ownLevels();
    for (const auto& [id, run] : runFiles()) all.push_back(run.newest);
    return all;
}
// What was read from a level's file as it was saved last, for a level of the player's own and for a run of the game's that is a file.
inline const OwnLevel* fileLevel(CourseId id) {
    if (isOwn(id)) return ownLevel(id);
    const auto at = runFiles().find(int(id));
    return at == runFiles().end() ? nullptr : at->second.newest.get();
}
// And what the hill was made from: while the newest file has a mistake in it, a run of the game's keeps the one before.
inline const OwnLevel* riddenLevel(CourseId id) {
    if (isOwn(id)) return ownLevel(id);
    const auto at = runFiles().find(int(id));
    return at == runFiles().end() ? nullptr : at->second.ridden.get();
}
// Whether there is such a level, and it can be ridden.
inline bool standing(CourseId id) {
    if (const OwnLevel* own = ownLevel(id)) return own->good();
    for (const Level& l : levels) if (l.id == id) return true;
    for (const Level& l : resting) if (l.id == id) return true;
    return false;
}
inline const Level& levelOf(CourseId id) {
    if (const OwnLevel* own = ownLevel(id)) return own->level;  // its name and key are there even when the rest can't be read
    if (const auto at = runFiles().find(int(id)); at != runFiles().end() && at->second.ridden) return at->second.ridden->level;
    for (const Level& l : levels) if (l.id == id) return l;
    for (const Level& l : resting) if (l.id == id) return l;
    return levels[0];
}

// The one mountain everybody rides. Give it BoardSim/data/mountain.bin before choosing its course;
// without that it is bare.
inline Mountain& unreadyMountain() {  // only for whoever reads that file away from the main thread
    static Mountain mountain;
    return mountain;
}
// Such a host puts a wait for its reading here, so that nobody sees half a mountain.
inline std::function<void()>& mountainReady() {
    static std::function<void()> wait;
    return wait;
}
inline Mountain& theMountain() {
    if (mountainReady()) mountainReady()();
    return unreadyMountain();
}

// A number from 0 to 1, the same every time for the same two.
inline double sameChance(int a, int b) {
    unsigned h = unsigned(a) * 374761393u + unsigned(b) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h = (h ^ (h >> 16)) * 2246822519u;
    return double((h ^ (h >> 15)) >> 8) / 16777216.0;
}
inline double sameNoise(double x, double y) {  // 0 to 1, smooth, about one hill per unit
    const auto smooth = [](double t) { return t * t * (3 - 2 * t); };
    const double i = std::floor(x), j = std::floor(y), u = smooth(x - i), v = smooth(y - j);
    const auto at = [&](int a, int b) { return sameChance(int(i) + a + 5000, int(j) + b + 9000); };
    return (at(0, 0) * (1 - u) + at(1, 0) * u) * (1 - v) + (at(0, 1) * (1 - u) + at(1, 1) * u) * v;
}
// The roll of snow that the wind has built out over the edge of a tall cliff (Ledge::crag), from the snow it grew from round to under the edge:
// how far past the edge and how far above it, for a size of 1. Nothing rides on it, but it hides who falls past it. `nth`: which ledge of the course, from 1.
inline constexpr int rollRound = 11;
inline constexpr double rollShape[rollRound][2] = {{-3.0, -0.06}, {-1.6, 0.05}, {-0.4, 0.09}, {0.4, 0.05}, {0.95, -0.14}, {1.35, -0.45}, {1.5, -0.85}, {1.35, -1.25}, {0.9, -1.55}, {0.35, -1.6}, {-0.2, -1.4}};
// The rock under it: how far past the edge it may reach at a height of `t`, 0 at its foot and 1 at the top. The layers and blocks that the drawing adds
// stand out by up to `cliffBlocks` more.
inline constexpr double cliffBlocks = 1.25;
inline double cliffLumps(int nth, double y, double k) { return sameNoise(y / 2.6, k * 0.9 + 200 + 11 * nth); }
inline double cliffReach(const Ledge& e, int nth, double y, double t) { return (1 - t) * (0.15 + 0.16 * e.height * (0.75 + 0.6 * cliffLumps(nth, y * 0.6, 7 + 1.5 * t))); }
inline double rollSize(const Ledge& e, int nth, double y) {
    const double t = std::max(0.0, std::min(1.0, 1.4 * e.tall(y) / e.height));
    return std::min(1.15, e.tall(y) / 4.5) * t * t * (3 - 2 * t) * (0.45 + 0.45 * cliffLumps(nth, y * 0.5, 60));
}
// The tree drawn for a course's trunk, counted from 1: its size against the model, and its kind as in Tree.
struct TrunkLook { double size; int kind; };
inline TrunkLook lookOfTrunk(int i) {
    const double luck = sameChance(i, 950);
    return {0.85 + 0.35 * sameChance(i, 952), luck > 0.955 ? 4 : luck > 0.8 ? 3 : int(3 * sameChance(i, 953))};
}

// One that folds is always a full-grown fir.
inline TrunkLook lookOfTrunk(int i, const Feature& f) {
    if (f.young) return {0.55 + 0.5 * sameChance(i, 954), 3};
    if (f.grown) return {1.5 + 0.35 * sameChance(i, 954), 1};
    return f.snap < 0 ? lookOfTrunk(i) : TrunkLook{1.0, f.snap % 3};
}
// What lies across the way of it: how long, and how wide at the thick end, m.
struct Crown { double tall, wide; };

class Course {
public:
    CourseId id;
    double halfWidth;                 // nothing solid stands further out than this
    double length;                    // the finish line
    double startY;
    std::vector<Feature> features;
    std::vector<Section> sections;    // in order down the hill
    std::vector<Pole> poles;
    std::vector<Dye> dyes;  // lines painted on the snow. `dyeShape` in FeaturePaint.h has their shape
    Mountain* mountain = nullptr;     // set for the open mountain, which then gives all the ground
    Paths paths;                      // snow that is not part of the hill
    Meshes models;                    // and pieces from 3D model files
    Folding fold;                     // land that bends as it is ridden

    explicit Course(CourseId which, double steepness = 1) : Course(which, levelOf(standing(which) ? which : levels[0].id).layout(), steepness) {}
    // One that isn't in the list, or for another thread than the one that changes the list.
    Course(CourseId which, Layout made, double steepness) : id(which), l_(std::move(made)), steepness_(steepness) {
        if (which == CourseId::Mountain) mountain = &theMountain();
        length = l_.length;
        halfWidth = l_.side;
        if (l_.tread > 0) dig_.bigTurns(l_.tread);
        run_.push_back({l_.line, l_.carved, l_.kicker, l_.pieces, surfaces::groomed});
        for (const Way& w : l_.ways) if (w.carved) { const double from = parts(w); run_.push_back({w.line, {{from - 4, 0}, {from + 16, 1}}, w.kicker, w.pieces, w.snow}); }
        for (const Way& w : l_.cuts) run_.push_back({w.line, {{w.x0, 0}, {w.x0 + 5, 1}, {w.x1 - 8, 1}, {w.x1, 0}}, 0, {}, w.snow});
        blown_.assign(l_.charges.size(), 1);  // paths are laid from the ground as it will be
        startY = l_.startY;
        features = l_.features;
        sections = l_.sections;
        // Height lost by each metre, so that the pitch can be in degrees.
        drop_.push_back(0);
        for (int i = 0; i < int(length) + 400; ++i) {
            const double a = fallAt(i), m = fallAt(i + 0.5), b = fallAt(i + 1);
            drop_.push_back(drop_.back() + (a + 4 * m + b) / 6);
        }
        for (const auto& r : l_.rivers) rivers_.emplace_back(r);
        for (const Bit& b : l_.bits) bits_.add(b);
        settle();
        lay();
        plant();
        roofs();
        show();
        if (l_.paths.empty() && !remote() && !mountain)  // no trees in the way of the lift
            features.erase(std::remove_if(features.begin(), features.end(), [this](const Feature& f) {
                const double x = (f.x0 + f.x1) / 2, y = (f.y0 + f.y1) / 2;
                return f.kind == Feature::Trunk && std::fabs(y - (halfWidth - 3 - (liftTop() - halfWidth + 3) * (x - length - 46) / (length + 66))) < 5;
            }), features.end());
        for (Path p : l_.paths) { p.from.z += bare(p.from.x, p.from.y); paths.add(p); }
        for (const PlacedModel& p : l_.models) if (p.shape) {
            int next = -1;  // the charge that its objects called "before" and "after" go by
            for (size_t i = 0; i < l_.charges.size(); ++i) if (next < 0 || std::hypot(l_.charges[i].x - p.x, l_.charges[i].y - p.y) < std::hypot(l_.charges[size_t(next)].x - p.x, l_.charges[size_t(next)].y - p.y)) next = int(i);
            models.add(p, bare(p.x, p.y), next);
        }
        models.done();
        if (!models.empty()) features.erase(std::remove_if(features.begin(), features.end(), [&](const Feature& f) {
            const Vec3 foot{(f.x0 + f.x1) / 2, (f.y0 + f.y1) / 2, bare((f.x0 + f.x1) / 2, (f.y0 + f.y1) / 2)};
            if ((f.kind != Feature::Trunk && f.kind != Feature::Boulder) || !models.about(foot, 14)) return false;
            if (models.cutAt(foot)) return true;
            for (double up : {1.0, 4.0, 7.0}) if (models.closest(foot + Vec3{0, 0, up}, 3.5).tri >= 0) return true;
            return false;
        }), features.end());
        wall();
        // No tree stands up through one.
        if (!paths.empty()) features.erase(std::remove_if(features.begin(), features.end(), [&](const Feature& f) {
            if (f.kind != Feature::Trunk) return false;
            const double x = (f.x0 + f.x1) / 2, y = (f.y0 + f.y1) / 2, foot = bare(x, y);
            for (size_t p = 0; p < paths.count(); ++p) for (double s = 0; s < paths.lengthOf(p); s += 2) {
                Vec3 at, along, right, up;
                paths.frameAt(p, s, at, along, right, up);
                if (std::hypot(at.x - x, at.y - y) < 11 && at.z > foot - 3 && at.z < foot + 12) return true;
            }
            return false;
        }), features.end());
        for (const Charge& c : l_.charges)
            features.erase(std::remove_if(features.begin(), features.end(), [&](const Feature& f) { return f.kind == Feature::Trunk && c.covers((f.x0 + f.x1) / 2, (f.y0 + f.y1) / 2); }), features.end());
        // Nor over a cavern, or in the cut that leads out of it.
        if (const Cavern& c = l_.cavern; c.any()) features.erase(std::remove_if(features.begin(), features.end(), [&](const Feature& f) {
            const double x = (f.x0 + f.x1) / 2, y = (f.y0 + f.y1) / 2;
            return f.kind == Feature::Trunk && x > c.x0 && x < c.x2 && std::fabs(y - l_.line(x)) < l_.half(x) + c.wall + 0.6 + (x < c.x1 + 4 ? 6 : 0);
        }), features.end());
        // Nor on the face of a wall that comes up, or right at its lip.
        if (!l_.heaves.empty()) features.erase(std::remove_if(features.begin(), features.end(), [&](const Feature& f) {
            const double w = walled((f.x0 + f.x1) / 2, (f.y0 + f.y1) / 2);
            return (f.kind == Feature::Trunk || f.kind == Feature::Boulder) && w > 0.1;
        }), features.end());
        for (size_t i = 0; i < l_.snaps.size(); ++i) {
            const Snap& t = l_.snaps[i];
            const double end = t.y + (t.side > 0 ? 1 : -1) * 0.92 * crown(i).tall;
            const Feature lies{Feature::Fallen, t.x - 0.55, t.x + 0.55, std::min(t.y, end), std::max(t.y, end), t.high + 0.9, surfaces::rock, 0, int(i)};
            features.erase(std::remove_if(features.begin(), features.end(), [&](const Feature& f) { return f.kind == Feature::Trunk && f.x1 > lies.x0 - 1.5 && f.x0 < lies.x1 + 1.5 && f.y1 > lies.y0 - 1.5 && f.y0 < lies.y1 + 1; }), features.end());
            features.push_back({Feature::Trunk, t.x - 0.3, t.x + 0.3, t.y - 0.3, t.y + 0.3, 6, surfaces::rock, 0, int(i)});
            features.push_back(lies);
        }
        // The lift beside the run, or over it. The snow past the finish leads down to it.
        const auto snow = [this](double x, double y) { return bare(x, y); };
        if (!mountain && !remote()) {
            const auto stand = [this](double x, double y) { return std::min(1.0, std::min(std::fabs(y - l_.line(x)), std::fabs(y - easiest(x)) + 1.5) / 7.5); };  // off the line, and off the lane through moguls
            if (!l_.paths.empty()) { lift_.emplace_back(length + 100, -halfWidth - 3, -20, -halfWidth - 3, -1, 5, 4, snow); lift_[0].open = false; }
            else if (l_.overhead == 0) lift_.emplace_back(length + 46, halfWidth - 3, -20, liftTop(), 1, 5, 4, snow);
            else {
                lift_.emplace_back(length + 46, halfWidth - 3, -20, liftTop(), 1, 5, 4, snow, stand, 7.2);
                for (const Lift::Tower& t : lift_[0].towers) features.push_back({Feature::Boulder, t.x - 0.4, t.x + 0.4, t.y - 0.4, t.y + 0.4, 3, surfaces::rock, 0, -1, false, false});  // Scenery draws them with the lift
            }
        }
        down_.assign(l_.snaps.size(), 0);
        rearm();
        openLandings();
        paintLines();
        for (size_t i = 0; i < features.size(); ++i)
            for (size_t b = bin(features[i].x0); b <= bin(features[i].x1); ++b) {
                if (bins_.size() <= b) bins_.resize(b + 1);
                bins_[b].push_back(int(i));
            }
        if (l_.cabin.x > 0) {
            cabin.there = true;
            const double y = l_.line(l_.cabin.x) + l_.cabin.y;
            cabin.at = {l_.cabin.x, y, bare(l_.cabin.x, y)};
            cabin.yaw = l_.cabin.yaw;
        }
        // The runs' trees stand close together, out of the wind.
        shapes_.cover(0, -halfWidth - 5, length + 80, halfWidth + 5);
        if (!mountain)
            for (const Feature& f : features) {
                const double x = (f.x0 + f.x1) / 2, y = (f.y0 + f.y1) / 2;
                if (f.kind == Feature::Trunk) shapes_.tree(x, y, 1.7, (f.x1 - f.x0) / 2, snowAt(x, y).depth, 0);
            }
        if (l_.photographers.empty()) for (const PhotoSpot& p : photo_spots::all) if (p.run == int(which)) l_.photographers.push_back(p.stands());
        fold.set(l_.folds, length, [this](double x) { const double y = l_.middle(x); return Vec3{x, y, bare(x, y)}; }, l_.heaves, l_.heaveHalf, l_.straight);
        fold.seaFrom = l_.seaFrom, fold.seaTo = l_.seaTo, fold.seaWash = l_.seaWash;
    }
    // How far a spot is from the edge of the nearest run or way, m. 0 on them.
    double offRuns(double x, double y) const {
        double least = std::max(0.0, std::fabs(y - l_.line(x)) - l_.half(x));
        for (const Way& w : l_.ways) if (x > w.x0 && x < w.x1) least = std::min(least, std::max(0.0, std::fabs(y - w.line(x)) - w.half(x)));
        return least;
    }
    double liftTop() const { return l_.overhead != 0 ? l_.overhead : halfWidth + 5; }
    bool remote() const { return l_.remote || l_.treeless; }
    bool official() const { return l_.official(); }  // the crew paints lines on it
    bool treeless() const { return l_.treeless; }
    double frosted() const { return mountain ? 1 : l_.laden ? 2 : 0; }  // the look's Rimed: 1 for the trees near the mountain's summit, 2 for all of them, and thicker
    bool fatal() const { return l_.fatal; }
    const std::vector<Layout::Restart>& restarts() const { return l_.restarts; }
    const std::vector<Lift>& lifts() const { return mountain ? mountain->lifts : lift_; }

    // What a box or a rail stands on: the snow as it was before gaps were cut into it, so that metal can lead over one.
    double metalBase(double x, double y) const { return hill(x, y) + notched(x, y); }

    // The hill without its features. Where a path crosses it, the snow that is nearest to the ride; see `watch`.
    double hill(double x, double y) const {
        double z;
        return overlaps() && onPath(x, y, z) ? z : bare(x, y);
    }
    // Where paths cross, one spot on the map has snow at several heights. The functions of x and y answer for
    // the snow around here: the highest that is not over the rider's head. `beneath` keeps it up to date.
    void watch(const Vec3& at) const { watched_ = at.z; watching_ = true; }
    void lookAway() const { watching_ = false; }
    bool overlaps() const { return watching_ && !paths.empty(); }
    // The ground under something anywhere in space. Without paths it is `sample`, to the last bit.
    Ground under(const Vec3& at) const {
        if (!models.empty() && models.about(at, 3)) return byModel(at);
        if (paths.empty()) return onRoof(at) ? roof(at.x, at.y) : sample(at.x, at.y);
        const Ground on = sample(at.x, at.y);
        const Paths::Spot spot = paths.nearest(at);
        if (spot.path < 0) return on;
        const double over = dot(at - on.point, on.normal);
        // A cliff's face is near in a straight line and yet far overhead or underfoot. Riders high on a tunnel's wall ran into the one it comes out of.
        if (over < spot.high && over > -Paths::behind && !paths.inside(spot) && !dug(at.x, at.y)) return on;
        return {spot.normal, spot.point, paths.surface(spot), 0, true};
    }
    // Whether something is over the snow on top of a short tunnel (Bits.h) and not in it. The hill itself has only the tunnel's floor there.
    bool onRoof(const Vec3& at) const {
        const double over = roofOver(at.x, at.y);
        return over > 0 && at.z > bare(at.x, at.y) + 0.7 * over;
    }
    // How far the snow on such a roof, or on a cavern's, is over the ground there, or 0 where there is none.
    double roofOver(double x, double y) const {
        if (l_.cavern.roofed(x)) return sunk(x, y);
        double over = 0;
        return !bits_.empty() && bits_.roof(x, y, over) ? over : 0;
    }
    const Cavern& cavern() const { return l_.cavern; }
    // How far under the hill a spot in a cavern lies, or in the way in or out of it, m. The way in is not there until its lid has gone.
    double sunk(double x, double y) const {
        const Cavern& c = l_.cavern;
        if (x <= c.x0 || x >= c.x2) return 0;
        for (size_t i = 0; i < l_.charges.size(); ++i) if (l_.charges[i].lid > 0 && !blown_[i] && l_.charges[i].covers(x, y)) return 0;
        const double off = y - l_.line(x);
        return c.at(x, std::fabs(off) - l_.half(x), off > 0 ? 1 : -1);
    }
    // How far in under a cavern's roof somebody is, 0 to 1, over `soft` m at each end.
    double inside(const Vec3& at, double soft = 8) const {
        const Cavern& c = l_.cavern;
        return !c.roofed(at.x) || sunk(at.x, at.y) < 1 || onRoof(at) ? 0 : ease(std::min(at.x - c.mouth(), c.x1 - at.x) / soft);
    }
    Ground roof(double x, double y) const {
        const auto top = [&](double px, double py) { return bare(px, py) + roofOver(px, py); };
        const double e = 0.02, dx = (top(x + e, y) - top(x - e, y)) / (2 * e), dy = (top(x, y + e) - top(x, y - e)) / (2 * e), k = 1 / std::sqrt(1 + dx * dx + dy * dy);
        return {{-dx * k, -dy * k, k}, {x, y, top(x, y)}, surfaces::groomed};
    }
    // The same for the ride itself, which everything else here is then seen from.
    Ground beneath(const Vec3& at) const {
        if (!models.empty() && models.about(at, 4)) return along(at, {0, 0, 1});
        if (paths.empty()) return under(at);
        watch(at);
        const Ground g = under(at);
        paths.follow(paths.nearest(at));
        return g;
    }
    // Whether snow may lie overhead or on end here: a height by x and y doesn't say then what somebody is on, and `under` does.
    bool spatial() const { return !paths.empty() || !models.empty(); }
    // The ground that somebody finds who looks for it along `up`, on models or the hill, whichever is higher.
    Ground along(const Vec3& at, const Vec3& up) const {
        const Meshes::Hit h = models.ray(at + up * Meshes::reach, up * -1.0, 60);
        const double model = h.tri < 0 ? -1e9 : h.front ? Meshes::reach - h.away : Meshes::reach;  // inside one it is a wall
        const Ground hill = onRoof(at) ? roof(at.x, at.y) : sample(at.x, at.y);
        const double square = dot(up, hill.normal), snow = square > 0.2 && !undug(at + up * 0.5) ? dot(hill.point - at, hill.normal) / square : -1e9;
        if (h.tri < 0 || (snow > model && snow > -1e8)) {
            if (snow > -1e8) return hill;
            // Nothing at all: a hole that somebody forgot to put a floor in.
            Ground none = hill;
            none.normal = up; none.point = at - up * 50.0; none.apart = true;
            return none;
        }
        return onModel(h.tri, at + up * model, h.front ? h.n : up, hill);
    }
    // Whether the hill was taken away for a model there: what is under its snow, or above a spot where that is gone.
    // Where a model is no way down for somebody who just rides along: walls, low roofs, deep holes. For Pilot.h, as boulders.
    const std::vector<Feature>& walls() const { return walls_; }
    bool undug(const Vec3& at) const { return models.digsAbout(at.x, at.y, 0) && (models.cutAt(at) || models.cutAt({at.x, at.y, bare(at.x, at.y)})); }
    bool keepsTracks(const Vec3& at) const {
        if (!models.empty() && models.about(at, 1) && under(at).apart) return false;
        if (paths.empty()) return sample(at.x, at.y).surface.loose > 0;  // nothing stays on a steep wall
        const Paths::Spot on = paths.nearest(at);
        return on.path < 0 || on.high > 1 || paths.keepsTracks(on);
    }
    // How far the snow at a spot stands out over it, along the way `n` that the snow faces nearby.
    double rise(const Vec3& at, const Vec3& n) const {
        if (!models.empty() && models.about(at, 3)) {
            const Ground there = along(at, n);
            const Meshes::Hit roof = models.ray(there.point + n * 0.25, n, Meshes::headRoom - 0.25);  // too low to get in under, even crouching
            return roof.tri >= 0 && roof.front && dot(roof.n, n) < -0.3 ? Meshes::reach : dot(there.point - at, n);
        }
        if (paths.empty()) return height(at.x, at.y) - at.z;
        const Ground there = under(at);
        const double gap = dot(at - there.point, there.normal);
        return gap > 1 ? -gap : dot(there.point - at, n);  // past the edge of a path there is nothing to run into
    }
    // Where the hill was dug away to let a path through.
    bool dug(double x, double y) const {
        for (size_t i = 0; i < l_.charges.size(); ++i) if (!blown_[i] && l_.charges[i].through > 0 && l_.charges[i].covers(x, y)) return false;
        return (!paths.empty() && paths.open({x, y, bare(x, y)})) || (models.digsAbout(x, y, 0) && models.cutAt({x, y, bare(x, y)}));
    }

    // Dynamite, and what it has done so far. Only Blasts.h sets it off, so that the ground changes in one place.
    const std::vector<Charge>& charges() const { return l_.charges; }
    bool blown(size_t i) const { return blown_[i] != 0; }
    void blow(size_t i) { blown_[i] = 1; models.blow(i, true); }
    int blows() const { return int(std::count(blown_.begin(), blown_.end(), char(1))); }
    void rearm() { std::fill(blown_.begin(), blown_.end(), char(0)); for (size_t i = 0; i < blown_.size(); ++i) models.blow(i, false); }

    // Trees that fold, and which of them lie. Only Snaps.h lays them down.
    const std::vector<Snap>& snaps() const { return l_.snaps; }
    const std::vector<Trace>& traces() const { return l_.traces; }
    const std::vector<Fold>& folds() const { return l_.folds; }
    bool down(size_t i) const { return down_[i] != 0; }
    void lay(size_t i, bool down) const { down_[i] = down; }
    Crown crown(size_t i) const {
        static constexpr Crown all[] = {{9.0, 1.7}, {8.4, 1.3}, {7.4, 2.0}};  // the firs of Scenery.h
        return {all[i % 3].tall - l_.snaps[i].high, all[i % 3].wide};
    }
    // Whether a spot lies where its crown comes down, or within `room` m of that.
    bool under(size_t i, double x, double y, double room) const {
        const Snap& t = l_.snaps[i];
        const double out = (y - t.y) * (t.side > 0 ? 1 : -1);
        return std::fabs(x - t.x) < 0.55 + room && out > -room && out < crown(i).tall + room;
    }

    // The hill as it is left between the paths, for a host to draw: squares of `step`, cut finely along the edges of what was dug away.
    // Where there is dynamite it leaves a gap, for `chargePiece`.
    Paths::Sheet hillPiece(double x0, double x1, double y0, double y1, double step) const {
        const int nx = std::max(1, int(std::ceil((x1 - x0) / step))), ny = std::max(1, int(std::ceil((y1 - y0) / step)));
        // Its squares have to be those of `chargePiece`, or strips of light show beside a blast. Then it may reach a little past y1.
        const bool blasted = !l_.charges.empty();
        const double wx = blasted ? step : (x1 - x0) / nx, wy = blasted ? step : (y1 - y0) / ny;
        return piece(x0, wx, nx, y0, wy, ny, step, [&](double x, double y) {
            for (const Charge& c : l_.charges) if (c.covers(x, y)) return true;
            return false;
        }, [this](double x, double y) { return bare(x, y); });
    }
    // The gap round a charge, before or after it goes off. Both are made at the start, and the host shows one of them.
    // x0, y0 and step are those of the hill's pieces, whose squares have to meet.
    Paths::Sheet chargePiece(size_t i, bool after, double x0, double y0, double step) const {
        const Charge& c = l_.charges[i];
        const auto first = [&](double middle, double from) { return std::floor((middle - c.reach() - from) / step - 0.5) + 1; };  // the squares whose middle it covers
        const double fx = first(c.x, x0), fy = first(c.y, y0);
        int nx = 0, ny = 0;
        while (std::fabs(x0 + (fx + nx + 0.5) * step - c.x) < c.reach()) ++nx;
        while (std::fabs(y0 + (fy + ny + 0.5) * step - c.y) < c.reach()) ++ny;
        const int fine = std::max(1, int(std::ceil(step / 0.27)));
        const double left = x0 + fx * step, low = y0 + fy * step, right = left + nx * step, high = low + ny * step, w = step / fine;
        const char was = blown_[i];
        blown_[i] = after;
        // Along its own edge it is as coarse as the hill beside it, or light shows through between them.
        const auto even = [&](double x, double y) {
            const bool endX = x < left + 1e-6 || x > right - 1e-6, endY = y < low + 1e-6 || y > high - 1e-6;
            if (!endX && !endY) return bare(x, y);
            const double t = endX ? (y - low) / step : (x - left) / step, k = std::floor(t + 1e-6), part = std::max(0.0, t - k);
            const auto at = [&](double n) { return endX ? bare(x, low + n * step) : bare(left + n * step, y); };
            return part < 1e-6 ? at(k) : at(k) * (1 - part) + at(k + 1) * part;
        };
        Paths::Sheet to = piece(left, w, nx * fine, low, w, ny * fine, w, [](double, double) { return false; }, even);
        blown_[i] = was;
        return to;
    }

    // Whether a spot is down in the hole that a charge has left right across the run, lower than anybody rides out of.
    bool inHole(size_t i, const Vec3& p) const {
        const Charge& c = l_.charges[i];
        if (!blown(i) || std::fabs(p.x - c.x) > 0.7 * c.radius || !c.covers(p.x, p.y)) return false;
        // The hill as it was, from above the wave to below the hole. The middle won't do, since toward the sides it isn't as deep.
        const double above = c.radius + Charge::runUp + 1, below = 1.6 * c.radius, from = bare(c.x - above, p.y), to = bare(c.x + below, p.y);
        return p.z < from + (to - from) * (p.x - c.x + above) / (above + below) - 0.6 * c.depth;
    }

    // The hill alone, whatever crosses it.
    double bare(double x, double y) const {
        if (mountain) return mountain->hill(x, y);
        double z = -dropTo(x) - l_.tilt(x) * (y - l_.route(x)) + rim(y > 0 ? y - terrace(x, y) : y);
        if (const double dug = l_.cut(x); dug > 0) z += dug * levelled(x, y);
        z += l_.banked(x, y - l_.line(x) - l_.wall(x)).up;
        if (l_.bowl(x) > 0) z -= l_.banked(x, -l_.wall(x)).up;
        const Dug d = dugAt(x, y);
        if (d.hold > 0) z += d.hold * d.height - (d.trodden > 0 ? d.trodden * laidAt(x, y, nullptr).depth : 0);
        if (!uneven_.empty()) z += natural(x, y);
        if (!rolls_.empty()) z += rolled(x, y);
        const double chop = l_.chop(x);
        if (chop != 0) z += chop * std::sin(x * 0.55 + 1.3 * std::sin(y * 0.21)) * std::cos(y * 0.33);
        for (const Rollers& r : l_.rollers) z += r.at(x, y);
        for (const Mound& m : l_.mounds) z += m.at(x, y);
        for (const Moguls& m : l_.moguls) z += stands(m, x, y - l_.route(x));
        if (!l_.ribs.empty()) z += Rib::all(l_.ribs, x, y - l_.route(x));
        if (!l_.pillows.empty()) z += Pillow::all(l_.pillows, x, y).up;
        for (const Ledge& e : l_.ledges) z += stands(e, x, y);
        if (!bits_.empty()) z += bits_.height(x, y);
        double top = 0;  // where the sides of two meet they are one pile of snow, as high as the higher
        for (const Table& t : l_.tables) top = std::max(top, stands(t, x, y));
        double over = 0;
        for (const FlowJump& j : l_.jumps) over += stands(j, x, y);
        z += top > 0 && over > 0 ? std::max(top, over) : top + over;
        double piped = 0;
        for (const Pipe& p : l_.pipes) piped = std::max(piped, stands(p, x, y));  // two side by side share one level ridge
        z += piped;
        for (const Quarter& q : l_.quarters) z += q.at(x, y - l_.route(x));
        const double heap = l_.heaped(x);
        if (heap != 0) z += heap;
        if (!l_.heaves.empty()) z += heaved(x, y);
        for (const Brink& b : l_.brinks) z -= b.deep * drops(b, x, y);
        z -= notched(x, y);
        if (!l_.cracks.empty()) z += heavedUp(x, y);
        for (size_t i = 0; i < l_.charges.size(); ++i) if (blown_[i] && l_.charges[i].lid <= 0 && l_.charges[i].covers(x, y)) z = blasted(l_.charges[i], x, y, z, heap);
        if (l_.cavern.any()) z -= sunk(x, y);
        for (const RiverBed& r : rivers_) if (const RiverBed::Spot s = r.at(x, y); s.out < s.half + s.bank) z += RiverBed::sunk(s) * (l_.trench > 0 ? -s.deep : -dropTo(s.x) * RiverBed::level - dropTo(x) * (1 - RiverBed::level) - s.deep - z);
        if (x > length && l_.paths.empty()) z -= 0.09 * ease((x - length - 4) / 26) * (y > halfWidth - 13 ? halfWidth - 13 + 8 * (1 - std::exp(-(y - halfWidth + 13) / 8)) : y < 5 - halfWidth ? 5 - halfWidth : y) - 0.09 * ease((x - length - 4) / 26) * l_.route(length);  // measured from where the run ends
        return z + shapes_.at(x, y) * (1 - d.trodden) + (swell.high != 0 ? swell.at(x, y) : 0);  // no tree digs its well into snow that riders pack
    }
    // The ribs and swells of Layout::wild. A run has them as they come; in the woods beside it they are taller.
    double natural(double x, double y) const {
        // Between three metres at a time and not two, or the snow would have a fold at every whole metre.
        const double at = std::max(0.51, std::min(x, double(uneven_.size()) - 1.51)), middle = std::floor(at + 0.5), t = at - middle;
        const Uneven* u = &uneven_[size_t(middle)];
        const double before = 0.5 * (0.5 - t) * (0.5 - t), after = 0.5 * (0.5 + t) * (0.5 + t), here = 1 - before - after;
        const double across = before * u[-1].across + here * u[0].across + after * u[1].across, along = before * u[-1].along + here * u[0].along + after * u[1].along;
        if (across == 0 && along == 0) return 0;
        const double off = y - l_.line(x), s = l_.wild.luck;
        const double beside = ease((std::fabs(off) - l_.half(x) - 2) / 18), felt = before * u[-1].felt + here * u[0].felt + after * u[1].felt;
        double more = 1 + 0.9 * beside;
        // The ways beside the run and the shelves under an open edge were made to be ridden as they are.
        for (const Way& w : l_.ways) if (x > w.x0 - 30 && x < w.x1 + 40) {
            const double there = ease((x - w.x0 + 30) / 30) * ease((w.x1 + 40 - x) / 30), clear = ease((std::fabs(y - w.line(x)) - w.half(x) - 5) / 12);
            more *= 1 - there * (1 - clear);
        }
        for (const Brink& e : l_.brinks) if (e.share(x) > 0) more *= 1 - ease(e.share(x) * 4) * ease((e.side * off - l_.half(x) + 4) / 8);
        return more * (across * (felt + (1 - felt) * beside) * (0.72 * std::sin(y / 15 + 1.5 * std::sin(x / 57 + s) + 2 * s) + 0.28 * std::sin(y / 7.1 + 1.1 * std::sin(x / 29 + 3 * s) + s))
                     + along * (0.70 * std::sin(x / 19 + 1.2 * std::sin(y / 17 + 2 * s) + 1.3 * std::sin(x / 83 + s)) + 0.30 * std::sin(x / 8.7 + 1.5 * std::sin(y / 11 + s) + 3 * s)));
    }
    // How much of a wall somebody is on that has come up beside the run, from its foot to its lip, 0 to 1.
    double walled(double x, double y) const {
        double w = 0;
        for (const Heave& h : l_.heaves) w += h.wall(x);
        if (w == 0) return 0;
        const double out = (y - l_.middle(x)) * (w < 0 ? -1 : 1);
        return std::fabs(w) * ease((out - Heave::wallFoot(l_.heaveHalf)) / 1.5) * (1 - ease((out - l_.heaveHalf - 1) / 1.5));
    }
    double heaved(double x, double y) const {
        const Folding::Lift h = Folding::lifted(l_.heaves, x);
        double z = h.up == 0 && h.lean == 0 && h.wall == 0 ? 0 : h.at(y - l_.middle(x), l_.heaveHalf);
        for (const Heave& s : l_.heaves) if (s.sharp && x > s.up.first() && x < s.up.last()) z += s.up(x) * s.across(y - l_.middle(x));
        return z;
    }
    // How much higher the snow lies where the run crosses a hillside, for it to be level from edge to edge: filled up on
    // its low side and cut away on its high one, as a cat leaves it.
    double levelled(double x, double y) const {
        const double out = y - l_.line(x), t = (l_.route(x + 1) - l_.route(x - 1)) / 2, in = 1 - ease((std::fabs(out) - l_.half(x)) / (l_.shelf > 0 ? l_.shelf : l_.trench > 0 ? 30 : 14));
        return in <= 0 || t == 0 ? 0 : in * (dropTo(x) - dropTo(x + out * t / (1 + t * t)));
    }
    // How far down an open edge a spot is, 0 to 1.
    double drops(const Brink& b, double x, double y) const {
        const double k = b.share(x);
        return k <= 0 ? 0 : k * ease((b.side * (y - l_.line(x)) - l_.half(x) - b.off) / b.faceAt(x));
    }
    // How far down a cut across the run a spot is, 0 to 1.
    double cuts(const Notch& n, double x, double y) const {
        if (x < n.x - 1 || x > n.x + n.gap + 2) return 0;
        const double in = ease((x - n.from(y)) / Notch::wall) * ease((n.to(y) - x) / Notch::wall);
        const double off = y - l_.line(x), open = n.broad > 0 ? ease((std::fabs(off - n.bridge) - n.broad) / Notch::wall) : 1;
        return in <= 0 ? 0 : in * open * (1 - ease((std::fabs(off) - l_.half(x) - 3) / n.past));
    }
    // And down a crack, 0 to 1.
    double cracked(const Crack& k, double x, double y) const {
        if (x < k.x - std::fabs(k.lean) - 2 || x > k.x + k.gap + std::fabs(k.lean) + 3) return 0;
        const double across = y - l_.line(x) - k.off;
        if (std::fabs(across) >= k.half) return 0;
        return ease((x - k.from(across)) / Crack::wall) * ease((k.to(across) - x) / Crack::wall);
    }
    // What the snow does beside one: above it, it has sunk toward the edge, and below it stands up in a lip. On a steep face that is all that lets anybody see the black of it from far enough off.
    double heavedUp(double x, double y) const {
        double up = 0;
        for (const Crack& k : l_.cracks) {
            if (x < k.x - std::fabs(k.lean) - 6 || x > k.x + k.gap + std::fabs(k.lean) + 12) continue;
            const double a = y - l_.line(x) - k.off, much = std::min(1.0, 1.5 * k.open(a));
            if (much <= 0) continue;
            const double above = k.from(a) - x, past = x - k.to(a);
            if (past > -Crack::wall) up = std::max(up, k.lip * much * (past < 0 ? ease(1 + past / Crack::wall) : 1 - ease(past / 10)));
            else if (above < 5) up = std::min(up, -0.45 * much * (1 - ease(above / 5)));
        }
        return up;
    }
    // Whether somebody who rides down there from x0 to x1 comes within `room` m of one, to either side.
    bool crackAhead(double x0, double x1, double off, double room) const {
        return std::any_of(l_.cracks.begin(), l_.cracks.end(), [&](const Crack& k) { return k.x + k.gap > x0 && k.x < x1 && std::fabs(off - k.off) < k.half + room; });
    }
    // For somebody who wants to ride `off` m right of the line and has from..to to do it in: where to be at x instead, to get past the cracks. Each at the end that is nearer, if there is room.
    double pastCracks(double x, double off, double from, double to) const {
        for (const Crack& k : l_.cracks) if (x > k.x - 45 && x < k.x + 14 && std::fabs(off - k.off) < k.half + 2.5) {
            const double left = k.off - k.half - 2.5, right = k.off + k.half + 2.5, aim = right > to || (left >= from && off < k.off) ? left : right;
            off += (aim - off) * ease((x - k.x + 45) / 32) * ease((k.x + 14 - x) / 8);
        }
        return off;
    }
    const std::vector<Crack>& cracks() const { return l_.cracks; }
    double notched(double x, double y) const {  // m that the gaps take away there
        double deep = 0;
        for (const Notch& n : l_.notches) deep += n.deep * cuts(n, x, y);
        for (const Crack& k : l_.cracks) deep = std::max(deep, k.deep * cracked(k, x, y));
        return deep;
    }
    bool inNotch(double x, double y) const {  // or hanging on its far edge
        return std::any_of(l_.notches.begin(), l_.notches.end(), [&](const Notch& n) { return x > n.from(y) && x < n.to(y) + 0.6 && cuts(n, (n.from(y) + n.to(y)) / 2, y) > 0.1; })
            || std::any_of(l_.cracks.begin(), l_.cracks.end(), [&](const Crack& k) { const double a = y - l_.line(x) - k.off; return k.open(a) > 0.2 && x > k.from(a) && x < k.to(a) + 0.6; });
    }
    double bitAt(double x, double y) const { const Bits& b = mountain ? mountain->bits : bits_; return b.empty() ? 0 : b.height(x, y); }  // how much of the hill is one of them
    const std::vector<Bit>& bits() const { return mountain ? mountain->bits.all() : bits_.all(); }
    const std::vector<Mound>& mounds() const { return l_.mounds; }
    const std::vector<Brink>& brinks() const { return l_.brinks; }
    const std::vector<Notch>& notches() const { return l_.notches; }
    // How far a spot lies under the run that it fell from, m, or 0 where nobody is lost. See Lost.h.
    double under(double x, double y, double z) const {
        double gone = 0;
        for (const Brink& b : l_.brinks) if (b.lost) gone += b.deep * drops(b, x, y);
        gone += notched(x, y);
        // Or through a hole that was made in the hill and given no floor.
        if (gone < 1 && models.digsAbout(x, y, 0) && z < bare(x, y) - 5 && models.ray({x, y, z + 1}, {0, 0, -1}, 60).tri < 0 && undug({x, y, z})) return bare(x, y) - z;
        return gone < 1 ? 0 : std::max(0.0, bare(x, y) + gone - z);
    }
    const std::vector<Sight>& sights() const { return l_.sights; }
    const std::vector<Photographer>& photographers() const { return l_.photographers; }
    double acrossAt(const Sight& s) const { return l_.line(s.x) + s.off; }
    const std::vector<RiverBed>& rivers() const { return rivers_; }
    bool inRiver(double x, double y, double room = 0) const {  // the banks count, and `room` m beside them
        return std::any_of(rivers_.begin(), rivers_.end(), [&](const RiverBed& r) { const RiverBed::Spot s = r.at(x, y); return s.out < s.half + s.bank + room; });
    }

    // Snow that heaves up for a moment and lies down again, for a scene. Nothing else about the hill ever moves, so a host
    // draws a sheet over this spot for as long as `high` isn't 0. Only the scene that uses it sets it, between two steps.
    struct Swell {
        double x = 0, y = 0, high = 0;       // the middle, and m above the snow there. Never below it
        double length = 2.4, width = 5.5;    // m from the middle to where it ends, down the hill and across
        double at(double px, double py) const {
            const double u = (px - x) / length, v = (py - y) / width, d = u * u + v * v;
            return d < 1 ? high * (1 - d) * (1 - d) : 0;
        }
    };
    mutable Swell swell;
    mutable Slide slide;  // an avalanche on its way down, while a mission has one. Like the swell, only that mission moves it
    struct Burial { bool on = false; Vec3 at; double open = 0; };  // somebody lies under what an avalanche left, and how far they have been dug out, 0 to 1
    mutable Burial burial;
    mutable Gem gem;  // the same goes for this: only a mission sets it
    mutable Cabin cabin;
    mutable Moments moments;  // between people, animals and the lift
    mutable double ahead = -1e9;  // how far down whoever is first of a party has come, for what has to be out of their way too. A mission sets it
    const std::vector<Heave>& heaves() const { return l_.heaves; }

    double trackCentre(double x) const { return l_.line(x); }  // middle of the ridden line
    double trackHalf(double x) const { return l_.half(x); }    // half its width
    // Where the floor of the run has broken away beside a wall (a lost Brink that begins inside the run), how far to the right of the middle the way goes: up on the wall.
    double dodge(double x) const {
        double most = 0;
        for (const Brink& b : l_.brinks) if (b.lost && b.off < -1 && x > b.x0 - 32 && x < b.x1 + 36) {
            const double to = -b.side * (l_.heaveHalf - 3) * ease((x - b.x0 + 32) / 26) * ease((b.x1 + 36 - x) / 26);
            if (std::fabs(to) > std::fabs(most)) most = to;
        }
        return most;
    }
    const std::vector<FlowJump>& jumps() const { return l_.jumps; }  // those that land downhill
    double kicker() const { return l_.kicker; }                // where a carved run ends in one, or 0
    const std::vector<Piece>& pieces() const { return l_.pieces; }  // what goes up and down along it
    const std::vector<Ledge>& ledges() const { return l_.ledges; }
    const std::vector<Pillow>& pillows() const { return l_.pillows; }
    // Steepness along the line without banks and bumps, degrees.
    double pitchAt(double x) const { return std::atan(fallAt(x)) * 57.29578; }

    const Section* sectionAt(double x) const {
        const Section* found = nullptr;
        for (const Section& s : sections) if (s.x <= x) found = &s;
        return found;
    }

    const std::vector<Table>& tables() const { return l_.tables; }
    // Topmost feature at a spot, or -1.
    int featureAt(double x, double y) const {
        int found = -1;
        if (x < 0 || bin(x) >= bins_.size()) return found;
        for (int i : bins_[bin(x)]) {
            const Feature& f = features[size_t(i)];
            if (x < f.x0 || x > f.x1 || y < f.y0 || y > f.y1 || (f.kind == Feature::Fallen && !down_[size_t(f.snap)]) || !f.covers(x, y)) continue;
            if (above(f, x, y) > 0 && (found < 0 || above(f, x, y) > above(features[size_t(found)], x, y))) found = i;
        }
        return found;
    }

    // Tells visit(x, y, half its width) of every trunk with its middle within `reach` of a spot.
    template <class Visit>
    void trunksNear(double x, double y, double reach, const Visit& visit) const {
        if (mountain) { mountain->trunksNear(x, y, reach, visit); return; }
        for (size_t b = bin(x - reach); b <= bin(x + reach) && b < bins_.size(); ++b)
            for (int i : bins_[b]) {
                const Feature& f = features[size_t(i)];
                const double tx = (f.x0 + f.x1) / 2, ty = (f.y0 + f.y1) / 2;
                if (f.kind == Feature::Trunk && bin(tx) == b && std::hypot(tx - x, ty - y) < reach) visit(tx, ty, (f.x1 - f.x0) / 2);
            }
    }
    // Whether nothing stands on the snow within `room` metres of a spot.
    bool clear(double x, double y, double room) const {
        if (mountain) return mountain->clear(x, y, room);
        for (const Feature& f : features) if (x > f.x0 - room && x < f.x1 + room && y > f.y0 - room && y < f.y1 + room) return false;
        for (const Pole& p : poles) if (std::hypot(p.x - x, p.y - y) < room) return false;
        return true;
    }

    double height(double x, double y) const {
        double z;
        if (overlaps() && onPath(x, y, z)) return z;
        return mountain ? mountain->height(x, y) : heightOn(featureAt(x, y), x, y) + beamAt(x, y);
    }
    // The top of the snow that tracks are drawn in: the hill, and the jumps built on it but for their last 10 cm,
    // where the sides that a host draws come down.
    double snowTop(double x, double y) const {
        const int f = mountain ? -1 : featureAt(x, y);
        if (f < 0) return bare(x, y);
        const Feature& shape = features[size_t(f)];
        const bool snow = shape.kind == Feature::Ramp || shape.kind == Feature::Lead || shape.roof;
        return snow && x > shape.x0 + 0.1 && x < shape.x1 - 0.1 && y > shape.y0 + 0.1 && y < shape.y1 - 0.1 ? heightOn(f, x, y) : bare(x, y);
    }

    Surface surfaceAt(double x, double y) const {
        if (mountain) return mountain->surfaceAt(x, y);
        if (double z; overlaps() && onPath(x, y, z)) return under({x, y, z}).surface;
        const int f = featureAt(x, y);
        return f >= 0 ? features[size_t(f)].surface : beamAt(x, y) > 0 ? surfaces::wood : snowAt(x, y);
    }
    double beamAt(double x, double y) const { const Bit* log = bits_.empty() ? nullptr : bits_.beam(x, y); if (!log) return 0; double a, b; log->place(x, y, a, b); return log->stands(a); }  // a log to ride along
    // What a carved run makes of a spot.
    struct Dug { double height = 0, hold = 0, packed = 0, trodden = 0, near = 0, shown = 0; Surface snow = surfaces::groomed; };
    // The snow itself, whatever stands on it.
    Surface snowAt(double x, double y) const {
        if (mountain) return mountain->surfaceAt(x, y);
        const Dug d = dugAt(x, y);
        const Surface s = laidAt(x, y, d.packed > 0 ? &d : nullptr);
        for (const Ledge& e : l_.ledges) if (e.spill <= 0 && y > e.y0 && y < e.y1 && e.tall(y) > 0.4) if (const double past = x - e.lip(y); past > 0 && past < e.face()) return surfaces::rock;
        if (const Bit* b = bits_.hard(x, y)) return b->wooden() ? surfaces::wood : surfaces::rock;
        return s;
    }
    // The snow as it was laid, with what the riders of a carved run packed, or without.
    Surface laidAt(double x, double y, const Dug* run) const {
        Surface s = l_.snow;
        if (l_.besides > 0) s = mix(s, l_.beside, l_.besides * ease((std::fabs(y - l_.line(x)) - l_.half(x)) / 4 + 0.5));
        for (const Way& w : l_.ways) if (!w.carved && x > w.x0 && x < w.x1) {
            const double out = std::max(std::fabs(y - w.line(x)) - w.half(x), l_.half(x) - std::fabs(y - l_.line(x)));  // the line keeps its own snow
            if (out < 2.5) s = mix(s, w.snow, ease(0.5 - out / 5));
        }
        if (run) s = mix(s, run->snow, run->packed);
        if (!l_.ribs.empty()) s = mix(s, surfaces::deep, ease(Rib::all(l_.ribs, x, y - l_.route(x)) / 1.2));
        for (const RiverBed& r : rivers_) if (const double k = RiverBed::ice(r.at(x, y)); k > 0) s = mix(s, surfaces::ice(), k);
        for (const Pipe& p : l_.pipes) if (const double k = lines(p, x, y); k > 0) s = mix(s, surfaces::scraped(), k);
        if (!l_.heaves.empty()) if (const double k = walled(x, y); k > 0) s = mix(s, surfaces::firm, std::min(1.0, 2 * k));  // nothing loose stays on a wall
        const double across = l_.patches.empty() ? 0 : y - l_.route(x), bent = l_.patches.empty() ? 0 : y - l_.line(x);
        for (const Patch& p : l_.patches) if (const double k = cover(p, x, p.bends ? bent : across); k > 0) s = mix(s, p.surface, k);
        for (const Moguls& m : l_.moguls) if (const double k = scraped(m, x, y - l_.route(x)); k > 0) s = mix(s, surfaces::scraped(), k);
        for (const Moguls& m : l_.moguls) if (m.powder > 0) if (const double v = y - l_.route(x), in = within(m, x, v); in > 0) {
            const double up = stands(m, x, v) / (m.height * in);
            s = mix(s, surfaces::firm, in * (1 - ease((up - 0.18) / 0.3)));
            Surface top = surfaces::untouched;
            top.depth = m.powder;
            s = mix(s, top, in * ease((up - 0.42) / 0.33));
        }
        if (!l_.pillows.empty()) if (const double on = Pillow::all(l_.pillows, x, y).snow; on > s.depth) s.depth = on;
        return s;
    }

    // How far out the edge of a blast is on that side of its middle, against its radius.
    static double ragged(const Charge& c, double u, double v) {
        const double turn = std::atan2(v, u), luck = c.x * 0.7 + c.y;
        return 1 + 0.07 * std::sin(3 * turn + luck) + 0.05 * std::sin(5 * turn + 2.3 * luck) + 0.025 * std::sin(11 * turn + luck);
    }

    // How black a blast has left the snow, 0..1, for drawing: burnt in the middle, with streaks thrown out from it.
    double sootAt(double x, double y) const {
        for (size_t i = 0; i < l_.charges.size(); ++i) {
            const Charge& c = l_.charges[i];
            if (!blown_[i] || c.hangs || c.lid > 0 || !c.covers(x, y)) continue;
            const double turn = std::atan2(y - c.y, x - c.x), d = std::hypot(x - c.x, y - c.y) / (c.through > 0 ? 7 : c.radius);
            const double ray = 0.5 + 0.5 * std::sin(9 * turn + c.x) * std::sin(23 * turn + c.y + 2 * std::sin(4 * turn));
            return std::max(0.95 * (1 - ease((d - 0.15) / 0.55)), ray * ray * 1.3 * (1 - ease((d - 0.5) / 1.1)));
        }
        return 0;
    }

    // The other ways down, where each parts from the line, and which of them a spot is on, or -1.
    const std::vector<Way>& ways() const { return l_.ways; }
    const Layout& layout() const { return l_; }  // what it was built from
    double parts(const Way& w) const {
        double x = w.x0;
        while (x < w.x1 && std::fabs(w.line(x) - l_.line(x)) - (w.carved ? 1 : w.half(x)) < l_.half(x) + 1.5) x += 0.5;
        return x;
    }
    int wayAt(double x, double y) const {
        for (size_t i = l_.ways.size(); i-- > 0;) {
            const Way& w = l_.ways[i];
            if (x > w.x0 && x < w.x1 && std::fabs(y - w.line(x)) < w.half(x) + 1 && std::fabs(y - l_.line(x)) > l_.half(x) + 4) return int(i);
        }
        return -1;
    }

    // How strongly to draw snow that others have packed, 0..1.
    double wornAt(double x, double y) const { return mountain ? mountain->shown(x, y) : std::max(dugAt(x, y).shown, troughAt(x, y)); }
    const std::vector<Quarter>& quarters() const { return l_.quarters; }
    const std::vector<Pipe>& pipes() const { return l_.pipes; }
    const std::vector<Rib>& ribs() const { return l_.ribs; }
    double route(double x) const { return l_.route(x); }  // where a winding level has taken its middle
    // How high the moguls stand there, m.
    double mogulAt(double x, double y) const { double z = 0; for (const Moguls& m : l_.moguls) z += stands(m, x, y - l_.route(x)); return z; }
    // The easiest line down: the middle of the run, or of the lane through a field of moguls. y at x.
    double easiest(double x) const {
        for (const Moguls& m : l_.moguls) if (m.lane > 0 && x > m.x0 - 12 && x < m.x1 + 12) return trackCentre(x) + (l_.route(x) + m.middle(x) - trackCentre(x)) * ease(std::min(x - m.x0 + 12, m.x1 + 12 - x) / 14);
        return trackCentre(x);
    }
    // How far down between moguls a spot is, 0..1. Everybody turns there, so it is scraped.
    double troughAt(double x, double y) const {
        const double v = y - l_.route(x);
        for (const Moguls& m : l_.moguls) if (const double k = scraped(m, x, v); k > 0.5) return k;
        for (const Moguls& m : l_.moguls) if (const double up = stands(m, x, v); up > 0) {
            const double in = within(m, x, v);
            return in * (1 - ease((up / (m.height * in) - 0.1) / 0.5));
        }
        return 0;
    }
    // How firm the snow is, 0..1, for drawing: 1 is groomed, packed or cut up, 0 is soft powder. Look/snow.hlsl roughens what is firm.
    double firmAt(double x, double y) const {
        if (mountain) return mountain->firmAt(x, y);
        return surfaces::firmness(snowAt(x, y));
    }
    // How icy the hill is, 0..1, for drawing.
    double iceAt(double x, double y) const {
        if (mountain) return mountain->iceAt(x, y);
        double ice = 0;
        for (const RiverBed& r : rivers_) ice = std::max(ice, RiverBed::ice(r.at(x, y)));
        const double across = l_.patches.empty() ? 0 : y - l_.route(x), bent = l_.patches.empty() ? 0 : y - l_.line(x);
        for (const Patch& p : l_.patches) if (const double k = cover(p, x, p.bends ? bent : across); k > 0) ice += ((p.surface.hold < 0.5 ? 1 : 0) - ice) * k;
        return ice;
    }
    // How grey the snow is where no ice is, 0..1, for drawing. The front of a pillow hangs over, so little light gets under it. It is
    // drawn a little that way, or nobody would see the drop.
    double greyAt(double x, double y) const {
        if (mountain) return 0.35 * std::min(1.0, mountain->cutUp(x, y));  // the slow snow inside bends there
        double grey = 0;
        for (const Pillow& p : l_.pillows) if (std::fabs(x - p.x) < 2 * p.length) grey = std::max(grey, 0.4 * p.hangs(x, y));
        for (const Moguls& m : l_.moguls) if (m.powder > 0) grey = std::max(grey, shade(m, x, y - l_.route(x)));
        // The snow sags toward a crack before it breaks, so that one sees it from above, where its own edge hides it.
        for (const Crack& k : l_.cracks) if (const double a = y - l_.line(x) - k.off; std::fabs(a) < k.half + 1 && x > k.x - 8 && x < k.x + k.gap + 8)
            grey = std::max(grey, 0.75 * ease(1 - (k.from(a) - x) / 5) * ease(1 - (x - k.to(a)) / 1.5) * ease((k.half + 1 - std::fabs(a)) / 1.5));
        // The big one that has to be jumped lies behind its own lip and can't be seen at all from above. There the shade runs up to the edge, and the snow bridge stays white.
        if (!l_.cracks.empty()) for (const Notch& n : l_.notches) if (x > n.x - 7 && x < n.from(y))
            grey = std::max(grey, 0.8 * ease(1 - (n.from(y) - x) / 6) * ease(cuts(n, (n.from(y) + n.to(y)) / 2, y)));
        return l_.official() ? std::max({grey, sided(x, y), rough(x, y)}) : grey;
    }
    // Slow snow on a groomed run, cut up or soft, is drawn: a light wash, and short ink strokes over it from paintLines. In its own white it
    // can't be told from combed snow at speed, and whether to cut a bend over it is a choice. A wash alone looks like the shade of a tree.
    double rough(double x, double y) const { return 0.3 * slowed(x, y); }
    double slowed(double x, double y) const {
        double slow = 0;
        const double across = l_.patches.empty() ? 0 : y - l_.route(x), bent = l_.patches.empty() ? 0 : y - l_.line(x);
        for (const Patch& p : l_.patches) if (const double k = cover(p, x, p.bends ? bent : across); k > 0) slow += ((p.surface.hold > 0.5 && p.surface.glide > 0.05 ? 1 : 0) - slow) * k;
        return slow <= 0 ? 0 : slow * ease((trackHalf(x) + 0.5 - std::fabs(y - trackCentre(x))) / 1.0);  // beside the run nobody has to choose
    }
    // How dark the sides of what was built or piled up on a groomed run are drawn. White on white, a landing, a wall or a pile hardly shows from
    // above. The steeper a side the darker, and the one on the right a little more; the top and the floor stay paper.
    double sided(double x, double y) const {
        const double d = 0.5;
        double most = 0;
        const auto side = [&](const auto& shape) {
            const double along = (shape(x + d, y) - shape(x - d, y)) / (2 * d), across = (shape(x, y + d) - shape(x, y - d)) / (2 * d);
            most = std::max(most, std::hypot(along, across) + 0.3 * std::max(0.0, -across));
        };
        for (const Mound& m : l_.mounds) if (std::fabs(x - m.x) < m.length + d && std::fabs(y - m.y) < m.width + d) side([&](double a, double b) { return m.at(a, b); });
        for (const Table& t : l_.tables) if (x > t.x0 - d && x < t.foot + d && std::fabs(y - t.y) < t.half + std::max(t.side, t.right) + d) side([&](double a, double b) { return stands(t, a, b); });
        for (const FlowJump& j : l_.jumps) if (std::fabs(x - j.lip) < j.shape.run + j.shape.back() + j.half && std::fabs(y - j.y) < j.shape.run + j.shape.back() + j.half) side([&](double a, double b) { return stands(j, a, b); });
        most = std::max(most, l_.banked(x, y - l_.line(x) - l_.wall(x)).slope);
        return 0.65 * ease((most - 0.06) / 0.32);
    }

    Ground sample(double x, double y) const {
        if (mountain) return mountain->sample(x, y);
        const int f = featureAt(x, y);
        const double e = 0.02;  // slopes are taken along one shape, never across its edge
        double left = y - e, right = y + e;
        for (const Pipe& p : l_.pipes) if (x > p.x0 && x < p.x1) for (double side : {-1.0, 1.0}) if (const double lip = p.y + side * lipOf(p, x); lip > left && lip < right) (lip > y ? right : left) = y;
        double dx = (heightOn(f, x + e, y) - heightOn(f, x - e, y)) / (2 * e), dy = (heightOn(f, x, right) - heightOn(f, x, left)) / (left == y - e && right == y + e ? 2 * e : right - left), log = 0;
        if (const Bit* b = bits_.empty() ? nullptr : bits_.beam(x, y)) {  // goes down as the hill does, but its top is level from side to side however the hill leans
            double a, out;
            b->place(x, y, a, out);
            const double c = std::cos(b->yaw), s = std::sin(b->yaw), falls = dx * c + dy * s + (b->stands(a + e) - b->stands(a - e)) / (2 * e);
            log = b->stands(a);
            dx = falls * c;
            dy = falls * s;
        }
        const double k = 1 / std::sqrt(1 + dx * dx + dy * dy);
        // What a boulder carries has settled there in layers, and holds together even where it hangs over the brow.
        const Surface on = f >= 0 ? features[size_t(f)].surface : log > 0 ? surfaces::wood : snowAt(x, y);
        double held = l_.pillows.empty() || f >= 0 ? 0 : std::min(1.0, 2 * Pillow::all(l_.pillows, x, y).snow);
        if (f < 0) for (const Patch& p : l_.patches) if (p.stays) held = std::max(held, cover(p, x, y - (p.bends ? l_.line(x) : l_.route(x))));
        Ground g{{-dx * k, -dy * k, k}, {x, y, heightOn(f, x, y) + log}, mix(surfaces::lying(on, k), on, held)};
        if (!fold.empty()) { const Folding::Felt felt = fold.felt(x, y); g.down = felt.pull.back()({0, 0, -1}); g.turns = felt.turns; g.curls = felt.curls; }
        return g;
    }
    Ground start() const { return sample(0, startY); }
    double startLine() const { return l_.startLine; }  // of a race, else 0
    Ground beneath(const State& s) const { return resting(!models.empty() && models.about(s.pos, 4) ? along(s.pos, looksAlong(s)) : beneath(s.pos), s); }
    // What the whole board rests on, where `g` is under its middle. Snow gives way under the ends, and metal doesn't: a box or
    // a rail carries the board for as long as any of the base lies over it. With the bar between the feet it lies level. Past
    // them it tips, more the further out the bar is, and slides off. Only from above: beside a rail there is just the snow.
    Ground resting(const Ground& g, const State& s) const {
        if (!models.empty() && s.fall == Fall::None && models.about(s.pos, 1)) if (Ground held; onBar(g, s, held)) return held;
        if (g.apart) return g;
        const double x = s.pos.x, y = s.pos.y;
        if (mountain || overlaps() || s.fall != Fall::None || x < 0 || bin(x) >= bins_.size()) return g;
        const double across = std::fabs(s.heading.y), base = Feature::baseHalf * std::fabs(s.heading.x) + Feature::baseReach * across, feet = Feature::feetReach * across;
        const Feature* on = nullptr;
        double best = 1e9;
        for (int i : bins_[bin(x)]) {
            const Feature& f = features[size_t(i)];
            if ((f.kind != Feature::Box && f.kind != Feature::Rail) || f.roof || x < f.x0 || x > f.x1) continue;
            const double out = std::fabs(y - f.middle(x)) - f.halfAt(x);
            if (out < base && out < best) { best = out; on = &f; }
        }
        if (!on) return g;
        const double off = std::max(0.0, best - feet), z = bare(x, y) + notched(x, y) + on->metalTop(x, y) - 0.5 * off * off, e = 0.02;
        if (s.pos.z < z - 0.12) return g;
        const auto top = [&](double a, double b) { return bare(a, b) + notched(a, b) + on->metalTop(a, b); };
        const double dx = (top(x + e, y) - top(x - e, y)) / (2 * e), dy = (top(x, y + e) - top(x, y - e)) / (2 * e) + (y > on->middle(x) ? -off : off);
        const double k = 1 / std::sqrt(1 + dx * dx + dy * dy);
        Ground held = g;
        held.normal = {-dx * k, -dy * k, k};
        held.point = {x, y, z};
        held.surface = surfaces::lying(on->surface, k);
        held.rut = 0;
        if (on->hollow()) return held;  // the board lies in it and can't tip over it, and the bends carry the rider
        held.over = cross(held.normal, Vec3{1, (on->middle(x + e) - on->middle(x - e)) / (2 * e), 0});
        held.over = held.over * (std::max(0.5, 1 - off / 0.2) / board::length(held.over));
        return held;
    }

private:
    static constexpr double pi = 3.14159265358979;
    // ---------- models ----------
    std::vector<Feature> walls_;
    void wall() {
        std::map<std::pair<int, int>, double> over;  // by the metre: how high the ground there stands over the hill
        const auto high = [&](int i, int j) {
            const auto at = over.find({i, j});
            if (at != over.end()) return at->second;
            const double z = bare(i, j);
            return over[{i, j}] = along({double(i), double(j), z + 0.3}, {0, 0, 1}).point.z - z;
        };
        std::set<std::pair<int, int>> spots;
        const auto touch = [&](const std::vector<Meshes::Tri>& all) {
            for (const Meshes::Tri& t : all) {
                const int x0 = int(std::floor(std::min({t.a.x, t.b.x, t.c.x}))), x1 = int(std::ceil(std::max({t.a.x, t.b.x, t.c.x})));
                const int y0 = int(std::floor(std::min({t.a.y, t.b.y, t.c.y}))), y1 = int(std::ceil(std::max({t.a.y, t.b.y, t.c.y})));
                const double low = std::min({t.a.z, t.b.z, t.c.z});
                for (int i = std::max(0, x0); i <= std::min(x1, int(length)); ++i) for (int j = std::max(y0, -int(halfWidth)); j <= std::min(y1, int(halfWidth)); ++j) if (low < bare(i, j) + 2.5) spots.insert({i, j});
            }
        };
        touch(models.skin());
        touch(models.cuts());
        // Somebody gets to a spot from above it, over nothing higher than a step and down no deeper than a drop.
        std::set<std::pair<int, int>> closed;
        const auto from = [&](int i, int j, double here) {
            if (closed.count({i, j})) return false;
            const double there = high(i, j);
            return here - there < 0.6 && there - here < 2.5;
        };
        for (const auto& [i, j] : spots) {
            const double here = high(i, j);
            if (models.ray({double(i), double(j), bare(i, j) + here + 0.2}, {0, 0, 1}, 1.7).tri >= 0 || !from(i - 1, j, here)) closed.insert({i, j});
        }
        for (const auto& [i, j] : closed) {
            constexpr double wide = 0.8;
            if (!walls_.empty() && walls_.back().x0 == i - wide && walls_.back().y1 == j - 1 + wide) walls_.back().y1 = j + wide;
            else walls_.push_back({Feature::Boulder, i - wide, i + wide, j - wide, j + wide, 1, surfaces::rock});
        }
    }
    Ground onModel(int tri, const Vec3& at, const Vec3& n, const Ground& hill) const {
        Ground g;
        g.normal = n;
        g.point = at;
        g.surface = surfaces::pressed(surfaces::lying(models.surface(tri), std::fabs(n.z)));
        g.bends = g.apart = true;
        g.down = hill.down; g.turns = hill.turns; g.curls = hill.curls;
        return g;
    }
    // For parts of a body, loose snow and others who have no board to say which way is up: the nearest there is.
    Ground byModel(const Vec3& at) const {
        const Ground hill = onRoof(at) ? roof(at.x, at.y) : sample(at.x, at.y);
        const Meshes::Near by = models.closest(at, 3);
        const bool there = !undug(at);
        const double snow = dot(at - hill.point, hill.normal);
        if (by.tri >= 0) {
            const double over = dot(at - by.on, by.n);
            if (over > -Meshes::behind && !(there && snow > -Meshes::behind && snow <= over)) return onModel(by.tri, at - by.n * over, by.n, hill);
        }
        return there ? hill : along(at, {0, 0, 1});
    }
    // Somebody on the snow looks along their own body, and in the air for what they are about to land on.
    Vec3 looksAlong(const State& s) const {
        if (!s.airborne) return s.up;
        const Meshes::Near by = models.closest(s.pos, 1);
        if (by.tri >= 0 && dot(s.pos - by.on, by.n) > -0.3 && dot(s.vel, by.n) < 0) {
            const Ground hill = sample(s.pos.x, s.pos.y);
            if (undug(s.pos) || dot(s.pos - hill.point, hill.normal) > by.away) return by.n;
        }
        return {0, 0, 1};
    }
    // As `resting` does for the boxes and rails of the hill: hard and narrow things carry the board wherever its base lies over them.
    bool onBar(const Ground& g, const State& s, Ground& held) const {
        const Meshes::Near by = models.closest(s.pos, 0.75);
        if (by.tri < 0 || models.surface(by.tri).hold > 0) return false;
        const Vec3 up = g.normal, flat = onPlane(s.heading, up);
        if (board::length(flat) < 0.05) return false;
        const Vec3 fore = flat * (1 / board::length(flat)), aside = cross(up, fore);
        double best = dot(g.point - s.pos, up) + 0.02;
        bool any = false;
        const auto probe = [&](const Vec3& way, double off) {
            const Meshes::Hit h = models.ray(s.pos + way * off + up * 0.25, up * -1.0, 0.6);
            if (h.tri < 0 || !h.front || models.surface(h.tri).hold > 0 || dot(h.n, up) < 0.8) return;
            const double past = std::max(0.0, std::fabs(off) - Feature::feetReach), z = 0.25 - h.away - 0.5 * past * past;
            if (z <= best || z > 0.13) return;
            best = z;
            const Vec3 tips = h.n - way * (off > 0 ? past : -past);  // off the end that hangs out
            held = onModel(h.tri, s.pos + up * z, tips * (1 / board::length(tips)), g);
            held.bends = false;
            any = true;
        };
        for (int i = -10; i <= 10; ++i) probe(fore, 0.07 * i);
        for (double off : {-0.13, -0.065, 0.065, 0.13}) probe(aside, off);
        return any;
    }

    // nx by ny squares of the hill, without those whose middle is left out and without what was dug away.
    template <class Without, class Height> Paths::Sheet piece(double x0, double wx, int nx, double y0, double wy, int ny, double step, const Without& without, const Height& high) const {
        Paths::Sheet to;
        const auto put = [&](double x, double y) {
            const double e = 0.05, dx = (bare(x + e, y) - bare(x - e, y)) / (2 * e), dy = (bare(x, y + e) - bare(x, y - e)) / (2 * e), k = 1 / std::sqrt(1 + dx * dx + dy * dy);
            to.corners.push_back({float(x), float(y), float(high(x, y)), float(-dx * k), float(-dy * k), float(k), float(iceAt(x, y) - std::max(greyAt(x, y), sootAt(x, y)))});
            return unsigned(to.corners.size() - 1);
        };
        const auto quad = [&](unsigned a, unsigned b, unsigned c, unsigned d) { for (unsigned i : {a, b, c, b, d, c}) to.indices.push_back(i); };
        std::vector<char> gone;
        for (int i = 0; i <= nx; ++i) for (int j = 0; j <= ny; ++j) { put(x0 + i * wx, y0 + j * wy); gone.push_back(dug(x0 + i * wx, y0 + j * wy)); }
        const auto corner = [&](int i, int j) { return unsigned(i * (ny + 1) + j); };
        for (int i = 0; i < nx; ++i) for (int j = 0; j < ny; ++j) {
            if (without(x0 + (i + 0.5) * wx, y0 + (j + 0.5) * wy)) continue;
            const int open = gone[corner(i, j)] + gone[corner(i + 1, j)] + gone[corner(i, j + 1)] + gone[corner(i + 1, j + 1)];
            if (open == 0) { quad(corner(i, j), corner(i, j + 1), corner(i + 1, j), corner(i + 1, j + 1)); continue; }
            if (open == 4) continue;
            const int fine = std::max(1, int(std::ceil(step / 0.1)));
            for (int a = 0; a < fine; ++a) for (int b = 0; b < fine; ++b) {
                const double x = x0 + (i + double(a) / fine) * wx, y = y0 + (j + double(b) / fine) * wy, dx = wx / fine, dy = wy / fine;
                if (dug(x + dx / 2, y + dy / 2)) continue;
                const unsigned p = put(x, y), q = put(x, y + dy), r = put(x + dx, y), s = put(x + dx, y + dy);
                quad(p, q, r, s);
            }
        }
        return to;
    }

    // ---------- dynamite ----------
    // How far off the middle a spot is, against the radius. Snow never breaks in a circle.
    static double brokenAt(const Charge& c, double x, double y) {
        const double u = x - c.x, v = (y - c.y) / c.across;
        return std::hypot(u, v) / (c.radius * ragged(c, u, v));
    }
    // What a charge that has gone off left of ground that was `z` high, of which `heap` was heaped on.
    static double blasted(const Charge& c, double x, double y, double z, double heap) {
        if (c.through > 0) {
            const double rough = 0.45 * std::sin(1.9 * x + c.x + (y > c.y ? 2 : 0)) + 0.3 * std::sin(4.3 * x), off = std::max(0.0, std::fabs(y - c.y) - c.radius - rough);
            return std::min(z, z - heap + 1.7 * off + 0.35 * off * off + 4 * std::max(0.0, x - c.through + 0.3 * std::sin(1.3 * y + 1) + 0.2 * std::sin(3.1 * y)));
        }
        const double d = brokenAt(c, x, y);
        if (d < 1) z -= c.depth * (1 - d * d) * (1 - d * d);
        if (c.pit > 0) z -= c.pit * (1 - ease((d - 0.46) / 0.14));  // straight down, inside of where anybody could still ride out
        // What came out lies round it in a low rim.
        const double t = (d - 1.05) / 0.5;
        if (std::fabs(t) < 1) z += 0.08 * c.depth * (1 - t * t) * (1 - t * t);
        if (c.ramp > 0) {
            const double lip = c.x - 0.85 * c.radius + 0.25 * std::sin(1.7 * (y - c.y) + c.x), u = 1 - (lip - x) / Charge::runUp;
            if (u > 0) z += c.ramp * (u < 1 ? u * u : 1 - ease((x - lip) / 0.7)) * (1 - ease((std::fabs(y - c.y) - 0.55 * c.radius * c.across) / 2));
        }
        return z;
    }

    Layout l_;
    mutable std::vector<char> blown_, down_;
    double steepness_;
    std::vector<RiverBed> rivers_;
    Bits bits_;
    SnowShapes shapes_;
    std::vector<Lift> lift_;
    std::vector<double> drop_;
    // The benches of Layout::wild. Their crests cross the run at a slant and never in a straight line.
    double rolled(double x, double y) const {
        const double s = l_.wild.luck, off = y - l_.line(x);
        const double at = std::max(0.51, std::min(x + 11 * std::sin(off / 31 + 1.3 * std::sin(x / 120 + s)) * std::sin(x / 210 + 2 * s), double(rolls_.size()) - 1.51)), middle = std::floor(at + 0.5), t = at - middle;
        const double* h = &rolls_[size_t(middle)];
        const double before = 0.5 * (0.5 - t) * (0.5 - t), after = 0.5 * (0.5 + t) * (0.5 + t);
        double more = 1;  // and none below an open edge, which has to lead back up
        for (const Brink& e : l_.brinks) if (x > e.x0 && x < e.x1 + 30) more *= 1 - ease((x - e.x0) / 20) * ease((e.x1 + 30 - x) / 30) * ease((e.side * off - l_.half(x) + 4) / 8);
        return more * (before * h[-1] + (1 - before - after) * h[0] + after * h[1]);
    }
    std::vector<double> rolls_;  // for `rolled`, how much higher the snow lies, by the metre
    // Each bench gains height over the hill by being flatter than it, but never so flat that somebody at rest would stay there. The
    // drop behind its crest gives it all back.
    void lay() {
        const double share = l_.wild.rolls;
        if (mountain || share <= 0) return;
        const std::vector<std::pair<double, double>> built = l_.works(16);
        const auto free = [&](double a, double b) { return std::none_of(built.begin(), built.end(), [&](const auto& w) { return a < w.second && b > w.first; }); };
        rolls_.assign(size_t(length) + 3, 0.0);
        double x = 40;
        for (int i = 0; x < length - 60; ++i) {
            const double bench = 34 + 34 * sameChance(i, 121 + int(10 * l_.wild.luck)), drop = 20 + 9 * sameChance(i, 131 + int(10 * l_.wild.luck));
            if (x + bench + drop > length - 25) break;
            if (!free(x, x + bench + drop)) { x += 12; continue; }
            double high = 0;
            for (int k = 0; k <= int(bench + drop); ++k) {
                if (k <= bench) high += share * std::max(0.0, std::min(0.075, fallAt(x + k) - 0.11));
                rolls_[size_t(x) + size_t(k)] = k <= bench ? high : high * (1 - ease((k - bench) / drop));
            }
            x += bench + drop + 6 + 30 * sameChance(i, 141 + int(10 * l_.wild.luck));
        }
        for (int twice = 0; twice < 2; ++twice) {
            const std::vector<double> was = rolls_;
            for (int i = 0; i < int(was.size()); ++i) { double sum = 0; for (int by = -5; by <= 5; ++by) sum += was[size_t(std::max(0, std::min(int(was.size()) - 1, i + by)))]; rolls_[size_t(i)] = sum / 11; }
        }
    }
    struct Uneven { double across, along, felt; };  // `felt` is how much of the ribs the run itself has
    std::vector<Uneven> uneven_;  // for `natural`, by the metre
    std::vector<std::vector<int>> bins_;  // features by where they lie down the hill
    mutable double watched_ = 0;
    mutable bool watching_ = false;
    bool onPath(double x, double y, double& z) const {
        const double most = watched_ + 1.5;
        if (!paths.top(x, y, most, z)) return false;
        const double hill = bare(x, y);
        return hill < z || hill > most || dug(x, y);
    }
    static size_t bin(double x) { return size_t(std::max(0.0, x) / 4); }

    // The tree run dug along the line: its height against the snow around, how far it decides the ground, and how packed it is.
    struct Run { Curve line, carved; double kicker; std::vector<Piece> pieces; Surface snow; };
    Dug dugAt(double x, double y) const {
        Dug all;
        double sum = 0;
        for (const Run& r : run_) if (const Dug d = dugAt(r, x, y); d.hold > 0) {  // where two part, the one whose middle is closer counts for more
            const double near = std::pow(d.near, 4) * d.hold + 1e-9, part = near / (sum += near);
            all.height += (d.height - all.height) * part;
            all.trodden += (d.trodden - all.trodden) * part;
            if (d.packed >= all.packed) all.snow = d.snow;
            all.packed = std::max(all.packed, d.packed);
            all.shown += (d.shown - all.shown) * part;
            all.hold = std::max(all.hold, d.hold);
        }
        return all;
    }
    Dug dugAt(const Run& r, double x, double y) const {
        Dug d;
        const double share = r.kicker > 0 && x > r.kicker + dig_.behind() ? 0 : r.carved(x);
        if (share <= 0) return d;
        const double e = 2;
        // Where the run goes more across the hill than down it, the nearest spot on it lies further up or down.
        if (const double head = (r.line(x + e) - r.line(x - e)) / (2 * e); std::fabs(head) > 0.5) {
            if (std::fabs(y - r.line(x)) > 3 * dig_.reach) return d;
            double foot = x;
            for (int i = 0; i < 4; ++i) { const double way = (r.line(foot + 1) - r.line(foot - 1)) / 2; foot += 0.8 * ((x - foot) + (y - r.line(foot)) * way) / (1 + way * way); }
            const double lean = (r.line(foot + 1) - r.line(foot - 1)) / 2, much = ease((std::fabs(head) - 0.5) / 0.3);
            const double off = ((y - r.line(foot)) - lean * (x - foot)) / std::sqrt(1 + lean * lean);
            if (much > 0) { x += much * (foot - x); y += much * (r.line(x) + off * std::sqrt(1 + lean * lean) - y); }
        }
        const double b = r.line(x);
        if (std::fabs(y - b) > 2 * dig_.reach) return d;
        const double a = r.line(x - e), c = r.line(x + e), way = (c - a) / (2 * e), flat = 1 / std::sqrt(1 + way * way);
        const double off = (y - b) * flat, sharp = (c - 2 * b + a) / (e * e) * flat * flat * flat, left = r.kicker > 0 ? (r.kicker - x) / flat : 1e4;  // sharp is positive for a bend to the right
        const double slope = dig_.bank(sharp, 8) * (1 - dig_.kick(left)), out = sharp > 0 ? -off : off;
        double floor = dig_.floorAt(left, r.kicker > 0 ? fallAt(r.kicker) : 0);
        double wide = dig_.widens(left);
        for (const Piece& p : r.pieces) if (std::fabs(p.at - x) < 49) { floor += dig_.pieceAt(p, (p.at - x) / flat, fallAt(p.at)); wide += dig_.widens(p, (p.at - x) / flat); }
        d.height = dig_.across(out, slope, floor, wide);
        d.hold = share * dig_.hold(out);
        d.near = std::max(0.0, 1 - std::fabs(off) / dig_.reach);
        d.packed = share * dig_.packed(out, slope, wide);
        d.shown = d.packed * (1 - dig_.brightens(out, slope, wide));
        d.trodden = share * dig_.trodden(out, slope, left, wide);
        d.snow = r.snow;
        return d;
    }
    TreeRunShape dig_;
    std::vector<Run> run_;  // the line, and every way that is carved

    static double ease(double t) {
        t = std::max(0.0, std::min(1.0, t));
        return t * t * (3 - 2 * t);
    }
    // The run lies in a shallow valley: past its edge the snow curves up, and gravity turns riders back.
    double rim(double y) const {
        const double out = std::fabs(y) - (halfWidth - 7), curved = 10, steep = 0.35;
        return out <= 0 ? 0 : out < curved ? steep * out * out / (2 * curved) : steep * (out - curved / 2);
    }

    static double stands(const Table& t, double x, double y) {
        if (x <= t.x0 || x >= t.foot) return 0;
        const double u = (x - t.x0) / (t.lip - t.x0), along = u < 1 ? u * u : 1 - ease((x - t.knuckle) / (t.foot - t.knuckle));
        return t.height * along * (1 - ease((std::fabs(y - t.y) - t.half) / (y > t.y && t.right > 0 ? t.right : t.side)));
    }
    static double stands(const FlowJump& j, double x, double y) {
        const double past = j.past(x, y);
        if (past <= -j.shape.run || past >= j.shape.back()) return 0;
        const double wide = j.half + (past > 0 ? 1.5 * ease(past / 3) : 0);
        return j.shape.at(past) * (1 - ease((std::fabs(j.off(x, y)) - wide) / j.side));
    }
    // How much of a field of moguls a spot is in, 0..1: less at its edges, none on the lane.
    static double within(const Moguls& m, double x, double y) {
        const double ends = std::max(8.0, 0.6 * m.along), sides = std::max(2.5, 0.4 * m.across);
        double in = std::min({(x - m.x0) / ends, (m.x1 - x) / ends, (y - m.y0) / sides, (m.y1 - y) / sides});
        if (in > 0 && m.lane > 0) in = std::min(in, (std::fabs(y - m.middle(x)) - m.lane) / (0.8 * sides));
        return in <= 0 ? 0 : ease(in);
    }
    // How much of the lane through a field of moguls a spot is on, 0..1.
    static double scraped(const Moguls& m, double x, double y) {
        if (m.lane <= 0 || x <= m.x0 || x >= m.x1) return 0;
        return ease((m.lane + 0.6 - std::fabs(y - m.middle(x))) / 1.2) * ease(std::min(x - m.x0, m.x1 - x) / 8);
    }
    static double stands(const Moguls& m, double x, double y) {
        const double in = within(m, x, y);
        if (in <= 0) return 0;
        // Each row stands half a bump to the side of the one above it, so every other row lines up. Skiers cut them one turn at a time, so
        // no row is quite straight, and no two bumps are the same. Their tops are round and the troughs between them narrow.
        const double a = x * 8 / m.along, b = y * 4.4 / m.across;  // so that large ones are the same shape
        const double u = (a + 0.7 * std::sin(0.37 * b + 0.05 * a) + 0.8 * grow::noise(a / 9, b / 7, 71)) / 8, v = (b + 0.5 * std::sin(0.21 * a) + 0.6 * grow::noise(a / 8, b / 10, 72)) / 4.4;
        const double low = 0.5 - 0.5 * std::cos(2 * pi * u) * std::cos(2 * pi * v);
        return m.height * in * (1 - low * std::sqrt(low)) * (0.84 + 0.26 * grow::noise(a / 5.5, b / 5, 73));
    }
    // How dark a big mogul is drawn there, 0..1. Seen from above, on snow with little shadow, even a tall one looks flat. So the side that faces down
    // the hill gets darker toward its foot, the side turned from the light a little, and the top stays paper.
    static double shade(const Moguls& m, double x, double y) {
        const double in = within(m, x, y);
        if (in <= 0) return 0;
        const double d = 0.05 * m.across, up = stands(m, x, y) / (m.height * in), steep = 2 * d * m.height * in / (0.25 * m.across);
        const double down = (stands(m, x - d, y) - stands(m, x + d, y)) / steep, across = (stands(m, x, y - d) - stands(m, x, y + d)) / steep;
        return in * std::min(0.66, 0.5 * ease((0.8 - up) / 0.7) + 0.95 * ease((down + 0.05) / 0.5) * (1 - 0.85 * ease((up - 0.55) / 0.4)) + 0.45 * ease(across / 0.6) * (1 - ease((up - 0.6) / 0.4)));
    }
    static double stands(const Ledge& e, double x, double y) {
        if (y <= e.y0 || y >= e.y1 || x < e.x - e.run - e.turns - 2 || x > e.x + e.face() + 2) return 0;
        const double past = x - e.lip(y);
        if (past < 0) return e.tall(y) * ease(1 + past / e.run) + e.wedge(past, y);
        return (e.tall(y) + e.wedge(0, y)) * (1 - ease(past / e.face()));
    }
    // How far out from its middle a pipe's wall ends, where the walls stand as steep as they do at x.
    static double lipOf(const Pipe& p, double x) { return p.floor + p.radius * std::sin(p.steep * ease((x - p.x0) / p.grow) * ease((p.x1 - x) / p.sink)); }
    static double stands(const Pipe& p, double x, double y) {
        if (x <= p.x0 || x >= p.x1) return 0;
        const double steep = p.steep * ease((x - p.x0) / p.grow) * ease((p.x1 - x) / p.sink);
        const double out = std::fabs(y - p.y) - p.floor, wide = p.radius * std::sin(steep);
        if (out <= 0) return 0;
        if (out < wide) return p.radius - std::sqrt(p.radius * p.radius - out * out);
        return p.radius * (1 - std::cos(steep)) * (1 - ease((out - wide - p.deck) / 9));
    }

    // How much of the snow is a pipe's own, 0..1: cut and ridden until it is one step short of ice, from deck to deck.
    static double lines(const Pipe& p, double x, double y) {
        if (x <= p.x0 || x >= p.x1) return 0;
        const double out = std::fabs(y - p.y) - p.floor, wide = p.radius * std::sin(p.steep), there = ease((x - p.x0) / p.grow) * ease((p.x1 - x) / p.sink);
        return std::min(1.0, 2 * there) * (1 - ease((out - wide - p.deck) / 3));
    }

    static double cover(const Patch& p, double x, double y) {
        // Most patches are far off, and this is asked for every corner of the hill: the waves below move an edge by 3.1 m at most.
        const double off = 3.2 + p.blend / 2;
        if (x < p.x0 - off || x > p.x1 + off || y < p.y0 - off || y > p.y1 + off) return 0;
        const double u = x + 2.2 * std::sin(y * 0.31 + p.x0) + 0.9 * std::sin(y * 0.83), v = y + 2.2 * std::sin(x * 0.27 + p.y0);  // ragged, as if wind-scoured
        const double in = std::min(std::min(u - p.x0, p.x1 - u), std::min(v - p.y0, p.y1 - v));  // blends across its edge
        return p.amount * ease(in / p.blend + 0.5);
    }

    // Where people get on and off the lift the rise at the edge of the hill begins further out, to leave room to stand.
    double terrace(double x, double y) const {
        return y < halfWidth - 11 || !l_.paths.empty() ? 0 : 11 * std::max(1 - ease((x - 6) / 22), ease((x - length - 14) / 14));
    }
    // Drop per metre. After the finish the hill levels off and then climbs to a crest, to bring riders to rest.
    double fallAt(double x) const {
        const double level = 1 - ease((x - length - 5) / 35), up = (0.2 * ease((x - length - 30) / 30) + 0.25 * ease((x - length - 55) / 30)) * (1 - ease((x - length - 102) / 18));
        const double fall = std::tan(l_.pitch(x) * steepness_ / 57.29578) * level - up;
        return x < 0 ? fall - (fall - gentle(fall)) * ease(-x / crest) : fall;
    }
    // Above the start of a run that drops in the hill rounds off to a gentle top, where the lift can let people off. The start itself stays as steep as it is.
    static constexpr double crest = 10;
    double gentle(double fall) const { return levelOf(id).story || remote() || !l_.paths.empty() ? fall : std::min(fall, 0.14); }
    double dropTo(double x) const {
        if (x <= 0) {
            const double fall = fallAt(0), t = std::min(1.0, -x / crest);
            return fall * x + (fall - gentle(fall)) * (crest * t * t * t * (1 - t / 2) + std::max(0.0, -x - crest));
        }
        const size_t i = size_t(x);
        if (i + 1 >= drop_.size()) return drop_.back() + fallAt(x) * (x - double(drop_.size() - 1));
        const double t = x - double(i);  // the exact slope at whole metres, so steps in height or slope never show
        const double a = drop_[i], b = drop_[i + 1], da = fallAt(double(i)), db = fallAt(double(i) + 1);
        return a + t * (da + t * (3 * (b - a) - 2 * da - db + t * (da + db - 2 * (b - a))));
    }

    double heightOn(int f, double x, double y) const {
        if (f < 0) return bare(x, y);
        const Feature& on = features[size_t(f)];
        return bare(x, y) + above(on, x, y) + ((on.kind == Feature::Box && !on.roof) || on.kind == Feature::Rail ? notched(x, y) : 0);
    }

    double above(const Feature& f, double x, double y) const {
        if (f.roof) return std::max(0.0, (*f.roof)(x) - bare(x, y));
        const double u = (x - f.x0) / (f.x1 - f.x0);
        switch (f.kind) {
        case Feature::Ramp: return f.height * u * u;
        case Feature::Lead: return f.height * u * u * (3 - 2 * u);  // levels off, so the board stays down
        case Feature::Box: return f.metalTop(x, y);
        case Feature::Rock: {
            const double v = (y - f.y0) / (f.y1 - f.y0);
            return f.height * (1 - 4 * ((u - 0.5) * (u - 0.5) + (v - 0.5) * (v - 0.5)));
        }
        case Feature::Trunk: case Feature::Fallen: return f.height;
        case Feature::Boulder: {
            const double v = (y - f.y0) / (f.y1 - f.y0);
            return (u - 0.5) * (u - 0.5) + (v - 0.5) * (v - 0.5) < 0.25 ? f.height : 0;
        }
        case Feature::Rail: {
            const double off = std::max(0.0, std::fabs(y - f.middle(x)) - f.halfAt(x));
            return f.metalTop(x, y) - 0.5 * off * off;
        }
        }
        return 0;
    }

    // How much of that there is at each metre: less where the hill is flat, so that nobody is left in a dip, and none at the ends or
    // where something was built.
    void settle() {
        const Wild& n = l_.wild;
        if (mountain || (n.across == 0 && n.along == 0)) return;
        std::vector<std::pair<double, double>> built{{-1e9, 22}, {length - 34, 1e9}};
        for (const FlowJump& j : l_.jumps) built.push_back({j.lip - 34, j.lip + j.shape.gap + j.shape.back() + 26});
        for (const Table& t : l_.tables) built.push_back({t.x0 - 24, t.foot + 24});
        for (const Pipe& p : l_.pipes) built.push_back({p.x0 - 20, p.x1 + 20});
        for (const Quarter& q : l_.quarters) built.push_back({q.x0 - 20, q.x1 + 20});
        for (const Charge& c : l_.charges) built.push_back({c.x - c.reach() - 20, std::max(c.x, c.through) + c.reach() + 20});
        for (const Feature& f : l_.features) if (f.ridden()) built.push_back({f.x0 - 22, f.x1 + 14});
        for (const auto& r : l_.rivers) for (const RiverNode& at : r) if (std::fabs(at.y - l_.line(at.x)) < l_.half(at.x) + 8) built.push_back({at.x - 22, at.x + 22});
        for (int i = 0; i <= int(length) + 2; ++i) {
            double share = 1;
            for (const auto& [from, to] : built) share = std::min(share, ease(std::max(from - i, i - to) / 28));
            double fall = 1;
            for (int by = -20; by <= 20; by += 4) fall = std::min(fall, std::max(0.0, fallAt(i + by) - 0.07));
            uneven_.push_back({share * std::min(n.across, 9 * fall), share * std::min(n.along * (1 - 0.7 * n.rolls), 3.5 * fall), 0.08 + 0.92 * ease((l_.half(i) - 5) / 9)});  // a narrow run that leaned would only shed its riders
        }
        // Rounded off, so that no crease shows where one limit takes over from another.
        std::vector<Uneven> round = uneven_;
        for (int i = 0; i < int(round.size()); ++i) {
            Uneven sum{0, 0, 0};
            for (int by = -5; by <= 5; ++by) { const Uneven& u = uneven_[size_t(std::max(0, std::min(int(round.size()) - 1, i + by)))]; sum.across += u.across / 11; sum.along += u.along / 11; sum.felt += u.felt / 11; }
            round[size_t(i)] = sum;
        }
        uneven_ = round;
    }

    // How likely a tree stands at a spot, 0 to 1, and whether it is a small one, as the front of the woods has them.
    double treesAt(double tx, double ty, bool& young) const {
        const double out = std::fabs(ty - l_.line(tx)) - l_.half(tx);
        double trees = out > 1.5 ? l_.woods(tx) : out < 0 ? l_.glades(tx) : 0;
        for (const Brink& b : l_.brinks) {  // the view is open, and so is the way along below and back up
            const double below = b.lost ? b.face + 3 : !b.cliff() ? (tx > b.x1 - 70 ? 40.0 : b.face + 3) : 64;
            if (b.share(tx) > 0 && b.side * (ty - l_.line(tx)) - l_.half(tx) - b.off < below && b.side * ty > b.side * l_.line(tx)) trees = 0;
        }
        for (const Way& w : l_.ways) if (tx > w.x0 && tx < w.x1 + 12 && std::fabs(ty - w.line(tx)) < w.half(tx) + 1.5) trees = 0;
        for (const Way& w : l_.cuts) if (tx > w.x0 - 1 && tx < w.x1 + 6 && std::fabs(ty - w.line(tx)) < Layout::clears(w, tx)) trees = 0;
        young = false;
        if (l_.wild.edge > 0 && out > 1.5 && trees > 0) {
            const int hand = ty > l_.line(tx) ? 1 : -1, island = l_.islandAt(tx, out, hand);
            const double back = out - l_.cove(tx, hand), thick = std::sin(tx / 13 + 1.7 * std::sin(ty / 9 + l_.wild.luck)) * std::sin(ty / 10 + 1.3 * std::sin(tx / 17));  // they stand in clumps
            trees = island > 0 ? 0.95 : island < 0 ? 0 : back < 0 ? 0.07 : back < 7 && l_.half(tx) > 10 && tx < length - 80 ? std::max(0.75, trees) : std::min(0.97, trees * (1 + 0.55 * thick));
            young = island < 0 || back < 0 || (island == 0 && back < 5 && sameChance(int(10 * tx), int(10 * ty)) < 0.6);
        }
        return inRiver(tx, ty, 0.8) ? 0 : trees;
    }
    // Trees and rocks, on a loose grid so that none stand on top of each other.
    void plant() {
        if (mountain) return;  // it has its own forest
        unsigned seed = l_.seed;
        auto random = [&] { seed = seed * 1664525u + 1013904223u; return double(seed >> 8) / 16777216.0; };
        const auto atBoulder = [&](double tx, double ty) { return std::any_of(l_.features.begin(), l_.features.end(), [&](const Feature& f) { return f.kind == Feature::Boulder && tx > f.x0 - 0.6 && tx < f.x1 + 0.6 && ty > f.y0 - 0.6 && ty < f.y1 + 0.6; }); };
        const auto past = [&](double tx, double ty) { return tx > length - 5 && std::fabs(ty - l_.line(length)) < 14; };  // room to stop past the finish
        for (double x = 28; x < length + 60; x += 7) {
            for (double y = -halfWidth + 3; y < halfWidth - 3; y += 7) {
                const double tx = x + random() * 4.5, ty = y + random() * 4.5, kind = random();
                const double out = std::fabs(ty - l_.line(tx)) - l_.half(tx);
                if (ty + 0.3 >= halfWidth || past(tx, ty)) continue;
                bool young;
                const double trees = treesAt(tx, ty, young);
                if (kind > 1 - trees && atBoulder(tx, ty)) continue;
                if (kind > 1 - trees) { features.push_back({Feature::Trunk, tx - 0.3, tx + 0.3, ty - 0.3, ty + 0.3, 6, surfaces::rock}); features.back().young = young; }
                else if (out < 0 && kind < l_.rocks(tx)) features.push_back({Feature::Rock, tx - 1, tx + 1, ty - 0.8, ty + 0.8, 0.16, surfaces::rock});
            }
        }
        if (l_.wild.edge > 0) fringe();
        if (l_.treeless || l_.paths.size() > 3) return;  // nor under a run that hangs in the sky
        // More of them between those, up to what a wood has that nobody thins, for as far as a rider sees into it (see Thicket).
        Thicket stand;
        for (const Feature& f : features) if (f.kind == Feature::Trunk) stand.add((f.x0 + f.x1) / 2, (f.y0 + f.y1) / 2);
        for (int i = 0; 28 + i * Thicket::step < length + 60; ++i)
            for (int j = 0; j * Thicket::step < 2 * halfWidth - 6; ++j) {
                const double tx = 28 + Thicket::step * (i + sameChance(i, j + 4000)), ty = 3 - halfWidth + Thicket::step * (j + sameChance(i, j + 14000));
                if (std::fabs(ty) + 0.4 >= halfWidth || past(tx, ty) || std::fabs(ty - l_.line(tx)) < l_.half(tx) + 2) continue;
                if (kept(tx, ty)) continue;
                const double back = offRuns(tx, ty), near = Thicket::near(back);
                if (!l_.tables.empty() && back < 4) continue;  // beside a park they are kept back a little, as riders come off jumps and metal off their line
                bool young = false;
                if (near <= 0 || sameChance(i, j + 24000) >= near * l_.thick(tx) * Thicket::share * Thicket::clump(tx, ty) * treesAt(tx, ty, young) * (byTreeRun(tx, ty) ? Thicket::inTreeRuns : 1)) continue;
                if (inView(tx, ty) || atBoulder(tx, ty) || !stand.room(tx, ty)) continue;
                stand.add(tx, ty);
                features.push_back({Feature::Trunk, tx - 0.3, tx + 0.3, ty - 0.3, ty + 0.3, 6, surfaces::rock}); features.back().young = young;
                features.back().grown = !young && sameChance(i, j + 34000) < 0.8 * (Thicket::taller(back) - 1);
            }
    }
    // Where the thick woods leave room: close beside a side trail, whose riders come wide out of its bends, in the wedge where one parts
    // from the run or comes back to it, and between the finish and the lift.
    bool kept(double x, double y) const {
        const double run = l_.line(x);
        for (const Way& w : l_.ways) {
            if (x < w.x0 - 10 || x > w.x1 + 30) continue;
            const double way = w.line(x);
            if (std::fabs(y - way) < w.half(x) + (w.carved ? Thicket::besideCarved : Thicket::beside)) return true;
            if ((y - way) * (y - run) < 0 && std::fabs(way - run) - w.half(x) - l_.half(x) < Thicket::wedge) return true;
        }
        if (remote() || !l_.paths.empty()) return false;
        return x > length - 70 && y > run && y < halfWidth + 5;
    }
    bool byTreeRun(double x, double y) const {
        return std::any_of(run_.begin(), run_.end(), [&](const Run& r) { return std::fabs(y - r.line(x)) < 25 && r.carved(x) > 0.5; });
    }
    // Whether a tree at a spot would stand between a rider on a tree run and the track they are about to ride. The line is found by
    // the gap in the trees, as nothing marks it.
    bool inView(double x, double y) const {
        for (const Run& r : run_) {
            if (std::fabs(y - r.line(x)) > 9 || r.carved(x) < 0.3) continue;
            for (double from = x - Thicket::ahead + 1; from < x; from += 3) {
                const double a = r.line(from), b = r.line(from + Thicket::ahead);
                if (std::fabs(a + (b - a) * (x - from) / Thicket::ahead - y) < Thicket::branches) return true;
            }
        }
        return false;
    }
    // What a crew that clears a run leaves standing: small firs along the front of the woods, and where the run is wide a few
    // trees together out on it, always to one side, with more room on the other.
    void fringe() {
        const auto stand = [&](double x, double y, bool young) {
            if (x < 34 || x > length - 80 || std::fabs(y) > halfWidth - 4 || inRiver(x, y, 1.5)) return;
            for (const Way& w : l_.ways) if (x > w.x0 - 25 && x < w.x1 + 25 && std::fabs(y - w.line(x)) < w.half(x) + 3) return;
            for (const Way& w : l_.cuts) if (x > w.x0 - 2 && x < w.x1 + 10 && std::fabs(y - w.line(x)) < Layout::clears(w, x) + 1.4) return;
            for (const Brink& e : l_.brinks) if (e.share(x) > 0 && e.side * (y - l_.line(x)) > 0) return;
            for (const FlowJump& j : l_.jumps) if (x > j.lip - 45 && x < j.lip + j.shape.gap + j.shape.back() + 40 && std::fabs(y - j.y) < j.half + 7) return;
            for (const Feature& f : features) if (x > f.x0 - 1.6 && x < f.x1 + 1.6 && y > f.y0 - 1.6 && y < f.y1 + 1.6) return;
            features.push_back({Feature::Trunk, x - 0.3, x + 0.3, y - 0.3, y + 0.3, 6, surfaces::rock}); features.back().young = young;
        };
        const double s = l_.wild.luck;
        for (int hand : {-1, 1}) for (int i = 8; 4.0 * i < length; ++i) {
            const double x = 4.0 * i + 2.5 * sameChance(i, 61 + hand), back = l_.cove(x, hand), out = back + 1.2 + 4.5 * sameChance(i, 71 + hand);
            if (l_.half(x) > 10 && l_.woods(x) > 0.05 && sameChance(i, 81 + hand) < 0.32 + 0.3 * std::sin(x / 11 + s + 2 * hand) && l_.islandAt(x, out, hand) == 0) stand(x, l_.line(x) + hand * (l_.half(x) + out), true);
        }
        if (!l_.wild.clumps || l_.woods(length / 2) <= 0.05) return;
        for (int i = 1; 70.0 * i < length - 60; ++i) {
            const double x = 70.0 * i + 34 * sameChance(i, 91), half = l_.half(x), side = sameChance(i, 92) < 0.5 ? -1 : 1;
            if (half < 15 || half > 40 || sameChance(i, 93) < 0.25) continue;
            const double y = side * half * (0.8 + 0.12 * sameChance(i, 94));
            const int trees = 2 + int(3 * sameChance(i, 95));
            for (int k = 0; k < trees; ++k) { const double at = x + 3.1 * k + 1.5 * sameChance(i, 96 + k); stand(at, l_.line(at) + y + 3.4 * (sameChance(i, 106 + k) - 0.5), k != trees / 2); }
        }
    }

    // Houses to ride over, see Roof.
    void roofs() {
        std::shared_ptr<const Curve> last;
        for (size_t i = 0; i < l_.roofs.size(); ++i) {
            const Roof& r = l_.roofs[i];
            const double end = r.x1 + r.drift, k = r.half / 4.3, house = k * Roof::house;  // a wider roof lies on bigger houses
            const double from = bare(r.x0, r.y) + r.high, to = bare(r.x1, r.y) + r.low, slope = (to - from) / (r.x1 - r.x0);
            std::vector<Curve::Key> keys{{r.x0 - 12, from - 12 * slope}, {r.x0, from}, {(r.x0 + r.x1) / 2, (from + to) / 2}, {r.x1, to}};
            if (r.drift > 0) for (double by : {0.0, 12.0}) keys.push_back({end + by, bare(end + by, r.y)});
            else keys.push_back({r.x1 + 12, to + 12 * slope});
            const auto lies = std::make_shared<const Curve>(Curve::through(keys));
            features.erase(std::remove_if(features.begin(), features.end(), [&](const Feature& f) {
                const double x = (f.x0 + f.x1) / 2, y = (f.y0 + f.y1) / 2;
                return f.kind == Feature::Trunk && x > r.x0 - r.gap - r.run - 20 && x < end + (r.drift > 0 ? 45 : 0) && std::fabs(y - r.y) < r.half + 3;
            }), features.end());
            if (r.run > 0) {  // level across, or a street that leans sends everybody off to one side
                const double lip = r.x0 - r.gap, foot = lip - r.run, a = bare(foot, r.y), b = bare(lip, r.y);
                std::vector<Curve::Key> way;
                for (double u = -0.2; u < 1.25; u += 0.1) way.push_back({foot + u * r.run, a + (b - a) * u + (u > 0 ? r.rise * u * u : 0)});
                features.push_back({Feature::Ramp, foot, lip, r.y - r.half + 0.3, r.y + r.half - 0.3, r.rise, surfaces::groomed});
                features.back().roof = std::make_shared<const Curve>(Curve::through(way));
            }
            double tall = 0;
            for (double x = r.x0; x < end; x += 1) tall = std::max(tall, (*lies)(x) - bare(x, r.y));
            features.push_back({Feature::Box, r.x0, r.drift > 0 ? end : end - 0.4, r.y - r.half, r.y + r.half, tall, surfaces::groomed});
            features.back().roof = lies;
            l_.sights.erase(std::remove_if(l_.sights.begin(), l_.sights.end(), [&](const Sight& s) { return s.x > r.x0 - r.gap - r.run - 4 && s.x < end + 16 && std::fabs(acrossAt(s) - r.y) < r.half + (s.kind == Sight::House ? 12 : 5); }), l_.sights.end());
            for (double x = r.x0 + house / 2 - 0.15; x < r.x1; x += house) {
                const double y = r.y + r.faces * 4.5 * k;  // its front. The roof shows nowhere through the snow
                l_.sights.push_back({Sight::House, x, y - l_.line(x), r.faces < 0 ? 0 : pi, k, (*lies)(x + house / 2) - 0.05 - Roof::tall * k - bare(x, y)});
                // Its chimney stands out of the snow, at the back.
                const double cx = x + r.faces * 2.45 * k, cy = y - r.faces * 8.2 * k, top = bare(x, y) + l_.sights.back().up + 12.2 * k;
                features.push_back({Feature::Boulder, cx - 0.55, cx + 0.55, cy - 0.5, cy + 0.5, top - bare(cx, cy), surfaces::rock});
                features.back().drawn = false;
            }
            if (i && l_.roofs[i - 1].bridge > 0) {
                // It leaves one roof level with its snow and comes down to the next, and swings on the way.
                const Roof& a = l_.roofs[i - 1];
                const double gap = r.x0 - a.x1, over = 1.5, x0 = a.x1 - over, mid = a.y + a.faces * 2.7;
                // On the street's side, and it leaves whoever rides it heading for the middle of the roof.
                const Curve way = {{0, 0}, {a.bridge / 3, -0.6 * a.faces}, {2 * a.bridge / 3, 0.6 * a.faces}, {a.bridge, 0}}, aside = {{0, 0}, {a.bridge, r.y - a.y}};
                const Curve top = Curve::through({{-4, (*last)(x0 - 4)}, {0, (*last)(x0) + 0.03}, {over, (*last)(a.x1) + 0.05}, {over + gap, (*lies)(r.x0) + 0.25}, {a.bridge, (*lies)(x0 + a.bridge) + 0.05}, {a.bridge + 4, (*lies)(x0 + a.bridge + 4)}});
                const auto off = [&](double u) { return way(u) + aside(u); };
                MetalLine b;
                b.half = 1.0;
                std::vector<Curve::Key> offs, ups, leans;
                double out = 0, most = 0;
                for (double u = -2; u <= a.bridge + 2; u += 0.5) offs.push_back({u, off(u)});
                for (double u = 0; u <= a.bridge + 0.01; u += 0.5) {
                    const double x = x0 + u, y = mid + off(u), turn = (off(u + 1.5) - 2 * off(u) + off(u - 1.5)) / 2.25, ends = ease(std::min(u, a.bridge - u) / 4);
                    const double lean = ends * std::max(-0.15, std::min(0.15, -turn * 22 * 22 / 15.3));
                    ups.push_back({u, top(u) + std::fabs(lean) * b.half + 0.03 * ends - bare(x, y)});
                    leans.push_back({u, lean - (bare(x, y + 0.5) - bare(x, y - 0.5))});
                    out = std::max(out, std::fabs(off(u)) + 1.5 * b.half); most = std::max(most, ups.back().value);
                }
                b.off = Curve::through(offs); b.up = Curve::through(ups); b.lean = Curve::through(leans); b.dish = Curve({{0, 0}, {3, 0.08}, {a.bridge - 3, 0.08}, {a.bridge, 0}});
                features.push_back({Feature::Box, x0, x0 + a.bridge, mid - out, mid + out, most, surfaces::metal});
                features.back().bend = std::make_shared<const MetalLine>(std::move(b));
            }
            last = lies;
        }
    }

    // Clears the trees round what there is to see, and makes solid what a rider could run into.
    void show() {
        for (const Bit& b : l_.bits)  // nor does a tree stand in the way to or from the small ones
            features.erase(std::remove_if(features.begin(), features.end(), [&](const Feature& f) {
                double u, v;
                b.place((f.x0 + f.x1) / 2, (f.y0 + f.y1) / 2, u, v);
                return (f.kind == Feature::Trunk || f.kind == Feature::Rock) && u > -b.before() - 9 && u < b.after() + 11 && std::fabs(v) < b.side() + 1.2;
            }), features.end());
        for (const Bit& b : l_.bits) if (b.kind == Bit::Rock) {  // more of it stands out of the snow on the side away from the line
            const double out = b.y > l_.line(b.x) ? 1 : -1, r = 0.3 + 0.2 * b.high;
            double x, y;
            b.spot(0.1, out * (b.half + 0.75), x, y);
            features.push_back({Feature::Boulder, x - r, x + r, y - 0.9 * r, y + 0.9 * r, 0.9 * r, surfaces::rock});
        }
        for (const Sight& s : l_.sights) {
            const double y = acrossAt(s), c = std::cos(s.yaw), d = std::sin(s.yaw);
            const auto clear = [&](double x, double w, double r) {
                features.erase(std::remove_if(features.begin(), features.end(), [&](const Feature& f) { return f.kind == Feature::Trunk && std::hypot((f.x0 + f.x1) / 2 - x, (f.y0 + f.y1) / 2 - w) < r; }), features.end());
            };
            const auto solid = [&](double along, double aside, double r, double high) {
                const double x = s.x + s.scale * (along * c - aside * d), w = y + s.scale * (along * d + aside * c);
                clear(x, w, s.scale * r + 1.5);
                features.push_back({Feature::Boulder, x - s.scale * r, x + s.scale * r, w - s.scale * r, w + s.scale * r, high, surfaces::rock}); features.back().drawn = false;
            };
            if (s.room() > 0) clear(s.x, y, s.room());
            if (s.up > 3) continue;  // it hangs in the air, so there is room to ride under it
            switch (s.kind) {
            case Sight::Icefall: for (double a : {-5.0, -2.5, 0.0, 2.5, 5.0}) solid(a, 0, 1.9, 6); break;
            case Sight::Gondola: solid(0, 0, 1.3, 1.6); break;
            case Sight::Mine: for (double a : {-2.6, 2.6}) for (double b : {-2.2, 2.2}) solid(a, b, 0.6, 5); solid(-6, 0, 2.6, 4); break;
            case Sight::Trestle: for (double b : {-41.0, -29.0, -17.0, 17.0, 29.0, 41.0}) for (double a : {-1.6, 1.6}) solid(a, b, 0.7, 7); break;
            case Sight::Arch: for (double b : {-7.2, 7.2}) solid(0, b, 2.3, 6); break;
            case Sight::Elk: solid(0, 0, 0.7, 1.4); break;
            case Sight::Gun: solid(0, 0, 0.8, 2.6); break;
            case Sight::Boards: for (double a : {-2.2, -1.1, 0.0, 1.1, 2.2}) solid(a, 0, 0.55, 1.7); break;
            case Sight::Sled: for (double a : {-0.9, 0.2, 1.0}) solid(a, 0, 0.5, 0.8); break;
            case Sight::Lamp: solid(0, 0, 0.3, 5); break;
            case Sight::Signal: for (double b : {-14.5, 14.5}) solid(0, b, 0.3, 8); break;
            case Sight::Cab: for (double a : {-1.4, 0.0, 1.4}) solid(a, 0, 0.9, 1.5); break;
            case Sight::House: if (s.up < -0.5) break;  // the snow on its roof is what is solid, see `roofs`
                for (double a : {-2.6, 0.0, 2.6}) for (double b : {1.6, 4.5, 7.4}) solid(a, b, 1.6, 10); break;
            case Sight::Lot: for (double a : {-7.6, 7.6}) for (double b : {-9.0, -3.0, 3.0, 9.0}) solid(a, b, 2.4, 1.6); break;
            case Sight::Bent: for (double b : {-3.1, 3.1}) solid(0, b, 0.28, 5); break;
            case Sight::OldTree: solid(0, 0, 0.6, 8); break;
            case Sight::Buoy: solid(0, 0, 0.6, 2.6); break;
            case Sight::Lighthouse: solid(0, 0, 3.6, 16); break;
            case Sight::Cottage: for (double a : {-2.2, 0.0, 2.2}) for (double b : {1.3, 4.2}) solid(a, b, 1.5, 6); break;
            case Sight::Snowman: solid(0, 0, 0.7, 2.8); break;
            case Sight::Judges: for (double a : {-2.0, 2.0}) for (double b : {0.0, 2.4}) solid(a, b, 0.3, 6); break;
            case Sight::Crowd: for (double a : {-3.3, -1.1, 1.1, 3.3}) solid(a, 0.3, 1.1, 1.8); break;
            case Sight::StartArch: for (double b : {-7.5, 7.5}) solid(0, b, 0.7, 5); break;
            case Sight::Wheel: solid(-3.4, 0, 2.6, 4); solid(0.8, 0, 1.0, 4); break;
            default: break;
            }
        }
    }

    // No trunk beside a landing between trees. The gap in the wood is all that tells of one: tree runs carry no marks (Josh, 2026-12-30).
    void openLandings() {
        const auto hides = [&](const Run& r, double lip, const Feature& f) {
            const double x = (f.x0 + f.x1) / 2, y = (f.y0 + f.y1) / 2;
            return x > lip - 5 && x < lip + 40 && std::fabs(y - r.line(x)) < (x < lip + 24 ? 5.0 : 3.8);
        };
        features.erase(std::remove_if(features.begin(), features.end(), [&](const Feature& f) {
            return f.kind == Feature::Trunk && std::any_of(run_.begin(), run_.end(), [&](const Run& r) {
                return (r.kicker > 0 && hides(r, r.kicker, f)) || std::any_of(r.pieces.begin(), r.pieces.end(), [&](const Piece& p) { return p.shows() && hides(r, p.at, f); });
            });
        }), features.end());
    }
    static double chance(int i, int k, double salt) { const double v = std::sin(i * 12.9898 + k * 78.233 + salt) * 43758.5453; return v - std::floor(v); }
    // One of the strokes that show slow snow, like the cuts that boards leave: bent, thin at both ends, of any length. `way` is where the run goes.
    void stroke(int i, int k, double x, double y, double way, double size) {
        const auto any = [&](double salt) { return chance(i, k, salt); };
        const double turn = way + (any(4) < 0.5 ? -1 : 1) * (0.35 + 0.75 * any(5)), out = (0.3 + 0.55 * any(6)) * size, bend = 0.5 * (any(7) - 0.5) * out, a = std::cos(turn), b = std::sin(turn);
        Dye cut{{}, 0.07 + 0.07 * any(8)};
        cut.flick = true;
        for (int j = -2; j <= 2; ++j) { const double u = out * j / 2, v = bend * (1 - j * j / 4.0); cut.through.push_back({x + a * u - b * v, y + b * u + a * v, 0}); }
        dyes.push_back(std::move(cut));
    }
    void paintLines() {
        poles = l_.poles;
        dyes.clear();
        if (mountain) {  // the slow snow inside bends there. Fewer and longer ones than on the other runs, for there are miles of it
            for (const Trail& t : mountain->trails) if (t.groomed) for (size_t i = 6; i + 6 < t.points.size(); i += 2) {
                const Trail::Point &p = t.points[i], &q = t.points[i - 6], &r = t.points[i + 6];
                const double way = std::atan2(r.y - q.y, r.x - q.x), half = Mountain::groomedHalf(p.x);
                for (int k = -int(half / 1.6); k <= int(half / 1.6); ++k) {
                    const double off = (k + 0.8 * chance(int(i), k, 2) - 0.4) * 1.6, on = 1.6 * chance(int(i), k, 1), x = p.x + on * std::cos(way) - off * std::sin(way), y = p.y + on * std::sin(way) + off * std::cos(way);
                    if (std::fabs(off) < half - 1 && mountain->cutUp(x, y) > 0.35 + 0.3 * chance(int(i), k, 3)) stroke(int(i), k, x, y, way, 1.3);
                }
            }
        }
        if (!l_.official()) return;
        dyes.insert(dyes.end(), l_.dyes.begin(), l_.dyes.end());
        for (const Dye& d : dyes) if (d.clear > 0) features.erase(std::remove_if(features.begin(), features.end(), [&](const Feature& f) {
            return f.kind == Feature::Trunk && std::any_of(d.through.begin(), d.through.end(), [&](const Vec3& p) { return std::hypot(p.x - (f.x0 + f.x1) / 2, p.y - (f.y0 + f.y1) / 2) < d.clear; });
        }), features.end());
        const auto along = [&](double x0, double x1, const auto& at, const auto& there) {  // only where `there` says so
            std::vector<Vec3> line;
            const auto done = [&] { if (line.size() > 1) dyes.push_back({line, 0.3}); line.clear(); };
            for (double x = x0; x <= x1; x += 2) if (there(x)) line.push_back({x, at(x), 0}); else done();
            done();
        };
        const auto whole = [&](double x) { return std::none_of(l_.notches.begin(), l_.notches.end(), [&](const Notch& n) { return x > n.x - 1 && x < n.x + n.gap + 2.5; }); };  // a line over a gap would stand up in teeth
        if (l_.marked) for (double side : {-1.0, 1.0}) along(14, length, [&](double x) { return l_.line(x) + side * (l_.half(x) - 0.3); }, whole);
        // Nobody races between trees that stand right at the edge.
        if (l_.marked && l_.startLine > 0) features.erase(std::remove_if(features.begin(), features.end(), [&](const Feature& f) {
            const double x = (f.x0 + f.x1) / 2, y = (f.y0 + f.y1) / 2;
            if (f.kind != Feature::Trunk || x < 0 || x > length) return false;
            for (double at = std::max(0.0, x - 9); at <= x + 9; at += 1.5) for (double side : {-1.0, 1.0}) if (std::hypot(at - x, l_.line(at) + side * l_.half(at) - y) < 9) return true;
            return false;
        }), features.end());
        for (const Brink& b : l_.brinks) if (b.cliff())
            along(b.x0, b.x1, [&](double x) { return l_.line(x) + b.side * (l_.half(x) + b.off - 1.6); }, [&](double x) { return b.share(x) > 0.15 && whole(x); });
        if (const double x = l_.startLine; x > 0) { const double out = l_.half(x) + 1, y = l_.line(x); dyes.push_back({{{x, y - out, 0}, {x, y, 0}, {x, y + out, 0}}, 0.6}); }
        // Where all of the way is soft there is nothing to choose, and the wash will do.
        if (!l_.patches.empty()) for (int i = 0; i * 1.5 < length; ++i) {
            int soft = 0;
            for (int k = -4; k <= 4; ++k) soft += slowed(i * 1.5, trackCentre(i * 1.5) + k * trackHalf(i * 1.5) / 5) > 0.4;
            const double half = trackHalf(i * 1.5), apart = std::min(1.3, half / 4);  // a narrow track gets smaller ones, closer together
            if (soft > 0 && soft < 8) for (int k = -int(half / apart); k <= int(half / apart); ++k) {
                const auto any = [&](double salt) { return chance(i, k, salt); };
                const double x = (i + 0.8 * any(1)) * 1.5, y = trackCentre(x) + (k + 0.8 * any(2) - 0.4) * apart;
                if (std::fabs(y - trackCentre(x)) > trackHalf(x) - apart || slowed(x, y) < 0.35 + 0.3 * any(3)) continue;
                stroke(i, k, x, y, 0, std::min(1.0, half / 5));
            }
        }
        const double half = std::min(10.0, l_.half(length));
        // The finish is a chequered band.
        const int squares = std::max(1, int(half));
        for (int row = 0; row < 2; ++row) for (int i = -squares; i < squares; ++i) if ((i + row) & 1) { const double y = l_.line(length) + i + 0.5; dyes.push_back({{{length + row, y, 0}, {length + row + 1, y, 0}}, 1}); }
    }
};

}  // namespace board

// Files of the game's own runs. In the game the host reads them; tests and tools read them from Levels/ by themselves, in LevelFile.h.
#include "LevelFile.h"
