// Paints the open mountain's trail map: the real ground and trees seen from the front, in ink. No places and no lines
// are in it, because the rider finds those. From the repository root:
//
//   g++ -std=c++20 -O2 -pthread -IBoardSim/core BoardSim/tools/paint_map.cpp -o paint_map && ./paint_map map.rgba
//   python3 -c "from PIL import Image; Image.frombytes('RGBA', (2000, 1440), open('map.rgba', 'rb').read()).save('BoardSim/data/menu/map.png', optimize=True)"
#include "../core/Courses.h"
#include "../core/TrailMap.h"
#include <array>
#include <cstdio>
using namespace board;

namespace {

constexpr int S = 2, W = int(TrailMap::width) * S, H = int(TrailMap::height) * S;
struct Rgb { float r, g, b; };
Rgb mix(const Rgb& a, const Rgb& b, double t) { const float k = float(std::max(0.0, std::min(1.0, t))); return {a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k}; }
double ease(double a, double b, double v) { const double t = std::max(0.0, std::min(1.0, (v - a) / (b - a))); return t * t * (3 - 2 * t); }
double noise(double x, double y, int seed) { return grow::noise(x, y, seed); }
double cloud(double x, double y, int seed) { return 0.55 * noise(x, y, seed) + 0.3 * noise(x * 2.1, y * 2.1, seed + 1) + 0.15 * noise(x * 4.3, y * 4.3, seed + 2); }
uint32_t scramble(uint32_t h) { h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; return h ^ (h >> 15); }
double chance(uint32_t a, uint32_t b) { return (scramble(scramble(a * 2654435761u + 77) + b * 40503u) >> 8) / 16777216.0; }

constexpr Rgb paper{0.945f, 0.918f, 0.862f}, white{0.985f, 0.972f, 0.938f}, blue{0.555f, 0.620f, 0.672f}, deep{0.400f, 0.472f, 0.535f}, ink{0.105f, 0.115f, 0.120f}, pine{0.165f, 0.215f, 0.205f}, moss{0.36f, 0.42f, 0.36f};

std::vector<Rgb> sheet(size_t(W) * H, paper);
Rgb* dot(int x, int y) { return x < 0 || y < 0 || x >= W || y >= H ? nullptr : &sheet[size_t(y) * W + size_t(x)]; }
void lay(double x, double y, const Rgb& c, double a) { if (Rgb* p = dot(int(std::floor(x)), int(std::floor(y)))) *p = mix(*p, c, a); }
// A line with soft sides, that gets thinner or thicker along its way.
void pull(double x0, double y0, double x1, double y1, double w0, double w1, const Rgb& c, double a) {
    const double r = std::max(w0, w1) / 2 + 1, dx = x1 - x0, dy = y1 - y0, l2 = std::max(1e-6, dx * dx + dy * dy);
    for (int y = int(std::floor(std::min(y0, y1) - r)); y <= int(std::max(y0, y1) + r); ++y)
        for (int x = int(std::floor(std::min(x0, x1) - r)); x <= int(std::max(x0, x1) + r); ++x) {
            const double px = x + 0.5 - x0, py = y + 0.5 - y0, t = std::max(0.0, std::min(1.0, (px * dx + py * dy) / l2));
            const double on = (w0 + (w1 - w0) * t) / 2 + 0.5 - std::hypot(px - t * dx, py - t * dy);
            if (on > 0) lay(x, y, c, a * std::min(1.0, on));
        }
}

void sky() {
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
        const double v = double(y) / (0.24 * H), wash = cloud(x / 760.0 + y / 900.0, y / 210.0, 21), hair = noise(x / 300.0, y / 5.0, 25) - 0.5;
        lay(x, y, mix(blue, paper, ease(-0.15, 1.0, v + 0.75 * (wash - 0.5) + 0.10 * hair)), 0.85);
    }
    // Ranges further off, paler the further away.
    for (int range = 0; range < 3; ++range) {
        const double base = 122 + range * 19, tall = 80 - range * 13, wide = 170 - range * 26;
        const Rgb shade = mix(mix(blue, paper, 0.45 - 0.12 * range), deep, range * 0.14), lit = mix(paper, white, 0.7);
        const auto top = [&](double x) {
            const double u = x / S / wide + range * 9.7;
            const double a = 1 - std::fabs(2 * noise(u, 1.5, 31 + range) - 1), b = 1 - std::fabs(2 * noise(u * 2.7, 2.5, 41 + range) - 1), c = noise(u * 9, 3.5, 51 + range);
            return S * (base - tall * (0.60 * a + 0.28 * b + 0.12 * c));
        };
        std::vector<double> tops(size_t(W) + 400);
        for (int x = 0; x < W + 400; ++x) tops[size_t(x)] = top(x - 200);
        for (int x = 0; x < W; ++x) {
            const double t = tops[size_t(x) + 200];
            for (int y = std::max(0, int(t)); y < H / 2; ++y) {
                // The side away from the light, its edge running down from each top in teeth.
                const double in = (y - t) / S, back = in * 0.55 + 16 * (noise(x / 30.0, y / 17.0, 61 + range) - 0.5);
                const int from = std::max(0, std::min(W + 380, int(x + 200 - back)));
                const double turned = (tops[size_t(from) + 9] - tops[size_t(std::max(0, from - 9))]) / 18 + 0.55 * (noise(x / 13.0 - in * 0.22, in / 34.0, 65 + range) - 0.5);
                lay(x, y, mix(mix(lit, shade, ease(0.05, 0.30, turned)), paper, 0.80 * ease(20, 70, in)), std::min(1.0, y - t));
            }
        }
    }
}

