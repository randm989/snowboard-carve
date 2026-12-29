// The lines that a 3D model (Meshes.h) says it is ridden by, laid on its surface for a scripted rider. PathRider reads them as it
// reads the course's own paths. Standard C++17, no engine dependency.
#pragma once
#include "Courses.h"

namespace board {

class Guide {
public:
    explicit Guide(const Course& course) {
        for (const Meshes::Way& w : course.models.ways()) lay(course, w);
        std::sort(lines_.begin(), lines_.end(), [](const Line& a, const Line& b) { return a.spots.front().at.x < b.spots.front().at.x; });
        floor_.flat = 1.5;
    }
    // What of a line lies further than this off anything there is to ride, m from its start, or -1 where all is well.
    double loose(size_t i) const { return lines_[i].loose; }

    // As in Paths.
    size_t count() const { return lines_.size(); }
    double lengthOf(size_t i) const { return step * double(lines_[i].spots.size() - 1); }
    const Path& at(size_t) const { return floor_; }  // a narrow flat floor, whatever is beside it
    void frameAt(size_t i, double s, Vec3& at, Vec3& along, Vec3& right, Vec3& up) const {
        const Spot f = spot(i, s);
        at = f.at; along = f.along; up = f.up; right = unit(cross(up, along));
    }
    Vec3 pointAt(size_t i, double s, double) const { return spot(i, s).at; }
    Paths::Spot nearest(const Vec3& pos) const { return nearest(pos, 0); }
    Paths::Spot nearest(const Vec3& pos, size_t from) const {
        Paths::Spot best;
        double least = 8 * 8;
        for (size_t i = from; i < lines_.size(); ++i) for (size_t k = 0; k < lines_[i].spots.size(); ++k) {
            const Spot& f = lines_[i].spots[k];
            const Vec3 d = pos - f.at;
            const double off = dot(d, d);
            if (off >= least || dot(d, f.up) < -1) continue;
            const double on = dot(d, f.along);
            if ((k == 0 && on < 0) || (k + 1 == lines_[i].spots.size() && on > 0)) continue;  // not there yet, or past it
            least = off;
            best = {int(i), std::max(0.0, std::min(lengthOf(i), step * double(k) + on)), dot(d, unit(cross(f.up, f.along))) / floor_.flat(0), dot(d, f.up), f.at, f.up};
        }
        return best;
    }

private:
    static constexpr double step = 0.5;
    struct Spot { Vec3 at, along, up; };
    struct Line { std::vector<Spot> spots; double loose = -1; };
    std::vector<Line> lines_;
    Path floor_{};

    static Vec3 unit(const Vec3& v) { return v * (1 / std::max(1e-9, length(v))); }
    Spot spot(size_t i, double s) const {
        const std::vector<Spot>& all = lines_[i].spots;
        const double t = std::max(0.0, std::min(double(all.size()) - 1.001, s / step));
        const size_t k = size_t(t);
        const double part = t - double(k);
        const auto mixed = [&](Vec3 Spot::*m) { return all[k].*m * (1 - part) + all[k + 1].*m * part; };
        return {mixed(&Spot::at), unit(mixed(&Spot::along)), unit(mixed(&Spot::up))};
    }
    void lay(const Course& course, const Meshes::Way& way) {
        // Even steps along it, with its corners rounded off.
        std::vector<Vec3> even{way.front()};
        double left = step;
        for (size_t i = 0; i + 1 < way.size(); ++i) {
            const Vec3 d = way[i + 1] - way[i];
            const double l = length(d);
            for (; left <= l && even.size() < 8000; left += step) even.push_back(way[i] + d * (left / std::max(1e-9, l)));
            left -= l;
        }
        if (even.size() < 6) return;
        Line made;
        // Which way is up along it: at first over the hill, then whatever turns least from there to a surface.
        Vec3 up{0, 0, 1};
        std::vector<Vec3> ups;
        for (size_t i = 0; i < even.size(); ++i) {
            const Vec3 along = unit(even[std::min(i + 1, even.size() - 1)] - even[i ? i - 1 : 0]);
            up = unit(onPlane(up, along));
            const Meshes::Hit h = course.models.ray(even[i] + up * 1.0, up * -1.0, 2.5);
            if (h.tri >= 0 && h.front) up = h.n;
            else if (made.loose < 0 && dot(even[i] - course.sample(even[i].x, even[i].y).point, {0, 0, 1}) > 1.5) made.loose = step * double(i);
            ups.push_back(up);
        }
        const auto rounded = [](std::vector<Vec3>& all, int times) {
            for (; times > 0; --times) { std::vector<Vec3> was = all; for (size_t i = 1; i + 1 < all.size(); ++i) all[i] = (was[i - 1] + was[i] * 2 + was[i + 1]) * 0.25; }
        };
        rounded(even, 4);
        rounded(ups, 4);
        for (size_t i = 0; i < even.size(); ++i) {
            const Vec3 along = unit(even[std::min(i + 1, even.size() - 1)] - even[i ? i - 1 : 0]);
            made.spots.push_back({even[i], along, unit(onPlane(ups[i], along))});
        }
        lines_.push_back(std::move(made));
    }
};

}  // namespace board
