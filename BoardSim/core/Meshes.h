// Pieces of a level that come from a 3D model: ramps, walls, loops, tunnels, rails, whatever somebody shaped in a modelling
// program and saved as an .obj file. Standard C++17, no engine dependency.
//
// The rider meets the triangles themselves, by the same Ground that hills and paths (Paths.h) are met by. So BoardSim knows
// nothing of models, and all it can do on snow, ice, metal, wood and rock it can do on them. `Course` decides between a model
// and the hill under it.
#pragma once
#include "BoardSim.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace board {

// What a file holds, in its own axes and metres.
struct ModelFile {
    enum Kind { Snow, Ice, Metal, Wood, Rock };  // how it is drawn
    struct Matter { Kind kind = Snow; Surface surface = surfaces::groomed; };
    struct Tri { Vec3 a, b, c, na, nb, nc; int matter = 0, when = 0; };  // when: 1 until dynamite goes off, -1 from then on
    std::vector<Matter> matters;
    std::vector<Tri> skin;                 // what is ridden and seen
    std::vector<Tri> cut;                  // closed bodies in which there is no hill: objects whose name begins with "cut"
    std::vector<std::vector<Vec3>> lines;  // ways through it, for riders who don't have eyes
    std::vector<std::string> wrong, notes; // with any `wrong` it can't be used
    bool closed = false;                   // it has an inside

    static constexpr size_t biggest = 40u << 20;  // bytes of a file
    static constexpr size_t most = 200000;        // triangles, in one file and in all of a level

    // Reads the text of an .obj file. Never fails in another way than by saying what is wrong.
    static std::shared_ptr<const ModelFile> read(const std::string& text);

private:
    using Key = std::array<long long, 3>;
    static Key keyOf(const Vec3& v) { return {std::llround(v.x * 1e4), std::llround(v.y * 1e4), std::llround(v.z * 1e4)}; }
    static bool fine(const Vec3& v) { return std::fabs(v.x) < 1e4 && std::fabs(v.y) < 1e4 && std::fabs(v.z) < 1e4; }  // and no NaN
    static Vec3 faceOf(const Tri& t) { return cross(t.b - t.a, t.c - t.a); }
    // Corners that several triangles share get one normal, unless the triangles meet at a sharp edge.
    static void smooth(std::vector<Tri>& all, const std::vector<char>& given) {
        std::map<Key, std::vector<std::pair<int, int>>> at;
        for (int i = 0; i < int(all.size()); ++i) for (int k = 0; k < 3; ++k) at[keyOf((&all[size_t(i)].a)[k])].push_back({i, k});
        std::vector<Vec3> face;
        for (const Tri& t : all) face.push_back(faceOf(t));
        for (const auto& [where, corners] : at) {
            if (corners.size() > 64) continue;  // the hub of a fan: flat is good enough
            for (const auto& [i, k] : corners) {
                if (given[size_t(i)]) continue;
                const Vec3 mine = face[size_t(i)];
                Vec3 sum = {0, 0, 0};
                for (const auto& other : corners) { const Vec3 f = face[size_t(other.first)]; if (dot(f, mine) > 0.766 * length(f) * length(mine)) sum = sum + f; }  // 40 degrees
                (&all[size_t(i)].na)[k] = sum * (1 / std::max(1e-12, length(sum)));
            }
        }
    }
    static bool shut(const std::vector<Tri>& all) {
        std::map<std::pair<Key, Key>, int> edges;
        for (const Tri& t : all) for (int k = 0; k < 3; ++k) { Key a = keyOf((&t.a)[k]), b = keyOf((&t.a)[(k + 1) % 3]); if (b < a) std::swap(a, b); ++edges[{a, b}]; }
        return !edges.empty() && std::all_of(edges.begin(), edges.end(), [](const auto& e) { return e.second % 2 == 0; });
    }
    static Matter matterOf(std::string name, bool& known);
};