// Which spot of the mountain each point of the picture shows.
struct Seen { float x = -1, y = 0; };
std::vector<Seen> seen(size_t(W) * H);
std::vector<int> skyline(size_t(W), H);

// How far the ground is turned from the light, which comes from the upper left: below 0 it is lit.
double turnedAway(const TrailMap& map, double x, double y) {
    const double e = 45, dy = (map.lift(x, y + e) - map.lift(x, y - e)) / (2 * e), dx = (map.lift(x + e, y) - map.lift(x - e, y)) / (2 * e);
    const double e2 = 130, wy = (map.lift(x, y + e2) - map.lift(x, y - e2)) / (2 * e2);
    return 7.5 * dy + 6.0 * wy + 2.4 * std::max(0.0, -dx);
}
// Past the sides of the mountain everything pales.
double mist(double x, double y) { (void)x; return ease(Mountain::halfWidth - 60, Mountain::halfWidth + 420, std::fabs(y)); }

void ground(const TrailMap& map) {
    for (int px = 0; px < W; ++px) {
        int top = H;
        for (double x = Mountain::length; x >= 0; x -= 2.5) {
            const double y = (TrailMap::width / 2 - (px + 0.5) / S) / TrailMap::across(x);
            const int to = int((TrailMap::down(x) - map.lift(x, y)) * S);
            for (int py = std::min(top, H) - 1; py >= std::max(0, to); --py) seen[size_t(py) * W + size_t(px)] = {float(x), float(y)};
            top = std::min(top, std::max(0, to));
        }
        skyline[size_t(px)] = top;
    }
        // Light from the upper left. Slopes that turn away from it are washed blue, and steep ones darker.
    for (int py = 0; py < H; ++py) for (int px = 0; px < W; ++px) {
        const Seen& s = seen[size_t(py) * W + size_t(px)];
        if (s.x < 0) continue;
        // Brush marks run down the fall of the hill.
        const double streak = noise(s.y / 21.0 + 1.6 * noise(s.x / 160.0, s.y / 160.0, 81), s.x / 210.0, 82) - 0.5, blotch = cloud(s.x / 330.0, s.y / 260.0, 83) - 0.5;
        const double turned = turnedAway(map, s.x, s.y) + 0.42 * streak + 0.45 * blotch;
        const double shade = ease(-0.05, 0.62, turned), core = ease(0.55, 1.25, turned);
        Rgb c = mix(white, paper, ease(-0.7, 0.1, turned));
        c = mix(c, blue, 0.74 * shade);
        c = mix(c, deep, 0.62 * core);
        const double far = 1 - s.x / Mountain::length;
        c = mix(c, paper, 0.12 * far);
        c = mix(c, paper, 0.55 * mist(s.x, s.y));
        c = mix(c, white, s.x > Mountain::length - 3 ? 1 : 0);
        const double lip = std::min(1.0, (py - skyline[size_t(px)]) / 3.0);
        lay(px, py, mix(mix(ink, blue, 0.55), c, lip), 1);
    }
}

