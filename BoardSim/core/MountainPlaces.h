// Lays out the places to find on the open mountain. Included by Mountain.h.
//
// Each place hangs on a trail, so that somebody riding it can come across it, and nearly all stand a
// little to the side. Ground is only ever cut or filled here; the ride knows nothing of places.
#pragma once

namespace board {

class PlaceMaker {
public:
    explicit PlaceMaker(Mountain& m) : m_(m), all(m.former) {  // a line that has moved leaves its places where they were
        for (const Trail& t : m.trails) if (std::none_of(m.former.begin(), m.former.end(), [&](const Trail& f) { return f.name == t.name; })) all.push_back(t);
    }

    void make() {
        cornice();
        m_.guides.clear();
        junctions();
        links();
        combed_ = true;
        crossedSkis();
        frozenCreek();
        oldOne();
        needle();
        foxDen();
        quietOnes();
        lostMitten();
        backDoor();
        lookout();
        hut();
        trough();
        oldLift();
        splitRock();
        log();
        pond();
        plane();
        bones();
        igloo();
        flags();
        steps();
        tarn();
        watch();
        bell();
        stump();
        hollow();
        council();
        boat();
        piano();
        signposts();
        Mountain::eachArea([this](const auto& area) { area.places(*this); });
    }

    // What the places are made with, for the areas too.
    Mountain& m_;
    std::vector<Trail> all;  // the lines that have grown over as well, whose places are still there
    struct Spot { double x = 0, y = 0, fx = 1, fy = 0; bool good = false; };  // and which way the trail heads there

    // A spot beside a trail: share of its length, and metres to its right.
    Spot beside(const char* trail, double share, double right) const {
        for (const Trail& t : all) {
            if (t.name != trail) continue;
            const int n = int(t.points.size()), i = std::max(12, std::min(n - 13, int(share * n)));
            const Trail::Point &a = t.points[size_t(i - 12)], &b = t.points[size_t(i + 12)];
            Spot s;
            const double l = std::hypot(b.x - a.x, b.y - a.y);
            s.fx = (b.x - a.x) / l;
            s.fy = (b.y - a.y) / l;
            s.x = (a.x + b.x) / 2 - s.fy * right;  // the trail's middle, without its weave
            s.y = (a.y + b.y) / 2 + s.fx * right;
            s.good = true;
            return s;
        }
        return {};
    }
    // The same spot, facing straight down the hill.
    Spot downhill(Spot s) const {
        const double e = 6, dx = m_.bare(s.x - e, s.y) - m_.bare(s.x + e, s.y), dy = m_.bare(s.x, s.y - e) - m_.bare(s.x, s.y + e), l = std::hypot(dx, dy);
        if (l > 1e-6) { s.fx = dx / l; s.fy = dy / l; }
        return s;
    }
    static Spot shift(const Spot& s, double along, double right) {
        Spot q = s;
        q.x += s.fx * along - s.fy * right;
        q.y += s.fy * along + s.fx * right;
        return q;
    }
    // tall: how high up the middle of it is.
    void found(const char* name, const Spot& s, double near, Place::Kind kind, double pull, double tall, double radius) {
        m_.places.push_back({name, s.x, s.y, near, m_.bare(s.x, s.y) + tall, radius, pull, kind, -1, false});
    }
    void open(const Spot& s, double r) { m_.openings_.push_back({s.x, s.y, r}); }
    void put(Thing::Kind kind, const Spot& s, double turn = 0, double scale = 1, double sink = 0, double tilt = 0) {
        m_.things.push_back({kind, s.x, s.y, m_.bare(s.x, s.y) - sink, std::atan2(s.fy, s.fx) + turn, scale, tilt});
    }
    void block(const Spot& s, double halfLong, double halfWide, double top, double slope = 0, const Surface& surface = surfaces::rock) {
        m_.solids.push_back({s.x, s.y, s.fx, s.fy, halfLong, halfWide, top, slope, surface});
        m_.openings_.push_back({s.x, s.y, std::hypot(halfLong, halfWide)});  // no tree through it
    }
    void boulder(const Spot& s, double turn, double scale) {
        put(Thing::RockTall, s, turn, scale, 0.15 * scale);
        block(s, 0.85 * scale, 0.75 * scale, m_.bare(s.x, s.y) + 1.4 * scale);
    }

    // The edge of the peak that the wind has built out over its face, ice on its top, and the rocks that stick out of its rib.
    void cornice() {
        if (std::none_of(m_.trails.begin(), m_.trails.end(), [](const Trail& t) { return t.name == peak::name; })) return;
        const Spot top{peak::xAt(0, 0), peak::yAt(0, 0), peak::c, peak::c, true};
        cut(top, 190, [&](double u, double v, double z) {
            const double ribs = 0.07 * std::sin((v + 0.35 * u) * 1.1 + 2 * grow::noise(u / 14, v / 9, 201)) * peak::ease((u + 10) / 15) * (1 - peak::ease((u - 100) / 12));  // what the wind carves into hard snow
            return z + peak::cornice(u, v) + ribs * peak::ease((peak::half(u) - std::fabs(v)) / 6);
        }, [&](double u, double v) {
            if (u > peak::edge(v) - 2) return 0.0;
            return 0.5 * peak::scoured(u, v) * grow::ease((grow::noise(u / 21, v / 10, 202) - 0.02) / 0.22);
        });
        put(Thing::Cairn, shift(top, 1, -8), 0.4, 1.9);
        block(shift(top, 1, -8), 0.7, 0.7, m_.bare(peak::xAt(1, -8), peak::yAt(1, -8)) + 2.4);
        for (auto [u, v, size] : {std::array{34.0, 12.5, 1.0}, {52, -14, 1.3}, {88, -26, 1.6}, {93, -21, 1.0}, {190, -60, 1.7}, {212, -30, 1.2}, {238, -47, 1.9}, {262, -36, 1.3}, {292, -47, 1.4}, {300, 4.6, 1.1}, {452, 48, 1.6}, {463, 75, 1.3}, {338, -44, 1.6}, {346, 27.8, 1.5}, {348, 31, 2.1}, {345, 34.4, 1.7}, {350, 38, 1.5}, {366, 45, 1.8}, {352, -13, 1.7}, {356, -9.6, 1.3}, {353, -6.2, 2.0}, {357, -2.6, 1.5}, {354, 0.6, 1.9}, {358, 3.6, 1.3}, {355, 6.4, 1.6}, {540, -14, 1.6}, {552, 17, 1.4}, {452, -46, 1.5},
                                    {815, 33.5, 1.9}, {820, 36, 1.4}, {828, 34.5, 1.7}, {838, 35.5, 2.1}, {847, 34, 1.4}, {856, 35.5, 1.6}, {810, -57, 1.4}, {811, 61, 1.2}})
            boulder({peak::xAt(u, v), peak::yAt(u, v), peak::c, peak::c, true}, u, size);
        for (const peak::Band& band : peak::bands) {
            int n = 0;
            for (double v = -84; v < 85; ++n) {
                const double size = 1.9 + 0.9 * grow::chance(n, int(band.u), 205), u = band.u + 4 * std::sin(v / 9 + band.u) + 2.5 * (grow::chance(n, int(band.u), 206) - 0.5);
                if (std::none_of(std::begin(band.gaps), std::end(band.gaps), [&](double gap) { return std::fabs(v - gap) < peak::gapHalf + 0.95 * size; }))
                    boulder({peak::xAt(u, v), peak::yAt(u, v), peak::c, peak::c, true}, u + v, size);
                v += 1.75 * size;
            }
        }
        // From above the lower half is white on white. Two stands of old firs, the only trees out here, part it into its three ways: the edge on the left, the open middle, and right behind the fin.
        for (auto [u, v, size] : {std::array{799.0, 32.5, 1.9}, {802, 35, 2.1}, {805.5, 32, 2.0}, {808, 35.5, 1.8}, {811, 32.5, 1.7}, {799, -30, 1.8}, {802.5, -32.5, 2.0}, {806, -30.5, 1.9}, {809, -32.5, 1.7}}) {
            Tree t; t.x = float(peak::xAt(u, v)); t.y = float(peak::yAt(u, v)); t.size = float(size); t.turn = float(0.13 * u - std::floor(0.13 * u)); t.kind = uint8_t(int(10 * v + 600) % 3);
            m_.planted_.push_back(t);
        }
        // Rock breaks through its flanks, where nobody rides, in ribs that run down the hill. From the bowl that is what makes it a horn.
        for (int side : {-1, 1}) for (int rib = 0; rib < 6; ++rib) for (int k = 0; k < 4; ++k) {
            const int n = rib * 4 + k + (side > 0 ? 40 : 0);
            const double u = -14 + 62 * rib + 9 * k + 14 * grow::chance(n, 1, 203), v = side * (peak::half(u) + 13 + 13 * k + 5 * grow::chance(n, 2, 203));
            boulder({peak::xAt(u, v), peak::yAt(u, v), peak::c, peak::c, true}, 6.28 * grow::chance(n, 3, 203), 2.2 + 2.6 * grow::chance(n, 4, 203));
        }
    }

