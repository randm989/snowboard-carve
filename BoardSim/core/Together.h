// Riding together: who is here, which hill they are on, and everything that goes between the machines. One
// player hosts and the others talk only to that one, who passes it all on. Every machine works out its
// own rider and nobody waits for anybody, so a slow connection never slows the player's own board.
// It is made for friends: a machine is believed about its own rider.
//
// The packets go through a Link (Wire.h), which may be a home network or Steam. Standard C++17.
#pragma once
#include "Company.h"
#include "Ghosts.h"
#include "Wire.h"
#include <memory>
#include <string>

namespace board {

class Together {
public:
    enum Stage { Alone, Hosting, Joining, Joined };
    static constexpr int version = 35;     // machines with different ones do not meet. Raise it when the messages or the riding change.
    static constexpr int seats = 8;       // with the host
    static constexpr double patience = 25; // s of silence before somebody is taken to have gone; building a hill can take a few

    struct Person { int id; std::string name; int color = 0; };  // color: their scarf, from Scarves.h, the same on every machine
    struct Near { uint64_t address; std::string name; uint32_t self; double heard; };

    Company company;                      // the friends, to be stepped and drawn
    std::string note;                     // the last thing that happened, for the player to read
    double noted = -99;                   // when, by the clock given to step()
    uint64_t close = 0;                   // who rides on this same computer, by their address (Pair.h), or 0. They are told more often, so that the two halves of a screen agree

    Stage stage() const { return stage_; }
    bool together() const { return stage_ == Hosting || stage_ == Joined; }
    bool guest() const { return stage_ == Joining || stage_ == Joined; }
    int me() const { return me_; }
    const std::vector<Person>& people() const { return people_; }  // everybody, the host first and the player too
    int course() const { return course_; }        // the hill that the host has chosen, from 1; 0 for none yet
    int errand() const { return errand_; }        // and the mission there, by its place in missions(); -1 for none
    // A few bytes about how somebody is getting on in it, for the others. They go out when they change, and always arrive.
    void share(const Bytes& b) {
        if (!together() || b == mine_) return;
        mine_ = b;
        for (auto& p : peers_) if (p.second.in) p.second.wire.sendSurely(shared(b));
    }
    const Bytes& heard() const { return theirs_; }  // the last from somebody else, or empty
    unsigned turn() const { return turn_; }       // goes up when the host chooses, also when it is the same hill
    int round() const { return round_; }          // the host's own count of hills, the same on every machine; it starts again after 255
    const std::vector<Near>& nearby() const { return near_; }
    double trip() const { return stage_ == Joined && !peers_.empty() ? peers_.begin()->second.wire.trip() : 0; }

    // Opens the hill to friends. `standing` is the course that the host is on.
    void host(Link& link, const std::string& name, int number, const Course& standing, double now) {
        leave();
        now_ = now;
        self_ = unlikely(now, 0);
        link_ = &link;
        stage_ = Hosting;
        name_ = clean(name);
        me_ = 0;
        next_ = 1;
        people_ = {{0, name_, 0}};
        choose(number, standing);
    }
    // For the host: everybody goes to this hill, which must be standing here already.
    void choose(int number, const Course& standing, int errand = -1) {
        if (stage_ != Hosting) return;
        course_ = number;
        errand_ = errand;
        print_ = Ghosts::fingerprint(standing);
        fresh(standing.mountain != nullptr);
        for (auto& p : peers_) if (p.second.in) { p.second.wire.sendSurely(hill()); p.second.snow = false; }
    }
    // Asks to join. `stage` says how it goes.
    void join(Link& link, uint64_t address, const std::string& name, double now) {
        leave();
        link_ = &link;
        stage_ = Joining;
        name_ = clean(name);
        started_ = now;
        Peer& p = peers_[address];
        p.visit = unlikely(now, address);
        p.heard = now;
    }
    // One guest goes, and the others are told.
    void part(uint64_t address) { if (stage_ == Hosting) lose(address, " called it a day"); }
    void leave() {
        if (link_) for (auto& p : peers_) { for (int i = 0; i < 3; ++i) link_->send(p.first, head(Bye, p.second.visit)); link_->drop(p.first); }
        link_ = nullptr;
        stage_ = Alone;
        peers_.clear();
        people_.clear();
        company.clear();
        near_.clear();
        snow_.reset();
        course_ = 0;
        errand_ = -1;
        mine_.clear(); theirs_.clear();
        me_ = 0;
        wrongHill_ = false;
    }
    // Looks for hosts on the same network, a few times a second at most. They turn up in nearby().
    void look(Link& link, double now) {
        if (guest()) return;  // a host looks through another link than it hosts on
        if (now - looked_ > 1) { looked_ = now; link.send(Link::everybody, head(Who, 0)); }
        uint64_t from;
        Bytes b;
        while (link.receive(from, b)) {
            wire::Reader r{b.data(), b.data() + b.size()};
            if (open(r) != Here) continue;
            const std::string name = clean(read(r));
            if (!r.good) continue;
            // One host can answer from two addresses, when it is this same machine.
            const auto n = std::find_if(near_.begin(), near_.end(), [&](const Near& a) { return a.self == visit_; });
            if (n == near_.end()) near_.push_back({from, name, visit_, now}); else n->heard = now;
        }
        near_.erase(std::remove_if(near_.begin(), near_.end(), [&](const Near& a) { return now - a.heard > 4; }), near_.end());
    }

