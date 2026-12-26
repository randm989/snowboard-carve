// Film: plays a RideLog for a camera, at any speed, from a short text that says what to show. The words are explained in
// Film/README.md. Everything here depends only on the time in the clip, so any picture can be worked out by itself, and
// the check in Film/film.cpp sees what Unreal will. Standard C++17, no engine dependency.
#pragma once
#include "Courses.h"
#include "RideLog.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <sstream>

namespace board {

class FilmScript {
public:
    // ---------- what the text says ----------
    std::string rideFile, title = "clip";
    int width = 1080, height = 1920, fps = 60;
    double begins = 0, ends = 1e9;  // s of the ride
    double hours = -1;           // of the day, below 0 as it was
    int light = 2;               // of lightLevels
    double sharp = 200;          // percent, drawn this much larger and shrunk
    bool twos = false;           // poses held for two frames, as in the game's drawn setting
    bool others = true;          // the other people on the hill
    bool gusts = true;           // wind drawn across the snow, with its black curls
    int every = 1;               // keeps one picture in this many, for a quick look
    int hud = -1;                // what is written over a ride: -1 nothing at all, else a ui::Settings::View
    int scarf = -1;              // the rider's colour, from Scarves.h; below 0 the one of the day

    // Others who ride with them, as in riding with friends, each from a ride of their own.
    struct Friend { std::string rideFile, name = "Friend"; int scarf = 1; double late = 0; };  // late: s that they set off after
    std::vector<Friend> friends;
    // Instead of a ride: the game itself, played by a scripted player (StandIn.h), with menus, scenes and all. Times are s since it began.
    struct Play {
        bool on = false;
        std::string mission, course;  // keys, of one or the other; neither is the title
        int level = 2, view = 0;      // a Helper::Level and a ui::Settings::View
        double seed = 1, speed = 0, weave = 0, wave = 60;
        bool goofy = false;
    } play;
    struct Press { double at = 0, held = 0.08; std::string key; };
    std::vector<Press> presses;
    std::vector<double> falls;   // s at which that player catches an edge

    struct View {
        Vec3 eye, target, overhead{0, 0, 1};
        double fov = 45;         // from top to bottom, degrees
        double roll = 0;
        bool game = false;       // the game's own camera, which the host has
    };
    struct Frame { double ride; bool held; };  // s of the ride

    // Empty when all is well, or what is wrong and in which line.
    std::string read(const std::string& text) {
        *this = FilmScript();
        std::istringstream lines(text);
        std::string line;
        for (int number = 1; std::getline(lines, line); ++number) {
            line = line.substr(0, line.find('#'));
            for (char& c : line) if (c == '\r' || c == '\t') c = ' ';
            std::istringstream words(line);
            std::string word, part;
            if (!(words >> word)) continue;
            std::map<std::string, std::string> with;
            while (words >> part) {
                const size_t is = part.find('=');
                if (is == std::string::npos || is == 0 || is + 1 == part.size()) return at(number, "'" + part + "' should be name=value");
                with[part.substr(0, is)] = part.substr(is + 1);
            }
            const std::string wrong = take(word, with, number);
            if (!wrong.empty()) return at(number, wrong);
        }
        if (play.on && (!rideFile.empty() || !friends.empty())) return "play is instead of a ride, and has no friends";
        if (!play.on && (!presses.empty() || !falls.empty())) return "press and fall are for play";
        if (play.on && ends > 3600) return "play needs to= in the film line";
        if (rideFile.empty() && !play.on) return "no ride. Start with: film ride=FILE";
        if (shots_.empty()) shots_.push_back(Cut{});
        return "";
    }