    // Where groomed runs part or meet, the hill eases off and lies level across, so that people can stop, look and choose. It rolls away below.
    void junctions() {
        static constexpr Thing::Kind marks[] = {Thing::MapBoard, Thing::Clock, Thing::StoneMan, Thing::BigBoard, Thing::Mast};
        for (size_t n = 0; n < m_.junctions.size(); ++n) {
            const Mountain::Junction& q = m_.junctions[n];
            const Spot s = downhill({q.x, q.y, q.fx, q.fy, true});
            const double z0 = m_.bare(q.x, q.y), wide = q.wide + 12;
            if (q.x < Mountain::shelf - 100) cut(s, 2.4 * wide, [&](double u, double v, double z) {
                return z + 0.75 * (z0 - 0.085 * u - z) * (1 - grow::ease((std::hypot(u, v) - 0.55 * wide) / (1.8 * wide)));
            });
            // The landmark stands where whoever comes down looks: as nearly straight ahead as it can from each run that leads here, out on
            // the wide groomed part if need be, but clear of the snow that a run would take up without the junction.
            struct Look { double x, y, way; };
            std::vector<Look> looks;
            std::vector<Trail::Point> taken;  // the middles of the runs near here
            for (const Trail& t : m_.trails) if (t.groomed) {
                size_t here = 0;
                const auto off = [&](size_t i) { return std::hypot(t.points[i].x - q.x, t.points[i].y - q.y); };
                for (size_t i = 0; i < t.points.size(); ++i) { if (off(i) < off(here)) here = i; if (off(i) < 160 && i % 4 == 0) taken.push_back(t.points[i]); }
                if (off(here) < 20 && here > 50) for (size_t back : {90, 60, 35}) if (here >= back) {
                    const Trail::Point &p = t.points[here - back], &on = t.points[here - back + 10];
                    looks.push_back({p.x, p.y, std::atan2(on.y - p.y, on.x - p.x)});
                }
            }
            const auto seen = [&](double aside, const Spot* beside) {  // and not in front of or behind that one
                Spot best;
                double least = 190;
                for (double u = -16; u <= 90; u += 3) for (double v = -80; v <= 80; v += 3) {
                    const Spot at = shift({q.x, q.y, q.fx, q.fy, true}, u, v);
                    if (m_.nearest(at.x, at.y, 14).trail >= 0 || m_.solidAt(at.x, at.y)) continue;
                    bool free = true;
                    for (const Trail::Point& p : taken) free = free && std::hypot(p.x - at.x, p.y - at.y) > Mountain::groomedHalf(p.x) + aside;
                    for (const Thing& t : m_.things) free = free && std::hypot(t.x - at.x, t.y - at.y) > 12;
                    if (!free) continue;
                    // Clear of the lifts, which are laid later: along the right of the lower runs, and over the upper part of Slow Sunday.
                    if (q.x > 2700 ? v > 0 : q.y > 1000 && std::fabs(at.y - 1772.4 - 0.0581 * at.x) < 13) continue;
                    double far = 0.25 * std::hypot(u, v);
                    for (const Look& l : looks) far += 57.3 * std::fabs(std::remainder(std::atan2(at.y - l.y, at.x - l.x) - l.way, 6.283185307179586)) / double(looks.size());
                    if (beside) for (const Look& l : looks) far += 2 * std::max(0.0, 14 - 57.3 * std::fabs(std::remainder(std::atan2(at.y - l.y, at.x - l.x) - std::atan2(beside->y - l.y, beside->x - l.x), 6.283185307179586))) / double(looks.size());
                    if (far < least) { least = far; best = at; best.good = true; }
                }
                return best;
            };
            Spot best = seen(3, nullptr);
            if (!best.good) continue;
            const double a = std::atan2(best.y - (q.y - 45 * q.fy), best.x - (q.x - 45 * q.fx));  // faces whoever comes down
            best.fx = std::cos(a); best.fy = std::sin(a);
            open(best, 9);
            for (double t = 0; t < 1; t += 0.12) open({q.x + (best.x - q.x) * t, q.y + (best.y - q.y) * t}, 6);
            const double size = std::array{2.3, 1.9, 2.9, 2.0, 2.6}[n % 5];
            put(marks[n % 5], best, 0, size, 0.1);  // bigger than life, to be seen from the run above
            block(best, 0.35 * size, (marks[n % 5] == Thing::MapBoard ? 1.4 : 0.45) * size, m_.bare(best.x, best.y) + 3);
            guide(q, seen(1, &best));
        }
    }