inline ModelFile::Matter ModelFile::matterOf(std::string name, bool& known) {
    std::string word;
    for (char c : name) { if (c >= 'A' && c <= 'Z') c = char(c + 32); if (c < 'a' || c > 'z') break; word += c; }  // "Ice.001" is ice
    known = true;
    static const std::pair<const char*, Matter> all[] = {{"snow", {}}, {"groomed", {}}, {"powder", {Snow, surfaces::powder}}, {"medium", {Snow, surfaces::medium}}, {"deep", {Snow, surfaces::deep}},
        {"chopped", {Snow, surfaces::chopped}}, {"ice", {Ice, surfaces::ice()}}, {"metal", {Metal, surfaces::metal}}, {"wood", {Wood, surfaces::wood}}, {"rock", {Rock, surfaces::rock}}};
    for (const auto& [of, is] : all) if (word == of) return is;
    known = false;
    return {};
}

inline std::shared_ptr<const ModelFile> ModelFile::read(const std::string& text) {
    auto made = std::make_shared<ModelFile>();
    ModelFile& s = *made;
    if (text.size() > biggest) { s.wrong.push_back("is larger than " + std::to_string(biggest >> 20) + " MB"); return made; }
    std::vector<Vec3> spots, ways;
    std::vector<std::pair<size_t, size_t>> steps;  // of lines
    std::vector<char> given, cutGiven;
    std::map<std::string, int> matters;
    int matter = -1, number = 0, lost = 0, when = 0;
    bool cutting = false;
    const auto matterAt = [&](const std::string& name) {
        const auto found = matters.find(name);
        if (found != matters.end()) return found->second;
        bool known = true;
        s.matters.push_back(matterOf(name, known));
        if (!known && !name.empty() && s.notes.size() < 10) s.notes.push_back("the material \"" + name.substr(0, 40) + "\" is none that the game knows, so it is groomed snow");
        return matters[name] = int(s.matters.size()) - 1;
    };
    std::string line;
    struct Corner { size_t v; long n; };
    std::vector<Corner> face;
    for (size_t from = 0; from < text.size();) {
        size_t to = text.find('\n', from);
        if (to == std::string::npos) to = text.size();
        line.assign(text, from, to - from);
        from = to + 1;
        ++number;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
        while (!line.empty() && line.back() == '\\' && from < text.size()) {  // it goes on in the next one
            line.pop_back();
            to = std::min(text.find('\n', from), text.size());
            line.append(text, from, to - from);
            from = to + 1;
            ++number;
            while (!line.empty() && line.back() == '\r') line.pop_back();
        }
        const size_t word = line.find_first_not_of(" \t");
        if (word == std::string::npos || line[word] == '#') continue;
        const size_t after = std::min(line.find_first_of(" \t", word), line.size());
        const std::string what = line.substr(word, after - word);
        const char* at = line.c_str() + after;
        const auto three = [&] {
            Vec3 v;
            for (double* n : {&v.x, &v.y, &v.z}) { char* end = nullptr; *n = std::strtod(at, &end); if (end == at) *n = std::nan(""); at = end; }
            return v;
        };
        // A number of the file counts from 1, and one below 0 back from the end. 0 for one that isn't there.
        const auto index = [&](size_t count) -> size_t {
            char* end = nullptr;
            const long long n = std::strtoll(at, &end, 10);
            if (end == at) return 0;
            at = end;
            const long long is = n < 0 ? (long long)(count) + n + 1 : n;
            return is < 1 || is > (long long)(count) ? 0 : size_t(is);
        };
        const auto rest = [&] { std::string name = at; name.erase(0, std::min(name.find_first_not_of(" \t"), name.size())); return name; };
        const auto skip = [&] { while (*at == ' ' || *at == '\t') ++at; return *at != 0; };
        if (what == "v") spots.push_back(three());
        else if (what == "vn") ways.push_back(three());
        else if (what == "o" || what == "g") {
            std::string name = rest();
            for (char& c : name) if (c >= 'A' && c <= 'Z') c = char(c + 32);
            when = name.rfind("before", 0) == 0 ? 1 : name.rfind("after", 0) == 0 ? -1 : 0;
            if (when) { name.erase(0, when > 0 ? 6 : 5); name.erase(0, std::min(name.find_first_not_of("- _."), name.size())); }
            cutting = name.rfind("cut", 0) == 0;
        }
        else if (what == "usemtl") matter = matterAt(rest());
        else if (what == "l") {
            size_t before = 0;
            while (skip()) {
                const size_t v = index(spots.size());
                while (*at && *at != ' ' && *at != '\t') ++at;
                if (!v) { ++lost; break; }
                if (before && before != v) steps.push_back({before - 1, v - 1});
                before = v;
            }
        }
        else if (what == "f") {
            face.clear();
            bool good = true;
            while (skip()) {
                const size_t v = index(spots.size());
                size_t n = 0;
                if (*at == '/') { ++at; if (*at != '/') index(size_t(1) << 40); if (*at == '/') { ++at; n = index(ways.size()); } }
                while (*at && *at != ' ' && *at != '\t') ++at;
                good = good && v && fine(spots[v - 1]);
                face.push_back({v, long(n)});
            }
            if (!good || face.size() < 3) { ++lost; continue; }
            if (matter < 0 && !cutting) matter = matterAt("");
            for (size_t k = 1; k + 1 < face.size(); ++k) {
                Tri t{spots[face[0].v - 1], spots[face[k].v - 1], spots[face[k + 1].v - 1], {}, {}, {}, std::max(0, matter), when};
                const Vec3 out = faceOf(t);
                if (!(length(out) > 1e-9)) continue;  // without a size, as where a wall runs out
                const Vec3 n = out * (1 / length(out));
                t.na = t.nb = t.nc = n;
                char has = 0;
                if (face[0].n && face[k].n && face[k + 1].n) {
                    const Vec3 as[3] = {ways[size_t(face[0].n) - 1], ways[size_t(face[k].n) - 1], ways[size_t(face[k + 1].n) - 1]};
                    has = 1;
                    for (const Vec3& a : as) has = has && dot(a, n) > 0.3 * length(a) && length(a) > 0.1 && length(a) < 10;
                    if (has) { t.na = as[0] * (1 / length(as[0])); t.nb = as[1] * (1 / length(as[1])); t.nc = as[2] * (1 / length(as[2])); }
                }
                (cutting ? s.cut : s.skin).push_back(t);
                (cutting ? cutGiven : given).push_back(has);
            }
            if (s.skin.size() + s.cut.size() > most) { s.wrong.push_back("has more than " + std::to_string(most) + " triangles"); return made; }
        }
    }
    if (s.skin.empty()) { s.wrong.push_back("has no faces in it"); return made; }
    if (lost > 0) s.notes.push_back(std::to_string(lost) + " faces or lines in it are broken, and were left out");
    // Programs that shade a model flat give every corner the normal of its face. It would be ridden as facets then, so only
    // normals that differ within some triangle count as meant.
    bool meant = false;
    for (size_t i = 0; i < s.skin.size() && !meant; ++i) meant = given[i] && dot(s.skin[i].na, s.skin[i].nb) < 0.9999;
    if (!meant) std::fill(given.begin(), given.end(), char(0));
    smooth(s.skin, given);
    s.closed = shut(s.skin);
    if (!s.cut.empty() && !shut(s.cut)) { s.wrong.push_back("has a \"cut\" object with holes in it. It has to be a closed body"); return made; }
    // The lines may come as one, or edge by edge in any order.
    std::map<size_t, std::vector<size_t>> next;
    for (const auto& [a, b] : steps) if (fine(spots[a]) && fine(spots[b])) { next[a].push_back(b); next[b].push_back(a); }
    while (!next.empty()) {
        auto end = std::find_if(next.begin(), next.end(), [](const auto& n) { return n.second.size() == 1; });
        if (end == next.end()) { s.wrong.push_back("has a line that goes round in a ring. It needs a start and an end"); return made; }
        std::vector<Vec3> way;
        for (size_t on = end->first;;) {
            way.push_back(spots[on]);
            const auto here = next.find(on);
            if (here == next.end()) break;
            if (here->second.empty()) { next.erase(here); break; }
            const size_t onward = here->second.front();
            next.erase(here);
            std::vector<size_t>& back = next[onward];
            back.erase(std::remove(back.begin(), back.end(), on), back.end());
            on = onward;
        }
        s.lines.push_back(std::move(way));
    }
    return made;
}