    // Lays the clip out over a ride. Again empty when all is well.
    std::string plan(const RideLog& log, const Course& course) {
        log_ = &log;
        course_ = &course;
        if (log.empty()) return "the ride is empty";
        ends = std::min(ends, log.seconds());
        if (begins < 0 || begins >= ends) return "from=" + number(begins) + " is not before the end, " + number(ends) + " s";
        std::stable_sort(speeds_.begin(), speeds_.end(), [](const Pace& a, const Pace& b) { return a.at < b.at; });
        std::stable_sort(holds_.begin(), holds_.end(), [](const Hold& a, const Hold& b) { return a.at < b.at; });
        frames.clear();
        size_t hold = 0;
        while (hold < holds_.size() && holds_[hold].at < begins) ++hold;
        for (double t = begins; t <= ends + 1e-9 && frames.size() < 100000;) {
            frames.push_back({t, false});
            double next = t;
            for (int i = 0; i < 8; ++i) next += speedAt(next) / fps / 8;
            if (hold < holds_.size() && next > holds_[hold].at) {
                for (int n = int(std::lround(holds_[hold].seconds * fps)); n > 0; --n) frames.push_back({holds_[hold].at, true});
                next = std::max(next, holds_[hold].at + 1e-9);
                ++hold;
            }
            t = next;
        }
        for (Cut& c : shots_) {
            for (Key& k : c.keys) if (k.clip < 0) k.when = clipAt(k.at); else k.when = k.clip;
            for (size_t i = 1; i < c.keys.size(); ++i) if (c.keys[i].when <= c.keys[i - 1].when) return "line " + std::to_string(c.keys[i].line) + ": this key is not later than the one before it";
        }
        for (size_t i = 1; i < shots_.size(); ++i) {
            if (shots_[i].keys[0].when <= shots_[i - 1].keys[0].when) return "line " + std::to_string(shots_[i].keys[0].line) + ": this shot does not start later than the one before it";
            if (shots_[i - 1].keys.back().when > shots_[i].keys[0].when) return "line " + std::to_string(shots_[i - 1].keys.back().line) + ": this key comes after the next shot has started";
        }
        return "";
    }

    // The same for play, whose camera is the game's own and whose time always goes at its own pace.
    std::string planPlay() {
        if (!speeds_.empty() || !holds_.empty() || shots_.size() > 1 || shots_[0].keys.size() > 1) return "play has no speed, hold, shot or key";
        if (begins < 0 || begins >= ends) return "from=" + number(begins) + " is not before to=" + number(ends);
        shots_[0].kind = Cut::Game;
        frames.clear();
        for (int i = int(std::lround(begins * fps)); i <= int(std::lround(ends * fps)); ++i) frames.push_back({double(i) / fps, false});
        return "";
    }

    std::vector<Frame> frames;
    double seconds() const { return double(frames.size()) / fps; }
    // The first time in the clip that shows this time of the ride.
    double clipAt(double rideTime) const {
        size_t i = 0;
        while (i + 1 < frames.size() && frames[i].ride < rideTime - 1e-6) ++i;
        return double(i) / fps;
    }
    double speedAt(double rideTime) const {
        if (speeds_.empty()) return 1;
        if (rideTime <= speeds_.front().at) return speeds_.front().x;
        for (size_t i = 1; i < speeds_.size(); ++i)
            if (rideTime < speeds_[i].at) {
                const Pace &a = speeds_[i - 1], &b = speeds_[i];
                return std::exp(std::log(a.x) + std::log(b.x / a.x) * smooth((rideTime - a.at) / (b.at - a.at)));
            }
        return speeds_.back().x;
    }
    int shotAt(size_t frame) const { return shotOf(double(frame) / fps); }