double runRoom(const Mountain& m, double x, double y) {  // m to the middle of the nearest groomed run
    double best = 1e9;
    for (const Trail& t : m.trails) {
        if (!t.groomed || t.points.empty() || x < t.points.front().x - 60 || x > t.points.back().x + 60) continue;
        const auto p = std::lower_bound(t.points.begin(), t.points.end(), x, [](const Trail::Point& q, double v) { return q.x < v; });
        const int i = int(p - t.points.begin()), n = int(t.points.size());
        for (int k = std::max(0, i - 60); k < std::min(n, i + 61); k += 4) best = std::min(best, std::hypot(t.points[size_t(k)].x - x, t.points[size_t(k)].y - y));
    }
    for (const Lift& l : m.lifts) { const double up = l.upOf(x, y - TrailMap::liftAside); if (up > -20 && up < l.length + 20) best = std::min(best, std::fabs(l.asideOf(x, y - TrailMap::liftAside)) + 24); }
    return best;
}
bool onSite(double x, double y) {  // among the runs of the other levels, which are placed on the picture itself
    for (const Level& l : levels) for (const TrailMap::Spot& s : TrailMap::site(l.id)) if (std::hypot(s.x - x, s.y - y) < 7.5) return true;
    return false;
}

void fir(double x, double y, double h, uint32_t id, double lit, double far) {
    const Rgb dark = mix(mix(mix(ink, pine, 0.2 + 0.8 * lit + 0.3 * chance(id, 1)), moss, 0.55 * lit * lit), blue, 0.30 * far), light = mix(mix(pine, blue, 0.55), mix(moss, paper, 0.45), lit);
    const int rows = std::max(4, int(h / 3.2));
    pull(x, y - h, x, y, 0.7, 1.6, dark, 0.95);
    for (int i = 0; i < rows; ++i) {
        const double t = (i + 0.6) / rows, r = h * 0.27 * std::pow(t, 0.8) * (0.85 + 0.35 * chance(id, 10 + i)), at = y - h + h * 0.94 * t;
        pull(x, at - 1.2, x + r, at + 1.6 + r * 0.25, 2.7, 1.0, dark, 0.95);
        pull(x, at - 1.2, x - r, at + 1.6 + r * 0.25, 2.5, 0.9, mix(dark, light, 0.25 + 0.55 * chance(id, 40 + i)), 0.95);
        if (chance(id, 70 + i) < 0.10 + 0.42 * lit) pull(x - r * 0.75, at + 0.2, x - r * 0.15, at - 0.9, 1.0, 1.0, white, 0.75);  // snow on the branches
    }
}
void birch(double x, double y, double h, uint32_t id, double far) {
    const Rgb wood = mix(Rgb{0.34f, 0.29f, 0.27f}, blue, 0.25 * far);
    const double tip = x + (chance(id, 1) - 0.5) * 3;
    pull(x, y, tip, y - h, 1.5, 0.6, wood, 0.8);
    for (int i = 0; i < 6; ++i) {
        const double t = 0.35 + 0.1 * i, side = i % 2 ? 1 : -1, r = h * 0.26 * (1 - 0.6 * std::fabs(t - 0.55)) * (0.7 + 0.6 * chance(id, 5 + i));
        const double bx = x + (tip - x) * t, by = y - h * t;
        pull(bx, by, bx + side * r, by - r * 0.95, 0.9, 0.5, wood, 0.62);
    }
    for (int i = 0; i < 5; ++i) { const double a = 6.28 * chance(id, 20 + i), r = h * 0.2 * chance(id, 30 + i); pull(x + r * std::cos(a), y - h * 0.68 + r * std::sin(a), x + r * std::cos(a) + 1, y - h * 0.68 + r * std::sin(a), h * 0.24, h * 0.24, mix(wood, paper, 0.35), 0.16); }
}
void burnt(double x, double y, double h, uint32_t id) {
    pull(x, y, x + (chance(id, 1) - 0.5) * 3, y - h, 1.9, 0.8, ink, 0.92);
    for (int i = 0; i < 2; ++i) { const double t = 0.45 + 0.35 * chance(id, 2 + i), side = chance(id, 4 + i) < 0.5 ? -1 : 1; pull(x, y - h * t, x + side * h * 0.16, y - h * t - h * 0.1, 0.9, 0.6, ink, 0.8); }
}

