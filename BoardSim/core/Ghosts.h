// Your own best ride down each level, and along each line on the mountain, ridden again as a faint
// figure. It is company and not a race: it comes out of the snow a moment ahead of you wherever you
// cross its path, waits for nobody, and thins away when you are close, when it is far off and where
// its ride ends. It reads the ride and never changes it. Standard C++17, no engine dependency.
#pragma once
#include "Replay.h"
#include "RiderFigure.h"
#include <map>
#include <string>

namespace board {

struct GhostTuning {
    double lead = 1.6;      // s ahead of the player that it comes out
    double meet = 6;        // m from its path that calls it
    double letGo = 110;     // m from the player at which it is given up
    double wait = 4;        // s before it can come out again
    double fade = 0.8;      // s to come and go
    double close = 1.2;     // m within which it has gone, so it never hides the player
    double aside = 1;       // m to the side of the player, as seen, that it keeps while it rides the same line
    double least = 8;       // s of riding worth keeping
};

class Ghosts {
public:
    GhostTuning tune;
    bool on = true;
    bool changed = false;  // there is something new to save(). The host clears this.

    struct Best {
        Tape tape;
        bool finished = false;  // got to the end
        bool whole = true;      // without going back to a saved spot
        double reach = 0;       // m, or points of a line, that it covered
        double seconds() const { return tape.ends() - tape.begins(); }
        // Further is better, then without going back, then quicker.
        bool beats(const Best& o) const {
            if (finished != o.finished) return finished;
            if (!finished) return reach > o.reach;
            if (whole != o.whole) return whole;
            return seconds() < o.seconds();
        }
    };

    // The player has been put at a start. The ride before it is over. With `keep` false nothing of the
    // new ride is kept and nobody comes out, as in a lesson.
    void begin(const Course& course, bool keep = true) {
        over();
        course_ = &course;
        keep_ = keep;
        print_ = keep ? fingerprint(course) : 0;
        now_ = Best{};
        now_.tape.clear();
        stop();
    }
    // The course is about to be thrown away, or the game to close.
    void over() {
        if (course_ && keep_) offer();
        now_ = Best{};
        now_.tape.clear();
        course_ = nullptr;
        stop();
    }
    // Somebody else has a go, or the owner is back. A visitor starts with no best rides, and theirs
    // are forgotten when they go. Ends the ride there is, so call it before the next begin().
    void visit(bool now) {
        if (now == visiting_) return;
        over();
        visiting_ = now;
        std::swap(bests_, others_);
        std::swap(prints_, otherPrints_);
        if (!now) { others_.clear(); otherPrints_.clear(); }
    }
    // Back at a saved spot, `seconds` into the ride.
    void returned(double seconds) {
        now_.tape.rewind(seconds);
        now_.whole = false;
        now_.finished = false;
        stop();
    }

    // After each step of the ride.
    void step(const State& s, const Input& in, bool goofy, double dt) {
        const double was = me_.x;
        me_ = s.pos;
        if (!course_ || !keep_) return;
        if (const double line = course_->startLine(); line > 0 && was <= line && s.pos.x > line && s.pos.x - was < 5) { now_.tape.clear(); now_.finished = false; }  // a race begins here, for the clock as well
        if (!now_.finished) {
            now_.tape.note(s, in, goofy);
            if (!course_->mountain && s.fall == Fall::None && s.pos.x > course_->length) { now_.finished = true; offer(); }
        }
        before_ = shown_.s.pos;
        if (playing_) {
            time_ += dt;
            shown_ = playing_->play(time_);
            shown_.settle(*course_, false);
            airTime_ = shown_.s.airborne ? airTime_ + dt : 0;
            shown_.s.airTime = airTime_;
            const double left = playing_->ends() - time_, away = length(shown_.s.pos - me_);
            if (!on || left < tune.fade || away > tune.letGo) leaving_ = true;
            strength_ += (leaving_ ? -1 : 1) * dt / tune.fade;
            if (strength_ > 1) strength_ = 1;
            if (strength_ <= 0) { stop(); rest_ = tune.wait; }
            return;
        }
        if (!on || (rest_ -= dt) > 0 || s.fall != Fall::None || std::hypot(s.vel.x, s.vel.y) < 1.5) return;
        rest_ = 0.2;
        look(s);
    }