    // ---------- the camera ----------
    View view(size_t frame) const {
        const double clip = double(frame) / fps;
        const Cut& cut = shots_[size_t(shotOf(clip))];
        if (cut.kind == Cut::Game) { View v; v.game = true; return v; }
        const double t = frames[std::min(frame, frames.size() - 1)].ride;
        const Setting k = settingAt(cut, clip);
        Vec3 eye = eyeOf(cut, k, t);
        // Over snow that is in the way, in good time and without a jolt: what is needed soon counts already.
        if (course_->paths.empty()) {
            double lift = 0;
            for (int i = -10; i <= 10; ++i) {
                const double on = clip + i * 0.06;
                if (on < cut.keys[0].when - 1e-9) continue;
                const size_t f = std::min(frames.size() - 1, size_t(std::max(0.0, on * fps + 0.5)));
                if (shotOf(double(f) / fps) != shotOf(clip)) continue;
                const Setting then = settingAt(cut, on);
                const Vec3 p = eyeOf(cut, then, frames[f].ride);
                lift = std::max(lift, (course_->height(p.x, p.y) + then.low - p.z) * smooth(1 - std::fabs(i) / 11.0));
            }
            eye.z += lift;
        }
        const Vec3 over = overhead(k, t), to = aimAt(k, t) - eye;
        const Vec3 ahead = unit(to), right = unit(cross(over, ahead)), up = cross(ahead, right);
        const double lens = std::tan(k.fov / 2 / degree), wide = lens * width / height;
        View v;
        v.eye = eye;
        v.target = eye + unit(ahead - right * (k.x * wide) - up * (k.y * lens)) * std::max(1.0, length(to));
        v.overhead = over;
        v.fov = k.fov;
        v.roll = k.roll;
        return v;
    }
    // Where a spot is in the picture: -1 to 1 from left to right and from bottom to top. False if it is behind the camera.
    bool seen(const View& v, const Vec3& spot, double& x, double& y) const {
        const Vec3 ahead = unit(v.target - v.eye), right = unit(cross(v.overhead, ahead)), up = cross(ahead, right), to = spot - v.eye;
        const double off = dot(to, ahead), lens = std::tan(v.fov / 2 / degree);
        if (off < 0.05) return false;
        x = dot(to, right) / off / lens * height / width;
        y = dot(to, up) / off / lens;
        return true;
    }
    // The rider, moved onto the snow as it lies now.
    RideLog::Now rideAt(double t) const {
        RideLog::Now n = log_->at(t);
        if (course_->paths.empty()) {
            const double off = course_->height(n.s.pos.x, n.s.pos.y) - n.ground;
            if (!n.s.airborne && std::fabs(off) < 0.3) n.s.pos.z += off;
        }
        return n;
    }

private:
    static constexpr double degree = 57.29577951308232;
    // What a key can set. A name left out keeps what the key before it had.
    struct Setting {
        double around = 0, up = 15, away = 4;    // follow: degrees round the rider from behind, degrees above, m
        double ahead = 10, side = 4, high = 0.7; // stand: m from where the rider is at `spot`, along their way, to the right, above the snow
        double fov = 45, x = 0, y = -0.1;        // the lens, and where in the picture what it aims at is
        double aim = 0.8;                        // m above the board
        double roll = 0, bank = 0;               // degrees; and how far it tips with the rider, 0 to 1
        double soft = 0.35;                      // s over which it evens out the ride
        double low = 0.25;                       // m, never nearer the snow
    };
    struct Key { double at = 0, clip = -1, when = 0; int line = 0; Setting set; };
    struct Cut {
        enum Kind { Follow, Stand, Game } kind = Follow;
        double spot = -1;  // s of the ride
        std::vector<Key> keys = std::vector<Key>(1);
    };
    struct Pace { double at, x; };
    struct Hold { double at, seconds; };
    std::vector<Cut> shots_;
    std::vector<Pace> speeds_;
    std::vector<Hold> holds_;
    const RideLog* log_ = nullptr;
    const Course* course_ = nullptr;