// A shape somewhere on a level.
struct PlacedModel {
    std::string file;
    std::shared_ptr<const ModelFile> shape;
    double x = 0, y = 0, up = 0;      // its zero point, `up` over the hill there
    double turn = 0, tilt = 0;        // rad: to the right, seen from above, and nose down
    double size = 1;
    bool zUp = false;                 // its axes: -z ahead and y up, as .obj files mostly are, or y ahead and z up
};

// All the shapes of a level, where they stand.
class Meshes {
public:
    static constexpr double reach = 1.2;   // how far over the board it looks for what the board is on, m.
    static constexpr double headRoom = 1.35;  // what a rider needs under a roof, folded up small, m
    static constexpr double behind = 0.6;  // how far through a surface something still counts as on it, m
    struct Tri { Vec3 a, b, c, na, nb, nc, n; int matter, when; };  // when: 0 for always, i + 1 until charge i of the level has gone off, -i - 1 from then on
    struct Hit { double away = 1e18; int tri = -1; bool front = true; Vec3 n; };
    struct Near { double away = 1e18; int tri = -1; Vec3 on, n; };
    using Way = std::vector<Vec3>;

    bool empty() const { return skin_.all.empty(); }
    const std::vector<Tri>& skin() const { return skin_.all; }
    const std::vector<Tri>& cuts() const { return cut_.all; }
    const std::vector<ModelFile::Matter>& matters() const { return matters_; }
    const Surface& surface(int tri) const { return matters_[size_t(skin_.all[size_t(tri)].matter)].surface; }
    const std::vector<Way>& ways() const { return ways_; }  // from their upper end
    bool closed() const { return closed_; }
    bool digs() const { return !cut_.all.empty(); }

