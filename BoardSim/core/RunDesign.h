// A number for how a run is designed, so that the trail map can tell one that was finished from one that has changed since.
// It is made from what a level's file says (Layout.h) and not from the hill that comes out of it. So it changes by itself with
// any change to that run, and stays when something all runs share does: the riding, the snow, how trees are planted. Words
// don't count. Standard C++17, no engine dependency.
#pragma once
#include "Courses.h"
#include <cmath>
#include <cstdint>
#include <iterator>
#include <string>
#include <tuple>
#include <type_traits>
#include <vector>

namespace board {

// While the game is being made, the trail map tells a finished run that has changed since from one that is as it was. Set this to
// false for a release: then what was finished stays finished.
inline constexpr bool tellChangedRuns = true;

namespace design {
// Whatever else a level is made of, part by part. One that still has the value everything starts out with is passed over, so a
// new part added at the end of one of these, or anywhere in Layout, leaves the runs that don't use it as they were. If one of these
// lines doesn't compile, something has a new part: add it here, too.
inline auto parts(const Rollers& it) { const auto& [a, b, c, d, e, f, g] = it; return std::tie(a, b, c, d, e, f, g); }
inline auto parts(const Patch& it) { const auto& [a, b, c, d, e, f, g, h, i] = it; return std::tie(a, b, c, d, e, f, g, h, i); }
inline auto parts(const Mound& it) { const auto& [a, b, c, d, e] = it; return std::tie(a, b, c, d, e); }
inline auto parts(const Moguls& it) { const auto& [a, b, c, d, e, f, g, h, i, j, k] = it; return std::tie(a, b, c, d, e, f, g, h, i, j, k); }
inline auto parts(const Pillow& it) { const auto& [a, b, c, d, e, f, g] = it; return std::tie(a, b, c, d, e, f, g); }
inline auto parts(const Rib& it) { const auto& [a, b, c, d, e, f, g, h, i] = it; return std::tie(a, b, c, d, e, f, g, h, i); }
inline auto parts(const Ledge& it) { const auto& [a, b, c, d, e, f, g, h, i, j, k, l] = it; return std::tie(a, b, c, d, e, f, g, h, i, j, k, l); }
inline auto parts(const Table& it) { const auto& [a, b, c, d, e, f, g, h, i] = it; return std::tie(a, b, c, d, e, f, g, h, i); }
inline auto parts(const FlowJump& it) { const auto& [a, b, c, d, e, f] = it; return std::tie(a, b, c, d, e, f); }
inline auto parts(const Rise& it) { const auto& [a, b, c, d, e, f, g, h, i, j] = it; return std::tie(a, b, c, d, e, f, g, h, i, j); }
inline auto parts(const Pipe& it) { const auto& [a, b, c, d, e, f, g, h, i] = it; return std::tie(a, b, c, d, e, f, g, h, i); }
inline auto parts(const Quarter& it) { const auto& [a, b, c, d, e, f, g, h, i, j, k] = it; return std::tie(a, b, c, d, e, f, g, h, i, j, k); }
inline auto parts(const RiverNode& it) { const auto& [a, b, c, d, e] = it; return std::tie(a, b, c, d, e); }
inline auto parts(const MetalLine& it) { const auto& [a, b, c, d, e] = it; return std::tie(a, b, c, d, e); }
inline auto parts(const Feature& it) { const auto& [a, b, c, d, e, f, g, h, i, j, k, l, m, n] = it; return std::tie(a, b, c, d, e, f, g, h, i, j, k, l, m, n); }
inline auto parts(const Roof& it) { const auto& [a, b, c, d, e, f, g, h, i, j, k, l] = it; return std::tie(a, b, c, d, e, f, g, h, i, j, k, l); }
inline auto parts(const Path& it) { const auto& [a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p] = it; return std::tie(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p); }
inline auto parts(const Charge& it) { const auto& [a, b, c, d, e, f, g, h, i, j] = it; return std::tie(a, b, c, d, e, f, g, h, i, j); }
inline auto parts(const Cavern& it) { const auto& [a, b, c, d, e, f, g] = it; return std::tie(a, b, c, d, e, f, g); }
inline auto parts(const Fold& it) { const auto& [a, b, c, d, e, f, g, h, i, j, k] = it; return std::tie(a, b, c, d, e, f, g, h, i, j, k); }
inline auto parts(const Straight& it) { const auto& [a, b] = it; return std::tie(a, b); }
inline auto parts(const Heave& it) { const auto& [a, b, c, d, e, f, g, h, i] = it; return std::tie(a, b, c, d, e, f, g, h, i); }
inline auto parts(const Snap& it) { const auto& [a, b, c, d, e, f] = it; return std::tie(a, b, c, d, e, f); }
inline auto parts(const Pole& it) { const auto& [a, b, c] = it; return std::tie(a, b, c); }
inline auto parts(const Dye& it) { const auto& [a, b, c, d] = it; return std::tie(a, b, c, d); }
inline auto parts(const Layout::Restart& it) { const auto& [a, b] = it; return std::tie(a, b); }
inline auto parts(const Brink& it) { const auto& [a, b, c, d, e, f, g, h, i] = it; return std::tie(a, b, c, d, e, f, g, h, i); }
inline auto parts(const Crack& it) { const auto& [a, b, c, d, e, f] = it; return std::tie(a, b, c, d, e, f); }
inline auto parts(const Notch& it) { const auto& [a, b, c, d, e, f, g, h, i] = it; return std::tie(a, b, c, d, e, f, g, h, i); }
inline auto parts(const Sight& it) { const auto& [a, b, c, d, e, f, g] = it; return std::tie(a, b, c, d, e, f, g); }
inline auto parts(const Wild& it) { const auto& [a, b, c, d, e, f] = it; return std::tie(a, b, c, d, e, f); }
inline auto parts(const Island& it) { const auto& [a, b, c, d, e] = it; return std::tie(a, b, c, d, e); }
inline auto parts(const Bit& it) { const auto& [a, b, c, d, e, f, g, h] = it; return std::tie(a, b, c, d, e, f, g, h); }
inline auto parts(const Way& it) { const auto& [a, b, c, d, e, f, g, h, i, j, k, l] = it; return std::tie(a, b, c, d, e, f, g, h, i, j, k, l); }
inline auto parts(const Layout::Hut& it) { const auto& [a, b, c] = it; return std::tie(a, b, c); }
inline auto parts(const Trace& it) { const auto& [a, b, c, d, e] = it; return std::tie(a, b, c, d, e); }
inline auto parts(const PlacedModel& it) { const auto& [a, b, c, d, e, f, g, h, i] = it; return std::tie(a, b, c, d, e, f, g, h, i); }
inline auto parts(const Piece& it) { const auto& [a, b, c] = it; return std::tie(a, b, c); }
}  // namespace design

class RunDesign {
public:
    // A whole number above 0, small enough to be kept exactly in a double. Runs whose numbers differ are different.
    static double of(const Layout& l) { RunDesign d; d.layout(l); return d.number(); }
    // Of a run or a line on the mountain: the way it goes, how high it lies, and what was built along it.
    static double of(const Mountain& m, const Trail& t) {
        RunDesign d;
        d.add(t.groomed);
        d.add(double(t.points.size()));
        for (size_t i = 0; i < t.points.size(); i += 10) {
            const Trail::Point& p = t.points[i];
            for (double v : {p.x, p.y, m.bare(p.x, p.y)}) d.add(std::round(v));  // m
            if (t.groomed) for (double off : {-6.0, 6.0}) d.add(std::round(4 * m.cutUp(p.x, p.y + off)));  // the slow snow inside its bends
        }
        for (const Bit& b : m.bits.all()) for (size_t i = 0; t.groomed && i < t.points.size(); i += 10)
            if (std::hypot(b.x - t.points[i].x, b.y - t.points[i].y) < 24) { d.add(b); break; }
        return d.number();
    }

private:
    uint64_t h_ = 14695981039346656037ull;

