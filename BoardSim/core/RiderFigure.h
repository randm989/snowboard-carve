// RiderFigure: the other people on the mountain, as one list of plain triangles each. Standard
// C++17, no engine dependency. The body is made here from the bones that RiderPose.h poses.
//
// Clothes are tubes: rings of points round a bone in the rest pose, each carried by one or two
// bones, joined into a skin. A ring at a joint takes half the turn, so a bent knee stays closed.
// Tones are plain greys, chosen so that parts which meet differ. The ink pass does the rest. Only the
// scarf of a friend has a colour, from Scarves.h. Where Person.h has a model of somebody, it wears the same greys instead,
// and only the board, the bindings, a rucksack and the loose ends of the scarf are made here.
#pragma once
#include "Person.h"
#include "RiderPose.h"
#include "Scarves.h"
#include "Scenery.h"

namespace rider {

struct Outfit {
    double tall = 1, broad = 1;                    // against the player's body; a child is about 0.68 tall
    double jacket = 0.1, trousers = 0.2, hatTone = 0.08, boardTone = 0.06;  // 0 is ink, 0.8 bare paper. Never a colour.
    enum Hat { Helmet, Beanie, Pompom, Hood, HatCount } hat = Helmet;
    enum Cut { Plain, Baggy, Long, Puffy, CutCount } cut = Plain;
    int pattern = 0;       // 0 plain, 1 a band across the chest, 2 dark shoulders, 3 one pale sleeve
    bool pack = false;     // a rucksack
    int scarf = -1;        // its dye, or -1 for none
    int self = -1;         // a Person::Who for somebody who has a model of their own, or -1 for one that fits the clothes
    enum Skis { NoSkis, OnSkis, WithPoles };
    int skis = NoSkis;     // on skis and not on a board. Animator::skis says how they stand on them

    bool child() const { return tall < 0.8; }

    int model() const { return self >= 0 ? self : child() ? int(Person::Child) : int(Person::Helmet) + int(hat); }
};
static_assert(int(Person::Beanie) - int(Person::Helmet) == int(Outfit::Beanie) && int(Person::Hood) - int(Person::Helmet) == int(Outfit::Hood));

class FigurePainter {
public:
    FigurePainter(board::Shape& mesh_, const Animator& animator, const board::State& s, const Outfit& outfit, int detail_, double sink)
        : mesh(mesh_), o(outfit), pose(animator.pose), afoot(animator.afoot), rides(s.board), detail(detail_ < 0 ? 0 : detail_ > 2 ? 2 : detail_), fine(detail_ > 2),
          hung(animator.scarf), roll(animator.skis.lean), falls(s.fall != board::Fall::None), origin(s.pos - s.up * sink + seated(s, animator.goofy, outfit.tall)), ahead(s.heading * outfit.tall), right(cross(s.up, s.heading) * outfit.tall), up(s.up * outfit.tall), used(mesh_.vertices.size()) {}

    // A chair is made for a grown-up, whose board hangs this far below and ahead of the seat. Somebody smaller sits on it all the same.
    static Vec3 seated(const board::State& s, bool goofy, double tall) {
        return s.seated ? (s.up * 0.45 - cross(s.up, s.heading) * (goofy ? -0.58 : 0.58)) * (1 - tall) : Vec3{};
    }
    void draw() {
        if (o.skis) { for (double side : {1.0, -1.0}) { ski(side); if (o.skis == Outfit::WithPoles && detail > 0) pole(side); } }
        else if (!afoot) deck();
        const Person* const model = detail > 0 ? Person::of(o.model()) : nullptr;
        if (model) {
            dress(*model, model->level[fine ? 0 : detail == 2 ? 1 : 2]);
            if (detail == 2 && !afoot && !o.skis) for (double side : {1.0, -1.0}) binding(side, against(o.trousers, 0.07, 0.5), model);
            if (o.pack) pack();
            if (o.scarf >= 0) { if (!model->scarf) wound(); if (hung) ends(); }
            room(used);
            return;
        }
        for (double side : {1.0, -1.0}) { leg(side); arm(side); }
        jacket();
        head();
        if (o.pack && detail > 0) pack();
        if (o.scarf >= 0) scarf();
        room(used);
    }

private:
    static constexpr double pi = 3.14159265358979;
    static constexpr int most = 12;

    // Left side and rest pose, like `bones`. A width of 0 closes the tube in a point.
    struct Ring {
        Vec3 at;
        double wide, deep;      // half sizes
        Bone from, to;
        double share = 0;       // how much of it follows `to`
        int least = 0;          // the lowest detail that has it
        double tip = 0;         // the front of the ring is this much higher for its depth
        double legs = 0;        // how much of the front goes with the thighs
    };
    struct Cloth {
        int around = 8;
        double side = 1;                  // -1 mirrors it to the right
        Vec3 u{1, 0, 0}, v{0, 1, 0};
        double square = 0;                // 0 round, 1 boxy
        double fold = 0;                  // depth of the creases, against the width
        double wide = 1;
        double start = 0, sweep = 2 * pi; // less than a full turn is an open strip
    };
    board::Shape& mesh;
    const Outfit& o;
    const std::array<BonePose, BoneCount>& pose;
    const bool afoot;  // without a board
    const int rides;   // which of Boards.h
    const int detail;
    const bool fine;  // so close that a model shows all it has
    const bool hung;  // the ends of the scarf move
    const double roll;  // how far skis are on their edges
    const bool falls;
    const Vec3 origin, ahead, right, up;
    size_t used;  // corners in the list; it is made longer in steps, which is quicker than one by one

