// TrailMap: where a spot on the open mountain lies on the painted trail map (BoardSim/data/menu/map.png). The painter
// (tools/paint_map.cpp) and the menu both ask this, so what the menu draws lands on the painted ground.
//
// The mountain is seen from the front and from above, as on a resort's map: the bottom nearer and wider, the top further
// off, heights drawn larger than they are, and the shoulders bent down so that the top reads as peaks. What is to the
// rider's right lies on the left. Standard C++17, no engine dependency.
#pragma once
#include "Mountain.h"

namespace board {

class TrailMap {
public:
    static constexpr double width = 1000, height = 720;  // the picture's size on a screen 720 high
    static constexpr double crest = 176, foot = 694;     // where the top and the bottom lie, before the relief
    static constexpr double grid = 20;                   // m
    static constexpr double relief = 0.70;               // of the picture's units for each metre above the average

    static constexpr double liftAside = 85;              // m that lifts are drawn further from their run than they stand, or the two would touch

    struct Spot { double x, y; };

    explicit TrailMap(const Mountain& m) {
        nx_ = int(Mountain::length / grid) + 1;
        ny_ = int(2 * Mountain::halfWidth / grid) + 1;
        rise_.resize(size_t(nx_) * size_t(ny_));
        std::vector<double> mean(size_t(nx_), 0.0), smooth(size_t(nx_), 0.0);
        for (int i = 0; i < nx_; ++i) for (int j = 0; j < ny_; ++j) {
            const double z = m.bare(i * grid, j * grid - Mountain::halfWidth);
            rise_[at(i, j)] = float(z);
            mean[size_t(i)] += z / ny_;
        }
        const int r = 15;  // the average fall of the hill, without its steps
        for (int i = 0; i < nx_; ++i) {
            double n = 0;
            for (int k = -r; k <= r; ++k) { const int a = std::max(0, std::min(nx_ - 1, i + k)); smooth[size_t(i)] += mean[size_t(a)]; ++n; }
            smooth[size_t(i)] /= n;
        }
        for (int i = 0; i < nx_; ++i) for (int j = 0; j < ny_; ++j) {
            const double t = i * grid / Mountain::length, y = j * grid - Mountain::halfWidth;
            rise_[at(i, j)] = float((rise_[at(i, j)] - smooth[size_t(i)]) * relief + peaks(t, y));
        }
    }

    // How far a spot is lifted on the picture. Past its sides the mountain goes on as if in a mirror, sinking away.
    double lift(double x, double y) const {
        if (const double past = std::fabs(y) - Mountain::halfWidth; past > 0) return lift(x, (y < 0 ? -1 : 1) * (Mountain::halfWidth - past)) - 0.075 * past * (1 - 0.8 * x / Mountain::length);
        const double a = std::max(0.0, std::min(nx_ - 1.001, x / grid)), b = std::max(0.0, std::min(ny_ - 1.001, (y + Mountain::halfWidth) / grid));
        const int i = int(a), j = int(b);
        const double u = a - i, v = b - j;
        return (rise_[at(i, j)] * (1 - v) + rise_[at(i, j + 1)] * v) * (1 - u) + (rise_[at(i + 1, j)] * (1 - v) + rise_[at(i + 1, j + 1)] * v) * u;
    }
    static double across(double x) { return 0.137 + 0.033 * x / Mountain::length; }  // units for each metre, side to side
    static double down(double x) { const double t = x / Mountain::length; return crest + (foot - crest) * (0.86 * t + 0.14 * t * t); }
    Spot at(double x, double y) const { return {width / 2 - y * across(x), std::min(height - 9, down(x) - lift(x, y))}; }

    // Names written large over a part of the mountain. All of them are starts from the first ride on.
    struct Country { const char* name; double x, y; };
    static const std::vector<Country>& countries() {
        static const std::vector<Country> all = {{"The bowl", 1150, -1900}, {"The Burn", 4300, -2100}, {"The Birches", 4300, -800}, {"The Gorge", 4500, 850}, {"The Terraces", 4900, 2480}};
        return all;
    }

    // How hard a way down is, as resorts sign it. The slopes are much alike here, so between the trees it is the turns that
    // count: a groomed run is easy or a little harder, an open line harder, a carved one through the woods hard, and the
    // steep ones of those hardest.
    enum class Grade { Easy, Middling, Hard, Hardest };
    Grade grade(const Mountain& m, int trail) const {
        if (grades_.size() != m.trails.size()) {
            grades_.clear();
            for (const Trail& t : m.trails) grades_.push_back(gradeOf(m, t));
        }
        return grades_[size_t(trail)];
    }

private:
    mutable std::vector<Grade> grades_;
    static Grade gradeOf(const Mountain& m, const Trail& t) {
        const std::vector<Trail::Point>& p = t.points;
        std::vector<double> steep;
        double turned = 0, way = 0, last = 0;
        for (size_t i = 0; i + 30 < p.size(); i += 10) {
            steep.push_back((m.bare(p[i].x, p[i].y) - m.bare(p[i + 30].x, p[i + 30].y)) / std::max(1.0, std::hypot(p[i + 30].x - p[i].x, p[i + 30].y - p[i].y)));
            const double a = std::atan2(p[i + 10].y - p[i].y, p[i + 10].x - p[i].x);
            if (i) turned += std::fabs(std::remainder(a - last, 6.283185307));
            last = a;
            way += 10;
        }
        if (steep.empty()) return Grade::Easy;
        std::sort(steep.begin(), steep.end());
        const double most = steep[steep.size() * 9 / 10], turns = turned / way * 100;  // the steepest tenth, and radians in 100 m
        if (t.groomed) return most < 0.196 ? Grade::Easy : Grade::Middling;
        if (turns < 1.72 && most < 0.215) return Grade::Middling;
        return most > 0.217 && turns > 2.05 ? Grade::Hardest : Grade::Hard;
    }

    int nx_ = 0, ny_ = 0;
    std::vector<float> rise_;
    size_t at(int i, int j) const { return size_t(i) * size_t(ny_) + size_t(j); }

    static double peaks(double t, double y) {
        const auto bump = [&](double c, double w) { return std::exp(-(y - c) * (y - c) / (w * w)); };
        const double far = std::max(0.0, 1 - t / 0.42), k = far * far;
        const double jag = 9 * (grow::noise(y / 330, 3.3, 71) - 0.5) + 6 * (grow::noise(y / 120, 9.1, 72) - 0.5);
        const double side = std::max(0.0, std::fabs(y) / Mountain::halfWidth - 0.55) / 0.45;
        return k * (62 * bump(0, 620) + 40 * bump(1780, 560) + 50 * bump(-1750, 640) + jag * 1.6) - 60 * side * side * (1 - t) * (1 - t);
    }
};

}  // namespace board