    // `ground` is the height of the hill where its zero point is.
    // `charge` is the one that its "before" and "after" objects go by, or -1.
    void add(const PlacedModel& p, double ground, int charge = -1) {
        const double c = std::cos(p.turn), s = std::sin(p.turn), ct = std::cos(p.tilt), st = std::sin(p.tilt);
        const auto turned = [&](const Vec3& v) {
            const Vec3 a = p.zUp ? Vec3{v.y, v.x, v.z} : Vec3{-v.z, v.x, v.y};
            const double ahead = a.x * ct + a.z * st, up = a.z * ct - a.x * st;
            return Vec3{ahead * c - a.y * s, ahead * s + a.y * c, up};
        };
        const auto placed = [&](const Vec3& v) { return turned(v) * p.size + Vec3{p.x, p.y, ground + p.up}; };
        const int first = int(matters_.size());
        matters_.insert(matters_.end(), p.shape->matters.begin(), p.shape->matters.end());
        const auto take = [&](const std::vector<ModelFile::Tri>& from, std::vector<Tri>& to) {
            for (const ModelFile::Tri& t : from) {
                Tri q{placed(t.a), placed(t.b), placed(t.c), turned(t.na), turned(t.nb), turned(t.nc), {}, first + t.matter, charge < 0 ? 0 : t.when * (charge + 1)};
                if (charge < 0 && t.when < 0) continue;  // nothing here ever goes off
                const Vec3 out = cross(q.c - q.a, q.b - q.a);  // the game's axes are the mirror image of the file's
                if (!(length(out) > 1e-10)) continue;
                q.n = out * (1 / length(out));
                to.push_back(q);
            }
        };
        take(p.shape->skin, skin_.all);
        take(p.shape->cut, cut_.all);
        closed_ = (skin_.all.size() == p.shape->skin.size() || closed_) && p.shape->closed;
        for (const auto& l : p.shape->lines) {
            Way w;
            for (const Vec3& v : l) w.push_back(placed(v));
            if (w.size() > 1 && w.back().x < w.front().x) std::reverse(w.begin(), w.end());
            if (w.size() > 1) ways_.push_back(std::move(w));
        }
    }
    void done() { skin_.build(); cut_.build(); }
    // Whether a charge has gone off. Only Course::blow and rearm say so.
    void blow(size_t charge, bool off) { if (gone_.size() <= charge) gone_.resize(charge + 1); gone_[charge] = off; }
    bool there(int when) const { return when == 0 || (when > 0) != (size_t(std::abs(when)) <= gone_.size() && gone_[size_t(std::abs(when)) - 1]); }

    // Whether anything of them is less than `room` away, at a glance.
    bool about(const Vec3& p, double room) const { return skin_.about(p, room) || cut_.about(p, room); }
    // The same for what was dug, seen from above.
    bool digsAbout(double x, double y, double room) const { return digs() && x > cut_.lo().x - room && x < cut_.hi().x + room && y > cut_.lo().y - room && y < cut_.hi().y + room; }
    bool digsAlong(double x0, double x1) const { return digs() && x1 > cut_.lo().x && x0 < cut_.hi().x; }