    static Bone other(Bone b) { return b >= ClavicleL && b <= HandL ? Bone(b + 4) : b >= ThighL && b <= FootL ? Bone(b + 3) : b; }
    static double against(double tone, double dark, double pale) { return tone > 0.3 ? dark : pale; }
    int pick(int far, int middle, int near) const { return detail == 0 ? far : detail == 1 ? middle : near; }
    Vec3 turned(const Vec3& v) const { return ahead * v.x + right * v.y + up * v.z; }
    Vec3 world(const Vec3& p) const { return origin + turned(p); }
    Vec3 carried(Bone b, const Vec3& p) const { return pose[size_t(b)].pos + pose[size_t(b)].turn * (p - bones[b].rest); }
    // The same for a part of the board, which can be longer and wider than the first one.
    Vec3 laid(Bone b, const Vec3& p, const Vec3& size) const { const Vec3 out = p - bones[b].rest; return pose[size_t(b)].pos + pose[size_t(b)].turn * Vec3{out.x * size.x, out.y * size.y, out.z * size.z}; }
    static Vec3 normal(const Vec3& v) { return v * (1 / std::sqrt(dot(v, v) + 1e-18)); }

    void corner(const Vec3& p, const Vec3& n, double tone) {
        if (used == mesh.vertices.size()) room(used + 1200);
        mesh.indices[used] = unsigned(used);
        mesh.vertices[used++] = {float(p.x), float(p.y), float(p.z), float(n.x), float(n.y), float(n.z), float(tone)};
    }
    void room(size_t count) { mesh.vertices.resize(count); mesh.indices.resize(count); }
    void flat(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& out, double tone) {
        const Vec3 n = normal(cross(b - c, a - c));
        const bool turn = dot(n, out) < 0;
        const Vec3 m = turn ? n * -1 : n;
        corner(a, m, tone); corner(turn ? c : b, m, tone); corner(turn ? b : c, m, tone);
    }

    // Joins the rings that this detail has, but for the last `without`. toneOf(ring, step round) gives each patch its tone.
    template <int count, class Tone> void tube(const Ring (&all)[count], const Cloth& c, const Tone& toneOf, int without = 0) {
        static_assert(count <= most, "too many rings");
        const int n = c.around;
        const bool open = c.sweep < 6;
        const int points = open ? n + 1 : n;
        // Few corners lose width, so they stand a little further out.
        const double fat = c.wide * (n < 4 ? 1.3 : n < 6 ? 1.14 : n < 8 ? 1.05 : 1.02);
        double cosine[most + 1], sine[most + 1], twice[most + 1][2];
        for (int k = 0; k < points; ++k) {
            const double angle = c.start + c.sweep * k / n, x = std::cos(angle), y = std::sin(angle), out = 1 + c.square * 0.8 * x * x * y * y;
            cosine[k] = x * out * fat; sine[k] = y * out * fat;
            twice[k][0] = 2 * x * y; twice[k][1] = x * x - y * y;
        }
        Vec3 p[most][most + 1], axis[most];
        double worn[most][most + 1] = {};
        int which[most], rows = 0;
        for (int i = 0; i < count - without; ++i) {
            const Ring& r = all[i];
            if (r.least > detail) continue;
            const Bone from = c.side < 0 ? other(r.from) : r.from, to = c.side < 0 ? other(r.to) : r.to;
            const Vec3 at{r.at.x * c.side, r.at.y, r.at.z}, u{c.u.x * c.side, c.u.y, c.u.z}, v = c.v + Vec3{0, 0, r.tip};
            const Quat a = pose[size_t(from)].turn;
            Quat q = a;
            Vec3 middle = carried(from, at);
            if (r.share > 0) {
                const Quat b = pose[size_t(to)].turn;
                const double t = r.share, w = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0 ? -t : t;
                q = unit(Quat{a.x * (1 - t) + b.x * w, a.y * (1 - t) + b.y * w, a.z * (1 - t) + b.z * w, a.w * (1 - t) + b.w * w});
                middle = middle * (1 - t) + carried(to, at) * t;
            }
            const Vec3 m = world(middle), U = turned(q * u) * r.wide, V = turned(q * v) * r.deep;
            axis[rows] = normal(turned(q * cross(u, c.v))) * c.side;
            const double slant = std::sin(i * 2.4 + c.side), level = std::cos(i * 2.4 + c.side);  // folds wind round the limb
            for (int k = 0; k < points; ++k) {
                const double crease = c.fold > 0 ? twice[k][0] * level + twice[k][1] * slant : 0, f = 1 + c.fold * crease;
                worn[rows][k] = crease * std::fabs(crease);
                p[rows][k] = m + U * (cosine[k] * f) + V * (sine[k] * f);
                if (r.legs <= 0) continue;
                const Vec3 rest = at + u * (r.wide * cosine[k]) + v * (r.deep * sine[k]);
                const double left = std::min(1.0, std::max(0.0, 0.5 + rest.x / 0.2)), go = r.legs * (sine[k] > 0 ? 1 : 1 + 0.75 * sine[k] / fat);
                p[rows][k] = p[rows][k] * (1 - go) + world(carried(ThighR, rest) * (1 - left) + carried(ThighL, rest) * left) * go;
            }
            which[rows++] = i;
        }
        // Tubes run up or down the body and either hand round it, so find which way is out.
        const Vec3 along{all[count - 1].at.x - all[0].at.x, all[count - 1].at.y - all[0].at.y, all[count - 1].at.z - all[0].at.z};
        const double out = dot(cross(c.u, c.v), along) < 0 ? -c.side : c.side, end = dot(cross(c.u, c.v), along) < 0 ? -1 : 1;
        Vec3 normals[most][most + 1];
        for (int i = 0; i < rows; ++i)
            for (int k = 0; k < points; ++k) {
                if (all[which[i]].wide <= 0) { normals[i][k] = axis[i] * (i ? end : -end); continue; }
                const int next = open ? std::min(k + 1, n) : (k + 1) % n, last = open ? std::max(k - 1, 0) : (k + n - 1) % n;
                normals[i][k] = normal(cross(p[i][next] - p[i][last], p[std::min(i + 1, rows - 1)][k] - p[std::max(i - 1, 0)][k])) * out;
            }
        // Dark cloth catches light along its folds, pale cloth has shade in them. Without this both are flat in ink.
        const auto put = [&](int i, int k, double tone) {
            if (::scarf::dyed(float(tone))) { corner(p[i][k], normals[i][k], ::scarf::lit(float(tone), 1 + 0.45 * std::min(0.0, worn[i][k]))); return; }
            corner(p[i][k], normals[i][k], tone < 0.3 ? tone + 0.24 * std::max(0.0, worn[i][k]) : tone * (1 + 0.45 * std::min(0.0, worn[i][k])));
        };
        const auto three = [&](int i, int k, int j, int l, int g, int m, double tone) {
            put(i, k, tone);
            if (out > 0) std::swap(j, g), std::swap(l, m);
            put(j, l, tone);
            put(g, m, tone);
        };
        for (int i = 0; i + 1 < rows; ++i)
            for (int k = 0; k < n; ++k) {
                const int next = open ? k + 1 : (k + 1) % n;
                const double tone = toneOf(which[i], k);
                if (all[which[i]].wide > 0) three(i, k, i, next, i + 1, k, tone);
                if (all[which[i + 1]].wide > 0) three(i, next, i + 1, next, i + 1, k, tone);
            }
    }