    // Adds the ghost to a list of triangles like Life's. Once a frame. `blend` is how far the picture is
    // between the last two steps, `snow` how light bare snow is where it rides, 0 to 0.8.
    void draw(Shape& mesh, const Vec3& eye, double dt, double blend = 1) {
        if (!playing_) return;
        State s = shown_.s;
        if (blend < 1 && length(s.pos - before_) < 1) s.pos = before_ + (s.pos - before_) * blend;
        animator_.goofy = shown_.goofy;
        animator_.scarf = animator_.lively = false;  // those are the player's
        animator_.update(s, {0, 0, 0, shown_.twist}, tuning_, dt);
        const double away = length(s.pos - me_), far = length(s.pos - eye);
        stepAside(s, eye, dt);
        const double there = smooth(strength_) * smooth((away - tune.close) / 1.3) * (1 - smooth((away - 0.7 * tune.letGo) / (0.3 * tune.letGo))) * rider::beforeLens(s, eye);
        if (there <= 0) return;
        const size_t from = mesh.vertices.size();
        rider::drawRider(mesh, animator_, s, outfit(), rider::detailAt(far), s.sink);  // as deep in soft snow as the board was
        // Ink that has nearly dried: pale, and paler still until it is the white of the snow. Only then does it come apart, or
        // somebody a few steps ahead would seem to fall to pieces.
        const float dry = pale + (bare - pale) * float(1 - there);
        for (size_t i = from; i < mesh.vertices.size(); ++i) mesh.vertices[i].tone = dry + (1 - dry / 0.8f) * mesh.vertices[i].tone;
        rider::thin(mesh, from, there / 0.3);
    }

    bool out() const { return playing_ != nullptr; }
    const State& state() const { return shown_.s; }
    double strength() const { return playing_ ? strength_ : 0; }
    const std::map<std::string, Best>& bests() const { return bests_; }
    // Tells `take` the name of each run that somebody got to the end of. For GameUi::finishedBefore.
    template <class Take> void eachFinished(const Take& take) const { for (const auto& b : bests_) if (b.second.finished) take(b.first); }

    // Every best ride of the owner's, for the host to keep: about 20 KB for each minute of riding.
    std::vector<uint8_t> save() const {
        std::vector<uint8_t> out = {'G', 'H', 'O', '2'};
        const auto& prints = visiting_ ? otherPrints_ : prints_;
        for (const auto& b : visiting_ ? others_ : bests_) {
            put32(out, uint32_t(b.first.size()));
            out.insert(out.end(), b.first.begin(), b.first.end());
            put32(out, prints.at(b.first));
            out.push_back(uint8_t((b.second.finished ? 1 : 0) | (b.second.whole ? 2 : 0)));
            put32(out, uint32_t(std::lround(b.second.reach)));
            put32(out, uint32_t(b.second.tape.moments.size()));
            for (const Moment::Bytes& m : b.second.tape.moments) out.insert(out.end(), m.begin(), m.end());
        }
        return out;
    }
    bool load(const uint8_t* data, size_t size) {
        const uint8_t *p = data, *end = data + size;
        if (size < 4 || std::string(p, p + 4) != "GHO2") return false;
        p += 4;
        std::map<std::string, Best> all;
        std::map<std::string, uint32_t> prints;
        while (p < end) {
            uint32_t letters = 0, print = 0, reach = 0, count = 0;
            if (!get32(p, end, letters) || letters > 200 || size_t(end - p) < letters) return false;
            const std::string name(p, p + letters);
            p += letters;
            if (!get32(p, end, print) || p >= end) return false;
            const int flags = *p++;
            if (!get32(p, end, reach) || !get32(p, end, count) || size_t(end - p) / Moment::size < count) return false;
            Best b;
            b.finished = flags & 1;
            b.whole = flags >> 1 & 1;
            b.reach = reach;
            b.tape.moments.resize(count);
            for (Moment::Bytes& m : b.tape.moments) { std::copy(p, p + Moment::size, m.begin()); p += Moment::size; }
            if (b.tape.empty()) continue;
            all[name] = std::move(b);
            prints[name] = print;
        }
        stop();
        (visiting_ ? others_ : bests_) = std::move(all);
        (visiting_ ? otherPrints_ : prints_) = std::move(prints);
        return true;
    }

