// A connection between two machines, over messages that may be lost, late or out of order. Some of what it
// carries may go missing, like where a rider is now. The rest arrives whole and in order: it goes in
// numbered pieces, each of which is sent again until the other side has it. All of it shares the same few
// packets, so it works the same over a home network and over Steam. Standard C++17, no engine dependency.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <map>
#include <vector>

namespace board {

using Bytes = std::vector<uint8_t>;

// Whatever takes packets to other machines. An address is any number that means something to it.
class Link {
public:
    static constexpr size_t most = 1150;     // bytes in a packet, so that no network has to cut it up
    static constexpr uint64_t everybody = 0; // whoever is near, for links that can
    virtual ~Link() = default;
    virtual void send(uint64_t to, const Bytes& packet) = 0;
    virtual bool receive(uint64_t& from, Bytes& packet) = 0;  // false when there are no more for now
    virtual void drop(uint64_t) {}                            // nothing more will be said to this one
};

namespace wire {
inline void put(Bytes& out, uint64_t v, int bytes) { for (int i = 0; i < bytes; ++i) out.push_back(uint8_t(v >> (8 * i))); }
// Reads on from `p`, which goes past `end` when there is too little.
struct Reader {
    const uint8_t *p, *end;
    bool good = true;
    uint64_t get(int bytes) {
        if (end - p < bytes) { good = false; p = end; return 0; }
        uint64_t v = 0;
        for (int i = 0; i < bytes; ++i) v |= uint64_t(*p++) << (8 * i);
        return v;
    }
    Bytes take(size_t n) {
        if (size_t(end - p) < n) { good = false; p = end; return {}; }
        const Bytes b(p, p + n);
        p += n;
        return b;
    }
    bool more() const { return good && p < end; }
};
// Snow is mostly untouched, so runs of nothing are told by their length.
inline Bytes squeeze(const Bytes& b) {
    Bytes out;
    put(out, b.size(), 4);
    for (size_t i = 0; i < b.size();) {
        size_t n = 0;
        if (b[i] == 0) {
            while (i + n < b.size() && b[i + n] == 0 && n < 0x7fff) ++n;
            put(out, 0x8000 | n, 2);
        } else {
            while (i + n < b.size() && n < 0x7fff && !(b[i + n] == 0 && (i + n + 1 >= b.size() || b[i + n + 1] == 0))) ++n;
            put(out, n, 2);
            out.insert(out.end(), b.begin() + long(i), b.begin() + long(i + n));
        }
        i += n;
    }
    return out;
}
inline bool unsqueeze(const Bytes& b, Bytes& out, size_t limit) {
    Reader r{b.data(), b.data() + b.size()};
    const size_t size = size_t(r.get(4));
    out.clear();
    if (!r.good || size > limit) return false;
    while (r.more()) {
        const size_t n = size_t(r.get(2)), many = n & 0x7fff;
        if (out.size() + many > size) return false;
        if (n & 0x8000) { out.insert(out.end(), many, uint8_t(0)); continue; }
        const Bytes part = r.take(many);
        out.insert(out.end(), part.begin(), part.end());
    }
    return r.good && out.size() == size;
}
}  // namespace wire

class Wire {
public:
    static constexpr size_t piece = 900;                      // bytes
    static constexpr size_t limit = size_t(64) << 20;         // of one message

    // To arrive for certain and in order.
    void sendSurely(const Bytes& message) {
        size_t at = 0;
        do {
            const size_t n = std::min(piece, message.size() - at);
            Out o;
            o.last = at + n == message.size();
            o.bytes.assign(message.begin() + long(at), message.begin() + long(at + n));
            waiting_.push_back(std::move(o));
            at += n;
        } while (at < message.size());
    }
    // To arrive soon or not at all. At most a few hundred bytes.
    void send(const Bytes& message) { loose_.push_back(message); }