    // ---------- a model ----------
    void dress(const Person& who, const Person::Level& l) {
        struct Carry { Vec3 x, y, z, at; } carry[BoneCount];
        for (int b = 0; b < BoneCount; ++b) {
            const Quat q = pose[size_t(b)].turn;
            const Vec3 x = q * Vec3{1, 0, 0}, y = q * Vec3{0, 1, 0}, z = q * Vec3{0, 0, 1}, r = bones[b].rest;
            carry[b] = {turned(x), turned(y), turned(z), world(pose[size_t(b)].pos - (x * r.x + y * r.y + z * r.z))};
        }
        const double leather = against(o.trousers, 0.07, 0.5), wool = against(o.jacket, 0.06, 0.42);
        const double plain[] = {o.jacket, o.trousers, o.hatTone, wool, leather, against(o.jacket, 0.3, 0.55)};
        const bool dyed = who.scarf && o.scarf >= 0;
        const size_t count = l.corners.size();
        std::vector<board::Shape::Vertex> posed(count);
        for (size_t i = 0; i < count; ++i) {
            const Person::Corner& c = l.corners[i];
            const Vec3 p = l.spine[i] + (Vec3{c.x, c.y, c.z} - l.spine[i]) * o.broad;
            Vec3 at, out;
            for (int k = 0; k < 3; ++k) {
                if (!c.share[k]) continue;
                const Carry& b = carry[c.bone[k]];
                const double w = c.share[k] / 255.0;
                at = at + (b.at + b.x * p.x + b.y * p.y + b.z * p.z) * w;
                out = out + (b.x * c.nx + b.y * c.ny + b.z * c.nz) * w;
            }
            out = normal(out);
            posed[i] = {float(at.x), float(at.y), float(at.z), float(out.x), float(out.y), float(out.z), 0};
        }
        room(used + l.indices.size() + 1200);
        for (size_t i = 0; i < l.indices.size(); i += 3) {
            for (size_t k = 0; k < 3; ++k) {
                const uint32_t which = l.indices[i + k];
                const Person::Corner& c = l.corners[which];
                const double fold = (c.shade - 128) / 127.0;
                double tone;
                if (c.part == Person::Own) tone = c.marks && o.hatTone < 0.3 ? 0.62 + c.shade / 1000.0 : c.shade / 255.0;  // a lens under a dark hat is pale, or there would be no face
                else if (c.part == Person::Scarf && dyed) tone = ::scarf::tone(o.scarf, 1 + 0.45 * std::min(0.0, fold));
                else {
                    tone = plain[c.part];
                    if (c.part == Person::Jacket) {
                        if (o.pattern == 1 && (c.marks & Person::Band)) tone = band();
                        else if (o.pattern == 2 && (c.marks & Person::Shoulder)) tone = 0.05;
                        else if (o.pattern == 3 && (c.marks & Person::LeftSleeve)) tone = 0.72;
                    }
                    // As in `tube`: dark cloth catches light along its folds, pale cloth has shade in them.
                    tone = tone < 0.3 ? std::max(0.02, tone + (fold > 0 ? 0.13 : 0.05) * fold) : tone * (1 + (fold < 0 ? 0.42 : 0.10) * fold);
                }
                mesh.vertices[used] = posed[which];
                mesh.vertices[used].tone = float(tone);
                mesh.indices[used] = unsigned(used);
                ++used;
            }
        }
    }