    static std::string at(int line, const std::string& what) { return "line " + std::to_string(line) + ": " + what; }
    static std::string number(double v) { std::ostringstream o; o << v; return o.str(); }
    static double smooth(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
    static Vec3 unit(const Vec3& v) { return v * (1 / std::max(1e-9, length(v))); }

    template <class F> static void eachSetting(Setting& s, F use) {
        use("around", s.around); use("up", s.up); use("away", s.away); use("ahead", s.ahead); use("side", s.side); use("high", s.high);
        use("fov", s.fov); use("x", s.x); use("y", s.y); use("aim", s.aim); use("roll", s.roll); use("bank", s.bank); use("soft", s.soft); use("low", s.low);
    }

    std::string take(const std::string& word, std::map<std::string, std::string>& with, int line) {
        std::string wrong;
        const auto text = [&](const char* name, std::string& to) { const auto f = with.find(name); if (f != with.end()) { to = f->second; with.erase(f); } };
        const auto value = [&](const char* name, double& to) {
            const auto f = with.find(name);
            if (f == with.end()) return false;
            char* end = nullptr;
            const std::string& v = f->second;
            const std::string named = name;
            const double known = named == "aim" ? v == "board" ? 0.05 : v == "hips" ? 0.8 : v == "head" ? 1.5 : -99 : -99;
            const double got = known > -99 ? known : std::strtod(v.c_str(), &end);
            if (known <= -99 && (*end || !std::isfinite(got))) wrong = "'" + v + "' is no number for " + name;
            to = got;
            with.erase(f);
            return true;
        };
        const auto whole = [&](const char* name, auto& to) { double v = double(to); if (value(name, v)) to = static_cast<std::decay_t<decltype(to)>>(v); };
        const auto pick = [&](const char* name, int otherwise, std::initializer_list<const char*> names) {
            std::string said;
            text(name, said);
            if (said.empty()) return otherwise;
            int i = 0;
            for (const char* n : names) { if (said == n) return i; ++i; }
            wrong = std::string(name) + " has no " + said;
            return otherwise;
        };
        const auto viewOf = [&](const char* name, int otherwise) { return pick(name, otherwise, {"calm", "learning", "nothing"}); };
        if (word == "friend") {
            Friend f;
            text("ride", f.rideFile); text("name", f.name); std::replace(f.name.begin(), f.name.end(), '_', ' ');  // words here end at a space
            whole("scarf", f.scarf); value("late", f.late);
            if (f.rideFile.empty()) return "friend needs ride=";
            friends.push_back(f);
        } else if (word == "play") {
            play.on = true;
            text("mission", play.mission); text("course", play.course);
            play.level = pick("level", play.level, {"beginner", "medium", "expert"});
            play.view = viewOf("hud", play.view);
            value("seed", play.seed); value("speed", play.speed); value("weave", play.weave); value("wave", play.wave); whole("goofy", play.goofy);
            if (!play.mission.empty() && !play.course.empty()) return "play is a mission or a course";
        } else if (word == "press") {
            Press p;
            text("key", p.key);
            if (!value("at", p.at) || p.key.empty()) return "press needs at= and key=";
            value("for", p.held);
            presses.push_back(p);
        } else if (word == "fall") {
            double when = 0;
            if (!value("at", when)) return "fall needs at=";
            falls.push_back(when);
        } else if (word == "film") {
            std::string size;
            text("ride", rideFile); text("clip", title); text("size", size);
            if (!size.empty()) {
                char* end = nullptr;
                width = int(std::strtol(size.c_str(), &end, 10));
                height = *end == 'x' ? int(std::strtol(end + 1, &end, 10)) : 0;
                if (*end || width < 64 || height < 64 || width > 7680 || height > 7680 || width % 2 || height % 2) return "size should be like 1080x1920, both even";
            }
            value("from", begins); value("to", ends); value("hours", hours); value("sharp", sharp);
            whole("scarf", scarf);
            hud = viewOf("hud", hud);
            whole("fps", fps); whole("light", light); whole("twos", twos); whole("others", others); whole("gusts", gusts); whole("every", every);
            if (wrong.empty() && (fps < 1 || fps > 240 || every < 1 || sharp < 25 || sharp > 400 || light < 0 || light > 2)) wrong = "fps is 1 to 240, every at least 1, sharp 25 to 400, light 0 to 2";
            for (const char c : title) if (!std::isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_') wrong = "clip may only have letters, digits, - and _";
        } else if (word == "speed") {
            Pace p{-1, 1};
            if (!value("at", p.at) || !value("x", p.x)) return "speed needs at= and x=";
            if (wrong.empty() && (p.x < 0.01 || p.x > 20)) wrong = "x is 0.01 to 20. To stand still, use hold";
            for (const Pace& o : speeds_) if (o.at == p.at) wrong = "two speeds at the same time";
            speeds_.push_back(p);
        } else if (word == "hold") {
            Hold h{-1, 0};
            if (!value("at", h.at) || !value("for", h.seconds)) return "hold needs at= and for=";
            if (h.seconds <= 0 || h.seconds > 60) wrong = "for is up to 60 s";
            holds_.push_back(h);
        } else if (word == "shot" || word == "key") {
            Key k;
            if (word == "shot") {
                Cut c;
                std::string kind = "follow";
                text("kind", kind);
                if (kind == "stand") c.kind = Cut::Stand; else if (kind == "game") c.kind = Cut::Game; else if (kind != "follow") return "kind is follow, stand or game";
                if (c.kind == Cut::Stand) { k.set.fov = 30; k.set.y = 0; k.set.soft = 0.15; }
                value("spot", c.spot);
                c.keys.clear();
                shots_.push_back(c);
            } else {
                if (shots_.empty()) return "a key needs a shot before it";
                k.set = shots_.back().keys.back().set;
            }
            const bool a = value("at", k.at), b = value("clip", k.clip);
            if (a == b) return word + " needs either at= (time of the ride) or clip= (time in the clip)";
            if (b && k.clip < 0) wrong = "clip can't be below 0";
            eachSetting(k.set, [&](const char* name, double& v) { value(name, v); });
            if (wrong.empty() && (k.set.fov < 2 || k.set.fov > 140 || k.set.away < 0.3 || std::fabs(k.set.up) > 85 || k.set.soft < 0 || k.set.soft > 3)) wrong = "fov is 2 to 140, away at least 0.3, up -85 to 85, soft 0 to 3";
            k.line = line;
            shots_.back().keys.push_back(k);
        } else return "no such word: " + word + ". There are film, speed, hold, shot, key, friend, play, press and fall";
        if (!wrong.empty()) return wrong;
        if (!with.empty()) return word + " has no " + with.begin()->first;
        return "";
    }

    int shotOf(double clip) const {
        int i = 0;
        while (size_t(i) + 1 < shots_.size() && shots_[size_t(i) + 1].keys[0].when <= clip + 1e-6) ++i;
        return i;
    }
    // Through every key without a stop, and never past one.
    static Setting settingAt(const Cut& cut, double clip) {
        const std::vector<Key>& k = cut.keys;
        if (clip <= k.front().when || k.size() == 1) return k.front().set;
        if (clip >= k.back().when) return k.back().set;
        size_t i = 0;
        while (k[i + 1].when < clip) ++i;
        const double h = k[i + 1].when - k[i].when, u = (clip - k[i].when) / h;
        Setting out = k[i].set, before = k[i ? i - 1 : 0].set, next = k[i + 1].set, after = k[std::min(k.size() - 1, i + 2)].set;
        std::vector<double> p[4];
        eachSetting(before, [&](const char*, double& v) { p[0].push_back(v); });
        eachSetting(out, [&](const char*, double& v) { p[1].push_back(v); });
        eachSetting(next, [&](const char*, double& v) { p[2].push_back(v); });
        eachSetting(after, [&](const char*, double& v) { p[3].push_back(v); });
        const double hBefore = i ? k[i].when - k[i - 1].when : 0, hAfter = i + 2 < k.size() ? k[i + 2].when - k[i + 1].when : 0;
        const auto lean = [](double a, double b, double ha, double hb) {  // Fritsch and Butland: flat at a turn, so it cannot overshoot
            if (ha <= 0 || hb <= 0 || a * b <= 0) return 0.0;
            const double w1 = 2 * hb + ha, w2 = hb + 2 * ha;
            return (w1 + w2) / (w1 / a + w2 / b);
        };
        size_t n = 0;
        eachSetting(out, [&](const char*, double& v) {
            const double a = p[1][n], b = p[2][n], d = (b - a) / h;
            const double m0 = lean(hBefore > 0 ? (a - p[0][n]) / hBefore : 0, d, hBefore, h), m1 = lean(d, hAfter > 0 ? (p[3][n] - b) / hAfter : 0, h, hAfter);
            const double u2 = u * u, u3 = u2 * u;
            v = a * (2 * u3 - 3 * u2 + 1) + m0 * h * (u3 - 2 * u2 + u) + b * (3 * u2 - 2 * u3) + m1 * h * (u3 - u2);
            ++n;
        });
        return out;
    }

    // The ride evened out over `soft` seconds each way. It knows what comes, so it does not lag.
    template <class F> Vec3 even(double t, double soft, F of) const {
        Vec3 sum;
        double all = 0;
        const int n = soft > 0.005 ? 8 : 0;
        for (int i = -n; i <= n; ++i) {
            const double u = n ? double(i) / (n + 1) : 0, w = (1 - u * u) * (1 - u * u);
            sum = sum + of(rideAt(t + u * soft).s) * w;
            all += w;
        }
        return sum * (1 / all);
    }
    // The way the ride goes, along the slope. Somebody who stands or lies keeps the way they came.
    Vec3 way(double t, double soft) const {
        Vec3 sum = even(t, std::max(0.4, 1.5 * soft), [](const State& s) { return s.vel; });
        for (int i = 1; i <= 12; ++i) sum = sum + rideAt(t - i * 0.35).s.vel * (0.02 / i);
        const double flat = std::hypot(sum.x, sum.y);
        if (flat < 1e-3) return unit(log_->at(t).s.heading);
        if (course_->paths.empty()) sum.z = std::max(-0.7 * flat, std::min(0.5 * flat, sum.z));
        return unit(sum);
    }
    Vec3 overhead(const Setting& k, double t) const {
        const Vec3 level = course_->fold.empty() ? Vec3{0, 0, 1} : course_->fold.up(rideAt(t).s.pos.x, rideAt(t).s.pos.y);
        if (k.bank <= 0) return level;
        const Vec3 theirs = unit(even(t, std::max(0.15, k.soft), [](const State& s) { return s.up; }));
        return unit(level * (1 - k.bank) + theirs * k.bank);
    }
    Vec3 eyeOf(const Cut& cut, const Setting& k, double t) const {
        if (cut.kind == Cut::Stand) {
            const double spot = cut.spot >= 0 ? cut.spot : frames[size_t(std::min(double(frames.size() - 1), cut.keys[0].when * fps + 0.5))].ride;
            const Vec3 there = rideAt(spot).s.pos;
            Vec3 on = way(spot, 0.3);
            on.z = 0;
            on = unit(on);
            Vec3 at = there + on * k.ahead + Vec3{-on.y, on.x, 0} * k.side;
            at.z = (course_->paths.empty() ? course_->height(at.x, at.y) : there.z) + k.high;
            return at;
        }
        const Vec3 up = overhead(k, t), on = way(t, k.soft), right = unit(cross(up, on)), middle = even(t, k.soft, [](const State& s) { return s.pos; });
        const double a = k.around / degree, b = k.up / degree;
        return middle + up * k.aim + ((right * std::sin(a) - on * std::cos(a)) * std::cos(b) + up * std::sin(b)) * k.away;
    }
    Vec3 aimAt(const Setting& k, double t) const {
        const double aim = k.aim;
        return even(t, std::min(0.12, k.soft), [aim](const State& s) { return s.pos + (s.fall == Fall::None ? s.up * aim : Vec3{0, 0, std::min(aim, 0.3)}); });
    }
};

}  // namespace board