    // Whether the hill was taken away there.
    bool cutAt(const Vec3& p) const {
        if (!cut_.about(p, 0)) return false;
        int deep = 0;  // in how many of the bodies, as they may lie in each other
        const Vec3 way{0.000123, 0.000217, 1};
        cut_.along(p, way, 1e9, [&](const Tri& t, int, double, double, double) { if (there(t.when)) deep += dot(way, t.n) > 0 ? 1 : -1; return false; });
        return deep != 0;
    }

    // The first triangle that way, up to `far_` m off.
    Hit ray(const Vec3& from, const Vec3& way, double far_) const {
        Hit h;
        h.away = far_;
        double bu = 0, bv = 0;
        skin_.along(from, way, far_, [&](const Tri& t, int i, double r, double u, double v) {
            const bool front = dot(way, t.n) < 0;
            if ((!front && !closed_) || !there(t.when)) return false;
            if (r < h.away) { h.away = r; h.tri = i; h.front = front; bu = u; bv = v; return true; }
            return false;
        });
        if (h.tri >= 0) {
            const Tri& t = skin_.all[size_t(h.tri)];
            h.n = t.na * (1 - bu - bv) + t.nb * bu + t.nc * bv;
            const double l = length(h.n);
            h.n = l > 1e-9 ? h.n * (1 / l) : t.n;
            if (dot(h.n, t.n) < 0.2) h.n = t.n;
        }
        return h;
    }
    // Whether something stands between two spots, whichever way it faces, and how much of the way is free, 0 to 1.
    double clear(const Vec3& from, const Vec3& to) const {
        const Vec3 way = to - from;
        double free = 1;
        skin_.along(from, way, 1, [&](const Tri& t, int, double r, double, double) { if (r < free && there(t.when)) { free = r; return true; } return false; });
        return free;
    }
    // The spot of them that is closest.
    Near closest(const Vec3& p, double within) const {
        Near best;
        double least = within * within, faces = 0;
        skin_.round(p, least, [&](const Tri& t, int i) {
            if (!there(t.when)) return;
            const Vec3 q = onTri(p, t), d = p - q;
            const double r = dot(d, d), f = std::fabs(dot(d, t.n));  // at an edge, the triangle that faces it most
            if (r < least - 1e-10 || (r < least + 1e-10 && f > faces)) { least = std::min(least, r); faces = f; best.on = q; best.tri = i; }
        });
        if (best.tri >= 0) { best.n = skin_.all[size_t(best.tri)].n; best.away = std::sqrt(least); }
        return best;
    }

private:
    // Triangles in boxes in boxes, so that few of them have to be looked at.
    struct Tree {
        struct Node { Vec3 low, high; int from, count, right; };
        std::vector<Tri> all;
        std::vector<Node> nodes;
        const Vec3& lo() const { return nodes[0].low; }
        const Vec3& hi() const { return nodes[0].high; }