    // ---------- the board ----------
    // Half of its length: how far out, half width, height. The middle arches off the snow, the ends turn up.
    void deck() {
        struct Station { double x, wide, z; int least; };
        static constexpr Station half[] = {{0, 0.127, 0.016, 1}, {0.34, 0.134, 0.010, 2}, {0.57, 0.149, 0, 0},
                                           {0.65, 0.146, 0.014, 2}, {0.71, 0.124, 0.044, 1}, {0.755, 0.074, 0.080, 2}, {0.775, 0.022, 0.098, 0}};
        constexpr int all = int(sizeof(half) / sizeof(half[0]));
        const auto sized = [&](int end) { const auto z = board::Boards::size(rides, end); return Vec3{z.along, z.across, z.up}; };
        const Vec3 middle = sized(0), ends[] = {sized(1), sized(-1)};
        const double thick = detail == 2 ? 0.014 : 0.02;
        Vec3 left[2 * all], rightSide[2 * all], over[2 * all];
        double out[2 * all];
        int n = 0;
        for (int i = 1 - all; i < all; ++i) {
            const Station& s = half[i < 0 ? -i : i];
            if (s.least > detail) continue;
            const double x = i < 0 ? -s.x : s.x, bent = std::min(1.0, std::max(0.0, (s.x - 0.32) / 0.2));
            const Bone tip = i < 0 ? BoardTail : BoardNose;
            const double wide = detail == 0 && s.x > 0.6 ? 0.07 : s.wide;
            const auto at = [&](double y) { const Vec3 p{x, y, s.z}; return world(laid(Board, p, middle) * (1 - bent) + laid(tip, p, ends[i < 0]) * bent); };
            left[n] = at(-wide); rightSide[n] = at(wide);
            out[n] = x;
            over[n] = turned(pose[size_t(bent > 0.5 ? tip : Board)].turn * Vec3{0, 0, thick});
            ++n;
        }
        // As Look/decks.hlsl paints them, but broader: soft is pale with dark ends, stiff dark with a stripe, wide dark between pale ends,
        // and the race one black with a chequered tail and a pale bar toward the nose.
        constexpr double dark = 0.05, pale = 0.74;
        for (int i = 0; i + 1 < n; ++i) {
            const Vec3 a = left[i], b = rightSide[i], c = left[i + 1], d = rightSide[i + 1], t = over[i], w = over[i + 1], across = b - a + d - c;
            const double end = std::max(std::fabs(out[i]), std::fabs(out[i + 1]));
            const double top = rides == board::Boards::AllMountain ? o.boardTone : dark;
            const double base = against(top, 0.12, 0.42);
            flat(a + t, b + t, c + w, t, top); flat(b + t, d + w, c + w, t, top);
            flat(a, b, c, t * -1, base); flat(b, d, c, t * -1, base);
            // Dark all round, or a pale one would be lost on the snow.
            const double bare = rides == board::Boards::Stiff ? 0.15 : rides == board::Boards::Wide ? (end > 0.6 ? 0.42 : 0) : rides == board::Boards::Soft ? (end > 0.72 && detail ? 0 : 0.42) : 0;
            if (bare > 0) {
                const auto lies = [&](const Vec3& from, const Vec3& to, double share, const Vec3& high) { return from * (1 - share) + to * share + high * 1.15; };
                const Vec3 e = lies(a, b, 0.5 - bare, t), f = lies(a, b, 0.5 + bare, t), g = lies(c, d, 0.5 - bare, w), h = lies(c, d, 0.5 + bare, w);
                flat(e, f, g, t, pale); flat(f, h, g, t, pale);
            }
            if (rides == board::Boards::Race && detail) {
                const double at = (out[i] + out[i + 1]) / 2;
                const auto patch = [&](double from, double to, double x0, double x1) {
                    const auto spot = [&](double x, double y) { return (a * (1 - y) + b * y) * (1 - x) + (c * (1 - y) + d * y) * x + (t * (1 - x) + w * x) * 1.15; };
                    const Vec3 e = spot(x0, from), f = spot(x0, to), g = spot(x1, from), h = spot(x1, to);
                    flat(e, f, g, t, pale); flat(f, h, g, t, pale);
                };
                if (at < -0.3) for (int k = 0; k < 4; ++k) patch(0.08 + 0.21 * k, 0.29 + 0.21 * k, (k + i) % 2 * 0.5, (k + i) % 2 * 0.5 + 0.5);
                if (at > 0.55 && at < 0.7) patch(0.08, 0.92, 0, 1);
            }
            if (detail < 2) continue;
            flat(a, c, a + t, across * -1, top); flat(c, c + w, a + t, across * -1, top);
            flat(b, d, b + t, across, top); flat(d, d + w, b + t, across, top);
        }
    }

