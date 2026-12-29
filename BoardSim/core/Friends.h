// Riding with friends. Each machine works out only its own rider, sends it as moments (Replay.h) and
// draws the others from theirs a little late, so that a moment which comes late or not at all is
// seldom missed. Nothing here opens a connection: Together.h carries the bytes. Standard C++17, no
// engine dependency.
//
// Two kinds of bytes, because losing them matters differently:
//   moments   many a second, may be lost or come in any order (Voice sends, Friend receives)
//   snow      must all arrive, in the order they were sent by each player (SharedSnow)
#pragma once
#include "Replay.h"
#include "RiderFigure.h"
#include "Snow.h"
#include "Tracks.h"
#include <algorithm>
#include <deque>
#include <memory>

namespace board {

// The player's ride on its way out. Each packet carries the last two moments, so one lost packet costs nothing.
class Voice {
public:
    static constexpr int every = 8;  // steps between packets: 15 a second, about 1 KB a second
    static constexpr int often = 2;  // and for somebody on the same computer, where it costs nothing
    explicit Voice(int steps = every) : picker_{steps} {}
    // After each step. An empty answer means there is nothing to send yet. `now` is a clock in seconds that
    // also runs while the ride does not, behind a menu or in a long frame; without it the steps are the clock.
    std::vector<uint8_t> step(const State& s, const Input& in, bool goofy, double now = -1) {
        const double ticks = now < 0 ? tick_ + 1.0 : std::max(tick_ + 1.0, std::floor(now * Moment::perSecond));
        if (ticks - tick_ > 60) placed_ = true;  // nothing happened meanwhile, so there is no way from there to here
        tick_ = ticks;
        const bool placed = placed_;
        if (!picker_.pick(s, placed)) return {};
        placed_ = false;
        Moment m;
        m.tick = uint32_t(uint64_t(tick_) & Moment::longest); m.s = s; m.twist = in.twist; m.goofy = goofy; m.placed = placed;
        const Moment::Bytes fresh = m.pack();
        std::vector<uint8_t> out(fresh.begin(), fresh.end());
        if (spoke_) out.insert(out.end(), last_.begin(), last_.end());
        last_ = fresh;
        spoke_ = true;
        return out;
    }
    void placed() { placed_ = true; }  // the player was put somewhere

private:
    MomentPicker picker_;
    Moment::Bytes last_{};
    double tick_ = 0;
    bool spoke_ = false, placed_ = true;
};

struct FriendTuning {
    double least = 0.09, most = 0.4;  // s behind the newest moment that a friend is drawn
    int every = Voice::every;         // steps between their packets
    void beside() { every = Voice::often; least = 0.02; }  // for somebody on the same computer
    double guess = 0.35;              // s to carry on a ride that has gone quiet, before it eases to a halt
    double mend = 0.15;               // s to close most of the gap when a guess was wrong
    double lost = 4;                  // s of silence before a friend fades from the hill
};

// Somebody else's ride, coming in.
class Friend {
public:
    FriendTuning tune;

    // A packet has come. `now` is this machine's clock in seconds, the same one that step() is given.
    void receive(const uint8_t* data, size_t size, double now) {
        if (size == 0 || size > 4 * Moment::size || size % Moment::size) return;
        const Moment newest = Moment::unpack(data);
        const double tick = unrolled(newest.tick);
        // The quickest packets say how the two clocks compare. How much later the others come says how
        // far behind to stay.
        const double off = now - tick / Moment::perSecond;
        if (offs_.empty()) { play_ = tick - tune.least * Moment::perSecond; }
        offs_.push_back(off);
        if (offs_.size() > 60) offs_.pop_front();
        heard_ = now;
        // What comes late can change what is being shown: a guess, or a curve drawn past a moment that was missing.
        const bool shown = !moments_.empty();
        const Moment before = shown ? at(play_) : Moment{};
        const Vec3 went = shown ? pace(before) : Vec3{};
        const double newestPut = lastPut();
        for (size_t i = 0; i < size; i += Moment::size) add(Moment::unpack(data + i));
        if (shown) {
            const Moment after = at(play_);
            const Vec3 gap = before.s.pos - after.s.pos;
            const bool put = lastPut() > newestPut;
            const bool jumped = put || length(gap) > 6, fell = after.s.fall != before.s.fall;  // word of a fall can come late, and they slide on from where they are seen
            put_ = put_ || jumped;
            gap_ = jumped ? Vec3{} : gap_ + gap;
            closing_ = jumped ? Vec3{} : closing_ + went - pace(after);  // so that they do not change speed at once either
            turn_ = jumped ? 0 : turn_ + yawBetween(after.s.heading, before.s.heading);
            lean_ = jumped || fell ? 0 : lean_ + before.s.lean - after.s.lean;
            edge_ = jumped || fell ? 0 : edge_ + before.s.edge - after.s.edge;
        }
        aim();
    }