    // The ways from run to run. They go across the hill, so they are dug into it: level from side to side, with an even fall along them, and
    // where they leave and join they lie on the run as it is. A sign stands in the fork, and the wood behind it is open, so that one sees both ways go.
    void links() {
        for (const Mountain::Link& l : m_.links) {
            const std::vector<Trail::Point>& p = l.points;
            const int n = int(p.size());
            std::vector<double> z(p.size()), smooth(p.size());
            for (int i = 0; i < n; ++i) z[size_t(i)] = m_.bare(p[size_t(i)].x, p[size_t(i)].y);
            for (int i = 0; i < n; ++i) {
                const int r = std::min({l.from == l.to ? 30 : 22, i, n - 1 - i});
                double sum = 0, weight = 0;
                for (int k = -r; k <= r; ++k) { const double w = 1 - std::abs(k) / (r + 1.0); sum += w * z[size_t(i + k)]; weight += w; }
                smooth[size_t(i)] = sum / weight;
            }
            const double cell = Wear::cell, reach = Mountain::linkHalf + 15;
            std::unordered_map<int64_t, std::pair<float, int>> nearest;  // the nearest point to each cell
            for (int k = 0; k < n; ++k) for (int i = int(std::floor((p[size_t(k)].x - reach) / cell)); i <= int((p[size_t(k)].x + reach) / cell) + 1; ++i) for (int j = int(std::floor((p[size_t(k)].y - reach) / cell)); j <= int((p[size_t(k)].y + reach) / cell) + 1; ++j) {
                const float d = float(std::hypot((i + 0.5) * cell - p[size_t(k)].x, (j + 0.5) * cell - p[size_t(k)].y));
                if (d > reach) continue;
                auto& best = nearest.try_emplace((int64_t(i) << 32) ^ uint32_t(j), d, k).first->second;
                if (d < best.first) best = {d, k};
            }
            for (const auto& [key, best] : nearest) {
                const int i = int(key >> 32), j = int(int32_t(key & 0xffffffff)), k = best.second;
                const double x = (i + 0.5) * cell, y = (j + 0.5) * cell;
                const Trail::Point &a = p[size_t(std::max(0, k - 3))], &b = p[size_t(std::min(n - 1, k + 3))];
                const double long_ = std::hypot(b.x - a.x, b.y - a.y), u = ((x - p[size_t(k)].x) * (b.x - a.x) + (y - p[size_t(k)].y) * (b.y - a.y)) / long_;  // past that point
                const double fall = (smooth[size_t(std::min(n - 1, k + 3))] - smooth[size_t(std::max(0, k - 3))]) / long_;
                double apart = 1;  // a strand leaves the run beside it as it is
                if (l.from == l.to) {
                    double off = 1e9, half = 0;
                    for (const Trail::Point& q : m_.trails[size_t(l.from)].points) if (std::fabs(q.x - x) < 40) if (const double d = std::hypot(q.x - x, q.y - y); d < off) { off = d; half = Mountain::groomedHalf(q.x); }
                    apart = grow::ease((off - half + 1) / 8);
                }
                const double share = apart * (1 - grow::ease((best.first - Mountain::linkHalf + 1) / (reach - Mountain::linkHalf + 1))) * grow::ease((std::min(k, n - 1 - k) - 14) / 50.0), was = plain(x, y, i, j);
                if (share > 0) set(i, j, share * (smooth[size_t(k)] + fall * u - was), 0);
            }
            // The fork: the first place where the snow of the two has parted.
            const std::vector<Trail::Point>& run = m_.trails[size_t(l.from)].points;
            const auto beside = [&](const Trail::Point& q) { size_t best = 0; for (size_t i = 0; i < run.size(); ++i) if (std::hypot(run[i].x - q.x, run[i].y - q.y) < std::hypot(run[best].x - q.x, run[best].y - q.y)) best = i; return best; };
            const size_t from = beside(p[0]);
            for (int i = 30; i < n; ++i) {
                const Trail::Point &a = p[size_t(i)], &b = run[beside(a)];
                const double gap = std::hypot(a.x - b.x, a.y - b.y), wide = Mountain::groomedHalf(b.x);
                if (gap < wide + Mountain::linkHalf + 3) continue;
                Spot s;
                double most = 2.6;  // room to the snow of both, where there is most of it between them
                for (double t = wide / gap; t < 1; t += 0.5 / gap) {
                    const double x = b.x + (a.x - b.x) * t, y = b.y + (a.y - b.y) * t;
                    double room = 1e9;
                    for (const Trail::Point& q : p) room = std::min(room, std::hypot(q.x - x, q.y - y) - Mountain::linkHalf);
                    room = std::min(room, gap * t - wide);
                    if (room > most) { most = room; s.x = x; s.y = y; s.good = true; }
                }
                if (!s.good) continue;
                for (int k = 0; k < 40; k += 6) open({(a.x + b.x) / 2 + 0.7 * k, (a.y + b.y) / 2}, 9);
                const Trail::Point &q = p[0], &up = run[from - 12], &down = run[from + 80], &off = p[size_t(std::min(n - 1, 80))];
                const auto way = [&](int trail, const Trail::Point& to) { const double d = std::hypot(to.x - q.x, to.y - q.y); return Mountain::Onward{trail, (to.x - q.x) / d, (to.y - q.y) / d}; };
                const double d = std::hypot(q.x - up.x, q.y - up.y);
                const bool strand = l.from == l.to;  // no sign where both ways are the same run
                if (!strand) sign({q.x, q.y, (q.x - up.x) / d, (q.y - up.y) / d, 0}, s, {way(l.from, down), way(l.to, off)});
                if (strand) for (int k = 0; k < 84; k += 6) { for (const auto& [at, r] : {std::pair{size_t(k), 14 - 0.07 * k}, {size_t(n - 1 - k), 11 - 0.06 * k}}) open({p[at].x, p[at].y}, r); }  // a mouth wide enough to be seen from the run
                // Snow parts from snow unseen, so a tight stand of old firs behind the sign splits the two from afar.
                int firs = 0;
                for (int k = i + (strand ? 0 : 8); k < std::min(n, i + (strand ? 130 : 60)) && firs < (strand ? 26 : 9); k += strand ? 4 : 3) {
                    const Trail::Point &c = p[size_t(k)], &e = run[beside(c)];
                    const double apart = std::hypot(c.x - e.x, c.y - e.y), in = Mountain::groomedHalf(e.x) + 4, out = apart - Mountain::linkHalf - 5;
                    if (out < in) continue;
                    for (double v = in; v <= std::min(out, in + 9) && firs < (strand ? 26 : 9); v += 3.2, ++firs) {
                        Tree t;
                        t.x = float(e.x + (c.x - e.x) * v / apart + 0.5 * std::sin(2.1 * k)); t.y = float(e.y + (c.y - e.y) * v / apart + 0.5 * std::cos(1.7 * k));
                        if (!strand && (t.x - s.x) * s.fx + (t.y - s.y) * s.fy < 3 && std::hypot(t.x - s.x, t.y - s.y) < 9) { --firs; continue; }  // not in front of the sign
                        t.size = float(1.5 + 0.22 * ((k + firs) % 4)); t.turn = float(0.37 * firs - std::floor(0.37 * firs)); t.kind = uint8_t(firs % 3);
                        m_.planted_.push_back(t);
                    }
                }
                break;
            }
        }
    }