    // ---------- skis ----------
    // One under each boot, along its toes. A child's are shorter for their size.
    void ski(double side) {
        struct Station { double y, wide, z; int least; };
        static constexpr Station all[] = {{-0.74, 0.040, 0.012, 0}, {-0.55, 0.046, 0, 1}, {0, 0.036, 0.004, 1}, {0.60, 0.050, 0, 0}, {0.74, 0.056, 0.020, 1}, {0.84, 0.046, 0.065, 1}, {0.90, 0.016, 0.105, 0}};
        constexpr double thick = 0.020;
        const Bone foot = side < 0 ? FootR : FootL;
        const double shorter = o.child() ? Animator::Skis::childs : 1, c = std::cos(roll), q = std::sin(roll);
        // Somebody lying down has their toes anywhere. A ski can't go into the snow, so it gives at the boot and lies on it.
        const Vec3 sole{side * 0.26, -0.01, 0}, under = carried(foot, sole);
        Quat gives;
        if (falls) {
            const Vec3 along = pose[size_t(foot)].turn * Vec3{0, 1, 0};
            const double high = std::max(0.0, under.z - 0.03), rise = std::min(high / (0.74 * shorter), std::max(-high / (0.90 * shorter), along.z));
            const double level = std::hypot(along.x, along.y), keeps = std::sqrt(std::max(0.0, 1 - rise * rise)) / std::max(1e-6, level);
            if (std::fabs(rise - along.z) > 1e-6 && level > 1e-3) {
                const Vec3 to{along.x * keeps, along.y * keeps, rise}, axis = cross(along, to);
                if (const double s = length(axis); s > 1e-6) gives = about(axis * (1 / s), std::atan2(s, dot(along, to)));
            }
        }
        const auto at = [&](double x, double y, double z) { return world(under + gives * (carried(foot, {side * 0.26 + x * c + z * q, y, z * c - x * q}) - under)); };
        const Vec3 above = at(0, 0, 1) - at(0, 0, 0), aside = at(1, 0, 0) - at(0, 0, 0);
        const double top = o.boardTone, base = against(top, 0.12, 0.42);
        const Station* last = nullptr;
        for (const Station& s : all) {
            if (s.least > detail) continue;
            if (last) {
                const double wide = detail ? 1 : 1.5;
                const auto edge = [&](const Station& e, double way, double high) { return at(way * e.wide * wide, e.y * shorter, e.z + high); };
                const Vec3 a = edge(*last, -1, thick), b = edge(*last, 1, thick), d = edge(s, -1, thick), e = edge(s, 1, thick);
                flat(a, b, d, above, top); flat(b, e, d, above, top);
                const Vec3 f = edge(*last, -1, 0), g = edge(*last, 1, 0), h = edge(s, -1, 0), i = edge(s, 1, 0);
                flat(f, g, h, above * -1, base); flat(g, i, h, above * -1, base);
                if (detail == 2) { flat(a, f, d, aside * -1, top); flat(f, h, d, aside * -1, top); flat(b, g, e, aside, top); flat(g, i, e, aside, top); }
            }
            last = &s;
        }
        if (detail < 2) return;
        // What holds the boot, before its toes and behind its heel.
        for (const double y : {0.155, -0.165}) {
            const double deep = 0.030, high = 0.060;
            const auto spot = [&](double x, double v, double z) { return at(0.030 * x, y + deep * v, thick + high * z); };
            const Vec3 front = at(0, 1, 0) - at(0, 0, 0);
            const double tone = against(top, 0.05, 0.6);
            const auto four = [&](const Vec3& a, const Vec3& b, const Vec3& d, const Vec3& e, const Vec3& out) { flat(a, b, d, out, tone); flat(b, e, d, out, tone); };
            four(spot(-1, -1, 1), spot(1, -1, 1), spot(-1, 1, 1), spot(1, 1, 1), above);
            for (double w : {-1.0, 1.0}) {
                four(spot(-1, w, 0), spot(1, w, 0), spot(-1, w, 1), spot(1, w, 1), front * w);
                four(spot(w, -1, 0), spot(w, 1, 0), spot(w, -1, 1), spot(w, 1, 1), aside * w);
            }
        }
    }
    // From the fist down and back, as far as the snow for somebody who stands.
    void pole(double side) {
        const Bone hand = side < 0 ? HandR : HandL;
        const Quat& chest = pose[Spine3].turn;
        const Vec3 fist = carried(hand, {side * 0.60, -0.008, 1.02}), fore = normal(fist - pose[size_t(hand - 1)].pos), down = chest * Vec3{side * 0.10, -0.55, -0.85};
        const Vec3 way = normal(down - fore * (0.6 * dot(down, fore)));
        const double whole = 1.02, far = way.z < -0.1 && fist.z > 0.3 ? std::min(whole, (fist.z - 0.02) / -way.z) : whole;
        const Vec3 u = normal(cross(way, Vec3{0.3, 0.9, 0.2})), v = cross(way, u);
        const double thin = detail == 2 ? 0.009 : 0.013, tone = 0.06;
        const auto rod = [&](double from, double to, double wide, double end) {
            for (int i = 0; i < 3; ++i) {
                const auto at = [&](int k, double along, double r) { const double a = 2 * pi * k / 3; return world(fist + way * along + (u * std::cos(a) + v * std::sin(a)) * r); };
                const Vec3 a = at(i, from, wide), b = at(i + 1, from, wide), d = at(i, to, end), e = at(i + 1, to, end), out = a + b - world(fist + way * from) * 2;
                flat(a, b, d, out, tone); flat(b, e, d, out, tone);
            }
        };
        rod(-0.09, far, thin, thin);
        if (detail == 2) rod(far - 0.085, far - 0.060, 0.045, 0.012);
    }

    // ---------- legs, boots and bindings ----------
    void leg(double side) {
        static constexpr Ring trouser[] = {  // the last one stands in for the boot, far away
            {{0.095, -0.035, 0.97}, 0.110, 0.125, Pelvis, ThighL, 0.35, 1},
            {{0.115, -0.030, 0.87}, 0.122, 0.135, ThighL, ThighL},
            {{0.142, -0.022, 0.72}, 0.108, 0.118, ThighL, ThighL, 0, 2},
            {{0.166, -0.012, 0.60}, 0.096, 0.104, ThighL, CalfL, 0.15, 2},
            {{0.180, -0.008, 0.53}, 0.094, 0.104, ThighL, CalfL, 0.5},
            {{0.198, -0.018, 0.44}, 0.088, 0.100, ThighL, CalfL, 0.9, 1},
            {{0.225, -0.030, 0.31}, 0.086, 0.104, CalfL, CalfL, 0, 2},
            {{0.246, -0.040, 0.21}, 0.094, 0.116, CalfL, FootL, 0.4, 1},
            {{0.255, -0.044, 0.165}, 0.078, 0.102, CalfL, FootL, 0.7, 2},
            {{0.260, -0.020, 0.026}, 0.060, 0.120, FootL, FootL}};
        Cloth c;
        c.around = pick(3, 4, 7); c.side = side;
        c.wide = o.broad * (o.cut == Outfit::Baggy ? 1.18 : 1); c.fold = detail == 2 ? (o.cut == Outfit::Baggy ? 0.10 : 0.06) : 0;
        tube(trouser, c, [&](int, int) { return o.trousers; }, detail ? 1 : 0);
        if (!detail) return;

        static constexpr Ring boot[] = {
            {{0.26, -0.010, 0.026}, 0.058, 0.143, FootL, FootL},
            {{0.26, -0.010, 0.090}, 0.060, 0.143, FootL, FootL, 0, 2},
            {{0.26, -0.045, 0.150}, 0.056, 0.108, FootL, FootL, 0, 1, -0.25},
            {{0.258, -0.058, 0.270}, 0.056, 0.084, FootL, CalfL, 0.4}};
        const double leather = against(o.trousers, 0.07, 0.5);
        c.around = pick(3, 4, 6); c.wide = 1; c.fold = 0; c.square = 0.5; c.start = pi / 2;
        tube(boot, c, [&](int, int) { return leather; });
        if (detail == 2 && !afoot && !o.skis) binding(side, leather);
    }
    // The plate behind the calf and a strap over the foot, round a modelled boot if there is one.
    void binding(double side, double leather, const Person* who = nullptr) {
        const double strap = against(leather, 0.05, 0.6), set = who ? who->boot.back : 0;
        const auto at = [&](double x, double y, double z) { return world(carried(side < 0 ? BindingR : BindingL, {side * (0.26 + x), y, z})); };
        const Vec3 back = at(0, -1, 0.14) - at(0, 0, 0.14);
        const Vec3 rim[] = {at(-0.066, -0.120 - set, 0.03), at(-0.050, -0.152 - set, 0.25), at(0, -0.172 - set, 0.03), at(0, -0.186 - set, 0.28), at(0.066, -0.120 - set, 0.03), at(0.050, -0.152 - set, 0.25)};
        for (int i = 0; i < 4; i += 2)
            for (double way : {1.0, -1.0}) { flat(rim[i], rim[i + 1], rim[i + 2], back * way, 0.26); flat(rim[i + 1], rim[i + 3], rim[i + 2], back * way, 0.26); }
        const Vec3 above = at(0, 0, 1) - at(0, 0, 0), aside = at(1, 0, 0) - at(0, 0, 0);
        const auto band = [&](const Vec3& a, const Vec3& b, const Vec3& d, const Vec3& e, const Vec3& out) { flat(a, b, d, out, strap); flat(b, e, d, out, strap); };
        if (who) {
            const auto edge = [&](int e, int i) { const double* p = who->boot.strap[e][i]; return at(p[0], e ? 0.080 : 0.035, p[1]); };
            for (int i = 0; i < 5; ++i) band(edge(0, i), edge(1, i), edge(0, i + 1), edge(1, i + 1), above + aside * (i - 2.0) * 2);
            return;
        }
        const double arch[][2] = {{-0.070, 0.03}, {-0.045, 0.142}, {0.045, 0.142}, {0.070, 0.03}};
        for (int i = 0; i < 3; ++i) {
            const auto edge = [&](int k, double y) { return at(arch[k][0], y, arch[k][1] - (y > 0.03 ? 0.024 : 0)); };
            band(edge(i, 0.015), edge(i, 0.065), edge(i + 1, 0.015), edge(i + 1, 0.065), above + aside * (i - 1.0) * 3);
        }
    }