    // Draws them there instead, until the next step.
    void hold(const Vec3& at) { shown_.s.pos = at; }

    // Moves on by dt. Call it at the pace of the simulation or once a frame.
    void step(double now, double dt, const Course* course = nullptr) {
        now_ = now;
        if (moments_.empty()) return;
        // Time runs a touch fast or slow to get to the right distance behind, which nobody sees.
        const double want = (now - base_ - delay_) * Moment::perSecond, off = (want - play_) / Moment::perSecond;
        const double from = play_;
        if (std::fabs(off) > 1) {
            const Moment before = at(play_), after = at(want);
            const Vec3 gap = before.s.pos - after.s.pos;
            if (length(gap) <= 6) { gap_ = gap_ + gap; closing_ = closing_ + pace(before) - pace(after); }
            play_ = want;
        }
        else play_ += dt * Moment::perSecond * (1 + std::max(-0.12, std::min(0.12, off * 1.5)));
        const double left = std::exp(-dt / tune.mend);
        // The gap closes like a spring that never swings past: it starts and ends gently.
        const double stiff = 1.6 / tune.mend, soft = std::exp(-stiff * dt);
        const Vec3 pull = closing_ + gap_ * stiff;
        gap_ = (gap_ + pull * dt) * soft;
        closing_ = (closing_ - pull * (stiff * dt)) * soft;
        turn_ *= left; lean_ *= left; edge_ *= left;
        bool put = put_;  // somewhere else, by their own doing
        put_ = false;
        for (size_t i = 0; i < moments_.size(); ++i) put = put || (moments_[i].when > from && moments_[i].when <= play_ && placed(i));
        while (moments_.size() > 2 && moments_[1].when <= play_) moments_.pop_front();
        const bool flew = shown_.s.airborne;
        const Vec3 was = shown_.s.pos;
        shown_ = at(play_);
        State& s = shown_.s;
        s.pos = s.pos + gap_;
        if (s.up.z > 0.5) s.heading = Moment::turned(s.heading, {std::cos(std::atan2(s.heading.y, s.heading.x) + turn_), std::sin(std::atan2(s.heading.y, s.heading.x) + turn_), 0}, 1, s.up);
        s.lean += lean_;
        s.edge += edge_;
        if (course) {  // onto the ground as it is here, but not up the side of a box in one frame
            Moment down = shown_;
            down.settle(*course, true);
            lift_ += (down.s.pos.z - s.pos.z - lift_) * (1 - std::exp(-dt / 0.08));
            s.pos.z += lift_;
        }
        air_ = s.airborne ? (flew ? air_ + dt : 0) : 0;
        s.airTime = air_;
        moved_ = put || length(s.pos - was) > 6;
        strength_ = std::max(0.0, std::min(1.0, strength_ + (now - heard_ > tune.lost ? -dt : dt) / 0.8));
    }