    // ---------- the player's own ride ----------

    // The player was put somewhere: the top, a saved spot, beside a friend. Their last ride is over.
    void placed() { voice_.placed(); quick_.placed(); if (snow_) snow_->finish(); }
    // After each step of the ride.
    void ride(const State& s, const Input& in, bool goofy, double now) {
        if (!together()) return;
        const Bytes b = voice_.step(s, in, goofy, now);
        // A guest's own go to the host both ways, who passes these on.
        if (!b.empty()) tell(uint8_t(me_), b, stage_ == Hosting ? close : 0);
        if (snow_) snow_->note(s);
        const auto beside = close ? peers_.find(close) : peers_.end();
        if (beside == peers_.end() || !beside->second.in) return;
        const Bytes q = quick_.step(s, in, goofy, now);
        if (!q.empty()) beside->second.wire.send(loose(uint8_t(me_), q, true));
    }

    // ---------- once a frame, also behind a menu ----------

    // `now` is a clock that never stops, in seconds.
    void step(double now) {
        if (stage_ == Alone) return;
        now_ = now;
        uint64_t from;
        Bytes b;
        while (stage_ != Alone && link_->receive(from, b)) hear(from, b);
        if (stage_ == Alone) return;
        std::vector<uint64_t> gone;
        for (auto& p : peers_) if (now - p.second.heard > (stage_ == Joining ? 12 : patience)) gone.push_back(p.first);
        for (uint64_t g : gone) {
            if (stage_ == Hosting) lose(g, " lost connection");
            else { end(stage_ == Joining ? "No one answered" : "Lost connection to the host"); return; }
        }
        if (stage_ == Joining && now - asked_ > 0.5) {
            asked_ = now;
            Bytes hello = head(Hello, peers_.begin()->second.visit);
            write(hello, name_);
            link_->send(peers_.begin()->first, hello);
        }
        company.alike = people_.size() == 2;
        passSnow();
        for (auto& p : peers_) if (p.second.in) for (const Bytes& out : p.second.wire.packets(head(Data, p.second.visit), now)) link_->send(p.first, out);
    }
    // The snow of finished rides, on the open mountain. When this says so, call press() with nothing else reading the mountain.
    bool snowDue(const Vec3& player, bool riding) const { return snow_ && snow_->due(player, riding); }
    // True when the ground has changed; Tracks::touched has where.
    bool press(Mountain& m, Tracks& tracks, const Vec3& player, bool riding) {
        if (!snow_) return false;
        passSnow();  // whoever comes in with this has the rest of it in their welcome
        const bool any = snow_->press(m, tracks, player, riding);
        const std::vector<Bytes> last = std::move(snow_->out);
        snow_->out.clear();
        for (const Bytes& b : last) for (auto& p : peers_) if (p.second.snow) p.second.wire.sendSurely(snowy(b));
        for (const Bytes& b : snow_->welcome) {
            if (b[0] == SharedSnow::marks) {
                newest_ = asking_.empty() ? 0 : asking_.front();
                if (!asking_.empty()) asking_.pop_front();
            }
            for (auto& p : peers_) if (p.second.id == newest_) { p.second.snow = true; p.second.wire.sendSurely(snowy(b)); }
        }
        snow_->welcome.clear();
        return any;
    }
    // Everybody is on the mountain's snow as the host has it, once it has come.
    bool sharesSnow() const { return snow_ != nullptr; }
    uint32_t pressed() const { return snow_ ? snow_->pressed() : 0; }
    bool settled() const {
        for (const auto& p : peers_) if (!p.second.wire.quiet()) return false;
        return !snow_ || snow_->waiting() == 0;
    }
    // The guest's copy of the hill is not the host's, so the two versions of the game differ.
    bool wrongHill() const { return wrongHill_; }
    // For a guest, once the host's hill stands here.
    void standing(const Course& c) { if (guest()) wrongHill_ = print_ != Ghosts::fingerprint(c); }