    // ---------- arms ----------
    void arm(double side) {
        static constexpr Ring sleeve[] = {
            {{0.135, -0.040, 1.445}, 0.085, 0.095, ClavicleL, ClavicleL, 0, 1},
            {{0.195, -0.040, 1.435}, 0.090, 0.098, ClavicleL, UpperArmL, 0.5},
            {{0.262, -0.043, 1.367}, 0.078, 0.086, UpperArmL, UpperArmL, 0, 2},
            {{0.335, -0.048, 1.289}, 0.070, 0.076, UpperArmL, LowerArmL, 0.1, 2},
            {{0.385, -0.050, 1.235}, 0.069, 0.075, UpperArmL, LowerArmL, 0.5},
            {{0.440, -0.041, 1.180}, 0.064, 0.070, LowerArmL, LowerArmL, 0, 2},
            {{0.505, -0.030, 1.115}, 0.062, 0.066, LowerArmL, LowerArmL, 0, 2},
            {{0.560, -0.021, 1.060}, 0.050, 0.054, LowerArmL, LowerArmL}};
        const bool puffy = o.cut == Outfit::Puffy;
        Cloth c;
        c.around = pick(3, 4, 6); c.side = side; c.u = {0.7071, 0, 0.7071};
        c.wide = o.broad * (puffy ? 1.16 : o.cut == Outfit::Baggy ? 1.1 : 1); c.fold = detail == 2 ? 0.07 : 0;
        const double body = o.pattern == 3 && side > 0 ? 0.72 : o.jacket;
        tube(sleeve, c, [&](int i, int) { return o.pattern == 2 && i < 3 ? 0.05 : o.pattern == 1 && i > 2 && i < 5 && detail ? band() : body; });
        static constexpr Ring mitten[] = {
            {{0.545, -0.024, 1.075}, 0.040, 0.046, LowerArmL, HandL, 0.5, 1},
            {{0.595, -0.012, 1.025}, 0.040, 0.054, HandL, HandL},
            {{0.640, -0.004, 0.980}, 0.036, 0.052, HandL, HandL, 0, 2},
            {{0.672, 0.002, 0.948}, 0, 0, HandL, HandL}};
        if (!detail) return;
        const double wool = against(body, 0.06, 0.42);
        c.around = pick(3, 4, 5); c.wide = 1; c.fold = 0;
        tube(mitten, c, [&](int, int) { return wool; });
        if (detail < 2) return;
        const Bone hand = side < 0 ? HandR : HandL;
        const auto at = [&](double x, double y, double z) { return world(carried(hand, {side * x, y, z})); };
        const Vec3 a = at(0.575, 0.025, 1.020), b = at(0.610, 0.030, 1.010), d = at(0.580, 0.020, 0.985), tip = at(0.612, 0.078, 0.985), m = (a + b + d) * (1.0 / 3);
        flat(a, b, tip, (a + b) * 0.5 - m, wool); flat(b, d, tip, (b + d) * 0.5 - m, wool); flat(d, a, tip, (d + a) * 0.5 - m, wool);
    }
    double band() const { return against(o.jacket, 0.05, 0.72); }

