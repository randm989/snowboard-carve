// Coach: after any fall, the smallest change that would have kept the rider up.
// Standard C++17, no engine dependency. It only reads the simulation.
//
// It keeps the last moments of the ride. After a fall it rides them again with a little more or
// less of one input, tries bigger changes until one works, and puts that one into words. The
// advice has therefore been tried in the same physics, on the same ground.
//
//     coach.reset();                          with every new ride
//     coach.record(sim.s, input, dt);         after every step, with the input it was given
//     coach.advise(course, sim.tune);         once State::fall is set
//
// `glimpse` looks back at how lean and edge came apart, for a player who asks to see it.
// `think` does the same work a few replays at a time, for a host that cannot spare the frame.
#pragma once
#include "Courses.h"
#include "Helper.h"
#include "Lessons.h"
#include "StickLean.h"
#include <string>
#include <vector>

namespace board {

struct Advice {
    enum Kind { None, Lean, Feet, Both, Twist, Fore, Landing } kind = None;  // which input to change; Twist is to leave it alone, Landing to come down with the sticks centered
    double lean = 0, feet = 0;  // how much to add, in input units; positive is to the board's right
    double fore = 0;      // the same along the board, positive toward where they were going
    double before = 0;    // s before hitting the snow: the last moment at which it would still have worked
    std::string line;     // what to do differently; controls stand in square brackets, as in Lessons.h
};

// One moment before a fall, for a look back at it. Angles are State's, positive to the board's right.
struct Glimpse {
    double before = 0;    // s before the fall
    double lean = 0;      // where the body was
    double matched = 0;   // the lean the ground was asking for
    double edge = 0;
    double strain = 0;
    double saved = 0;     // where the body would have been with the advice; the same as `lean` without any
};

class Coach {
public:
    bool goofy = false;
    int level = Helper::Expert;  // advice is only about what the player does for themselves
    Device device = Device::Keyboard;
    const StickLean* stick = nullptr;  // which way the stick leans; without it, sideways is across the board

    void reset() { count_ = 0; fallen_ = false; begin(); }

    void record(const State& s, const Input& in, double dt) {
        if (fallen_ && s.fall != Fall::None) return;
        if (fallen_) reset();  // back on their feet
        dt_ = dt;
        if (s.fall != Fall::None) { fallen_ = true; end_ = s; begin(); return; }
        if (log_.empty()) log_.resize(kept);
        log_[count_++ % kept] = {s, in};
    }

    const Advice& advise(const Course& course, const Tuning& tune) {
        while (!think(course, tune)) {}
        return advice_;
    }

    // Up to `replays` replays of about 2.5 s each. True once the advice is ready.
    bool think(const Course& course, const Tuning& tune, int replays = 4) {
        // Nothing the rider does with their balance would have moved the tree or softened the drop.
        if (!fallen_ || end_.fall == Fall::Crumpled || end_.fall == Fall::Collided || held() < 0.3 / dt_ || level == Helper::Beginner) done_ = true;
        for (; !done_ && replays > 0; --replays) {
            if (advice_.kind == Advice::None) look(course, tune);
            else if (advice_.kind == Advice::Landing) done_ = true;
            else later(course, tune);
        }
        return done_;
    }

    const Advice& advice() const { return advice_; }

    // The last 1.5 s, oldest first, once the advice is ready. The host decides whether to show it.
    size_t glimpses() const { return fallen_ ? std::min(held(), size_t(1.5 / dt_)) : 0; }
    Glimpse glimpse(size_t i) const {
        const size_t k = held() - glimpses() + i;
        const State& s = at(k).s;
        return {double(held() - k) * dt_, s.lean, s.balancedLean, s.edge, s.strain, k < saved_.size() ? saved_[k] : s.lean};
    }

private:
    struct Moment { State s; Input in; };
    static constexpr size_t kept = 216;       // 1.8 s at 120 Hz
    static constexpr double beyond = 0.5;     // s it has to stay up past the fall
    static constexpr double sizes[] = {0.08, 0.15, 0.25, 0.4, 0.6, 0.9};
    static constexpr int kinds = 5;           // lean left, lean right, weight left, weight right, no twist
    static constexpr int both = 6;            // lean and weight together, when neither is enough alone

    std::vector<Moment> log_;
    std::vector<double> saved_;
    size_t count_ = 0;
    State end_;
    double dt_ = 1.0 / 120;
    bool fallen_ = false, done_ = false;
    int size_ = 0, kind_ = 0, best_ = -1;
    double calmest_ = 0;
    size_t start_ = 0;
    Advice advice_;
    int early_ = 0;      // the landing: how many starts for centered sticks were tried
    size_t centred_ = 0, down_ = 0;

    size_t held() const { return std::min(count_, kept); }
    const Moment& at(size_t i) const { return log_[(count_ - held() + i) % kept]; }

    void begin() {
        done_ = false;
        size_ = kind_ = 0;
        best_ = -1;
        start_ = centred_ = 0;
        early_ = 0;
        advice_ = {};
        saved_.clear();
    }