    // A sign with nothing on it. The names of the runs that lead on float over it, larger than any sign (GameUi::drawGuides).
    void guide(const Mountain::Junction& q, Spot s) {
        if (!s.good) return;
        Mountain::Guide g{s.x, s.y, 0, {}};
        for (size_t t = 0; t < m_.trails.size(); ++t) {
            const std::vector<Trail::Point>& p = m_.trails[t].points;
            if (!m_.trails[t].groomed) continue;
            size_t here = 0;
            const auto off = [&](size_t i) { return std::hypot(p[i].x - q.x, p[i].y - q.y); };
            for (size_t i = 0; i < p.size(); ++i) if (off(i) < off(here)) here = i;
            if (off(here) > 20 || here + 100 > p.size()) continue;  // or it ends here
            const double l = off(here + 80);
            g.runs.push_back({int(t), (p[here + 80].x - q.x) / l, (p[here + 80].y - q.y) / l});
        }
        sign(q, s, std::move(g.runs));
    }
    void sign(const Mountain::Junction& q, Spot s, std::vector<Mountain::Onward> runs) {
        Mountain::Guide g{s.x, s.y, 0, std::move(runs)};
        const auto right = [&](const Mountain::Onward& o) { return std::atan2(o.fy * q.fx - o.fx * q.fy, o.fx * q.fx + o.fy * q.fy); };
        std::sort(g.runs.begin(), g.runs.end(), [&](const Mountain::Onward& a, const Mountain::Onward& b) { return right(a) < right(b); });
        const double a = std::atan2(s.y - (q.y - 45 * q.fy), s.x - (q.x - 45 * q.fx)), size = 1.4;
        s.fx = std::cos(a); s.fy = std::sin(a);
        open(s, 6);
        put(Thing::BlankSign, s, 0, size, 0.05);
        block(s, 0.2, 1.3 * size, m_.bare(s.x, s.y) + 2.4 * size);
        g.z = m_.bare(s.x, s.y) + 2.4 * size;
        m_.guides.push_back(g);
    }

    // Where two ways part, in the snow between them, with its boards across the hill.
    void signposts() {
        fork("Long Way Home", "East Ridge");
        fork("Long Way Home", "The Smuggler");
        fork("Slow Sunday", "The Long Quiet");
        fork("Slow Sunday", "Owl Light");
    }
    void fork(const char* run, const char* leaving) {
        const Trail *a = nullptr, *b = nullptr;
        for (const Trail& t : m_.trails) { if (t.name == run) a = &t; if (t.name == leaving) b = &t; }
        if (!a || !b || !b->groomed) return;  // nobody puts one up for a line that riders made
        for (const Trail::Point& p : b->points) {
            const Trail::Point* near_ = &a->points[0];
            for (const Trail::Point& q : a->points) if (std::hypot(q.x - p.x, q.y - p.y) < std::hypot(near_->x - p.x, near_->y - p.y)) near_ = &q;
            // Just off the edge of the run, on the side where the other way leaves.
            const double gap = std::hypot(p.x - near_->x, p.y - near_->y);
            Spot s;
            double out = 2;
            for (; out < gap - 3.5; out += 0.5) {
                s.x = near_->x + (p.x - near_->x) * out / gap; s.y = near_->y + (p.y - near_->y) * out / gap;
                if (m_.groomed(s.x, s.y) < 0.02 && m_.nearest(s.x, s.y, 50).away > 3.5) break;
            }
            if (out >= gap - 3.5) continue;
            if (std::any_of(m_.guides.begin(), m_.guides.end(), [&](const Mountain::Guide& g) { return std::hypot(g.x - s.x, g.y - s.y) < 120; })) return;  // a junction has its own sign
            open(s, 6);
            put(Thing::Signpost, s, 0, 1, 0.05);
            block(s, 0.15, 0.15, m_.bare(s.x, s.y) + 2.1);
            return;
        }
    }

    // Reshapes the ground within r metres. shape(along, right, z) gives the new height there, and ice how icy it is.
    template <class F, class I> void cut(const Spot& s, double r, F shape, I ice) {
        const double cell = Wear::cell;
        for (int i = int(std::floor((s.x - r) / cell)); i <= int((s.x + r) / cell) + 1; ++i)
            for (int j = int(std::floor((s.y - r) / cell)); j <= int((s.y + r) / cell) + 1; ++j) {
                const double x = (i + 0.5) * cell, y = (j + 0.5) * cell, dx = x - s.x, dy = y - s.y;
                if (std::hypot(dx, dy) > r) continue;
                const double u = dx * s.fx + dy * s.fy, v = dy * s.fx - dx * s.fy, z = plain(x, y, i, j);
                set(i, j, shape(u, v, z) - z, ice(u, v));
            }
    }
    template <class F> void cut(const Spot& s, double r, F shape) { cut(s, r, shape, [](double, double) { return 0.0; }); }
    // The ground as it is so far, in the middle of a cell.
    double plain(double x, double y, int i, int j) const {
        const Wear& cut = m_.cut_;
        const Wear::Tile* t = cut.tile(Wear::key(i >> 4, j >> 4));
        return m_.grown(x, y) + (t ? double(t->height[Wear::slot(i, j)]) : 0);
    }
    bool combed_ = false;  // from here on nothing is dug into a groomed run: snowcats would have filled it
    void set(int i, int j, double more, double ice) {
        if (combed_) { const double wild = 1 - grow::ease(1.5 * m_.groomed((i + 0.5) * Wear::cell, (j + 0.5) * Wear::cell)); more *= wild; ice *= wild; }
        if (std::fabs(more) < 1e-4 && ice == 0) return;
        Wear::Tile& t = m_.cut_.tile(Wear::key(i >> 4, j >> 4));
        t.height[Wear::slot(i, j)] += float(more);
        float& is = t.packed[Wear::slot(i, j)];
        is = ice < 0 && is <= 0 ? std::min(is, float(ice)) : std::max(is, float(ice));
    }