    // ---------- jacket ----------
    void jacket() {
        static constexpr Ring plain[] = {
            {{0, -0.024, 1.595}, 0.102, 0.112, Neck, Head, 0.3},
            {{0, -0.030, 1.535}, 0.112, 0.116, Spine3, Neck, 0.4, 1},
            {{0, -0.035, 1.482}, 0.190, 0.134, Spine3, Spine3, 0, 2},
            {{0, -0.035, 1.400}, 0.222, 0.155, Spine3, Spine3},
            {{0, -0.035, 1.290}, 0.226, 0.168, Spine2, Spine3, 0.5, 2},
            {{0, -0.035, 1.180}, 0.222, 0.168, Spine1, Spine2, 0.5, 1},
            {{0, -0.035, 1.000}, 0.228, 0.174, Pelvis, Spine1, 0.2, 2, 0, 0.05},
            {{0, -0.035, 0.830}, 0.246, 0.188, Pelvis, Pelvis, 0, 0, 0.08, 0.4},
            {{0, -0.035, 0.850}, 0.170, 0.130, Pelvis, Pelvis, 0, 1},
            {{0, -0.040, 0.780}, 0, 0, Pelvis, Pelvis, 0, 2}};
        Ring r[10];
        std::copy(std::begin(plain), std::end(plain), r);
        if (o.cut == Outfit::Long) { r[7].at.z = 0.70; r[7].legs = 0.6; r[7].wide = 0.262; r[7].deep = 0.205; r[6].at.z = 0.93; r[6].legs = 0.2; }
        if (o.cut == Outfit::Puffy) for (int i = 2; i < 8; ++i) { const double k = i % 2 ? 1.12 : 1.03; r[i].wide *= k; r[i].deep *= k; }
        Cloth c;
        c.around = pick(4, 6, 10); c.square = 0.35; c.start = detail ? 0 : pi / 4;
        c.wide = o.broad * (o.cut == Outfit::Baggy ? 1.06 : 1); c.fold = detail == 2 && o.cut != Outfit::Puffy ? 0.025 : 0;
        tube(r, c, [&](int i, int) {
            return i >= 7 ? o.trousers : o.pattern == 2 && i < 3 ? 0.05 : o.pattern == 1 && i == 3 && detail ? band() : o.jacket;
        });
    }

    void pack() {
        static constexpr Ring bag[] = {
            {{0, -0.215, 1.490}, 0, 0, Spine3, Spine3},
            {{0, -0.215, 1.460}, 0.100, 0.060, Spine3, Spine3, 0, 2},
            {{0, -0.225, 1.390}, 0.130, 0.085, Spine3, Spine3},
            {{0, -0.230, 1.170}, 0.140, 0.095, Spine2, Spine3, 0.7},
            {{0, -0.215, 1.090}, 0, 0, Spine2, Spine3, 0.7}};
        Cloth c;
        c.around = pick(4, 4, 8); c.square = 0.7; c.start = pi / 4; c.wide = o.broad;
        const double cloth = against(o.jacket, 0.07, 0.45);
        tube(bag, c, [&](int, int) { return cloth; });
    }

    // ---------- scarf ----------
    // Wound round the neck, a little larger than life so that its colour shows from far away. Its two
    // ends hang on the bones that Animator::hangScarf moves; without those they are left out.
    void scarf() {
        wound();
        if (hung) ends();
    }
    double cloth(double light) const { return ::scarf::tone(o.scarf, light); }
    void wound() {
        static constexpr Ring round[] = {
            {{0, -0.030, 1.440}, 0.165, 0.160, Spine3, Spine3, 0, 1},
            {{0, -0.026, 1.485}, 0.192, 0.182, Spine3, Neck, 0.3},
            {{0, -0.018, 1.560}, 0.180, 0.182, Spine3, Neck, 0.7, 2},
            {{0, -0.008, 1.625}, 0.150, 0.160, Neck, Head, 0.4},
            {{0, -0.004, 1.655}, 0.118, 0.132, Neck, Head, 0.6, 2}};
        Cloth c;
        c.around = pick(4, 6, 10); c.fold = detail == 2 ? 0.05 : 0;
        tube(round, c, [&](int i, int k) { return cloth(detail == 2 && (i + k) % 3 == 0 ? 0.86 : 1); });
    }
    void ends() {
        static constexpr Ring a[] = {
            {{0.06, -0.14, 1.50}, 0.060, 0.030, Spine3, Spine3}, {{0.06, -0.28, 1.50}, 0.080, 0.018, ScarfA1, ScarfA2, 0.5, 1}, {{0.06, -0.41, 1.50}, 0.086, 0.018, ScarfA2, ScarfA3, 0.5},
            {{0.06, -0.54, 1.50}, 0.090, 0.018, ScarfA3, ScarfA4, 0.5, 1}, {{0.06, -0.67, 1.50}, 0.092, 0.018, ScarfA4, ScarfA5, 0.5}, {{0.06, -0.82, 1.50}, 0.088, 0.014, ScarfA5, ScarfA5}};
        static constexpr Ring b[] = {
            {{-0.05, -0.14, 1.47}, 0.060, 0.030, Spine3, Spine3}, {{-0.05, -0.26, 1.47}, 0.078, 0.018, ScarfB1, ScarfB2, 0.5, 1}, {{-0.05, -0.37, 1.47}, 0.084, 0.018, ScarfB2, ScarfB3, 0.5},
            {{-0.05, -0.48, 1.47}, 0.088, 0.018, ScarfB3, ScarfB4, 0.5, 1}, {{-0.05, -0.59, 1.47}, 0.090, 0.018, ScarfB4, ScarfB5, 0.5}, {{-0.05, -0.72, 1.47}, 0.086, 0.014, ScarfB5, ScarfB5}};
        Cloth c;
        c.around = 4; c.v = {0, 0, 1}; c.square = 0.5; c.start = pi / 4;
        const auto stripes = [&](int i, int) { return cloth(i == 3 ? 0.7 : 1); };
        tube(a, c, stripes);
        tube(b, c, stripes);
    }