    bool here() const { return !moments_.empty() && strength_ > 0; }
    double strength() const { return strength_; }
    const State& state() const { return shown_.s; }
    const Moment& moment() const { return shown_; }
    bool moved() const { return moved_; }          // put somewhere else in the last step
    double delay() const { return delay_; }        // s behind the quickest packets
    double seconds() const { return play_ / Moment::perSecond; }  // of their own ride, that is shown now
    bool guessing() const { return !moments_.empty() && play_ > moments_.back().when; }

private:
    struct Numbered : Moment { double when = 0; };  // in ticks that never roll over
    std::deque<Numbered> moments_;
    std::deque<double> offs_;
    double play_ = 0, base_ = 0, delay_ = 0.15, heard_ = 0, now_ = 0, strength_ = 0, air_ = 0;
    double lift_ = 0;
    double turn_ = 0, lean_ = 0, edge_ = 0;  // what is left of a wrong guess
    Vec3 gap_, closing_;                     // and how fast that goes, m/s
    Moment shown_;
    bool moved_ = false, put_ = false;

    static double yawBetween(const Vec3& a, const Vec3& b) { return std::remainder(std::atan2(b.y, b.x) - std::atan2(a.y, a.x), 6.283185307179586); }
    double unrolled(uint32_t tick) const {
        if (moments_.empty()) return tick;
        const double all = double(Moment::longest) + 1, last = moments_.back().when;
        return last + std::remainder(double(tick) - last, all);
    }
    void add(const Moment& m) {
        Numbered n;
        static_cast<Moment&>(n) = m;
        n.when = unrolled(m.tick);
        if (!moments_.empty() && n.when <= moments_.front().when) return;
        auto at = moments_.end();
        while (at != moments_.begin() && (at - 1)->when > n.when) --at;
        if (at != moments_.begin() && (at - 1)->when == n.when) return;
        moments_.insert(at, n);
        if (moments_.size() > 200) moments_.pop_front();
    }
    // When they were last put somewhere, up to what is shown now.
    double lastPut() const {
        double when = -1;
        for (size_t i = 0; i < moments_.size(); ++i) if (moments_[i].when <= play_ && placed(i)) when = moments_[i].when;
        return when;
    }
    // They were put there, and did not ride there from the moment before. When the one that says so is lost,
    // it shows by being further than they could have gone.
    bool placed(size_t i) const {
        if (moments_[i].placed || i == 0) return moments_[i].placed;
        const Numbered &a = moments_[i - 1], &b = moments_[i];
        const double seconds = (b.when - a.when) / Moment::perSecond;
        return length(b.s.pos - a.s.pos) > 1 + 1.5 * std::max(length(a.s.vel), length(b.s.vel)) * seconds;
    }
    void aim() {
        std::vector<double> late(offs_.begin(), offs_.end());
        std::sort(late.begin(), late.end());
        base_ = late.front();
        const double usual = late[size_t(double(late.size() - 1) * 0.95)] - base_;
        // Two packets apart, since a lost one is made good by the next.
        const double want = std::max(tune.least, std::min(tune.most, usual + 1.6 * tune.every / Moment::perSecond));
        delay_ += (want - delay_) * (want > delay_ ? 0.3 : 0.04);
    }
    // How fast what is drawn moves at play_, m/s. That is not quite the speed it carries, least of all in a guess that eases off.
    Vec3 pace(const Moment& here) const {
        const Vec3 v = (at(play_ + 1).s.pos - here.s.pos) * double(Moment::perSecond);
        return length(v) < 60 ? v : here.s.vel;  // else they are put somewhere else just then
    }
    Moment at(double tick) const {
        size_t i = 0;
        while (i + 1 < moments_.size() && moments_[i + 1].when <= tick) ++i;
        if (tick <= moments_[i].when) return moments_[i];
        if (i + 1 < moments_.size() && !placed(i + 1)) {
            // Ticks on both sides of a roll-over, counted from the first.
            Moment a = moments_[i], b = moments_[i + 1];
            const double from = moments_[i].when;
            a.tick = 0;
            b.tick = uint32_t(moments_[i + 1].when - from);
            return Moment::between(a, b, tick - from);
        }
        // Nothing newer yet, or they were put somewhere else before the next one came: keep turning and slowing as they were, then ease to a halt.
        Moment m = moments_[i];
        State& s = m.s;
        const double t = (tick - moments_[i].when) / Moment::perSecond, go = t < tune.guess ? t : tune.guess + 0.3 * (1 - std::exp(-(t - tune.guess) / 0.3));
        const double bend = s.fall == Fall::None ? s.yawRate * std::min(go, tune.guess) : 0, c = std::cos(bend / 2), k = std::sin(bend / 2);
        s.pos = s.pos + (s.vel * c + cross(s.up, s.vel) * k) * go;
        if (s.airborne) s.pos.z -= 0.5 * 9.81 * ridePace * ridePace * go * go;
        s.vel = s.vel * std::cos(bend) + cross(s.up, s.vel) * std::sin(bend);
        s.heading = s.heading * std::cos(bend) + cross(s.up, s.heading) * std::sin(bend);
        if (t > tune.guess) s.vel = s.vel * std::exp(-(t - tune.guess) / 0.3);
        m.finish();
        return m;
    }
};

// The marks that friends make on the mountain, the same on every machine. A ride goes out in pieces
// while it is ridden. When it is over, the one who hosts gives it a number, and everybody presses the
// rides in the order of their numbers with Tracks::press. It is the same sum everywhere, so nobody ever
// sends the snow itself except to somebody who joins. Everything goes through the host, which passes it on.
//
// Nobody's ground changes under their own board: a ride waits until this player is well away from it.
class SharedSnow {
public:
    bool host = false;                          // exactly one of the players
    std::vector<std::vector<uint8_t>> out;      // to be sent, all of it and in order: to the host, or by the host to everybody. The sender empties it.
    double clear = 40;                          // m to keep from the player while pressing

