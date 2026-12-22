// Test courses as plain functions of position, shared by the browser page and Unreal.
// x runs downhill and y to the right, in metres. Rough shapes for comparing board feel.
#pragma once
#include "BoardSim.h"
#include <vector>

namespace board {

enum class CourseId { BunnyHill, Park, TreeRun, BoarderCross };

// A shape standing on the hill, over the rectangle x0..x1, y0..y1.
struct Feature {
    enum Kind { Ramp, Lead, Box, Rock, Trunk } kind;
    double x0, x1, y0, y1;
    double height;  // at its highest, above the hill
    Surface surface;
};

class Course {
public:
    static constexpr double halfWidth = 45;

    CourseId id;
    double length = 400;
    std::vector<Feature> features;

    explicit Course(CourseId which, double steepness = 1) : id(which) {
        const double degrees[] = {8, 10, 12, 7};
        fall_ = std::tan(degrees[int(which)] * steepness / 57.29578);
        if (which == CourseId::Park) buildPark();
        if (which == CourseId::TreeRun) buildTrees();
        for (size_t i = 0; i < features.size(); ++i)
            for (size_t b = bin(features[i].x0); b <= bin(features[i].x1); ++b) {
                if (bins_.size() <= b) bins_.resize(b + 1);
                bins_[b].push_back(int(i));
            }
    }

    // The hill without its features.
    double hill(double x, double y) const {
        double z = -fall_ * x;
        if (id == CourseId::TreeRun) z += 0.18 * std::sin(x * 0.55 + 1.3 * std::sin(y * 0.21)) * std::cos(y * 0.33) * fade(x, 10, 30);
        if (id == CourseId::BoarderCross) {
            // A channel that swings from side to side, so the outside of every turn is a bank.
            const double off = std::fabs(y - trackCentre(x));
            const double edge = 9;
            z += off < edge ? 0.028 * off * off : 0.028 * edge * (2 * off - edge);
            for (double start : {92.0, 202.0, 312.0}) {
                const double u = x - start;  // three rollers where the track crosses over
                if (u > 0 && u < 24) z += 0.4 * (1 - std::cos(u * 2 * pi / 8)) / 2;
            }
        }
        return z;
    }

    double trackCentre(double x) const { return 12 * std::sin(x * 2 * pi / 110) * fade(x, 0, 40); }

    // Topmost feature at a spot, or -1.
    int featureAt(double x, double y) const {
        int found = -1;
        if (x < 0 || bin(x) >= bins_.size()) return found;
        for (int i : bins_[bin(x)]) {
            const Feature& f = features[size_t(i)];
            if (x < f.x0 || x > f.x1 || y < f.y0 || y > f.y1) continue;
            if (above(f, x, y) > 0 && (found < 0 || above(f, x, y) > above(features[size_t(found)], x, y))) found = i;
        }
        return found;
    }

    double height(double x, double y) const { return heightOn(featureAt(x, y), x, y); }

    Surface surfaceAt(double x, double y) const {
        const int f = featureAt(x, y);
        if (f >= 0) return features[size_t(f)].surface;
        if (id == CourseId::TreeRun) return surfaces::powder;
        if (iceAt(x, y) > 0) return mix(surfaces::groomed, surfaces::ice(), iceAt(x, y));
        return surfaces::groomed;
    }

    // How icy the hill is, 0..1. One bank of the boarder cross is scraped partway to ice.
    double iceAt(double x, double) const {
        return id == CourseId::BoarderCross ? 0.6 * fade(x, 232, 240) * (1 - fade(x, 268, 276)) : 0;
    }

    Ground sample(double x, double y) const {
        const int f = featureAt(x, y);
        const double e = 0.02;  // slopes are taken along one shape, never across its edge
        const double dx = (heightOn(f, x + e, y) - heightOn(f, x - e, y)) / (2 * e);
        const double dy = (heightOn(f, x, y + e) - heightOn(f, x, y - e)) / (2 * e);
        const double k = 1 / std::sqrt(1 + dx * dx + dy * dy);
        return {{-dx * k, -dy * k, k}, {x, y, heightOn(f, x, y)}, surfaceAt(x, y)};
    }

private:
    static constexpr double pi = 3.14159265358979;
    double fall_ = 0;
    std::vector<std::vector<int>> bins_;  // features by where they lie down the hill
    static size_t bin(double x) { return size_t(std::max(0.0, x) / 4); }

    static double fade(double v, double from, double to) {
        const double t = std::max(0.0, std::min(1.0, (v - from) / (to - from)));
        return t * t * (3 - 2 * t);
    }

    double heightOn(int f, double x, double y) const {
        return hill(x, y) + (f < 0 ? 0 : above(features[size_t(f)], x, y));
    }

    static double above(const Feature& f, double x, double y) {
        const double u = (x - f.x0) / (f.x1 - f.x0);
        switch (f.kind) {
        case Feature::Ramp: return f.height * u * u;
        case Feature::Lead: return f.height * u * u * (3 - 2 * u);  // levels off, so the board stays down
        case Feature::Box: return f.height;
        case Feature::Rock: {
            const double v = (y - f.y0) / (f.y1 - f.y0);
            return f.height * (1 - 4 * ((u - 0.5) * (u - 0.5) + (v - 0.5) * (v - 0.5)));
        }
        case Feature::Trunk: return f.height;
        }
        return 0;
    }

    // Boxes down the left, jumps down the right, open snow between them.
    void buildPark() {
        length = 330;
        auto box = [&](double x, double y, double len, double width, double h) {
            features.push_back({Feature::Lead, x - 6, x, y - width / 2 - 0.4, y + width / 2 + 0.4, h + 0.02, surfaces::groomed});
            features.push_back({Feature::Box, x + 0.15, x + 0.15 + len, y - width / 2, y + width / 2, h, surfaces::metal});
        };
        auto jump = [&](double x, double y, double len, double h) {
            features.push_back({Feature::Ramp, x - len, x, y - 2.5, y + 2.5, h, surfaces::groomed});
        };
        box(45, -6, 9, 1.6, 0.3);
        box(105, -6, 9, 1.2, 0.35);
        box(165, -6, 12, 0.9, 0.4);
        box(230, -6, 9, 0.6, 0.4);
        jump(50, 6, 6, 0.5);
        jump(115, 6, 7, 0.8);
        jump(185, 6, 8, 1.1);
        jump(255, 6, 8, 1.4);
    }

    void buildTrees() {
        unsigned seed = 11;
        auto random = [&] { seed = seed * 1664525u + 1013904223u; return double(seed >> 8) / 16777216.0; };
        for (double x = 28; x < length + 60; x += 7) {
            for (double y = -halfWidth + 3; y < halfWidth - 3; y += 7) {
                const double tx = x + random() * 4.5, ty = y + random() * 4.5, kind = random();
                const double open = 1 - 0.55 * fade(x, 28, 160);  // trees close in further down
                if (kind > open * 0.75) features.push_back({Feature::Trunk, tx - 0.3, tx + 0.3, ty - 0.3, ty + 0.3, 6, surfaces::rock});
                else if (kind < 0.05) features.push_back({Feature::Rock, tx - 1, tx + 1, ty - 0.8, ty + 0.8, 0.16, surfaces::rock});
            }
        }
    }
};

}  // namespace board