    // A number for the shape of a course, so a ride is not played on ground that has been remade.
    // Snow that riders have moved does not count.
    static uint32_t fingerprint(const Course& c) {
        uint32_t h = 2166136261u;
        const auto add = [&](double v) { h = (h ^ uint32_t(std::lround(v * 20))) * 16777619u; };
        if (const Mountain* m = c.mountain) {
            add(double(m->trails.size()));
            for (const Trail& t : m->trails) for (size_t i = 0; i < t.points.size(); i += 40) add(m->bare(t.points[i].x, t.points[i].y));
        } else {
            add(c.length);
            for (int i = 0; i <= 80; ++i) { const double x = c.length * i / 80; add(c.trackCentre(x)); add(c.hill(x, c.trackCentre(x) + 3 * std::sin(i * 1.7))); }
            for (const Feature& f : c.features) { add(f.x0); add(f.y0); add(f.height); }
        }
        return h;
    }

private:
    static constexpr float pale = 0.57f;  // how light its darkest ink is
    static constexpr float bare = 0.78f;  // and when it is about to go
    const Course* course_ = nullptr;
    bool keep_ = false, leaving_ = false;
    uint32_t print_ = 0;
    Best now_;
    std::map<std::string, Best> bests_;
    std::map<std::string, uint32_t> prints_;  // what the ground was like when each was ridden
    bool visiting_ = false;
    std::map<std::string, Best> others_;  // the owner's, while somebody visits
    std::map<std::string, uint32_t> otherPrints_;
    const Tape* playing_ = nullptr;
    double time_ = 0, strength_ = 0, rest_ = 0, airTime_ = 0;
    double aside_ = 0, side_ = 0;  // how far it is drawn from its own line, and on which side of the player
    Moment shown_;
    Vec3 me_, before_;
    rider::Animator animator_;
    Tuning tuning_;