    // The player's place among those here, for Company::beside.
    int seat() const { for (size_t i = 0; i < people_.size(); ++i) if (people_[i].id == me_) return int(i); return 0; }
    // The player's own scarf; alone it is always the first.
    int color() const { for (const Person& p : people_) if (p.id == me_) return p.color; return 0; }
    std::string nameOf(int id) const { for (const Person& p : people_) if (p.id == id) return p.name; return ""; }
    // Letters that the menus can draw.
    static std::string clean(const std::string& s) {
        std::string out;
        for (char c : s) if (c >= 32 && c < 127 && c != '[' && c != ']' && out.size() < 24) out += c;  // brackets make a button
        while (!out.empty() && out.back() == ' ') out.pop_back();
        return out.empty() ? "A friend" : out;
    }

private:
    enum Kind : uint8_t { Who = 1, Here, Hello, Welcome, Full, Old, Bye, Data };
    enum Sure : uint8_t { People = 1, Hill, SnowPart, SnowWhole, Shared };
    static constexpr uint16_t mark = 0x4353;
    static constexpr size_t biggest = size_t(64) << 20;

    struct Peer {
        Wire wire;
        uint32_t visit = 0;
        int id = 0;
        bool in = false, snow = false;  // welcomed; and given the snow, so that they get the rest of it
        double heard = 0;
    };

    Link* link_ = nullptr;
    Stage stage_ = Alone;
    std::map<uint64_t, Peer> peers_;  // for a guest, only the host
    std::vector<Person> people_;
    std::vector<Near> near_;
    std::unique_ptr<SharedSnow> snow_;
    std::deque<int> asking_;          // who is waiting for the snow, in order
    int newest_ = 0;
    Voice voice_, quick_{Voice::often};
    std::string name_;
    int me_ = 0, next_ = 1, course_ = 0, errand_ = -1;
    Bytes mine_, theirs_;             // what share() last sent, and what came
    unsigned turn_ = 0;
    uint32_t visits_ = 0, print_ = 0, self_ = 0;
    uint8_t round_ = 0;               // of the hill, so that nothing from the last one is taken for this one
    bool wrongHill_ = false;
    double now_ = 0, started_ = 0, asked_ = -9, looked_ = -9;

    static Bytes head(Kind k, uint32_t visit) { Bytes b; wire::put(b, mark, 2); wire::put(b, version, 2); b.push_back(k); wire::put(b, visit, 4); return b; }
    // A number that is unlikely to come up twice, to tell one visit from another.
    uint32_t unlikely(double now, uint64_t address) { return uint32_t(uint64_t(now * 1e6)) * 2654435761u ^ uint32_t(address * 40503u) ^ ++visits_; }
    static void write(Bytes& b, const std::string& s) { b.push_back(uint8_t(s.size())); b.insert(b.end(), s.begin(), s.end()); }
    static std::string read(wire::Reader& r) { const Bytes b = r.take(size_t(r.get(1))); return std::string(b.begin(), b.end()); }
    uint32_t visit_ = 0;              // of the packet being read
    bool other_ = false;              // it came from another version
    int open(wire::Reader& r) {
        if (r.get(2) != mark) return 0;
        other_ = r.get(2) != version;
        const int kind = int(r.get(1));
        visit_ = uint32_t(r.get(4));
        return !r.good || (other_ && kind > Old) || (other_ && (kind == Welcome || kind == Full)) ? 0 : kind;  // another version may look, ask and be told
    }
    void say(const std::string& words, double linger = 0) { note = words; noted = now_ + linger; }
    void end(const std::string& why, double linger = 0) { leave(); say(why, linger); }