    // A channel along a path of points a metre apart. shape(off, i, floor, z) gives the new height `off`
    // metres to the side of point i, where the ground along the middle is `floor`.
    template <class F, class I> void channel(const std::vector<Trail::Point>& path, double r, F shape, I ice) {
        struct Hit { double off = 1e9; int i = 0; };
        std::unordered_map<int64_t, Hit> hits;
        std::vector<double> floor;
        for (int i = 0; i < int(path.size()); ++i) {
            double sum = 0;
            int n = 0;
            for (int k = std::max(0, i - 6); k <= std::min(int(path.size()) - 1, i + 6); ++k, ++n) sum += m_.bare(path[size_t(k)].x, path[size_t(k)].y);
            floor.push_back(sum / n);
        }
        const double cell = Wear::cell;
        for (int n = 0; n < int(path.size()); ++n) {
            const Trail::Point& p = path[size_t(n)];
            for (int i = int(std::floor((p.x - r) / cell)); i <= int((p.x + r) / cell) + 1; ++i)
                for (int j = int(std::floor((p.y - r) / cell)); j <= int((p.y + r) / cell) + 1; ++j) {
                    const double off = std::hypot((i + 0.5) * cell - p.x, (j + 0.5) * cell - p.y);
                    if (off > r) continue;
                    Hit& h = hits[Wear::key(i, j)];
                    if (off < h.off) h = {off, n};
                }
        }
        for (const auto& h : hits) {
            const int i = int(h.first >> 32), j = int(int32_t(h.first & 0xffffffff));
            const double x = (i + 0.5) * cell, y = (j + 0.5) * cell, z = plain(x, y, i, j);
            // Measured from the path itself, not its points, or the walls would ripple.
            double off = h.second.off, at = h.second.i;
            for (int n = std::max(0, h.second.i - 1); n <= std::min(int(path.size()) - 2, h.second.i); ++n) {
                const Trail::Point &a = path[size_t(n)], &b = path[size_t(n + 1)];
                const double ux = b.x - a.x, uy = b.y - a.y, t = std::max(0.0, std::min(1.0, ((x - a.x) * ux + (y - a.y) * uy) / (ux * ux + uy * uy))), d = std::hypot(a.x + ux * t - x, a.y + uy * t - y);
                if (d < off) { off = d; at = n + t; }
            }
            const size_t n = std::min(path.size() - 2, size_t(at));
            const double deep = floor[n] + (floor[n + 1] - floor[n]) * (at - double(n));
            set(i, j, shape(off, at, deep, z) - z, ice(off, at));
        }
    }
    // Part of a trail without its weave, moved to the right.
    std::vector<Trail::Point> path(const char* trail, double from, double to, double right) const {
        std::vector<Trail::Point> out;
        for (const Trail& t : all) {
            if (t.name != trail) continue;
            const int n = int(t.points.size()), round = 30;
            for (int i = std::max(round, int(from * n)); i < std::min(n - round, int(to * n)); ++i) {
                Trail::Point p{0, 0};
                for (int k = -round; k <= round; ++k) { p.x += t.points[size_t(i + k)].x / (2 * round + 1); p.y += t.points[size_t(i + k)].y / (2 * round + 1); }
                const Trail::Point &a = t.points[size_t(i - round)], &b = t.points[size_t(i + round)];
                const double l = std::hypot(b.x - a.x, b.y - a.y);
                p.x -= (b.y - a.y) / l * right;
                p.y += (b.x - a.x) / l * right;
                if (out.empty() || std::hypot(p.x - out.back().x, p.y - out.back().y) >= 0.9) out.push_back(p);
            }
        }
        return out;
    }

    // ---------- the places ----------
    // Somebody left their skis at the top of the first line.
    void crossedSkis() {
        const Spot s = beside("First Tracks", 0.06, 7);
        if (!s.good) return;
        put(Thing::Skis, s, 0.4);
        block(s, 0.25, 0.25, m_.bare(s.x, s.y) + 1.6);
        open(s, 3);
        found("Crossed Skis", s, 9, Place::Oddity, 0.5, 0.8, 1);
    }

    // What The Creek is named for: a stream under ice beside the line, with a frozen fall halfway.
    void frozenCreek() {
        const std::vector<Trail::Point> p = path("The Creek", 0.22, 0.52, 15);
        if (p.size() < 60) return;
        const int n = int(p.size()), fall = n / 2;
        const auto ends = [n](double i) { return grow::ease(i / 14.0) * grow::ease((n - 1 - i) / 14.0); };
        channel(p, 5.5, [&](double off, double i, double floor, double z) {
            const double deep = 0.55 + 1.35 * grow::ease((i - fall) / 1.6) * grow::ease((fall + 60 - i) / 50.0), wall = grow::ease((off - 1.5) / 2.6);
            return z + (floor - deep - z) * (1 - wall) * ends(i);
        }, [&](double off, double i) { return grow::ease((2.1 - off) / 0.8) * ends(i); });
        for (int i = 0; i < n; i += 4) m_.openings_.push_back({p[size_t(i)].x, p[size_t(i)].y, 4.2});
        Spot s{p[size_t(fall)].x, p[size_t(fall)].y, 1, 0, true};
        const Trail::Point& q = p[size_t(fall + 6)];
        const double l = std::hypot(q.x - s.x, q.y - s.y);
        s.fx = (q.x - s.x) / l;
        s.fy = (q.y - s.y) / l;
        for (double side : {-1.0, 1.0}) {
            const Spot r = shift(s, 0.8, side * 3.5);
            put(Thing::RockSplit, r, side, 1.3, 0.2);
            block(r, 0.9, 0.9, m_.bare(r.x, r.y) + 1.0);
        }
        found("The Frozen Fall", s, 16, Place::Ice, 0.8, 1, 9);
    }

    // Three firs far older than the rest.
    void oldOne() {
        const Spot s = beside("Old Growth", 0.46, 15);
        if (!s.good) return;
        open(s, 13);
        m_.planted_.push_back({float(s.x), float(s.y), 2.5f, 0.3f, 0});
        const Spot b = shift(s, 9, 6), c = shift(s, 4, -9);
        m_.planted_.push_back({float(b.x), float(b.y), 1.9f, 0.7f, 2});
        m_.planted_.push_back({float(c.x), float(c.y), 1.7f, 0.1f, 1});
        found("The Old Ones", s, 14, Place::Trees, 0.6, 6, 8);
    }

    // Two leaning stones with the line between them.
    void needle() {
        const Spot s = beside("Needle Thread", 0.52, 0);
        if (!s.good) return;
        boulder(shift(s, 0, -6.4), 0.3, 2.6);
        boulder(shift(s, 0.8, 6.4), 2.2, 2.3);
        open(s, 9);
        found("The Eye of the Needle", s, 6, Place::Rocks, 0.7, 1.5, 5);
    }

