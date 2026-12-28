// Clips: the last seconds of a ride, kept ready so that one press of a button saves them as a video. Here is what has
// nothing of Windows or Unreal in it: which pieces are kept, how the sound lines up with the pictures, and the colours that a
// video wants. ClipWindows.h does the encoding and writes the file. Standard C++17.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

namespace clips {

using Time = int64_t;  // tenths of a microsecond, as Windows counts for video
inline constexpr Time second = 10000000;

// One picture of the video, encoded. All but the whole ones only say what changed since the one before.
struct Packet { std::vector<uint8_t> bytes; Time time = 0; bool whole = false; };
using Kept = std::shared_ptr<const Packet>;

class Pictures {
public:
    // Forgets what is older than `keep`, though never so much that fewer than that are left to play.
    void add(Packet p, Time keep) {
        if (all_.empty() && !p.whole) return;  // nothing to build it on
        all_.push_back(std::make_shared<const Packet>(std::move(p)));
        const size_t from = start(keep);
        all_.erase(all_.begin(), all_.begin() + std::ptrdiff_t(from));
    }
    void clear() { all_.clear(); }
    bool empty() const { return all_.empty(); }
    Time length() const { return all_.empty() ? 0 : all_.back()->time - all_.front()->time; }
    // The last `keep` and up to one whole picture more. They stay good while newer ones are added here.
    std::vector<Kept> last(Time keep) const { return {all_.begin() + std::ptrdiff_t(start(keep)), all_.end()}; }

private:
    size_t start(Time keep) const {
        size_t from = 0;
        for (size_t i = 0; i < all_.size() && all_[i]->time <= all_.back()->time - keep; ++i) if (all_[i]->whole) from = i;
        return from;
    }
    std::deque<Kept> all_;
};

// Two channels. It comes in blocks whose times are only roughly right, so they are laid end to end until they are clearly off.
class Sound {
public:
    explicit Sound(int rate = 48000) : rate_(rate) {}
    int rate() const { return rate_; }
    void add(Time at, std::vector<int16_t> samples, Time keep) {
        const Time end = blocks_.empty() ? at : endOf(blocks_.back());
        if (at < end - slack) return;  // too much has come already
        const Time from = at > end + slack ? at : end;
        if (samples.size() >= 2) blocks_.push_back({from, std::move(samples)});
        while (!blocks_.empty() && endOf(blocks_.front()) < at - keep) blocks_.pop_front();
    }
    void clear() { blocks_.clear(); }
    // From one time to another, with silence where nothing was heard.
    std::vector<int16_t> between(Time from, Time to) const {
        std::vector<int16_t> out(size_t(std::max<Time>(0, frames(to - from))) * 2, 0);
        for (const Block& b : blocks_) {
            const int64_t at = frames(b.at - from) * 2, size = int64_t(b.samples.size());
            const int64_t first = std::max<int64_t>(0, -at), last = std::min(size, int64_t(out.size()) - at);
            for (int64_t i = first; i < last; ++i) out[size_t(at + i)] = b.samples[size_t(i)];
        }
        return out;
    }

private:
    static constexpr Time slack = second * 8 / 100;
    struct Block { Time at; std::vector<int16_t> samples; };
    int64_t frames(Time t) const { return int64_t(std::llround(double(t) * rate_ / double(second))); }
    Time endOf(const Block& b) const { return b.at + Time(b.samples.size() / 2) * second / rate_; }
    int rate_;
    std::deque<Block> blocks_;
};

// The loudspeakers' samples as two channels. Those of the middle and the back go to both sides, the one for the bass is left out.
inline std::vector<int16_t> stereo(const float* samples, int frames, int channels) {
    std::vector<int16_t> out(size_t(frames) * 2);
    const auto put = [](float v) { return int16_t(std::lround(std::max(-1.0f, std::min(1.0f, v)) * 32767)); };
    for (int i = 0; i < frames; ++i) {
        const float* s = samples + size_t(i) * size_t(channels);
        float left = s[0], right = channels > 1 ? s[1] : s[0];
        if (channels >= 6) {
            left += 0.7f * s[2]; right += 0.7f * s[2];
            for (int c = 4; c + 1 < channels; c += 2) { left += 0.7f * s[c]; right += 0.7f * s[c + 1]; }
        }
        out[size_t(i) * 2] = put(left);
        out[size_t(i) * 2 + 1] = put(right);
    }
    return out;
}

// How the graphics lay out a pixel: a byte for each colour, or ten bits.
enum class Pixels { Bgra8, Rgba8, Rgb10, Bgr10 };  // the first one named is in the lowest bits
struct Shot { const uint8_t* data = nullptr; int pitch = 0, width = 0, height = 0; Pixels pixels = Pixels::Bgra8; Time time = 0; };  // pitch: bytes from one row to the next

// The size of the video for a window: the same up to 1920 x 1080 or as many pixels in another shape, and even, as videos have to be.
struct Size { int width = 0, height = 0; };
inline Size sizeFor(int width, int height) {
    const double k = std::min(1.0, std::sqrt(1920.0 * 1080.0 / std::max(1.0, double(width) * height)));
    return {int(width * k) / 2 * 2, int(height * k) / 2 * 2};
}

// Into NV12: how bright each pixel is, then the colour of every two by two. Rec. 709, 16 to 235.
class Painter {
public:
    void paint(const Shot& s, Size to, uint8_t* out, int stride) {
        const size_t w = size_t(to.width);
        for (auto& row : rows_) for (auto& c : row) c.resize(w);
        for (auto& c : means_) c.resize(w / 2);
        for (int y = 0; y < to.height; y += 2) {
            for (int k = 0; k < 2; ++k) { read(s, to, y + k, rows_[k]); light(rows_[k], to.width, out + size_t(y + k) * size_t(stride)); }
            uint8_t* c = out + size_t(to.height) * size_t(stride) + size_t(y / 2) * size_t(stride);
            for (int i = 0; i < 3; ++i) {
                const uint16_t *up = rows_[0][i].data(), *low = rows_[1][i].data();
                uint16_t* mean = means_[i].data();
                for (int x = 0; x < to.width / 2; ++x) mean[x] = uint16_t((up[2 * x] + up[2 * x + 1] + low[2 * x] + low[2 * x + 1] + 2) >> 2);
            }
            const uint16_t *r = means_[0].data(), *g = means_[1].data(), *b = means_[2].data();
            for (int x = 0; x < to.width / 2; ++x) {
                const int u = (-26 * r[x] - 86 * g[x] + 112 * b[x] + 128) >> 8, v = (112 * r[x] - 102 * g[x] - 10 * b[x] + 128) >> 8;
                c[2 * x] = uint8_t(u + 128);
                c[2 * x + 1] = uint8_t(v + 128);
            }
        }
    }

private:
    // Red, green and blue, 0 to 255. In 16 bits the sums below just fit, and the processor does many at a time.
    using Row = std::vector<uint16_t>[3];
    static void light(const Row& row, int width, uint8_t* out) {
        const uint16_t *r = row[0].data(), *g = row[1].data(), *b = row[2].data();
        for (int x = 0; x < width; ++x) out[x] = uint8_t(uint16_t(47 * r[x] + 157 * g[x] + 16 * b[x] + 4224) >> 8);
    }
    static void unpack(const uint32_t* p, int width, Pixels pixels, Row& row) {
        uint16_t *a = row[0].data(), *g = row[1].data(), *b = row[2].data();
        if (pixels == Pixels::Bgra8 || pixels == Pixels::Bgr10) std::swap(a, b);
        if (pixels == Pixels::Bgra8 || pixels == Pixels::Rgba8) for (int x = 0; x < width; ++x) { a[x] = uint16_t(p[x] & 255); g[x] = uint16_t(p[x] >> 8 & 255); b[x] = uint16_t(p[x] >> 16 & 255); }
        else for (int x = 0; x < width; ++x) { a[x] = uint16_t(p[x] >> 2 & 255); g[x] = uint16_t(p[x] >> 12 & 255); b[x] = uint16_t(p[x] >> 22 & 255); }
    }
    void read(const Shot& s, Size to, int y, Row& row) {
        const auto line = [&](int at) { return reinterpret_cast<const uint32_t*>(s.data + size_t(at) * size_t(s.pitch)); };
        if (s.width - to.width < 2 && s.height - to.height < 2) { unpack(line(y), to.width, s.pixels, row); return; }  // an odd last row or column is left out
        // Smaller: each pixel is the mean of those it covers.
        const int top = int(int64_t(y) * s.height / to.height), bottom = std::max(top + 1, int(int64_t(y + 1) * s.height / to.height));
        for (auto& c : wide_) c.resize(size_t(s.width));
        for (auto& c : sum_) c.assign(size_t(s.width), 0);
        for (int from = top; from < bottom; ++from) {
            unpack(line(from), s.width, s.pixels, wide_);
            for (int c = 0; c < 3; ++c) for (int x = 0; x < s.width; ++x) sum_[c][size_t(x)] += wide_[c][size_t(x)];
        }
        for (int c = 0; c < 3; ++c)
            for (int x = 0; x < to.width; ++x) {
                const int left = int(int64_t(x) * s.width / to.width), right = std::max(left + 1, int(int64_t(x + 1) * s.width / to.width));
                int32_t all = 0;
                for (int from = left; from < right; ++from) all += sum_[c][size_t(from)];
                row[c][size_t(x)] = uint16_t(all / ((right - left) * (bottom - top)));
            }
    }
    Row rows_[2], wide_, means_;
    std::vector<int32_t> sum_[3];
};

// What a player needs to know before the first picture (H.264's SPS and PPS), out of a whole one. Empty if it isn't in there.
inline std::vector<uint8_t> header(const std::vector<uint8_t>& bytes) {
    std::vector<uint8_t> out;
    const size_t n = bytes.size();
    const auto mark = [&](size_t i) { while (i + 3 <= n && !(bytes[i] == 0 && bytes[i + 1] == 0 && bytes[i + 2] == 1)) ++i; return i + 3 <= n ? i : n; };
    bool sps = false, pps = false;
    for (size_t i = mark(0); i < n;) {
        const size_t next = mark(i + 3);
        const int kind = i + 3 < n ? bytes[i + 3] & 31 : 0;
        if ((kind == 7 && !sps) || (kind == 8 && !pps)) {
            (kind == 7 ? sps : pps) = true;
            size_t end = next;
            while (end > i + 4 && bytes[end - 1] == 0) --end;  // these belong to the next mark
            out.push_back(0);
            out.insert(out.end(), bytes.begin() + std::ptrdiff_t(i), bytes.begin() + std::ptrdiff_t(end));
        }
        i = next;
    }
    return sps && pps ? out : std::vector<uint8_t>{};
}

}  // namespace clips
