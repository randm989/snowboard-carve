// What is kept for a clip, how its sound lines up, its colours, and the button for it in the menus.
//   BoardSim/check.sh clips
#include "../core/Clips.h"
#include "../core/GameUi.h"
#include <chrono>
#include <cstdio>
using namespace clips;
static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static Packet packet(int i, int fps) { Packet p; p.bytes = {uint8_t(i)}; p.time = Time(i) * second / fps; p.whole = i % fps == 0; return p; }

static uint32_t pixel(Pixels p, uint32_t r, uint32_t g, uint32_t b) {
    switch (p) {
    case Pixels::Bgra8: return b | g << 8 | r << 16 | 255u << 24;
    case Pixels::Rgba8: return r | g << 8 | b << 16 | 255u << 24;
    case Pixels::Rgb10: return r << 2 | g << 12 | b << 22;
    default: return b << 2 | g << 12 | r << 22;
    }
}

int main() {
    {
        Pictures all;
        Packet late = packet(1, 60);
        all.add(late, 5 * second);
        CHECK(all.empty(), "a clip never begins with a picture that only says what changed");
        bool enough = true, whole = true;
        for (int i = 0; i < 60 * 40; ++i) {
            all.add(packet(i, 60), 5 * second);
            if (i > 60 * 6) enough = enough && all.length() >= 5 * second && all.length() <= 6 * second;
            whole = whole && all.last(5 * second).front()->whole;
        }
        CHECK(enough && whole, "the last 5 s are there at any time, and at most a second more");
        const auto cut = all.last(2 * second);
        CHECK(cut.front()->whole && cut.back()->time - cut.front()->time >= 2 * second && cut.back()->time - cut.front()->time <= 3 * second, "a shorter clip out of it");
        for (int i = 60 * 40; i < 60 * 60; ++i) all.add(packet(i, 60), 5 * second);
        CHECK(cut.front()->bytes[0] == uint8_t(cut.front()->time * 60 / second), "a clip being written stays whole while the ride goes on");
    }
    {
        Sound sound(48000);
        // Blocks of 1024 whose times shake by up to 20 ms, and a pause without sound from 2 s to 3 s.
        const auto value = [](int64_t frame) { return int16_t(frame % 30000 + 1); };
        for (int64_t f = 0; f < 48000 * 5; f += 1024) {
            if (f >= 96000 && f < 144000) continue;
            std::vector<int16_t> block;
            for (int64_t i = 0; i < 1024; ++i) { block.push_back(value(f + i)); block.push_back(value(f + i)); }
            sound.add(f * second / 48000 + (f / 1024 % 3 - 1) * second / 50 * (f > 0), std::move(block), 60 * second);
        }
        const auto out = sound.between(second / 2, 4 * second);
        CHECK(out.size() == size_t(3.5 * 48000) * 2, "as much sound as was asked for");
        int breaks = 0;
        for (size_t i = 2; i < out.size(); i += 2) breaks += out[i] != out[i - 2] + 1 && out[i] != 1 && !(out[i] == 0 && out[i - 2] == 0);
        CHECK(breaks == 2, "it only breaks where nothing was heard (%d)", breaks);
        const size_t at = size_t(1.0 * 48000) * 2;
        CHECK(std::abs(out[at] - value(72000)) < 48 * 25, "and stays in step with the pictures (%d ms off)", (out[at] - value(72000)) / 48);
        CHECK(out[size_t(2.0 * 48000) * 2] == 0, "silence in the pause");
        const float six[] = {0.1f, 0.2f, 0.1f, 1.0f, 0, 0.1f};
        const auto two = stereo(six, 1, 6);
        CHECK(std::abs(two[0] - int(0.17 * 32767)) < 3 && std::abs(two[1] - int(0.34 * 32767)) < 3, "six loudspeakers become two");
    }
    {
        bool right = true;
        for (Pixels p : {Pixels::Bgra8, Pixels::Rgba8, Pixels::Rgb10, Pixels::Bgr10})
            for (int large : {1, 3}) {
                const int w = 64 * large, h = 32 * large, pitch = w * 4 + 128;
                std::vector<uint8_t> from(size_t(pitch * h), 0xEE), to(64 * 32 * 3 / 2);
                for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) reinterpret_cast<uint32_t*>(from.data() + y * pitch)[x] = x < w / 2 ? pixel(p, 255, 0, 0) : pixel(p, 255, 255, 255);
                Painter().paint({from.data(), pitch, w, h, p, 0}, {64, 32}, to.data(), 64);
                const uint8_t *light = to.data() + 64 * 20, *color = to.data() + 64 * 32 + 64 * 10;
                right = right && std::abs(light[5] - 63) <= 1 && light[60] == 235 && std::abs(color[4] - 102) <= 1 && color[5] == 240 && color[60] == 128 && color[61] == 128;
            }
        CHECK(right, "red and white come out as Rec. 709 says, from all four kinds of pixel, also made smaller");
        const Size same = sizeFor(1600, 900), odd = sizeFor(1601, 901), large = sizeFor(3840, 2160), half = sizeFor(800, 900), full = sizeFor(1920, 1200), sharp = sizeFor(2880, 1800);
        CHECK(same.width == 1600 && same.height == 900 && odd.width == 1600 && odd.height == 900 && large.width == 1920 && large.height == 1080 && half.width == 800 && full.width == 1920 && full.height == 1200 && sharp.width == 1440 && sharp.height == 900, "sizes of the video");
        std::vector<uint8_t> from(1600 * 900 * 4, 90), to(1600 * 900 * 3 / 2);
        Painter painter;
        const auto began = std::chrono::steady_clock::now();
        for (int i = 0; i < 50; ++i) painter.paint({from.data(), 6400, 1600, 900, Pixels::Rgb10, 0}, {1600, 900}, to.data(), 1600);
        std::printf("      %.2f ms for a picture of 1600 x 900\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() / 50);
    }
    {
        const std::vector<uint8_t> bytes = {0, 0, 0, 1, 9, 16, 0, 0, 0, 1, 0x67, 1, 2, 0, 0, 0, 1, 0x68, 3, 0, 0, 1, 0x65, 7, 7};
        CHECK((header(bytes) == std::vector<uint8_t>{0, 0, 0, 1, 0x67, 1, 2, 0, 0, 0, 1, 0x68, 3}), "what a player needs first is found in a whole picture");
        CHECK(header({0, 0, 1, 0x65, 7}).empty(), "and missed where it is not");
    }
    {
        ui::GameUi game;
        ui::RideView ride;
        ui::MenuInput button, key, none;
        button.pressed = ui::Create; button.hasPad = true;
        key.keys = {"G"};
        CHECK(!game.update(key, ride, 0.02).saveClip, "no button where the host can't save clips");
        game.canClip = true;
        CHECK(game.update(button, ride, 0.02).saveClip && game.update(key, ride, 0.02).saveClip && !game.update(none, ride, 0.02).saveClip, "Create and G save a clip");
        ui::GameUi other;
        other.load("key.4=G\nclip=60\n");
        CHECK(other.settings.keys[4] == "G" && other.settings.keys[int(ui::Action::SaveClip)] == "B" && other.settings.clip == 60, "somebody who uses G for something keeps it");
        other.load("clip=17\n");
        CHECK(other.settings.clip == 60, "a length that is not on offer is passed over");
        ui::GameUi again;
        again.load(other.save());
        CHECK(again.settings.clip == 60, "the length is remembered");
    }
    std::printf(failed ? "%d FAILED\n" : "all good\n", failed);
    return failed != 0;
}
