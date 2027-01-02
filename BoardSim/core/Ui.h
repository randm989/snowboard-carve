// Ui: everything on the screen as one list of triangles from one picture (Look/ui.png), letters
// included, so the browser page and Unreal draw exactly the same thing. Standard C++17, no engine
// dependency. Sizes are for a screen 720 high; the host scales the list to its window.
#pragma once
#include "UiAtlas.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace ui {

// Colours are display values, 0..1. The picture is white; its alpha is how much ink there is.
struct Color { float r = 0, g = 0, b = 0, a = 1; };
inline Color fade(Color c, double by) { c.a *= float(std::max(0.0, std::min(1.0, by))); return c; }
inline Color mix(const Color& a, const Color& b, double t) {
    const float k = float(std::max(0.0, std::min(1.0, t)));
    return {a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k, a.a + (b.a - a.a) * k};
}
inline constexpr Color ink{0.105f, 0.098f, 0.094f, 1}, wash{0.36f, 0.33f, 0.30f, 1}, paper{0.905f, 0.862f, 0.785f, 1}, rust{0.74f, 0.23f, 0.12f, 1}, dark{0, 0, 0, 1};

struct Vertex { float x, y, u, v; Color color; };
struct Point { double x = 0, y = 0; };
enum class Align { Left, Centre, Right };

// Paintings in colours of their own, which the menus use where the host has them: the width of each over its height,
// by name. The files are <name>.png in BoardSim/data/menu, or in data/private/menu, which is not in this repository.
inline std::map<std::string, double>& paintings() { static std::map<std::string, double> all; return all; }
// Where a painting comes in the list: its two triangles start at this vertex and take its picture, not Look/ui.png.
struct Hung { size_t at; std::string name; };

class Canvas {
public:
    std::vector<Vertex> list;  // three to a triangle
    std::vector<Hung> hung;    // in the order of the list
    double width = 1280;
    static constexpr double height = 720;

    void clear(double newWidth) { list.clear(); hung.clear(); width = newWidth; }

    void quad(Point a, Point b, Point c, Point d, double u0, double v0, double u1, double v1, const Color& color) {
        const auto at = [&](Point p, double u, double v) { return Vertex{float(p.x), float(p.y), float(u / atlasSize), float(v / atlasSize), color}; };
        for (const Vertex& v : {at(a, u0, v0), at(b, u1, v0), at(c, u1, v1), at(a, u0, v0), at(c, u1, v1), at(d, u0, v1)}) list.push_back(v);
    }

    // As large as fits the rectangle, in its middle or against its left side. Without the painting it draws nothing and returns false.
    bool painting(const std::string& name, double x, double y, double w, double h, double strength = 1, Align align = Align::Centre, bool flip = false) {
        const auto found = paintings().find(name);
        if (found == paintings().end()) return false;
        const double wide = std::min(w, h * found->second), tall = wide / found->second;
        if (align == Align::Centre) x += (w - wide) / 2;
        y += (h - tall) / 2;
        hung.push_back({list.size(), name});
        quad({x, y}, {x + wide, y}, {x + wide, y + tall}, {x, y + tall}, flip ? atlasSize : 0, 0, flip ? 0 : atlasSize, atlasSize, fade({1, 1, 1, 1}, strength));
        return true;
    }

    // Fills the rectangle. `flip` mirrors it left to right.
    void sprite(Sprite which, double x, double y, double w, double h, const Color& color, bool flip = false) {
        const Rect& r = sprites[which];
        const double u0 = flip ? r.x + r.w : r.x, u1 = flip ? r.x : r.x + r.w;
        quad({x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}, u0, r.y, u1, r.y + r.h, color);
    }

    // Centred on a point and turned clockwise, in radians.
    void turned(Sprite which, Point at, double w, double h, double angle, const Color& color) {
        const Rect& r = sprites[which];
        const double c = std::cos(angle), s = std::sin(angle);
        const auto p = [&](double x, double y) { return Point{at.x + x * w / 2 * c - y * h / 2 * s, at.y + x * w / 2 * s + y * h / 2 * c}; };
        quad(p(-1, -1), p(1, -1), p(1, 1), p(-1, 1), r.x, r.y, r.x + r.w, r.y + r.h, color);
    }

    // A brush stroke along a path. `from` and `to` pick which part of the stroke's length to use.
    void stroke(Sprite which, const std::vector<Point>& path, double thick, const Color& color, double from = 0, double to = 1) {
        if (path.size() < 2) return;
        const Rect& r = sprites[which];
        double total = 0, gone = 0;
        for (size_t i = 1; i < path.size(); ++i) total += std::hypot(path[i].x - path[i - 1].x, path[i].y - path[i - 1].y);
        if (total <= 0) return;
        Point lastA, lastB;
        double lastU = 0;
        for (size_t i = 0; i < path.size(); ++i) {
            const Point& before = path[i ? i - 1 : 0];
            const Point& after = path[std::min(i + 1, path.size() - 1)];
            const double dx = after.x - before.x, dy = after.y - before.y, d = std::max(1e-6, std::hypot(dx, dy));
            if (i) gone += std::hypot(path[i].x - before.x, path[i].y - before.y);
            const double nx = -dy / d * thick / 2, ny = dx / d * thick / 2, u = r.x + r.w * (from + (to - from) * gone / total);
            const Point a{path[i].x - nx, path[i].y - ny}, b{path[i].x + nx, path[i].y + ny};
            if (i) quad(lastA, a, b, lastB, lastU, r.y, u, r.y + r.h, color);
            lastA = a; lastB = b; lastU = u;
        }
    }
    void line(Sprite which, Point a, Point b, double thick, const Color& color, double from = 0, double to = 1) { stroke(which, {a, b}, thick, color, from, to); }