    void foxDen() {
        const Spot s = beside("Fox Path", 0.42, 9);
        if (!s.good) return;
        open(s, 5);
        boulder(shift(s, -1.6, 1.8), 1.0, 1.4);
        put(Thing::RockLow, shift(s, -1.2, -1.3), 0.6, 1.1, 0.1);
        block(shift(s, -1.2, -1.3), 0.8, 0.8, m_.bare(s.x, s.y) + 0.8);
        put(Thing::Fox, s, 2.4);
        found("The Sleeping Fox", s, 8, Place::Oddity, 0.4, 0.4, 2.5);
    }

    // A ring of snowmen in a clearing, all looking at the middle.
    void quietOnes() {
        const Spot s = beside("Whisper", 0.5, 21);
        if (!s.good) return;
        open(s, 11);
        for (int i = 0; i < 7; ++i) {
            const double a = i * 6.2831853 / 7 + 0.2;
            Spot q = shift(s, 6 * std::cos(a), 6 * std::sin(a));
            put(Thing::Snowman, q, a + 3.14159265, 0.85 + 0.3 * grow::chance(i, 4, 91));
            block(q, 0.4, 0.4, m_.bare(q.x, q.y) + 1.3);
        }
        found("The Quiet Ones", s, 13, Place::Clearing, 0.8, 0.8, 7);
    }

    void lostMitten() {
        const Spot s = beside("Lost Mitten", 0.55, 4.6);
        if (!s.good) return;
        put(Thing::Mitten, s, 0.5);
        open(s, 2.5);
        found("The Lost Mitten", s, 6, Place::Oddity, 0.3, 0.8, 0.5);
    }

    // A door in its frame, on its own in the woods, standing open.
    void backDoor() {
        const Spot s = beside("Back Door", 0.62, 9);
        if (!s.good) return;
        put(Thing::Door, s);
        for (double side : {-1.0, 1.0}) block(shift(s, 0, side * 0.95), 0.12, 0.12, m_.bare(s.x, s.y) + 2.3);
        for (int i = -2; i <= 3; ++i) open(shift(s, i * 5, 0), 3.6);
        found("The Back Door", s, 9, Place::Oddity, 0.8, 1.1, 1.5);
    }

    // A knoll with a bench, and the trees below it cleared for the view.
    void lookout() {
        const Spot s = downhill(beside("The Trapline", 0.2, -17));
        if (!s.good) return;
        cut(s, 20, [](double u, double v, double z) { return z + 2.2 * grow::ease((17 - std::hypot(u, v * 1.1)) / 13); });
        for (int i = 0; i <= 9; ++i) open(shift(s, i * 14, 0), 9 + 2.2 * i);
        const Spot bench = shift(s, 1.5, 0), cairn = shift(s, 0.5, -3.2);
        put(Thing::Bench, bench);
        block(bench, 0.3, 0.95, m_.bare(bench.x, bench.y) + 0.5);
        put(Thing::Cairn, cairn);
        block(cairn, 0.4, 0.4, m_.bare(cairn.x, cairn.y) + 1.3);
        found("The Lookout", s, 11, Place::View, 0.7, 0.6, 5);
    }

    // Dug into the hill, so snow has drifted level with the back of its roof. Yes, you can.
    void hut() {
        const Spot s = downhill(beside("The Trapline", 0.365, 19));
        if (!s.good) return;
        const Spot front = shift(s, 2.4, 0);
        const double ground = m_.bare(front.x, front.y) - 0.35, back = ground + 2.42;
        cut(s, 22, [&](double u, double v, double z) {
            const double wide = grow::ease((5.5 - std::fabs(v)) / 3);
            if (u < -2.3) return z + (back + (-2.3 - u) * 0.06 - z) * wide * grow::ease((u + 17) / 13);     // the drift
            return z + (ground - 0.2 * std::max(0.0, u - 3.2) - z) * grow::ease((4.5 - std::fabs(v)) / 2) * grow::ease((14 - u) / 8);  // level floor and doorstep, then down with the hill
        });
        m_.things.push_back({Thing::Hut, s.x, s.y, ground, std::atan2(s.fy, s.fx), 1, 0});
        block(s, 2.75, 2.9, ground + 2.3, -0.045, surfaces::powder);
        block(shift(s, -0.6, 2.0), 0.3, 0.3, ground + 3.3);  // the chimney
        for (int i = -4; i <= 6; ++i) open(shift(s, i * 5, 0), 7.5);
        found("Trapper's Hut", s, 17, Place::Hut, 1, 1.5, 5);
    }

    // A gully with walls to turn on. The line runs down the middle of it.
    void trough() {
        const std::vector<Trail::Point> p = path("The Trapline", 0.45, 0.53, 0);
        if (p.size() < 60) return;
        const int n = int(p.size());
        channel(p, 17, [&](double off, double i, double floor, double z) {
            const double wall = std::max(0.0, off - 2.5), deep = 2.6, rise = 2.6 + 0.9;
            // A quarter of a circle, less its last steep part, then a rounded top and back to the hill.
            const double up = wall < 8 ? rise * (wall / 8) * (wall / 8) : rise - 0.35 * grow::ease((wall - 8) / 4);
            const double in = grow::ease(i / 24.0) * grow::ease((n - 1 - i) / 24.0) * grow::ease((17 - off) / 6);
            return z + (floor - deep + up - z) * in;
        }, [&](double off, double i) { return -grow::ease((13 - off) / 3) * grow::ease(i / 24.0) * grow::ease((n - 1 - i) / 24.0); });
        for (int i = 0; i < n; i += 6) m_.openings_.push_back({p[size_t(i)].x, p[size_t(i)].y, 12});
        found("The Trough", {p[size_t(n / 3)].x, p[size_t(n / 3)].y, 1, 0, true}, 13, Place::Gully, 0.9, 0.5, 14);
    }

    // What is left of a lift that nobody remembers.
    void oldLift() {
        const Spot s = downhill(beside("The Trapline", 0.72, -16));
        if (!s.good) return;
        const Spot a = shift(s, -14, 1), b = shift(s, 16, -1);
        put(Thing::Tower, a, 0.1, 0.8, 0.6, 0.13);
        put(Thing::Tower, b, -0.2, 0.8, 1.4, -0.09);
        for (const Spot& t : {a, b}) block(t, 0.35, 0.35, m_.bare(t.x, t.y) + 6);
        const Spot chair = shift(s, 4, 0.6);
        m_.things.push_back({Thing::OldChair, chair.x, chair.y, m_.bare(chair.x, chair.y) + 2.55, std::atan2(s.fy, s.fx) + 0.7, 1, 0.12});  // half sunk in the snow
        block(chair, 0.4, 0.9, m_.bare(chair.x, chair.y) + 0.8);
        for (int i = -4; i <= 4; ++i) open(shift(s, i * 7, 0), 7);
        found("The Old Lift", s, 18, Place::Oddity, 0.8, 4, 8);
    }