    double number() const { return double(((h_ ^ (h_ >> 48)) & 0xffffffffffffull) | 1); }
    void byte(uint8_t b) { h_ = (h_ ^ b) * 1099511628211ull; }
    void whole(int64_t v) { for (int i = 0; i < 8; ++i) byte(uint8_t(uint64_t(v) >> (8 * i))); }
    void name(const char* words) { for (; *words; ++words) byte(uint8_t(*words)); byte(0); }

    // To a tenth of a millimetre, so that another compiler comes to the same number.
    void add(double v) { whole(std::llround(std::max(-1e12, std::min(1e12, v)) * 1e4)); }
    template <class T> std::enable_if_t<std::is_integral_v<T> || std::is_enum_v<T>> add(T v) { whole(int64_t(v)); }
    void add(const char*) {}  // words
    void add(const Section&) {}
    void add(const std::vector<Photographer>&) {}  // who looks on doesn't change the run
    void add(const std::string&) {}
    void add(const std::shared_ptr<const ModelFile>& s) {
        if (!s) return;
        for (const auto* all : {&s->skin, &s->cut}) { whole(int64_t(all->size())); for (const ModelFile::Tri& t : *all) { add(t.a); add(t.b); add(t.c); whole(t.matter); } }
    }
    void add(const std::shared_ptr<const MetalLine>& b) { if (b) add(*b); }
    void add(const std::shared_ptr<const Curve>& c) { if (c) add(*c); }
    void add(const Vec3& v) { add(v.x); add(v.y); add(v.z); }
    void add(const Curve& c) {
        whole(int64_t(c.keys().size()) * 2 + c.flows());
        for (const Curve::Key& k : c.keys()) { add(k.x); add(k.value); }
    }
    // By its name, if it has one: how a kind of snow rides is no part of a run.
    void add(const Surface& s) {
        struct Named { const char* name; Surface snow; };
        static const Named all[] = {{"groomed", surfaces::groomed}, {"powder", surfaces::powder}, {"medium", surfaces::medium}, {"untouched", surfaces::untouched}, {"deep", surfaces::deep}, {"bottomless", surfaces::bottomless}, {"chopped", surfaces::chopped},
            {"metal", surfaces::metal}, {"wood", surfaces::wood}, {"rock", surfaces::rock}, {"ice", surfaces::ice()}};
        for (const Named& n : all) if (s.glide == n.snow.glide && s.scrape == n.snow.scrape && s.hold == n.snow.hold && s.loose == n.snow.loose && s.depth == n.snow.depth) { name(n.name); return; }
        for (double v : {s.glide, s.scrape, s.hold, s.loose, s.depth}) add(v);
    }
    template <class T> void add(const std::vector<T>& all) { whole(int64_t(all.size())); for (const T& one : all) add(one); }