    // ---------- head ----------
    void head() {
        // A child's head is nearly grown.
        const double size = 1 + 0.35 * std::max(0.0, 1 - o.tall);
        static constexpr Ring face[] = {
            {{0, -0.030, 1.490}, 0.080, 0.085, Spine3, Neck, 0.5, 2},
            {{0, -0.022, 1.570}, 0.070, 0.076, Neck, Head, 0.4, 1},
            {{0, 0.004, 1.630}, 0.068, 0.086, Head, Head, 0, 2},
            {{0, 0.004, 1.690}, 0.084, 0.106, Head, Head, 0, 2},
            {{0, 0.000, 1.780}, 0.084, 0.104, Head, Head, 0, 1}};
        Cloth c;
        c.around = detail < 2 ? 5 : 7; c.wide = size;
        const double collar = against(o.jacket, 0.08, 0.35);
        if (detail) tube(face, c, [&](int i, int) { return i < 2 ? collar : 0.62; });

        static constexpr Ring helmet[] = {
            {{0, -0.006, 1.740}, 0.080, 0.100, Head, Head, 0, 2, 0.42},
            {{0, -0.006, 1.725}, 0.118, 0.144, Head, Head, 0, 0, 0.42},
            {{0, -0.006, 1.790}, 0.124, 0.150, Head, Head, 0, 1, 0.22},
            {{0, -0.008, 1.855}, 0.106, 0.128, Head, Head, 0, 0, 0.08},
            {{0, -0.008, 1.900}, 0.066, 0.080, Head, Head, 0, 2},
            {{0, -0.008, 1.916}, 0, 0, Head, Head}};
        static constexpr Ring knitted[] = {
            {{0, -0.006, 1.740}, 0.080, 0.100, Head, Head, 0, 2, 0.36},
            {{0, -0.006, 1.715}, 0.110, 0.134, Head, Head, 0, 0, 0.36},
            {{0, -0.006, 1.775}, 0.112, 0.136, Head, Head, 0, 1, 0.28},
            {{0, -0.012, 1.850}, 0.104, 0.124, Head, Head, 0, 0, 0.12},
            {{0, -0.022, 1.915}, 0.062, 0.076, Head, Head, 0, 2},
            {{0, -0.026, 1.940}, 0, 0, Head, Head}};
        static constexpr Ring hood[] = {
            {{0, -0.010, 1.690}, 0.080, 0.100, Head, Head, 0, 2, 0.75},
            {{0, -0.014, 1.655}, 0.128, 0.150, Head, Neck, 0.2, 0, 0.75},
            {{0, -0.012, 1.765}, 0.126, 0.154, Head, Head, 0, 1, 0.35},
            {{0, -0.014, 1.850}, 0.106, 0.134, Head, Head, 0, 0, 0.12},
            {{0, -0.030, 1.905}, 0.060, 0.080, Head, Head, 0, 2},
            {{0, -0.040, 1.922}, 0, 0, Head, Head}};
        const bool wool = o.hat == Outfit::Beanie || o.hat == Outfit::Pompom;
        const double hat = o.hatTone, trim = against(hat, 0.10, 0.68);
        c.around = pick(4, 6, 10);
        tube(o.hat == Outfit::Hood ? hood : wool ? knitted : helmet, c, [&](int i, int) { return wool && i == 1 && detail == 2 ? against(hat, 0.3, 0.36) : hat; });
        if (o.hat == Outfit::Pompom && detail) {
            static constexpr Ring pompom[] = {
                {{0, -0.030, 1.925}, 0, 0, Head, Head}, {{0, -0.030, 1.970}, 0.056, 0.056, Head, Head}, {{0, -0.030, 2.022}, 0, 0, Head, Head}};
            c.around = pick(3, 4, 7);
            tube(pompom, c, [&](int, int) { return trim; });
        }
        if (!detail) return;
        static constexpr Ring strap[] = {{{0, -0.006, 1.728}, 0.128, 0.154, Head, Head, 0, 2, 0.2}, {{0, -0.006, 1.760}, 0.130, 0.156, Head, Head, 0, 2, 0.2}};
        static constexpr Ring lens[] = {
            {{0, 0.006, 1.688}, 0.092, 0.118, Head, Head, 0, 1}, {{0, 0.006, 1.758}, 0.106, 0.132, Head, Head, 0, 1}, {{0, 0.006, 1.782}, 0.104, 0.130, Head, Head, 0, 2}};
        c.around = pick(3, 3, 7); c.start = pi * 0.12; c.sweep = pi * 0.76;
        tube(lens, c, [&](int i, int) { return i ? 0.66 : 0.03; });
        if (detail < 2 || o.hat == Outfit::Hood) return;
        c.around = 8; c.start = pi * 0.86; c.sweep = pi * 1.28;
        tube(strap, c, [&](int, int) { return trim; });
    }
};

// How finely to make somebody this many metres from the camera, 3 the finest. A model's finest level has 9,000 triangles,
// more than everybody else on the hill together, so only those right in front of the camera get it.
inline int detailAt(double away) { return away < 4.5 ? 3 : away < 16 ? 2 : away < 65 ? 1 : 0; }

// Adds one person to a list of triangles like Life's: every triangle has its own three vertices and
// the indices count up. World space, metres. `sink` is how deep the board lies in the snow.
// detail is what detailAt says for how far off the camera is.
inline void drawRider(board::Shape& mesh, const Animator& animator, const board::State& s, const Outfit& outfit, int detail, double sink = 0) {
    FigurePainter(mesh, animator, s, outfit, detail, sink).draw();
}

// Takes away some of the triangles from `from` on, so that bare paper shows through. `there` is how much stays, 0 to 1.
inline void thin(board::Shape& mesh, size_t from, double there) {
    if (there >= 1) return;
    size_t to = from;
    for (size_t i = from; i + 2 < mesh.vertices.size(); i += 3) {
        if (board::grow::chance(int(i - from) / 3, 3, 41) > there) continue;
        for (size_t k = 0; k < 3; ++k) { mesh.vertices[to] = mesh.vertices[i + k]; mesh.indices[to] = unsigned(to); ++to; }
    }
    mesh.vertices.resize(to);
    mesh.indices.resize(to);
}
// How much of somebody to draw who comes so close to the camera that it is nearly inside them. They go within a step or two of
// the ride, because anybody who can be looked at for longer than that is seen to have holes.
inline double beforeLens(const board::State& s, const board::Vec3& eye) {
    const double t = std::max(0.0, std::min(1.0, (length(s.pos + s.up * 0.9 - eye) - 0.6) / 0.2));
    return t * t * (3 - 2 * t);
}

}  // namespace rider