void trees(const Mountain& m, const TrailMap& map) {
    struct Stand { double sx, sy; Tree t; uint32_t id; double far, lit, pale; };
    std::vector<Stand> all;
    uint32_t id = 0;
    for (int i = Mountain::treeSquare(0); i <= Mountain::treeSquare(Mountain::length); ++i)
        for (int j = Mountain::treeSquare(-Mountain::halfWidth); j <= Mountain::treeSquare(Mountain::halfWidth); ++j)
            for (const Tree& t : m.treesIn(i, j)) {
                ++id;
                const double keep = t.kind == 5 ? 0.07 : t.kind == 6 ? 0.055 : 0.07;  // a drawn tree stands for about ten
                if (chance(id, 3) > keep || t.x < 0 || t.x > Mountain::length) continue;
                if (runRoom(m, t.x, t.y) < 46) continue;  // runs are drawn wider than they are
                const double lit = 1 - ease(-0.45, 0.55, turnedAway(map, t.x, t.y) + 0.35 * (cloud(t.x / 240.0, t.y / 240.0, 87) - 0.5));
                for (double y : {double(t.y), (t.y < 0 ? -2 : 2) * Mountain::halfWidth - t.y}) {  // and the mountain's mirror past its sides
                    const TrailMap::Spot at = map.at(t.x, y);
                    if (at.x < -20 || at.x > TrailMap::width + 20) continue;
                    if (onSite(at.x, at.y) || onSite(at.x, at.y - 7)) continue;  // nor before one
                    all.push_back({at.x * S, at.y * S, t, id, 1 - t.x / Mountain::length, lit, mist(t.x, y)});
                }
            }
    std::printf("%zu trees\n", all.size());
    std::sort(all.begin(), all.end(), [](const Stand& a, const Stand& b) { return a.t.x < b.t.x; });
    const auto shows = [&](const Stand& s) {  // not behind a rise
        const int x = int(s.sx), y = int(s.sy) - 2;
        return x < 0 || x >= W || y < 0 || y >= H || std::fabs(seen[size_t(y) * W + size_t(x)].x - s.t.x) < 90;
    };
    for (const Stand& s : all) if (shows(s)) {  // the shadows first, away from the light
        const double h = (15 - 4 * s.far) * std::pow(double(s.t.size), 0.6) * (s.t.kind == 3 ? 0.7 : 1);
        pull(s.sx + 1, s.sy, s.sx + h * 0.75, s.sy + h * 0.30, 4.6, 1.5, deep, s.t.kind > 4 ? 0.22 : 0.42 * (1 - s.pale));
    }
    for (const Stand& s : all) if (shows(s)) {
        const double h = (19 - 6 * s.far) * std::pow(double(s.t.size), 0.6) * (0.85 + 0.35 * chance(s.id, 8));
        if (s.t.kind == 5) burnt(s.sx, s.sy, h * 0.95, s.id);
        else if (s.t.kind == 6) birch(s.sx, s.sy, h, s.id, s.far + s.pale);
        else fir(s.sx, s.sy, h * (s.t.kind == 3 ? 0.7 : 1), s.id, s.lit, s.far + 1.6 * s.pale);
    }
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<uint8_t> data(1 << 25);
    FILE* f = std::fopen("BoardSim/data/mountain.bin", "rb");
    data.resize(f ? std::fread(data.data(), 1, data.size(), f) : 0);
    if (f) std::fclose(f);
    Mountain& m = theMountain();
    if (argc < 2 || !m.load(data.data(), data.size())) { std::puts("paint_map <file>, from the repository root"); return 1; }
    const TrailMap map(m);
    sky();
    ground(map);
    trees(m, map);
    std::vector<uint8_t> out;
    out.reserve(size_t(W) * H * 4);
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
        const Rgb& c = sheet[size_t(y) * W + size_t(x)];
        const double grain = 1 + 0.03 * (noise(x / 2.1, y / 2.1, 91) - 0.5);
        for (float v : {c.r, c.g, c.b}) out.push_back(uint8_t(std::max(0.0, std::min(1.0, v * grain)) * 255 + 0.5));
        // The left edge and the foot run out in brush marks, where the list stands on bare paper.
        const double edge = 24 + 46 * noise(y / 120.0, 1.5, 95) + 22 * noise(y / 9.0, x / 160.0, 96);
        const double low = H - 34 - 26 * noise(x / 90.0, 2.5, 97) - 14 * noise(x / 11.0, y / 40.0, 98);
        out.push_back(uint8_t(255 * ease(edge - 14, edge + 14, double(x)) * ease(low + 10, low - 10, double(y)) + 0.5));
    }
    FILE* o = std::fopen(argv[1], "wb");
    if (!o) return 1;
    std::fwrite(out.data(), 1, out.size(), o);
    std::fclose(o);
}