    // Anything in design::parts, part by part.
    template <class T> auto add(const T& it) -> decltype(design::parts(it), void()) {
        static const T fresh{};
        each(design::parts(it), design::parts(fresh), std::make_index_sequence<std::tuple_size_v<decltype(design::parts(it))>>{}, [](size_t i, RunDesign& d) { d.whole(int64_t(i)); });
        whole(-1);
    }
    template <class Parts, size_t... I, class Call> void each(const Parts& now, const Parts& fresh, std::index_sequence<I...>, const Call& call) {
        const auto one = [&](size_t i, const auto& a, const auto& b) {
            RunDesign mine, plain;
            mine.add(a);
            plain.add(b);
            if (mine.h_ != plain.h_) { call(i, *this); whole(int64_t(mine.h_)); }
        };
        (one(I, std::get<I>(now), std::get<I>(fresh)), ...);
    }
    void layout(const Layout& l) {
        static constexpr const char* names[] = {
            "length", "side", "startY", "pitch", "line", "half", "flat", "bankLeft", "bankRight", "bowl", "wall", "shoulder", "heaped",
            "tilt", "route", "cut", "chop", "woods", "glades", "rocks", "carved", "kicker", "pieces", "seed", "besides",
            "beside", "marked", "startLine", "snow", "rollers", "patches", "mounds", "moguls", "ribs", "pillows", "ledges", "tables", "jumps", "pipes",
            "quarters", "rivers", "features", "sections", "paths", "charges", "cavern", "folds", "straight", "heaves", "heaveHalf", "seaFrom", "seaTo", "seaWash", "shelf", "trench", "snaps",
<<<<<<< HEAD
            "poles", "dyes", "brinks", "cracks", "notches", "sights", "photographers", "wild", "islands", "bits", "ways", "cuts", "cabin", "remote",
=======
            "poles", "dyes", "brinks", "notches", "sights", "photographers", "roofs", "wild", "islands", "bits", "ways", "cuts", "cabin", "remote",
>>>>>>> origin/claude/next-clean
            "treeless", "laden", "overhead", "traces", "models", "fatal", "thick", "restarts", "tread", "spine"};
        static const Layout fresh;
        const auto all = [](const Layout& it) {
            const auto& [length_, side_, startY_, pitch_, line_, half_, flat_, bankLeft_, bankRight_, bowl_, wall_, shoulder_, heaped_, tilt_,
                route_, cut_, chop_, woods_, glades_, rocks_, carved_, kicker_, pieces_, seed_, besides_, beside_, marked_, startLine_,
                snow_, rollers_, patches_, mounds_, moguls_, ribs_, pillows_, ledges_, tables_, jumps_, pipes_, quarters_, rivers_,
<<<<<<< HEAD
                features_, sections_, paths_, charges_, cavern_, folds_, straight_, heaves_, heaveHalf_, seaFrom_, seaTo_, seaWash_, shelf_, trench_, snaps_, poles_, dyes_, brinks_, cracks_, notches_,
                sights_, photographers_, wild_, islands_, bits_, ways_, cuts_, cabin_, remote_, treeless_, laden_, overhead_, traces_, models_, fatal_, thick_, restarts_, tread_, spine_] = it;
            return std::tie(length_, side_, startY_, pitch_, line_, half_, flat_, bankLeft_, bankRight_, bowl_, wall_, shoulder_, heaped_, tilt_,
                route_, cut_, chop_, woods_, glades_, rocks_, carved_, kicker_, pieces_, seed_, besides_, beside_, marked_, startLine_,
                snow_, rollers_, patches_, mounds_, moguls_, ribs_, pillows_, ledges_, tables_, jumps_, pipes_, quarters_, rivers_,
                features_, sections_, paths_, charges_, cavern_, folds_, straight_, heaves_, heaveHalf_, seaFrom_, seaTo_, seaWash_, shelf_, trench_, snaps_, poles_, dyes_, brinks_, cracks_, notches_,
                sights_, photographers_, wild_, islands_, bits_, ways_, cuts_, cabin_, remote_, treeless_, laden_, overhead_, traces_, models_, fatal_, thick_, restarts_, tread_, spine_);
=======
                features_, sections_, paths_, charges_, cavern_, folds_, straight_, heaves_, heaveHalf_, seaFrom_, seaTo_, seaWash_, shelf_, trench_, snaps_, poles_, dyes_, brinks_, notches_,
                sights_, photographers_, roofs_, wild_, islands_, bits_, ways_, cuts_, cabin_, remote_, treeless_, laden_, overhead_, traces_, models_, fatal_, thick_, restarts_, tread_, spine_] = it;
            return std::tie(length_, side_, startY_, pitch_, line_, half_, flat_, bankLeft_, bankRight_, bowl_, wall_, shoulder_, heaped_, tilt_,
                route_, cut_, chop_, woods_, glades_, rocks_, carved_, kicker_, pieces_, seed_, besides_, beside_, marked_, startLine_,
                snow_, rollers_, patches_, mounds_, moguls_, ribs_, pillows_, ledges_, tables_, jumps_, pipes_, quarters_, rivers_,
                features_, sections_, paths_, charges_, cavern_, folds_, straight_, heaves_, heaveHalf_, seaFrom_, seaTo_, seaWash_, shelf_, trench_, snaps_, poles_, dyes_, brinks_, notches_,
                sights_, photographers_, roofs_, wild_, islands_, bits_, ways_, cuts_, cabin_, remote_, treeless_, laden_, overhead_, traces_, models_, fatal_, thick_, restarts_, tread_, spine_);
>>>>>>> origin/claude/next-clean
        };
        using Parts = decltype(all(l));
        static_assert(std::tuple_size_v<Parts> == std::size(names), "a name for each part of Layout, in its order");
        each(all(l), all(fresh), std::make_index_sequence<std::tuple_size_v<Parts>>{}, [](size_t i, RunDesign& d) { d.name(names[i]); });
    }
};