    explicit SharedSnow(uint8_t me = 0) : me_(me) {}

    // After each step of the player's own ride on the mountain.
    void note(const State& s) {
        moved_ += std::hypot(s.pos.x - lastX_, s.pos.y - lastY_);
        lastX_ = s.pos.x;
        lastY_ = s.pos.y;
        if (moved_ < 0.4) return;
        Pass p;
        if (moved_ < 3 && Wear::touches(s, moved_, p)) mine_.push_back(p);
        moved_ = 0;
        if (mine_.size() >= piece) send();
    }
    // The player's ride is over.
    void finish() {
        moved_ = 0;
        send();
        if (sent_ == 0) return;
        say(ending(ride_, sent_));
        ++ride_;
        sent_ = 0;
    }
    // For the host, when somebody joins. Soon after, press() leaves in `welcome` what to send to them alone, and
    // from that moment they must also be sent everything in `out`. The snow is rounded as it is when saved,
    // and that is numbered like a ride, so that everybody holds exactly what the newcomer gets.
    void invite() { order(Tidy, 0, 0, 0); }
    std::vector<std::vector<uint8_t>> welcome;  // the sender empties it
    static constexpr uint8_t marks = 4;          // the first byte of the one that each welcome begins with
    // For the one who joins, before anything arrives. Their own marks go once the host's have come and that changes
    // nothing near a player who rides, so keep them elsewhere first.
    void join() { joining_ = true; }
    // For the host, when somebody has gone: what arrived of the ride they were on is their last.
    void left(uint8_t who) {
        std::vector<std::pair<uint32_t, uint32_t>> last;
        for (const auto& r : rides_) {
            bool numbered = false;
            for (const auto& o : orders_) numbered = numbered || (o.second.kind == Ride && o.second.who == who && o.second.ride == r.first.second);
            if (r.first.first == who && !numbered) last.push_back({r.first.second, uint32_t(r.second.size())});
        }
        for (const auto& l : last) order(Ride, who, l.first, l.second);
    }

