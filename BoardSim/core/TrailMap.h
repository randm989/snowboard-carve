// TrailMap: where a spot on the open mountain lies on the painted trail map (BoardSim/data/menu/map.png). The painter
// (tools/paint_map.cpp) and the menu both ask this, so what the menu draws lands on the painted ground.
//
// The mountain is seen from the front and from above, as on a resort's map: the bottom nearer and wider, the top further
// off, heights drawn larger than they are, and the shoulders bent down so that the top reads as peaks. What is to the
// rider's right lies on the left. Standard C++17, no engine dependency.
#pragma once
#include "Courses.h"

namespace board {

class TrailMap {
public:
    static constexpr double width = 1000, height = 720;  // the picture's size on a screen 720 high
    static constexpr double crest = 180, foot = 694;     // where the top and the bottom lie, before the relief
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
            const double y = j * grid - Mountain::halfWidth, z = m.bare(i * grid, y) + (y > 0 ? 0.8 * areas::Terraces::deeper(i * grid, y) : 0);  // or the foot of the farms would run off the picture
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
            const double high = (rise_[at(i, j)] - smooth[size_t(i)]) * relief + peaks(t, y);
            rise_[at(i, j)] = float(high > 90 ? 90 + 0.5 * (high - 90) : high);  // only the horn is taller than that, and it would stick out of the picture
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

    // Where each level has its run on the picture, from its start down. They are hills of their own, but the map makes one
    // resort of them. They are drawn longer than they are, or a short one would be a dot, with bends like those of their Layout::route. The
    // last two belong to no mountain, so they hang in the sky. A new level needs a line here. Empty for The Mountain
    // and for those only a story mission rides.
    static const std::vector<Spot>& site(CourseId id) {
        static const std::vector<std::pair<CourseId, std::vector<Spot>>> all = [] {
            std::vector<std::pair<CourseId, std::vector<Spot>>> rough = {
                {CourseId::BunnyHill, {{424, 560}, {434, 590}, {428, 620}, {438, 652}}},
                {CourseId::MineRoad, {{386, 388}, {352, 402}, {402, 420}, {336, 438}, {408, 458}, {368, 473}, {420, 490}, {350, 508}, {396, 522}, {366, 538}}},
                {CourseId::Ricochet, {{548, 212}, {572, 226}, {554, 242}, {586, 257}, {566, 273}, {602, 288}, {580, 304}, {612, 319}, {594, 338}}},
                {CourseId::Gully, {{690, 300}, {699, 320}, {701, 342}, {709, 363}, {736, 375}, {753, 391}, {749, 416}, {748, 440}}},
                {CourseId::BoarderCross, {{905, 470}, {903, 497}, {944, 526}, {902, 560}, {940, 592}, {898, 634}, {912, 652}, {914, 668}}},
                {CourseId::TreeRun, {{396, 196}, {382, 232}, {402, 266}, {384, 300}, {404, 334}, {390, 372}}},
                {CourseId::DeepWoods, {{916, 178}, {911, 199}, {907, 221}, {907, 244}, {911, 267}, {906, 289}, {901, 310}, {883, 327}, {866, 345}}},
                {CourseId::TopToBottom, {{668, 124}, {670, 146}, {669, 169}, {664, 192}, {660, 214}, {661, 237}, {664, 259}, {674, 281}, {679, 303}, {687, 325}, {697, 347}, {703, 369}, {700, 392}, {692, 415}, {685, 438}, {684, 460}, {685, 482}, {687, 505}, {690, 527}, {701, 549}, {713, 571}, {713, 593}, {704, 616}, {698, 639}, {697, 661}, {696, 684}}},
                {CourseId::LongWay, {{818, 330}, {838, 365}, {812, 402}, {842, 440}, {816, 478}, {840, 520}, {806, 560}, {830, 600}, {796, 640}, {802, 682}}},
                {CourseId::Sidewinder, {{584, 366}, {596, 396}, {580, 428}, {602, 460}, {582, 492}, {604, 524}, {586, 556}, {598, 590}, {594, 634}}},
                {CourseId::GoatPath, {{470, 150}, {486, 182}, {462, 208}, {490, 236}, {466, 262}, {492, 290}, {470, 318}, {484, 346}}},
                {CourseId::Knuckles, {{232, 214}, {231, 235}, {232, 256}, {237, 277}, {241, 298}, {236, 319}, {223, 340}, {216, 361}, {219, 382}, {228, 403}, {232, 424}}},
                {CourseId::Keyhole, {{746, 158}, {748, 179}, {750, 200}, {751, 221}, {751, 242}, {747, 264}, {747, 285}, {756, 306}, {764, 326}}},
                {CourseId::Spines, {{808, 160}, {808, 182}, {809, 204}, {817, 224}, {823, 244}, {823, 266}, {823, 288}, {823, 310}}},
                {CourseId::KennysRun, {{860, 150}, {868, 172}, {856, 194}, {868, 216}, {866, 238}, {854, 260}, {862, 284}}},
                {CourseId::Blasting, {{236, 528}, {227, 550}, {218, 573}, {230, 593}, {232, 614}, {233, 636}, {248, 656}}},
                {CourseId::Park, {{530, 468}, {536, 506}, {527, 545}, {534, 590}}},
                {CourseId::BigParkTwo, {{196, 300}, {203, 322}, {198, 344}, {207, 364}, {199, 384}, {205, 406}, {200, 428}, {206, 448}}},
                {CourseId::ParkAvenue, {{64, 300}, {66, 322}, {100, 344}, {142, 362}, {146, 380}, {112, 402}, {66, 424}, {58, 446}, {62, 470}, {104, 490}, {134, 506}, {132, 524}, {100, 542}, {94, 566}}},
                {CourseId::Impossible, {{122, 92}, {168, 84}, {205, 100}, {212, 126}, {188, 134}, {178, 112}, {204, 90}, {250, 84}, {296, 98}, {330, 118}}},
                {CourseId::Folding, {{690, 104}, {742, 102}, {772, 90}, {770, 70}, {744, 74}, {742, 100}, {776, 116}, {822, 108}}},
                {CourseId::Lopsided, {{560, 92}, {572, 112}, {556, 132}, {574, 150}, {590, 138}, {582, 158}, {566, 178}, {578, 200}}},
                {CourseId::Groundswell, {{352, 94}, {368, 80}, {384, 94}, {400, 82}, {416, 97}, {432, 85}, {448, 100}, {464, 90}}},
                {CourseId::HighWire, {{97, 204}, {90, 222}, {106, 240}, {92, 258}, {100, 274}, {100, 290}, {86, 308}, {102, 326}, {94, 342}, {110, 362}, {90, 382}, {103, 402}, {90, 430}}},
                {CourseId::FrozenRiver, {{296, 176}, {288, 198}, {304, 220}, {284, 242}, {302, 264}, {294, 288}, {282, 310}, {304, 332}, {286, 354}, {298, 374}}},
            };
            for (auto& one : rough) one.second = smoothed(one.second);
            return rough;
        }();
        static const std::vector<Spot> none;
        for (const auto& one : all) if (one.first == id) return one.second;
        return none;
    }