// The runs as they were on 2026-12-28 (63e6322), just before the game began to keep which design of a run was finished. Whoever finished
// one before that, which their best times show, is taken to have ridden it like this. The number in the middle is Level::remade.
struct EarlierRun { const char* key; int remade; double design; };
inline constexpr EarlierRun earlierRuns[] = {
    {"bunny-hill", 0, 239490158172807.0}, {"mine-road", 0, 181950872948001.0}, {"sidewinder", 0, 188924991130475.0},
    {"ricochet", 0, 106938678034573.0}, {"frozen-river", 1, 56405370219585.0}, {"gully", 0, 112084497539877.0},
    {"boarder-cross", 1, 169786817567807.0}, {"high-wire", 0, 20887433731691.0}, {"tree-run", 0, 80742508214229.0},
    {"bottomless", 0, 157868519815143.0}, {"park", 2, 20303106719111.0}, {"big-park", 2, 216006931137707.0},
    {"big-park-two", 0, 49422741874509.0}, {"park-avenue", 0, 125935114008377.0}, {"top-to-bottom", 0, 117601692039345.0},
    {"goat-path", 1, 228801150271777.0}, {"knuckles", 1, 206966142360463.0}, {"keyhole", 1, 270311591043101.0},
    {"spines", 1, 193242741384735.0}, {"long-way", 0, 107219852499265.0}, {"mountain", 0, 153923108425559.0},
    {"impossible", 0, 33808478733445.0}, {"blasting", 1, 59900994416967.0}, {"folding", 0, 276494262285791.0},
    {"restless", 0, 280812341308163.0}, {"mountain/Long Way Home", 0, 153923108425559.0},
    {"mountain/East Ridge", 0, 200674747672413.0}, {"mountain/Slow Sunday", 0, 236212958978143.0},
    {"mountain/Big Empty", 0, 53108718435343.0}, {"mountain/Skyline", 0, 41413483407337.0},
    {"mountain/The Narrows", 0, 219146571066571.0}, {"mountain/Homeward", 0, 109137196978261.0},
    {"mountain/Last Light", 0, 190619541430039.0}, {"mountain/Cinder Way", 0, 245244163840931.0},
    {"mountain/Backburn", 0, 10010601225353.0}, {"mountain/Meltwater", 0, 106385362124205.0},
    {"mountain/The Smuggler", 0, 189568024866485.0}, {"mountain/The Long Quiet", 0, 41548042787313.0},
    {"mountain/Every Last Birch", 0, 140153992707991.0}, {"mountain/The Far Acre", 0, 79885854054477.0},
    {"mountain/First Tracks", 0, 133752413541157.0}, {"mountain/The Trapline", 0, 96709100283041.0},
    {"mountain/Old Growth", 0, 243637139867783.0}, {"mountain/The Creek", 0, 225052913924049.0},
    {"mountain/Needle Thread", 0, 275280684479507.0}, {"mountain/Cathedral", 0, 234973669537277.0},
    {"mountain/Paperbark", 0, 177602029508815.0}, {"mountain/Rim Walk", 0, 44755974341779.0},
    {"mountain/The Cradle", 0, 73654587129935.0}, {"mountain/Hopscotch", 0, 35830068195135.0},
    {"mountain/Old Church Road", 0, 268991063532597.0}, {"mountain/Headland", 0, 186803892479479.0},
    {"mountain/Lamplighter", 0, 65615376857009.0}
};
inline const EarlierRun* earlierRun(const std::string& key) {
    for (const EarlierRun& e : earlierRuns) if (key == e.key) return &e;
    return nullptr;
}

}  // namespace board