        void build() { nodes.clear(); if (!all.empty()) split(0, int(all.size())); }
        int split(int from, int count) {
            const size_t me = nodes.size();
            Vec3 low{1e18, 1e18, 1e18}, high{-1e18, -1e18, -1e18};
            for (int i = from; i < from + count; ++i) for (int k = 0; k < 3; ++k) {
                const Vec3& p = (&all[size_t(i)].a)[k];
                low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
                high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
            }
            nodes.push_back({low, high, from, count, -1});
            if (count <= 4) return int(me);
            const Vec3 d = high - low;
            double Vec3::*const axis = d.x > d.y && d.x > d.z ? &Vec3::x : d.y > d.z ? &Vec3::y : &Vec3::z;
            const auto middle = [&](const Tri& t) { return t.a.*axis + t.b.*axis + t.c.*axis; };
            std::nth_element(all.begin() + from, all.begin() + from + count / 2, all.begin() + from + count, [&](const Tri& a, const Tri& b) { return middle(a) < middle(b); });
            nodes[me].count = 0;
            split(from, count / 2);
            const int right = split(from + count / 2, count - count / 2);
            nodes[me].right = right;
            return int(me);
        }
        bool about(const Vec3& p, double room) const {
            if (nodes.empty()) return false;
            const Vec3 &l = lo(), &h = hi();
            return p.x > l.x - room && p.x < h.x + room && p.y > l.y - room && p.y < h.y + room && p.z > l.z - room && p.z < h.z + room;
        }
        // `use` is told of each triangle on the way, and says if nothing further off than that one matters any more.
        template <class Use> void along(const Vec3& o, const Vec3& d, double most, const Use& use) const {
            if (nodes.empty()) return;
            const auto over = [](double v) { return 1 / (std::fabs(v) < 1e-12 ? 1e-12 : v); };
            const Vec3 inv{over(d.x), over(d.y), over(d.z)};
            int stack[96], top = 0;
            stack[top++] = 0;
            while (top) {
                const int me = stack[--top];
                const Node& n = nodes[size_t(me)];
                double a = 0, b = most;
                for (double Vec3::*k : {&Vec3::x, &Vec3::y, &Vec3::z}) {
                    const double p = (n.low.*k - 1e-6 - o.*k) * (inv.*k), q = (n.high.*k + 1e-6 - o.*k) * (inv.*k);
                    a = std::max(a, std::min(p, q)); b = std::min(b, std::max(p, q));
                }
                if (a > b) continue;
                if (n.right >= 0) { stack[top++] = n.right; stack[top++] = me + 1; continue; }
                for (int i = n.from; i < n.from + n.count; ++i) {
                    const Tri& t = all[size_t(i)];
                    const Vec3 e = t.b - t.a, f = t.c - t.a, p = cross(d, f);
                    const double det = dot(e, p);
                    if (std::fabs(det) < 1e-14) continue;
                    const Vec3 s = o - t.a, w = cross(s, e);
                    const double u = dot(s, p) / det, v = dot(d, w) / det, r = dot(f, w) / det;
                    if (u < -1e-7 || v < -1e-7 || u + v > 1 + 1e-7 || r < 0 || r > most) continue;
                    if (use(t, i, r, u, v)) most = r;
                }
            }
        }
        // `use` may lower `least`, the square of how near a triangle has to be.
        template <class Use> void round(const Vec3& p, const double& least, const Use& use) const {
            if (nodes.empty()) return;
            int stack[96], top = 0;
            stack[top++] = 0;
            while (top) {
                const int me = stack[--top];
                const Node& n = nodes[size_t(me)];
                const Vec3 off{std::max({n.low.x - p.x, 0.0, p.x - n.high.x}), std::max({n.low.y - p.y, 0.0, p.y - n.high.y}), std::max({n.low.z - p.z, 0.0, p.z - n.high.z})};
                if (dot(off, off) > least + 1e-9) continue;
                if (n.right >= 0) { stack[top++] = n.right; stack[top++] = me + 1; continue; }
                for (int i = n.from; i < n.from + n.count; ++i) use(all[size_t(i)], i);
            }
        }
    };
    static Vec3 onTri(const Vec3& p, const Tri& t) {
        const Vec3 ab = t.b - t.a, ac = t.c - t.a, ap = p - t.a, bp = p - t.b, cp = p - t.c;
        const double d1 = dot(ab, ap), d2 = dot(ac, ap), d3 = dot(ab, bp), d4 = dot(ac, bp), d5 = dot(ab, cp), d6 = dot(ac, cp);
        if (d1 <= 0 && d2 <= 0) return t.a;
        if (d3 >= 0 && d4 <= d3) return t.b;
        const double vc = d1 * d4 - d3 * d2;
        if (vc <= 0 && d1 >= 0 && d3 <= 0) return t.a + ab * (d1 / (d1 - d3));
        if (d6 >= 0 && d5 <= d6) return t.c;
        const double vb = d5 * d2 - d1 * d6;
        if (vb <= 0 && d2 >= 0 && d6 <= 0) return t.a + ac * (d2 / (d2 - d6));
        const double va = d3 * d6 - d5 * d4;
        if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) return t.b + (t.c - t.b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
        const double k = 1 / (va + vb + vc);
        return t.a + ab * (vb * k) + ac * (vc * k);
    }

    Tree skin_, cut_;
    std::vector<ModelFile::Matter> matters_;
    std::vector<Way> ways_;
    std::vector<char> gone_;
    bool closed_ = false;
};

}  // namespace board