    // The host has gone and this player gives the numbers now. Rides that had one keep their order, and what arrived of the
    // host's own last ride is all there will be of it. Of the others only whole rides count: whoever they belong to
    // comes back with the rest, see resume().
    void inherit(uint8_t gone) {
        std::vector<Due> due;
        const uint8_t* at = joined_.data() + 4;
        const uint32_t base = joining_ && !joined_.empty() ? uint32_t(Moment::take(at, 4)) : next_;
        for (const auto& o : orders_) if (o.first >= base && o.second.kind == Ride) due.push_back(o.second);
        host = true;
        joining_ = joining_ && !joined_.empty();
        given_ = base;
        orders_.clear();
        std::set<std::pair<uint8_t, uint32_t>> kept;
        const auto keep = [&](uint8_t who, uint32_t ride) { kept.insert({who, ride}); order(Ride, who, ride, uint32_t(rides_[{who, ride}].size())); };
        for (const Due& d : due) {
            const auto r = rides_.find({d.who, d.ride});
            if (r != rides_.end() && (d.who == gone || r->second.size() >= d.count)) keep(d.who, d.ride);
        }
        for (auto r = rides_.begin(); r != rides_.end();) {
            const uint8_t who = r->first.first;
            const uint32_t ride = r->first.second;
            const bool mine = who == me_, whole = who == gone || (mine && ride != (ride_ & 0xffff));
            if (whole && !kept.count(r->first)) keep(who, ride);
            if (mine || kept.count(r->first)) ++r; else r = rides_.erase(r);
        }
        for (const auto& k : kept) known(k.first, k.second);
        out.clear();  // everybody gets the whole snow when they are back
    }
    // The first ride of somebody's that is neither in this snow nor waiting to be.
    uint32_t wants(uint8_t who) const { const auto k = known_.find(who); return k == known_.end() ? 0 : k->second; }
    // Somebody else hosts now. Their snow comes whole, as for one who joins, and this player's own rides that they do not
    // have, from the ride numbered `from`, go to them once more. The ride that is on goes on.
    void resume(uint32_t from) {
        host = false;
        out.clear();
        orders_.clear();
        joined_.clear();
        theirs_.clear();
        own_.clear();
        ownKnown_ = false;
        joining_ = true;
        next_ = 0;
        for (auto r = rides_.begin(); r != rides_.end();) {
            const uint32_t ride = r->first.second;
            if (r->first.first != me_ || ride < from) { r = rides_.erase(r); continue; }
            pieces(r->first, r->second, out);
            if (ride != (ride_ & 0xffff)) out.push_back(ending(ride, uint32_t(r->second.size())));
            ++r;
        }
        if ((ride_ & 0xffff) < from) {  // they took the start of the ride that is on for all of it, so the rest is another one
            ride_ = from;
            sent_ = 0;
        }
    }

    // What came in, in the order it was sent. False for something that makes no sense.
    bool receive(const std::vector<uint8_t>& m) {
        if (m.size() < 4) return false;
        if (m[0] != Order && m[0] != Marks && m[1] == me_) return true;  // our own, passed round
        if (host && (m[0] == Order || m[0] == Marks)) return false;      // only the host gives those
        if (host) out.push_back(m);
        return take(m);
    }
    // Whether press() has something to do now. It is quick to ask, and the mountain can be left alone until then.
    bool due(const Vec3& player, bool riding) const {
        if (joining_) return !joined_.empty() && !(riding && ownKnown_ && marked(player));
        const auto o = orders_.find(next_);
        return o != orders_.end() && ready(o->second, player, riding);
    }
    // Presses whatever is next in line and has arrived. Once a frame or so. Says whether snow changed;
    // Tracks::touched has the tiles.
    bool press(Mountain& m, Tracks& tracks, const Vec3& player, bool riding) {
        bool any = false;
        if (joining_) {
            if (joined_.empty()) return false;
            if (!ownKnown_) { own_ = tracks.changed(); ownKnown_ = true; }
            if (riding && marked(player)) return false;
            const uint8_t* p = joined_.data() + 4;
            next_ = uint32_t(Moment::take(p, 4));
            tracks.clear(m);
            tracks.load(m, p, joined_.size() - 8);
            for (const auto& t : tracks.changed()) tracks.touched.push_back(t);
            joined_ = {};
            theirs_.clear();
            own_.clear();
            joining_ = false;
            any = true;
        }
        for (auto o = orders_.find(next_); o != orders_.end(); o = orders_.find(next_)) {
            const Due d = o->second;
            if (!ready(d, player, riding)) break;
            if (d.kind == Ride) {
                const auto r = rides_.find({d.who, d.ride});
                if (r != rides_.end()) {
                    any = tracks.press(m, r->second) || any;
                    rides_.erase(r);
                }
                known(d.who, d.ride);
            } else {
                const std::vector<uint8_t> snow = tracks.save(m);
                tracks.clear(m);
                tracks.load(m, snow.data(), snow.size());
                tracks.touched.clear();  // 2 mm at most, which nobody sees
                if (host) greet(snow);
            }
            orders_.erase(o);
            ++next_;
        }
        return any;
    }
    uint32_t pressed() const { return next_; }
    size_t waiting() const { return orders_.size(); }

private:
    enum Kind : uint8_t { Piece = 1, End, Order, Marks = marks, Ride, Tidy };
    static constexpr size_t piece = 64, passSize = 14;
    struct Due { uint8_t kind, who; uint32_t ride, count; };