    // The side the rider went down on. Advice that sends them further that way can be true, when an
    // earlier wobble set the fall up, but it reads as nonsense, so it is never given.
    bool sensible(int kind) const {
        const double down = end_.lean > 0 ? 1 : -1, way = kind % 2 ? 1 : -1;
        if (kind > 1 && kind < 4 && level != Helper::Expert) return false;
        if (kind == 4) return end_.fall != Fall::OverEdged;
        if (kind < 2) return way != down;
        return end_.fall == Fall::CaughtEdge ? way != down : way == down;
    }

    // The change a kind and size stand for.
    Advice changed(int kind, double size) const {
        Advice a;
        const double down = end_.lean > 0 ? 1 : -1;
        a.kind = kind == both ? Advice::Both : kind == 4 ? Advice::Twist : kind < 2 ? Advice::Lean : Advice::Feet;
        if (kind == both) {
            a.lean = -down * size;
            a.feet = (end_.fall == Fall::CaughtEdge ? -down : down) * size;
        } else if (kind < 4) (kind < 2 ? a.lean : a.feet) = kind % 2 ? size : -size;
        return a;
    }

    void look(const Course& course, const Tuning& tune) {
        if (early_ >= 0) {
            if (landing(course, tune)) return;
            early_ = -1;
        }
        if (end_.fall == Fall::OverNose) { lookBack(course, tune); return; }
        const int sizeCount = int(sizeof(sizes) / sizeof(sizes[0]));
        if (kind_ == both || (sensible(kind_) && (kind_ < 4 || (size_ == 2 && twisting() > 0.3)))) {
            const double strain = replay(changed(kind_, sizes[size_]), 0, course, tune);
            if (strain < 1 && (best_ < 0 || strain < calmest_)) { best_ = kind_; calmest_ = strain; }
        }
        if (kind_ != both && ++kind_ < kinds) return;
        if (best_ >= 0) {
            advice_ = changed(best_, sizes[size_]);
            advice_.before = double(held()) * dt_;
            replay(advice_, 0, course, tune, &saved_);
            say();
            return;
        }
        if (kind_ != both) kind_ = 0;
        if (++size_ < sizeCount) return;
        if (kind_ == both || level != Helper::Expert) done_ = true;
        else { kind_ = both; size_ = 0; }
    }

    // Coming down with the sticks held back or forward: whether that was the cause. The landing is ridden again by someone who
    // stays balanced sideways from then on. If they go down as well, and not once the sticks are centered in the air, it was.
    // True while that is being tried or has worked.
    bool landing(const Course& course, const Tuning& tune) {
        const size_t n = held(), soon = size_t(1.2 / dt_), beside = size_t(0.15 / dt_);
        size_t down = n;  // the moment they came down, which can be the fall itself
        while (down > 0 && n - down < soon && !(at(down - 1).s.airborne && (down == n || !at(down).s.airborne) && at(down - 1).s.airTime > 0.25)) --down;
        if (down == 0 || n - down >= soon) return false;
        double fore = 0, feet = 0, aside = 0, of = 0;
        for (size_t i = down - std::min(down, beside); i < std::min(n, down + beside); ++i, ++of) { fore += at(i).in.fore; feet += at(i).in.feet; aside += std::max(std::fabs(at(i).in.lean), std::fabs(at(i).in.twist)); }
        fore /= of; feet /= of;
        if (std::max(std::fabs(fore), std::fabs(feet)) < 0.4 || std::fabs(fore + feet) < 0.4 || aside / of > std::max(std::fabs(fore), std::fabs(feet))) return false;
        static constexpr double starts[] = {0.25, 0.5, 0.9, 1.7};  // s before touching down
        if (early_ == 5) return false;
        Advice a;
        a.kind = Advice::Landing;
        down_ = down;
        centred_ = early_ == 0 ? size_t(-1) : down - std::min(down, size_t(starts[early_ - 1] / dt_));
        if (early_++ == 0) return replay(a, 0, course, tune) >= 1;
        a.fore = -fore;
        if (replay(a, 0, course, tune, &saved_) >= 1) { saved_.clear(); return true; }
        a.before = double(n - centred_) * dt_;
        advice_ = a;
        const bool back = fore + feet < 0;
        std::string let;
        if (device == Device::Keyboard) {
            if (std::fabs(fore) > 0.2) let += std::string(" [") + StickLean::key(stick ? stick->along(fore < 0, end_.travel) : fore < 0 ? StickLean::Down : StickLean::Up) + "]";
            if (std::fabs(feet) > 0.2) let += feet < 0 ? " [K]" : " [I]";
        }
        advice_.line = std::string("You landed leaning too far ") + (back ? "back" : "forward") + ". " + (let.empty() ? "Center the sticks" : "Let go of" + let) + " before you touch down.";
        return true;
    }