    // A new hill, with no one's tracks shared on it yet.
    void fresh(bool mountain) {
        ++round_;
        ++turn_;
        mine_.clear(); theirs_.clear();
        company.clear();
        asking_.clear();
        newest_ = 0;
        voice_.placed();
        quick_.placed();
        snow_.reset();
        if (mountain) {
            snow_ = std::make_unique<SharedSnow>(uint8_t(me_));
            snow_->host = stage_ == Hosting;
            if (stage_ != Hosting) snow_->join();
            else for (auto& p : peers_) if (p.second.in) greet(p.second.id);
        }
    }
    void greet(int who) { asking_.push_back(who); snow_->invite(); }

    Bytes hill() const {
        Bytes b = {Hill, round_, uint8_t(course_), uint8_t(errand_ + 1), uint8_t(snow_ != nullptr)};
        wire::put(b, print_, 4);
        return b;
    }
    Bytes shared(const Bytes& what) const { Bytes b = {Shared, round_}; b.insert(b.end(), what.begin(), what.end()); return b; }
    Bytes list() const {
        Bytes b = {People, uint8_t(people_.size())};
        for (const Person& p : people_) { b.push_back(uint8_t(p.id)); b.push_back(uint8_t(p.color)); write(b, p.name); }
        return b;
    }
    Bytes snowy(const Bytes& b) const {
        Bytes out = {uint8_t(b[0] == SharedSnow::marks ? SnowWhole : SnowPart), round_};
        const Bytes body = b[0] == SharedSnow::marks ? wire::squeeze(b) : b;
        out.insert(out.end(), body.begin(), body.end());
        return out;
    }
    void passSnow() {
        if (!snow_) return;
        for (const Bytes& b : snow_->out) for (auto& p : peers_) if (p.second.in && (stage_ == Joined || p.second.snow)) p.second.wire.sendSurely(snowy(b));
        snow_->out.clear();
    }
    // `quick`: straight from the same computer, and nobody else's business.
    Bytes loose(uint8_t who, const Bytes& moments, bool quick) const {
        Bytes b = {who, round_, uint8_t(quick)};
        b.insert(b.end(), moments.begin(), moments.end());
        return b;
    }
    // Where somebody is, to everybody but them.
    void tell(uint8_t who, const Bytes& moments, uint64_t but) {
        const Bytes b = loose(who, moments, false);
        for (auto& p : peers_) if (p.second.in && p.first != but) p.second.wire.send(b);
    }
    void lose(uint64_t address, const std::string& how) {
        const auto p = peers_.find(address);
        if (p == peers_.end()) return;
        const int id = p->second.id;
        link_->send(address, head(Bye, p->second.visit));
        link_->drop(address);
        peers_.erase(p);
        say(nameOf(id) + how);
        people_.erase(std::remove_if(people_.begin(), people_.end(), [&](const Person& a) { return a.id == id; }), people_.end());
        company.leave(id);
        if (snow_) snow_->left(uint8_t(id));
        for (auto& q : peers_) q.second.wire.sendSurely(list());
    }