    uint8_t me_;
    std::vector<Pass> mine_;
    std::map<std::pair<uint8_t, uint32_t>, std::vector<Pass>> rides_;
    std::map<uint32_t, Due> orders_;
    std::map<uint8_t, uint32_t> known_;  // the number after the last ride of each that was pressed here
    uint32_t ride_ = 0, sent_ = 0, next_ = 0, given_ = 0;
    double moved_ = 0, lastX_ = 0, lastY_ = 0;
    bool joining_ = false;
    std::vector<uint8_t> joined_;  // the snow of the one who hosts
    std::vector<int64_t> theirs_, own_;  // the tiles with marks in that, and in the snow that it takes the place of
    bool ownKnown_ = false;

    // Whether the host's snow would change the ground near the player. Somebody who rides keeps what is under them until
    // they are clear of all marks or start again, however late it comes.
    bool marked(const Vec3& player) const {
        const double size = Wear::side * Wear::cell;
        const auto close = [&](int64_t key) {
            const double x = (int(key >> 32) + 0.5) * size, y = (int(int32_t(key & 0xffffffff)) + 0.5) * size;
            return std::fabs(x - player.x) < clear + size / 2 && std::fabs(y - player.y) < clear + size / 2;
        };
        return std::any_of(theirs_.begin(), theirs_.end(), close) || std::any_of(own_.begin(), own_.end(), close);
    }