    // How hard a way down is, by the same rule as the levels (README, "What the signs mean"). Black is only for what is steep and
    // hard to ride at once: a line through the woods on a mellow slope is blue however tight it is, and so is a steep groomed run.
    enum class Grade { Easy, Middling, Hard, Hardest };
    Grade grade(const Mountain& m, int trail) const {
        if (grades_.size() != m.trails.size()) {
            grades_.clear();
            for (const Trail& t : m.trails) grades_.push_back(gradeOf(m, t));
        }
        return grades_[size_t(trail)];
    }

    static Grade gradeOf(const Mountain& m, const Trail& t) {
        const std::vector<Trail::Point>& p = t.points;
        std::vector<double> steep;
        for (size_t i = 0; i + 30 < p.size(); i += 10)
            steep.push_back((m.bare(p[i].x, p[i].y) - m.bare(p[i + 30].x, p[i + 30].y)) / std::max(1.0, std::hypot(p[i + 30].x - p[i].x, p[i + 30].y - p[i].y)));
        if (steep.empty()) return Grade::Easy;
        std::sort(steep.begin(), steep.end());
        const double most = steep[steep.size() * 9 / 10];  // the steepest tenth, rise over run
        if (t.groomed) return most < 0.196 ? Grade::Easy : Grade::Middling;
        return most > 0.62 ? Grade::Hardest : most > 0.42 ? Grade::Hard : Grade::Middling;  // 32 and 23 degrees
    }

private:
    static std::vector<Spot> smoothed(const std::vector<Spot>& p) {  // through every spot given
        std::vector<Spot> out;
        for (size_t i = 0; i + 1 < p.size(); ++i) for (int k = 0; k < 6; ++k) {
            const Spot &a = p[i ? i - 1 : 0], &b = p[i], &c = p[i + 1], &d = p[std::min(p.size() - 1, i + 2)];
            const double t = k / 6.0;
            const auto mid = [&](double e, double f, double g, double h) { return 0.5 * (2 * f + (g - e) * t + (2 * e - 5 * f + 4 * g - h) * t * t + (3 * f - e - 3 * g + h) * t * t * t); };
            out.push_back({mid(a.x, b.x, c.x, d.x), mid(a.y, b.y, c.y, d.y)});
        }
        out.push_back(p.back());
        return out;
    }
    mutable std::vector<Grade> grades_;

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
