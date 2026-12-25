// Somebody modelled elsewhere: a whole person in their clothes, over the bones of RiderBones.h, in three levels of detail.
// RiderFigure.h dresses them in the greys of an Outfit and draws them in place of the figure it makes itself.
// Standard C++17, no engine dependency.
//
// The file ("PER1") comes from outside this repository, because the models may not be shared here: a uint32 count of
// levels, two uint32 (corners, indices) for each, the corners of all levels, 24 bytes each as in Corner, and their
// indices as uint32. It stands in the rest pose, in metres.
#pragma once
#include "RiderBones.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace rider {

struct Person {
    // Who there is a model of: the five who talk, then one for each Outfit::Hat in its order, and a child.
    enum Who { Rook, Isa, Bram, Patrol, Sam, Helmet, Beanie, Pompom, Hood, Child, WhoCount };
    enum Part : uint8_t { Jacket, Trousers, Hat, Mitten, Boot, Scarf, Own, PartCount };  // Own is what no outfit changes: skin, hair, lenses
    static constexpr int levels = 3;
    struct Corner {
        float x, y, z;
        int8_t nx, ny, nz;
        uint8_t part, bone[3], share[3];  // shares add up to 255
        uint8_t shade;                    // of Own its tone; else how the cloth is folded, 0 in, 128 flat, 255 out
        uint8_t marks;                    // where an Outfit's pattern can be, the same for all three corners of a triangle. Of Own, the lens of goggles
    };
    static_assert(sizeof(Corner) == 24);
    struct Level {
        std::vector<Corner> corners;
        std::vector<uint32_t> indices;
        std::vector<Vec3> spine;    // for each corner, the middle of the limb it is round
    };
    enum Mark : uint8_t { Band = 1, Shoulder = 2, LeftSleeve = 4 };
    Level level[levels];  // the finest first
    bool scarf = false;   // it has one modelled

    bool read(const uint8_t* data, size_t size) {
        uint32_t head[2 + 2 * levels];
        if (size < sizeof head) return false;
        std::memcpy(head, data, sizeof head);
        if (std::memcmp(data, "PER1", 4) != 0 || head[1] != levels) return false;
        size_t need = sizeof head;
        for (int i = 0; i < levels; ++i) {
            if (head[2 + 2 * i] > 40000 || head[3 + 2 * i] > 60000 || head[3 + 2 * i] % 3 != 0) return false;
            need += head[2 + 2 * i] * sizeof(Corner) + head[3 + 2 * i] * size_t(4);
        }
        if (size != need) return false;
        Person p;
        const uint8_t* at = data + sizeof head;
        for (int i = 0; i < levels; ++i) {
            p.level[i].corners.resize(head[2 + 2 * i]);
            std::memcpy(p.level[i].corners.data(), at, head[2 + 2 * i] * sizeof(Corner));
            at += head[2 + 2 * i] * sizeof(Corner);
        }
        for (int i = 0; i < levels; ++i) {
            p.level[i].indices.resize(head[3 + 2 * i]);
            std::memcpy(p.level[i].indices.data(), at, head[3 + 2 * i] * size_t(4));
            at += head[3 + 2 * i] * size_t(4);
        }
        for (Level& l : p.level) {
            for (const Corner& c : l.corners) {
                if (!(std::fabs(c.x) < 3 && std::fabs(c.y) < 3 && std::fabs(c.z) < 3) || c.part >= PartCount || c.share[0] + c.share[1] + c.share[2] != 255) return false;
                for (const uint8_t b : c.bone) if (b >= BoneCount) return false;
                if (c.part == Scarf) p.scarf = true;
                l.spine.push_back(middle(c));
            }
            for (const auto i : l.indices) if (size_t(i) >= l.corners.size()) return false;
        }
        *this = std::move(p);
        return true;
    }

    static bool give(int who, const uint8_t* data, size_t size) { return who >= 0 && who < WhoCount && all()[who].read(data, size); }
    static const Person* of(int who) { return who >= 0 && who < WhoCount && !all()[who].level[0].indices.empty() ? &all()[who] : nullptr; }
    static void forget() { for (int i = 0; i < WhoCount; ++i) all()[i] = {}; }  // for tests

private:
    static Person* all() { static Person people[WhoCount]; return people; }
    static int after(int bone) {
        switch (bone) {
            case Pelvis: return Spine1; case Spine1: return Spine2; case Spine2: return Spine3; case Spine3: return Neck;
            case UpperArmL: return LowerArmL; case LowerArmL: return HandL; case UpperArmR: return LowerArmR; case LowerArmR: return HandR;
            case ThighL: return CalfL; case CalfL: return FootL; case ThighR: return CalfR; case CalfR: return FootR;
        }
        return -1;
    }
    // Clothes grow away from here with Outfit::broad. Heads, hands and feet stay as they are.
    static Vec3 middle(const Corner& c) {
        const Vec3 p{c.x, c.y, c.z};
        Vec3 m;
        for (int k = 0; k < 3; ++k) {
            const int b = c.bone[k], next = after(b);
            Vec3 on = p;
            if (next >= 0) {
                const Vec3 from = bones[b].rest, way = bones[next].rest - from;
                on = from + way * (dot(p - from, way) / dot(way, way));
            } else if (b == ClavicleL || b == ClavicleR) on = {0, bones[b].rest.y, p.z};
            m = m + on * (c.share[k] / 255.0);
        }
        return m;
    }
};

}  // namespace rider