    // What to put in packets now, each after `head`. Call it once a frame or so.
    std::vector<Bytes> packets(const Bytes& head, double now) {
        std::vector<Bytes> all;
        size_t next = 0;  // in waiting_
        int under = 0;    // way there: sent, and not known to have arrived
        const double again = std::max(0.06, 1.3 * trip_ + 3 * uneven_ + 0.02);
        for (;;) {
            Bytes b = head;
            wire::put(b, wanted_, 4);
            uint32_t early = 0;
            for (const auto& e : early_) if (e.first - wanted_ - 1 < 32) early |= 1u << (e.first - wanted_ - 1);
            wire::put(b, early, 4);
            const size_t bare = b.size();
            while (!loose_.empty() && b.size() + loose_.front().size() + 3 <= Link::most) {
                b.push_back(Loose);
                wire::put(b, loose_.front().size(), 2);
                b.insert(b.end(), loose_.front().begin(), loose_.front().end());
                loose_.pop_front();
            }
            if (!loose_.empty() && loose_.front().size() + 3 + bare > Link::most) loose_.pop_front();  // too big ever to go
            // One that is missing holds up only itself. The other side keeps the 32 after it.
            for (; next < waiting_.size() && next < 33 && under < int(room_); ++next) {
                Out& o = waiting_[next];
                if (o.heard) continue;
                if ((o.times && !o.passed && now - o.when < again)) { ++under; continue; }
                if (b.size() + o.bytes.size() + 7 > Link::most) break;
                if (o.times && now - eased_ > trip_) { room_ = std::max(8.0, room_ * 0.8); eased_ = now; }  // the way is crowded
                b.push_back(o.last ? Last : Piece);
                wire::put(b, first_ + uint32_t(next), 4);
                wire::put(b, o.bytes.size(), 2);
                b.insert(b.end(), o.bytes.begin(), o.bytes.end());
                o.when = now;
                o.passed = false;
                ++o.times;
                ++under;
            }
            if (b.size() == bare && (!all.empty() || (!owed_ && now - spoke_ < 0.25))) return all;
            owed_ = false;
            spoke_ = now;
            all.push_back(std::move(b));
        }
    }
    // The rest of a packet, after the head. False for something that makes no sense.
    bool take(const uint8_t* data, size_t size, double now, std::vector<Bytes>& loose, std::vector<Bytes>& sure) {
        wire::Reader r{data, data + size};
        const uint32_t wanted = uint32_t(r.get(4)), early = uint32_t(r.get(4));
        if (!r.good || wanted - first_ > waiting_.size()) return r.good && first_ - wanted < 100000;  // an old one is no harm
        for (; first_ != wanted; ++first_) { arrived(waiting_.front(), now); waiting_.pop_front(); }
        for (int i = 0, last = early ? int(std::floor(std::log2(double(early)))) : -1; i <= last; ++i) {
            if (size_t(i) + 1 >= waiting_.size()) break;
            Out& o = waiting_[size_t(i) + 1];
            if (early >> i & 1) arrived(o, now);
        }
        // One that later ones have overtaken by far is lost.
        int after = 0;
        for (size_t i = std::min(waiting_.size(), size_t(33)); i-- > 0;) {
            if (waiting_[i].heard) ++after;
            else if (after >= 3 && waiting_[i].times == 1 && now - waiting_[i].when > trip_) waiting_[i].passed = true;
        }
        while (r.more()) {
            const uint8_t kind = uint8_t(r.get(1));
            if (kind == Loose) {
                Bytes b = r.take(size_t(r.get(2)));
                if (r.good) loose.push_back(std::move(b));
            } else if (kind == Piece || kind == Last) {
                const uint32_t number = uint32_t(r.get(4));
                Bytes b = r.take(size_t(r.get(2)));
                if (!r.good) return false;
                owed_ = true;
                if (number - wanted_ < 40) early_[number] = {std::move(b), kind == Last};
            } else return false;
        }
        for (auto e = early_.find(wanted_); e != early_.end(); e = early_.find(wanted_)) {
            whole_.insert(whole_.end(), e->second.bytes.begin(), e->second.bytes.end());
            if (whole_.size() > limit) return false;
            if (e->second.last) { sure.push_back(std::move(whole_)); whole_ = {}; }
            early_.erase(e);
            ++wanted_;
        }
        return r.good;
    }
    bool quiet() const { return waiting_.empty(); }  // all that had to arrive has
    double trip() const { return trip_; }            // s there and back
    size_t behind() const { return waiting_.size() * piece; }

private:
    enum Kind : uint8_t { Loose = 1, Piece, Last };
    struct Out { Bytes bytes; bool last = false, heard = false, passed = false; int times = 0; double when = 0; };
    struct In { Bytes bytes; bool last = false; };
    std::deque<Bytes> loose_;
    std::deque<Out> waiting_;       // sent or to be sent, and not known to have arrived
    std::map<uint32_t, In> early_;  // came before the ones they follow
    Bytes whole_;
    uint32_t first_ = 0, wanted_ = 0;
    double room_ = 10;              // pieces under way at once
    double trip_ = 0.15, uneven_ = 0.05, eased_ = -9, spoke_ = -9;
    bool owed_ = false, timed_ = false;

    void arrived(Out& o, double now) {
        if (o.heard) return;
        o.heard = true;
        room_ = std::min(32.0, room_ + 1 / room_ * 2);
        if (o.times != 1) return;  // no telling which one it was
        const double t = std::max(0.0, now - o.when);
        if (!timed_) { trip_ = t; uneven_ = t / 2; timed_ = true; }
        uneven_ += (std::fabs(t - trip_) - uneven_) * 0.25;
        trip_ += (t - trip_) * 0.125;
        o.bytes = {};
    }
};

}  // namespace board