    void splitRock() {
        const Spot s = beside("Far Side", 0.16, 14);
        if (!s.good) return;
        boulder(shift(s, 0, -4.1), 0.2, 3.6);
        boulder(shift(s, 0.5, 4.1), 3.3, 3.8);
        for (int i = -3; i <= 4; ++i) open(shift(s, i * 4, 0), i ? 3.5 : 8);
        found("Split Rock", s, 12, Place::Rocks, 0.6, 2, 5);
    }

    // An old trunk across a dip, worn flat and icy on top. It starts level with the snow.
    void log() {
        const Spot s = downhill(beside("Far Side", 0.5, 21));
        if (!s.good) return;
        const Spot a = shift(s, -7, 0), b = shift(s, 7, 0);
        const double z0 = m_.bare(a.x, a.y) + 0.02, slope = std::max(-0.5, (m_.bare(b.x, b.y) + 0.9 - z0) / 14);
        m_.things.push_back({Thing::Log, s.x, s.y, z0 + 7 * slope, std::atan2(s.fy, s.fx), 1, std::atan(slope)});
        block(s, 7, 0.42, z0 + 7 * slope, slope, mix(surfaces::groomed, surfaces::metal, 0.9));
        for (int i = -5; i <= 5; ++i) open(shift(s, i * 4, 0), 4);
        found("The Long Log", s, 12, Place::Oddity, 0.7, 0.5, 7);
    }

    // Flat ice, swept for a game that somebody left.
    void pond() {
        const Spot s = downhill(beside("Far Side", 0.72, 24));
        if (!s.good) return;
        const double level = m_.bare(s.x, s.y) - 0.5;
        const auto out = [](double u, double v) { return std::hypot(u / 13, v / 10); };
        cut(s, 26, [&](double u, double v, double z) { return z + (level - z) * grow::ease((1.9 - out(u, v)) / 0.85); },
            [&](double u, double v) { return grow::ease((1.0 - out(u, v)) / 0.12); });
        for (double end : {-1.0, 1.0}) {
            const Spot g = shift(s, end * 9, 0);
            put(Thing::Goal, g, end > 0 ? 3.14159265 : 0);
            for (double side : {-0.9, 0.9}) block(shift(g, 0, side), 0.08, 0.08, level + 0.9);
        }
        open(s, 19);
        found("Still Pond", s, 16, Place::Ice, 0.8, 0.3, 13);
    }

    // ---------- in the bowl ----------
    // It came down in soft snow, and whoever was in it walked away.
    void plane() {
        const Spot s = beside("Big Empty", 0.62, 26);
        if (!s.good) return;
        put(Thing::Plane, s, 0.5, 1.15, -0.55, -0.16);
        Spot body = s;
        const double a = std::atan2(s.fy, s.fx) + 0.5;
        body.fx = std::cos(a);
        body.fy = std::sin(a);
        const double z = m_.bare(s.x, s.y);
        block(shift(body, -1, 0), 4, 0.75, z + 1.3);
        block(shift(body, 0.4, 0), 0.8, 5.6, z + 1.6);
        open(s, 10);
        found("Mail Plane", s, 14, Place::Oddity, 0.9, 1, 6);
    }

    // Something lay down in the canyon a very long time ago. The line goes through it.
    void bones() {
        const Spot s = beside("The Narrows", 0.42, 0);
        if (!s.good) return;
        for (int i = 0; i < 8; ++i) {
            const double scale = 2.2 - 0.07 * (i - 3) * (i - 3);
            const Spot r = shift(s, -15 + i * 4.2, 0);
            put(Thing::Rib, r, 0.05 * (grow::chance(i, 5, 92) - 0.5), scale, 0.3);
            for (double side : {-1.0, 1.0}) block(shift(r, 0, side * 2.7 * scale), 0.35, 0.35, m_.bare(r.x, r.y) + 3);
        }
        const Spot head = shift(s, 23, -7.5);
        put(Thing::Skull, head, 0.35, 1.7, 0.2);
        block(shift(head, 1.5, 0.4), 3, 1.3, m_.bare(head.x, head.y) + 1.6);
        open(s, 14);
        open(shift(s, 22, -5), 8);
        found("The Long Sleeper", s, 13, Place::Oddity, 1, 4, 12);
    }

    void igloo() {
        const Spot s = downhill(beside("Skyline", 0.72, 18));
        if (!s.good) return;
        put(Thing::Igloo, s, 0, 1.15, 0.15);
        block(s, 1.7, 1.7, m_.bare(s.x, s.y) + 1.9);
        open(s, 8);
        found("The Igloo", s, 11, Place::Hut, 0.7, 1, 3);
    }

    // Strung across the top of the headwall. You ride out under them.
    void flags() {
        const Spot s = beside("Overhang", 0.09, 0);
        if (!s.good) return;
        put(Thing::Flags, s, 0, 1.25);
        for (double side : {-7.5, 7.5}) block(shift(s, 0, side), 0.12, 0.12, m_.bare(s.x, s.y) + 5);
        found("The Flags", s, 9, Place::View, 0.6, 3, 7);
    }

    // Four ledges, one below the other, each with a short drop to the next.
    void steps() {
        const Spot s = downhill(beside("Skyline", 0.40, -24));
        if (!s.good) return;
        const double z0 = m_.bare(s.x, s.y), fall = (m_.bare(s.x - 14 * s.fx, s.y - 14 * s.fy) - m_.bare(s.x + 14 * s.fx, s.y + 14 * s.fy)) / 28;
        cut(s, 34, [&](double u, double v, double z) {
            const double t = (u + 22) / 11, part = t - std::floor(t), down = std::floor(t) + grow::ease((part - 0.80) / 0.17);  // ledge, edge, ledge
            const double tread = z0 - fall * (down * 11 - 22) - 0.05 * 11 * std::min(part, 0.8);
            return z + (tread - z) * grow::ease((14 - std::fabs(v)) / 5) * grow::ease((u + 26) / 5) * grow::ease((25 - u) / 5);
        });
        for (int i = -2; i <= 3; ++i) open(shift(s, i * 11, 0), 12);
        found("Giant's Stairs", shift(s, -4, 0), 14, Place::Gully, 0.7, 0.4, 14);
    }