    static double smooth(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
    static void put32(std::vector<uint8_t>& out, uint32_t v) { for (int i = 0; i < 4; ++i) out.push_back(uint8_t(v >> (8 * i))); }
    static bool get32(const uint8_t*& p, const uint8_t* end, uint32_t& v) {
        if (end - p < 4) return false;
        v = uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
        p += 4;
        return true;
    }
    static const rider::Outfit& outfit() {
        static const rider::Outfit o = [] { rider::Outfit w; w.jacket = 0.12; w.trousers = 0.3; w.hatTone = 0.1; w.boardTone = 0.06; w.hat = rider::Outfit::Hood; return w; }();
        return o;
    }

    void stop() { playing_ = nullptr; strength_ = airTime_ = rest_ = aside_ = side_ = 0; leaving_ = false; }

    // On the player's own line the player would hide it, so it is drawn a little to one side of there.
    void stepAside(State& s, const Vec3& eye, double dt) {
        const double mx = me_.x - eye.x, my = me_.y - eye.y, near = std::hypot(mx, my);
        if (near < 0.5) return;
        const Vec3 across{-my / near, mx / near, 0};
        const double off = dot(s.pos - eye, across), ahead = ((s.pos.x - eye.x) * mx + (s.pos.y - eye.y) * my) / near;
        const double wide = std::min(3.0, tune.aside * ahead / near);
        if (side_ == 0) side_ = off < 0 ? -1 : 1;
        else if (off * side_ < -0.6) side_ = -side_;
        const auto clear = [&](double by) { return course_->clear(s.pos.x + across.x * by, s.pos.y + across.y * by, 0.5); };
        double want = ahead > near ? side_ * std::max(0.0, wide - off * side_) : 0;
        if (want != 0 && !clear(want)) want = 0;
        aside_ = strength_ < 0.05 ? want : aside_ + (want - aside_) * (1 - std::exp(-dt / 0.4));
        if (std::fabs(aside_) < 0.01) return;
        const Vec3 to = s.pos + across * aside_;
        if (!s.airborne) s.pos.z += course_->hill(to.x, to.y) - course_->hill(s.pos.x, s.pos.y);
        s.pos.x = to.x;
        s.pos.y = to.y;
    }


    // ---------- keeping the best ----------
    void offer() {
        if (now_.tape.empty()) return;
        // Up to the fall, if it ended in one.
        size_t last = now_.tape.moments.size();
        while (last > 0 && now_.tape.at(last - 1).s.fall != Fall::None) --last;
        if (course_->mountain) { lines(last); return; }
        Best b = now_;
        b.tape.moments.resize(last);
        for (size_t i = 0; i < last; ++i) b.reach = std::max(b.reach, b.tape.at(i).s.pos.x);
        if (last > 0) b.reach -= b.tape.at(0).s.pos.x;
        keep(levelOf(course_->id).key, std::move(b));
    }
    void keep(const std::string& name, Best&& b) {
        if (b.tape.empty() || b.seconds() < tune.least) return;
        const auto was = bests_.find(name);
        if (was != bests_.end() && prints_[name] == print_ && !b.beats(was->second)) return;
        if (was != bests_.end() && playing_ == &was->second.tape) stop();
        bests_[name] = std::move(b);
        prints_[name] = print_;
        if (!visiting_) changed = true;
    }
    // On the mountain every line in the trees has a best ride of its own, cut from wherever the player went.
    void lines(size_t last) {
        const Mountain& m = *course_->mountain;
        int line = -1, first = 0, reached = 0;
        size_t from = 0, latest = 0;
        const auto close = [&] {
            if (line < 0) return;
            const Trail& t = m.trails[size_t(line)];
            Best b;
            b.tape.moments.assign(now_.tape.moments.begin() + long(from), now_.tape.moments.begin() + long(latest) + 1);
            b.whole = now_.whole;
            b.reach = reached - first;
            b.finished = first < 30 && reached > int(t.points.size()) - 40;
            keep("mountain/" + t.name, std::move(b));
            line = -1;
        };
        for (size_t i = 0; i < last; ++i) {
            const Moment a = now_.tape.at(i);
            if (a.placed) close();
            const Mountain::Near n = m.nearest(a.s.pos.x, a.s.pos.y, 6);
            if (line >= 0 && n.trail == line) { latest = i; reached = std::max(reached, n.point); continue; }
            if (line >= 0 && a.tick - now_.tape.at(latest).tick < 2 * Moment::perSecond) continue;  // a short way off it
            close();
            if (n.trail < 0) continue;
            line = n.trail; first = reached = n.point; from = latest = i;
        }
        close();
    }

    // ---------- coming out ----------
    void look(const State& s) {
        std::string name;
        if (const Mountain* m = course_->mountain) {
            const int line = m->nearest(s.pos.x, s.pos.y, tune.meet).trail;
            if (line < 0) return;
            name = "mountain/" + m->trails[size_t(line)].name;
        } else name = levelOf(course_->id).key;
        const auto b = bests_.find(name);
        if (b == bests_.end() || prints_[name] != print_) return;
        const Tape& t = b->second.tape;
        double best = course_->mountain ? tune.meet : 4 * tune.meet, at = -1;  // a level is one wide path
        for (size_t i = 0; i < t.moments.size(); ++i) {
            const Moment a = t.at(i);
            const double d = length(a.s.pos - s.pos);
            if (d >= best || dot(a.s.vel, s.vel) < 0) continue;
            best = d;
            at = a.tick / double(Moment::perSecond);
        }
        if (at < 0 || t.ends() - at < tune.lead + 3) return;
        playing_ = &t;
        time_ = at + tune.lead;
        shown_ = t.play(time_);
        before_ = shown_.s.pos;
        animator_.reset();
        leaving_ = false;
        strength_ = aside_ = side_ = 0;
    }
};

}  // namespace board