    // It has all arrived, and the player is well away from it.
    bool ready(const Due& d, const Vec3& player, bool riding) const {
        if (d.kind != Ride) return true;
        const auto r = rides_.find({d.who, d.ride});
        if ((r == rides_.end() ? 0 : r->second.size()) < d.count) return false;
        if (riding && r != rides_.end()) for (const Pass& p : r->second) if (std::fabs(p.x - player.x) < clear && std::fabs(p.y - player.y) < clear) return false;
        return true;
    }
    static void put(std::vector<uint8_t>& out, uint32_t v, int bytes) { for (int i = 0; i < bytes; ++i) out.push_back(uint8_t(v >> (8 * i))); }
    // The snow, the rides that are still under way, and the numbers already given out.
    void greet(const std::vector<uint8_t>& snow) {
        std::vector<uint8_t> all = {Marks, me_, 0, 0};
        put(all, next_ + 1, 4);
        all.insert(all.end(), snow.begin(), snow.end());
        welcome.push_back(std::move(all));
        for (const auto& r : rides_) pieces(r.first, r.second, welcome);
        for (const auto& o : orders_) if (o.first > next_) welcome.push_back(numbered(o.first, o.second));
    }
    static void pieces(const std::pair<uint8_t, uint32_t>& whose, const std::vector<Pass>& ride, std::vector<std::vector<uint8_t>>& to) {
        for (size_t i = 0; i < ride.size(); i += piece) {
            std::vector<uint8_t> m = {Piece, whose.first};
            put(m, whose.second, 2);
            for (size_t k = i; k < std::min(i + piece, ride.size()); ++k) pack(m, ride[k]);
            to.push_back(std::move(m));
        }
    }
    std::vector<uint8_t> ending(uint32_t ride, uint32_t count) const {
        std::vector<uint8_t> m = {End, me_};
        put(m, ride, 2);
        put(m, count, 4);
        return m;
    }
    void known(uint8_t who, uint32_t ride) { known_[who] = std::max(known_[who], ride + 1); }
    static std::vector<uint8_t> numbered(uint32_t number, const Due& d) {
        std::vector<uint8_t> m = {Order, d.who};
        put(m, d.ride, 2);
        put(m, number, 4);
        put(m, d.count, 4);
        m.push_back(d.kind);
        return m;
    }
    // Everybody hears it, and so does the sender: they press the same rounded numbers as the others.
    void say(const std::vector<uint8_t>& m) { out.push_back(m); take(m); }
    bool take(const std::vector<uint8_t>& m) {
        const uint8_t* p = m.data() + 2;
        const uint8_t kind = m[0], who = m[1];
        const uint32_t ride = uint32_t(Moment::take(p, 2)) & 0xffff;
        if (kind == Piece) {
            if ((m.size() - 4) % passSize) return false;
            std::vector<Pass>& r = rides_[{who, ride}];
            if (r.size() > 60000) return false;  // nobody's run is 24 km long
            for (const uint8_t* end = m.data() + m.size(); p < end;) r.push_back(unpack(p));
            return true;
        }
        if (kind == End && m.size() == 8) {
            if (host) order(Ride, who, ride, uint32_t(Moment::take(p, 4)));
            return true;
        }
        if (kind == Order && m.size() == 13) {
            const uint32_t number = uint32_t(Moment::take(p, 4)), count = uint32_t(Moment::take(p, 4));
            if (number >= next_) orders_[number] = {*p, who, ride, count};
            return true;
        }
        if (kind == Marks && m.size() > 8) {
            joined_ = m;
            theirs_ = Tracks::tilesIn(m.data() + 8, m.size() - 8);
            return true;
        }
        return false;
    }
    void send() {
        if (mine_.empty()) return;
        std::vector<uint8_t> m = {Piece, me_};
        put(m, ride_, 2);
        for (const Pass& p : mine_) pack(m, p);
        sent_ += uint32_t(mine_.size());
        mine_.clear();
        say(m);
    }
    void order(uint8_t kind, uint8_t who, uint32_t ride, uint32_t count) {
        say(numbered(given_++, {kind, who, ride, count}));
    }
    static void pack(std::vector<uint8_t>& out, const Pass& p) {
        uint8_t b[passSize], *at = b;
        for (double v : {p.x, p.y}) Moment::put(at, Moment::whole(v * 100, 0x7fffff), 3);
        for (double v : {p.vx, p.vy}) Moment::put(at, Moment::whole(v * 100, 0x7fff), 2);
        Moment::put(at, Moment::whole(p.push * 40, 127), 1);
        Moment::put(at, Moment::whole(p.skid * 127, 127), 1);
        Moment::put(at, Moment::whole(p.moved * 1000, 0x7fff), 2);
        out.insert(out.end(), b, b + passSize);
    }
    static Pass unpack(const uint8_t*& at) {
        Pass p;
        for (double* v : {&p.x, &p.y}) *v = std::max(-5000.0, std::min(5000.0, Moment::take(at, 3) / 100.0));
        for (double* v : {&p.vx, &p.vy}) *v = Moment::take(at, 2) / 100.0;
        p.push = Moment::take(at, 1) / 40.0;
        p.skid = std::max(0.0, Moment::take(at, 1) / 127.0);
        p.moved = std::max(0.0, std::min(3.0, Moment::take(at, 2) / 1000.0));
        if (std::hypot(p.vx, p.vy) < 0.1) p.vx = 0.1;  // the direction is all that is lost
        return p;
    }
};

}  // namespace board