    // The lake that lies in the floor of every such bowl, behind the dam of rubble the ice left.
    void tarn() {
        const Spot s = downhill({1310, -1985, 1, 0, true});
        const double level = m_.bare(s.x, s.y) - 1.2;
        const auto out = [](double u, double v) { return std::hypot(u / 34, v / 44) + 0.05 * std::sin(3 * std::atan2(v, u) + 1) + 0.03 * std::sin(5 * std::atan2(v, u)); };
        cut(s, 92, [&](double u, double v, double z) { return z + (level - z) * grow::ease((2.0 - out(u, v)) / 0.92); },
            [&](double u, double v) { return grow::ease((1.0 - out(u, v)) / 0.05) * (0.55 + 0.45 * grow::ease(0.5 + 1.2 * grow::noise(u / 9, v / 14, 94))); });  // blown clear in places
        for (int i = 0; i < 5; ++i) {
            const double u = 40 + 7 * grow::chance(i, 7, 95);
            Spot r = shift(s, u, -34 + 15 * i);
            const auto free = [&](const Spot& at) { for (const Trail& t : m_.trails) for (const Trail::Point& p : t.points) if (std::hypot(p.x - at.x, p.y - at.y) < 5.5) return false; return true; };
            for (int k = 1; k < 9 && !free(r); ++k) r = shift(s, u, -34 + 15 * i + (k % 2 ? 1 : -1) * k);  // whoever comes over the dam finds a gap
            boulder(r, i * 1.3, 0.9 + 0.9 * grow::chance(i, 8, 95));
        }
        found("The Tarn", s, 40, Place::Ice, 0.8, 0.3, 40);
    }

    // On the pass, where somebody used to keep watch both ways. The lamp is lit.
    void watch() {
        const Spot s = beside("The Smuggler", 0.60, -20);
        if (!s.good) return;
        put(Thing::Lookout, s, 0.3, 1, 0.3);
        const double a = std::atan2(s.fy, s.fx) + 0.3;
        for (double u : {-2.1, 2.1}) for (double v : {-2.1, 2.1}) block({s.x + u * std::cos(a) - v * std::sin(a), s.y + u * std::sin(a) + v * std::cos(a), s.fx, s.fy, true}, 0.3, 0.3, m_.bare(s.x, s.y) + 6);
        open(s, 9);
        found("The Night Watch", s, 16, Place::View, 0.9, 9, 6);
    }

    // ---------- among the giants ----------
    void bell() {
        const Spot s = beside("Cathedral", 0.48, 16);
        if (!s.good) return;
        put(Thing::Bell, s, 0, 1.2);
        for (double side : {-1.5, 1.5}) block(shift(s, 0, side), 0.2, 0.2, m_.bare(s.x, s.y) + 3.5);
        for (int i = -2; i <= 2; ++i) open(shift(s, i * 5, 0), i ? 5 : 9);
        found("The Bell", s, 11, Place::Clearing, 0.8, 2, 3);
    }

    // The greatest of them was cut long ago. Snow has drifted up its back, so you can ride over it.
    void stump() {
        const Spot s = downhill(beside("The Long Quiet", 0.52, 20));
        if (!s.good) return;
        const double top = m_.bare(s.x, s.y) + 1.15;
        put(Thing::Stump, s, 0, 1, 0.25);
        cut(s, 20, [&](double u, double v, double z) { return u > -1.9 ? z : z + (top - 0.02 - (u + 1.9) * 0.05 - z) * grow::ease((4 - std::fabs(v)) / 2.4) * grow::ease((u + 14) / 11); });
        block(s, 2.0, 2.0, top, 0, surfaces::groomed);
        for (int i = -4; i <= 5; ++i) open(shift(s, i * 5, 0), 7);
        found("The Round Table", s, 13, Place::Trees, 0.8, 1, 4);
    }

    // The fallen giant beside the fast line. Ride in at one end and out at the other.
    void hollow() {
        const Spot s = downhill(beside("Slipstream", 0.55, 15));
        if (!s.good) return;
        const Spot a = shift(s, -8, 0), b = shift(s, 8, 0);
        const double za = m_.bare(a.x, a.y), zb = m_.bare(b.x, b.y), slope = (zb - za) / 16;
        cut(s, 16, [&](double u, double v, double z) { return z + ((za + zb) / 2 + slope * u - z) * grow::ease((4 - std::fabs(v)) / 1.5) * grow::ease((13 - std::fabs(u)) / 4); });
        m_.things.push_back({Thing::Hollow, s.x, s.y, (za + zb) / 2 - 0.35, std::atan2(s.fy, s.fx), 1.15, std::atan(slope)});
        for (double side : {-2.85, 2.85}) block(shift(s, 0, side), 8.4, 0.32, (za + zb) / 2 + 3, slope);
        for (int i = -5; i <= 6; ++i) open(shift(s, i * 5, 0), 5.5);
        found("The Hollow Giant", s, 13, Place::Trees, 0.9, 1.5, 7);
    }

    // Tall stones in a ring, one of them fallen.
    void council() {
        const Spot s = beside("Owl Light", 0.45, 22);
        if (!s.good) return;
        for (int i = 0; i < 9; ++i) {
            const double a = i * 6.2831853 / 9 + 0.35;
            const Spot q = shift(s, 8 * std::cos(a), 8 * std::sin(a));
            if (i == 6) { put(Thing::RockLow, q, a, 1.5, 0.2); block(q, 1.2, 1.1, m_.bare(q.x, q.y) + 0.7); }
            else boulder(q, a, 1.5 + 0.5 * grow::chance(i, 6, 93));
        }
        open(s, 13);
        found("The Council", s, 14, Place::Rocks, 0.8, 1.2, 9);
    }

    void boat() {
        const Spot s = downhill(beside("Low Tide", 0.55, 24));
        if (!s.good) return;
        const double level = m_.bare(s.x, s.y) - 0.6;
        const auto out = [](double u, double v) { return std::hypot(u / 11, v / 14) + 0.06 * std::sin(3 * std::atan2(v, u)); };
        cut(s, 28, [&](double u, double v, double z) { return z + (level - z) * grow::ease((1.9 - out(u, v)) / 0.85); },
            [&](double u, double v) { return grow::ease((1.0 - out(u, v)) / 0.12); });
        const Spot b = shift(s, 1.5, -4);
        put(Thing::Boat, b, 0.9, 1.2);
        block(b, 1.6, 1.3, level + 0.7);
        open(s, 19);
        found("Low Water", s, 16, Place::Ice, 0.7, 0.3, 12);
    }

    void piano() {
        const Spot s = beside("Root and Branch", 0.5, 11);
        if (!s.good) return;
        put(Thing::Piano, s, -0.6, 1.1);
        block(s, 0.5, 0.9, m_.bare(s.x, s.y) + 1.3);
        open(s, 7);
        found("The Recital", s, 9, Place::Oddity, 0.7, 0.8, 1.6);
    }
};

inline void Mountain::layPlaces() {
    places.clear();
    things.clear();
    solids.clear();
    sheds.clear();
    openings_.clear();
    planted_.clear();
    cut_ = Wear{};
    PlaceMaker(*this).make();
    for (size_t i = 0; i < trails.size(); ++i) {
        const Trail& t = trails[i];
        if (t.groomed || t.points.size() < 20) continue;
        const Trail::Point p = t.points[8];
        places.push_back({t.name, p.x, p.y, 4, bare(p.x, p.y) + 1, 5, 0.6, Place::Line, int(i), false});
    }
}

}  // namespace board