    // Over the nose, the only thing to change is how far back they sat.
    void lookBack(const Course& course, const Tuning& tune) {
        Advice a;
        a.kind = Advice::Fore;
        a.fore = -sizes[size_];
        if (replay(a, 0, course, tune) < 100) {
            advice_ = a;
            advice_.before = double(held()) * dt_;
            say();
        } else if (++size_ == int(sizeof(sizes) / sizeof(sizes[0]))) done_ = true;
    }

    // How long the rider could have left it.
    void later(const Course& course, const Tuning& tune) {
        start_ += size_t(0.15 / dt_ + 0.5);
        if (start_ >= held() || replay(advice_, start_, course, tune) >= (advice_.kind == Advice::Fore ? 100 : 1)) { done_ = true; return; }
        advice_.before = double(held() - start_) * dt_;
    }

    // The worst strain after the moment of the fall, or a big number if the rider still goes down.
    double replay(const Advice& a, size_t from, const Course& course, const Tuning& tune, std::vector<double>* leans = nullptr) const {
        const size_t n = held(), past = size_t(beyond / dt_);
        BoardSim sim;
        sim.tune = tune;
        sim.s = at(from).s;
        double worst = 0;
        if (leans) leans->assign(1, sim.s.lean);
        for (size_t i = from + 1; i < n + past; ++i) {
            Input in = at(std::min(i, n - 1)).in;
            in.lean = clamp(in.lean + a.lean * sim.s.travel);
            const double feet = clamp(in.right - in.left + a.feet);
            if (a.feet != 0) { in.left = std::max(0.0, -feet); in.right = std::max(0.0, feet); }
            if (a.kind == Advice::Twist) in.twist = 0;
            if (a.kind == Advice::Landing) {
                if (i >= centred_ && (i >= down_ || sim.s.airborne)) in = Input{};
                if (i >= down_) { in.lean = clamp(sim.s.balancedLean * sim.s.travel / tune.maxLean); in.left = in.right = in.twist = 0; }
            }
            else in.fore = clamp(in.fore + a.fore);
            sim.step(in, course.sample(sim.s.pos.x, sim.s.pos.y), course, dt_);
            if (sim.s.fall != Fall::None) return 100;
            if (leans && i < n) leans->push_back(sim.s.lean);
            if (i >= n) worst = std::max(worst, sim.s.strain);
        }
        return worst;
    }

    // Means over the last moments, to the board's right.
    double leaning() const { return mean([](const Moment& m) { return m.in.lean * m.s.travel; }); }
    double standing() const { return mean([](const Moment& m) { return m.in.right - m.in.left; }); }
    double twisting() const { return mean([](const Moment& m) { return std::fabs(m.in.twist); }); }
    template <class What> double mean(What what) const {
        double sum = 0;
        for (size_t i = 0; i < held(); ++i) sum += what(at(i));
        return sum / double(std::max<size_t>(1, held()));
    }

    // "less lean over your heels [L2]". Naming the side they were already on reads more plainly.
    std::string part(bool body, double change, double was) const {
        const char* feet[4][2] = {{"J", "L"}, {"L2", "R2"}, {"LT", "RT"}, {"ZL", "ZR"}};
        const bool less = was * change < 0 && std::fabs(was) > 0.7 * std::fabs(change);
        const bool right = less != (change > 0);  // the side of the board that is named
        const char* key = !body ? feet[int(device)][right] : device != Device::Keyboard ? "left stick"
                          : StickLean::key(stick ? stick->across(right ? 1 : -1, end_.travel) : right == (end_.travel > 0) ? StickLean::Right : StickLean::Left);
        return std::string(less ? "less " : "more ") + (body ? "lean over" : "weight on") + " your " + (right == goofy ? "heels" : "toes") + " [" + key + "]";
    }

    std::string back() const {
        const StickLean::Way to = stick ? stick->along(true, end_.travel) : StickLean::Down;
        return device == Device::Keyboard ? std::string("[") + StickLean::key(to) + "]" : std::string("[left stick] ") + StickLean::push(to);
    }

    void say() {
        write();
        if (stick) advice_.line = stick->worded(advice_.line);
    }
    void write() {
        const double size = std::max(std::fabs(advice_.lean), std::fabs(advice_.feet));
        if (advice_.kind == Advice::Fore) {
            const double more = -advice_.fore;
            advice_.line = std::string("Sitting ") + (more < 0.12 ? "a touch" : more < 0.3 ? "a little" : "much") + " further back " + back() + " would've kept the nose up.";
            return;
        }
        std::string text = size < 0.12 ? "A touch " : size < 0.3 ? "A little " : "A lot ";
        if (advice_.kind == Advice::Twist) text = std::string("Letting off the twist ") + (device == Device::Keyboard ? "[Q] [E]" : "[right stick]");
        if (advice_.lean != 0) text += part(true, advice_.lean, leaning());
        if (advice_.kind == Advice::Both) text += " and ";
        if (advice_.feet != 0) text += part(false, advice_.feet, standing());
        advice_.line = text + " would've saved it.";
    }

    static double clamp(double v) { return std::max(-1.0, std::min(1.0, v)); }
};

}  // namespace board