    void hear(uint64_t from, const Bytes& b) {
        wire::Reader r{b.data(), b.data() + b.size()};
        const int kind = open(r);
        const auto known = peers_.find(from);
        if (kind == Who && stage_ == Hosting && int(people_.size()) < seats) {
            Bytes here = head(Here, self_);
            write(here, name_);
            link_->send(from, here);
        } else if (kind == Hello && stage_ == Hosting) {
            if (other_) {
                link_->send(from, head(Old, visit_));
                const std::string who = clean(read(r));
                if (r.good) say(who + " is running a different version of the game", 10);
                return;
            }
            const std::string name = clean(read(r));
            if (!r.good) return;
            if (known != peers_.end() && known->second.visit != visit_) lose(from, " is rejoining");
            if (!peers_.count(from)) {
                if (int(people_.size()) >= seats) { link_->send(from, head(Full, visit_)); return; }
                admit(from, name);
            }
            Bytes welcome = head(Welcome, visit_);
            welcome.push_back(uint8_t(peers_[from].id));
            link_->send(from, welcome);
        } else if (known == peers_.end() || visit_ != known->second.visit) {
            if (kind == Data) link_->send(from, head(Bye, visit_));  // they think they are still here
        } else if (kind == Welcome && stage_ == Joining) {
            const int id = int(r.get(1));
            if (!r.good) return;
            me_ = id;
            stage_ = Joined;
            known->second.in = true;
            known->second.heard = now_;
            voice_ = Voice();
            quick_ = Voice(Voice::often);
        } else if (kind == Full && stage_ == Joining) end("The session is full");
        else if (kind == Old && stage_ == Joining) end("You and the host are running different game versions", 10);
        else if (kind == Bye) {
            if (stage_ == Hosting) lose(from, " called it a day"); else end("The host called it a day");
        } else if (kind == Data && known->second.in) {
            known->second.heard = now_;
            std::vector<Bytes> soon, sure;
            Peer& p = known->second;
            p.wire.take(r.p, size_t(r.end - r.p), now_, soon, sure);
            const int id = p.id;
            for (const Bytes& m : soon) if (m.size() > 3 && m[1] == round_ && m[0] != me_ && (stage_ == Joined || m[0] == id)) {
                const bool quick = m[2] != 0;
                if (quick || stage_ == Joined || from != close) company.receive(m[0], m.data() + 3, m.size() - 3, now_, quick);
                if (stage_ == Hosting && !quick) tell(m[0], Bytes(m.begin() + 3, m.end()), from);
            }
            for (const Bytes& m : sure) if (!obey(m, id)) { if (stage_ == Hosting) lose(from, " sent bad data"); else end("The host sent bad data"); return; }
        }
    }
    void admit(uint64_t address, const std::string& name) {
        while (next_ > 255 || next_ == 0 || std::any_of(people_.begin(), people_.end(), [&](const Person& p) { return p.id == next_; }) || std::count(asking_.begin(), asking_.end(), next_)) next_ = next_ % 255 + 1;
        Peer& p = peers_[address];
        p.visit = visit_;
        p.id = next_++;
        p.in = true;
        p.heard = now_;
        int color = 0;  // the first that nobody wears
        while (color + 1 < scarf::dyes && std::any_of(people_.begin(), people_.end(), [&](const Person& a) { return a.color == color; })) ++color;
        people_.push_back({p.id, name, color});
        company.dye(p.id, color);
        for (auto& q : peers_) q.second.wire.sendSurely(list());
        p.wire.sendSurely(hill());
        if (!mine_.empty()) p.wire.sendSurely(shared(mine_));
        if (snow_) greet(p.id);
        say(name + " joined");
    }
    // What has to arrive. False for something that makes no sense.
    bool obey(const Bytes& m, int from) {
        wire::Reader r{m.data(), m.data() + m.size()};
        const int kind = int(r.get(1));
        if (kind == People && stage_ == Joined) {
            std::vector<Person> now;
            const int many = int(r.get(1));
            for (int i = 0; i < many && r.good; ++i) { const int id = int(r.get(1)), color = int(r.get(1)) % scarf::dyes; now.push_back({id, clean(read(r)), color}); }
            if (!r.good) return false;
            const bool first = people_.empty();
            std::string words;
            const auto in = [](const std::vector<Person>& all, int id) { return std::any_of(all.begin(), all.end(), [&](const Person& p) { return p.id == id; }); };
            for (const Person& p : people_) if (!in(now, p.id)) { words = p.name + " headed out"; company.leave(p.id); }
            for (const Person& p : now) if (!first && !in(people_, p.id)) words = p.name + " joined";
            people_ = std::move(now);
            for (const Person& p : people_) company.dye(p.id, p.color);
            if (first && !people_.empty()) words = "Riding with " + people_.front().name;
            if (!words.empty()) say(words);
            return true;
        }
        if (kind == Hill && stage_ == Joined) {
            const uint8_t round = uint8_t(r.get(1));
            const int number = int(r.get(1)), errand = int(r.get(1)) - 1;
            const bool mountain = r.get(1) != 0;
            const uint32_t print = uint32_t(r.get(4));
            if (!r.good || number < 1 || number > courseCount) return false;
            course_ = number;
            errand_ = errand;
            print_ = print;
            wrongHill_ = false;
            fresh(mountain);
            round_ = round;
            return true;
        }
        if (kind == Shared) {
            const uint8_t round = uint8_t(r.get(1));
            if (!r.good || r.end - r.p > 16) return false;
            if (round == round_) theirs_.assign(r.p, r.end);
            return true;
        }
        if (kind == SnowPart || kind == SnowWhole) {
            const uint8_t round = uint8_t(r.get(1));
            if (round != round_ || !snow_) return true;  // of a hill that has been left
            Bytes b(r.p, r.end);
            if (kind == SnowWhole) { const Bytes tight = std::move(b); if (stage_ != Joined || !wire::unsqueeze(tight, b, biggest)) return false; }
            if (b.size() < 4 || (stage_ == Hosting && b[1] != from)) return false;
            return snow_->receive(b);
        }
        return false;
    }
};

}  // namespace board