    // Part of a circle; angles run clockwise from straight up.
    void arc(Sprite which, Point centre, double radius, double fromAngle, double toAngle, double thick, const Color& color) {
        std::vector<Point> path;
        const int n = std::max(2, int(std::fabs(toAngle - fromAngle) * 14));
        for (int i = 0; i <= n; ++i) {
            const double t = fromAngle + (toAngle - fromAngle) * i / n;
            path.push_back({centre.x + radius * std::sin(t), centre.y - radius * std::cos(t)});
        }
        stroke(which, path, thick, color);
    }

    // How far somebody is with a run or a mission, as a dot in its name: these letters are drawn as one, in any face, size and direction (see names
    // in GameUi.h). Empty, half full and full. Each brings its own space before it, so it never stands alone on the next line.
    static constexpr char RingDot = 1, HalfDot = 2, FullDot = 3;

    static double textWidth(Face face, const std::string& words, double size) {
        double w = 0;
        for (char c : words) w += isDot(c) ? dotWide * faces[face].size : glyph(face, c).advance;
        return w * size / faces[face].size;
    }

    // y is the baseline.
    void text(Face face, const std::string& words, double x, double y, double size, const Color& color, Align align = Align::Left) {
        const double k = size / faces[face].size;
        if (align != Align::Left) x -= textWidth(face, words, size) * (align == Align::Centre ? 0.5 : 1);
        for (char c : words) {
            if (isDot(c)) { dot(c, {x + 0.6 * size, y - 0.31 * size}, 0.56 * size, 0, color); x += dotWide * size; continue; }
            const Glyph& g = glyph(face, c);
            if (g.w > 0) {
                const double l = x + g.left * k, t = y - g.top * k;
                quad({l, t}, {l + g.w * k, t}, {l + g.w * k, t + g.h * k}, {l, t + g.h * k}, g.x, g.y, g.x + g.w, g.y + g.h, color);
            }
            x += g.advance * k;
        }
    }

    // Along a slant: `at` is where the baseline begins, the angle is clockwise in radians.
    void textTurned(Face face, const std::string& words, Point at, double size, double angle, const Color& color) {
        const double k = size / faces[face].size, c = std::cos(angle), s = std::sin(angle);
        double x = 0;
        for (char letter : words) {
            if (isDot(letter)) { const double u = x + 0.6 * size, v = -0.31 * size; dot(letter, {at.x + u * c - v * s, at.y + u * s + v * c}, 0.56 * size, angle, color); x += dotWide * size; continue; }
            const Glyph& g = glyph(face, letter);
            const auto p = [&](double u, double v) { return Point{at.x + u * c - v * s, at.y + u * s + v * c}; };
            const double l = x + g.left * k, t = -g.top * k, r = l + g.w * k, b = t + g.h * k;
            if (g.w > 0) quad(p(l, t), p(r, t), p(r, b), p(l, b), g.x, g.y, g.x + g.w, g.y + g.h, color);
            x += g.advance * k;
        }
    }

    static std::vector<std::string> wrap(Face face, const std::string& words, double size, double room) {
        std::vector<std::string> lines;
        std::string line, word;
        const auto put = [&] {
            if (word.empty()) return;
            const std::string longer = line.empty() ? word : line + " " + word;
            if (!line.empty() && textWidth(face, longer, size) > room) { lines.push_back(line); line = word; }
            else line = longer;
            word.clear();
        };
        for (char c : words) { if (c == ' ') put(); else word += c; }
        put();
        if (!line.empty()) lines.push_back(line);
        return lines;
    }

    // Returns the baseline after the last line.
    double paragraph(Face face, const std::string& words, double x, double y, double size, double room, const Color& color, Align align = Align::Left) {
        for (const std::string& line : wrap(face, words, size, room)) { text(face, line, x, y, size, color, align); y += size * 1.35; }
        return y;
    }

private:
    static constexpr double dotWide = 0.9;  // of the size of the letters
    static bool isDot(char c) { return c >= RingDot && c <= FullDot; }
    void dot(char which, Point at, double wide, double angle, const Color& color) {
        if (which == FullDot) { turned(Dot, at, wide, wide, angle, color); return; }
        arc(StrokeThin, at, wide * 0.42, 0, 6.2832, wide * 0.3, color);
        if (which != HalfDot) return;
        // The lower half of the same dot.
        const Rect& r = sprites[Dot];
        const double c = std::cos(angle), s = std::sin(angle), h = wide / 2;
        const auto p = [&](double x, double y) { return Point{at.x + x * c - y * s, at.y + x * s + y * c}; };
        quad(p(-h, 0), p(h, 0), p(h, h), p(-h, h), r.x, r.y + r.h / 2, r.x + r.w, r.y + r.h, color);
    }
    static const Glyph& glyph(Face face, char c) { return faces[face].glyphs[c >= 32 && c < 127 ? c - 32 : '?' - 32]; }
};

}  // namespace ui
