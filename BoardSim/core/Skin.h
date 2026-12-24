// An animal modelled elsewhere, as one skin over straight bones. Whoever draws it says where each bone is now.
// Units and axes as in Courses.h: it stands at its own origin, facing along x. Standard C++17.
//
// The file ("SKN1") comes from outside this repository, because the models may not be shared here:
// three uint32 (corners, indices, bones), then two points a bone as six floats, ten floats a corner (position, normal,
// tone, two bone numbers, how much the second one counts), and the indices as uint32.
#pragma once
#include "Scenery.h"

namespace board {

struct Skin {
    // Every animal has the same ones, whether or not it uses them all.
    enum Bone { Body, Head, Leg, Ear = Leg + 12, BoneCount = Ear + 2 };  // a leg is thigh, shin and foot. Legs: left hind, left fore, right hind, right fore
    struct Pose { Vec3 from, to, side; };  // the side it turns its right to
    struct Corner { float x, y, z, nx, ny, nz, tone, a, b, share; };
    Vec3 rest[BoneCount][2];
    std::vector<Corner> corners;
    std::vector<uint32_t> indices;

    bool read(const uint8_t* data, size_t size) {
        uint32_t head[4];
        if (size < sizeof head) return false;
        std::memcpy(head, data, sizeof head);
        static_assert(sizeof(Corner) == 40);
        const size_t bones = BoneCount * size_t(24);
        if (std::memcmp(data, "SKN1", 4) != 0 || head[1] > 20000 || head[2] > 120000 || head[2] % 3 != 0 || head[3] != BoneCount
            || size != sizeof head + bones + head[1] * size_t(40) + head[2] * size_t(4)) return false;
        Skin s;
        float ends[BoneCount][2][3];
        std::memcpy(ends, data + sizeof head, bones);
        for (int i = 0; i < BoneCount; ++i) {
            for (int k = 0; k < 2; ++k) s.rest[i][k] = {ends[i][k][0], ends[i][k][1], ends[i][k][2]};
            if (!(length(s.rest[i][1] - s.rest[i][0]) > 1e-3)) return false;
        }
        s.corners.resize(head[1]);
        s.indices.resize(head[2]);
        std::memcpy(s.corners.data(), data + sizeof head + bones, head[1] * size_t(40));
        std::memcpy(s.indices.data(), data + sizeof head + bones + head[1] * size_t(40), head[2] * size_t(4));
        for (const auto i : s.indices) if (size_t(i) >= s.corners.size()) return false;
        for (const Corner& c : s.corners) if (!(c.a >= 0 && c.a < float(BoneCount) && c.b >= 0 && c.b < float(BoneCount))) return false;
        *this = std::move(s);
        return true;
    }

    // Where a point of the standing animal goes with one bone, such as the root of an ear with the head.
    Vec3 carried(const Vec3& point, int bone, const Pose& now, double scale) const { return frame(bone, now, scale).place(point); }

    // Adds it to a mesh. A bone stretches along itself to reach; across, it only grows with `scale`.
    // Tones are times `tone`, but one below zero is its own: -0.36 is 0.36.
    void draw(Shape& mesh, const Pose (&now)[BoneCount], double scale, double tone) const {
        Frame f[BoneCount];
        for (int i = 0; i < BoneCount; ++i) f[i] = frame(i, now[i], scale);
        std::vector<Shape::Vertex> posed;
        posed.reserve(corners.size());
        for (const Corner& c : corners) {
            const Vec3 p{c.x, c.y, c.z}, n{c.nx, c.ny, c.nz};
            const int a = int(c.a), b = int(c.b);
            Vec3 at = f[a].place(p), out = f[a].turn(n);
            if (c.share > 0) {
                at = at + (f[b].place(p) - at) * double(c.share);
                out = out + (f[b].turn(n) - out) * double(c.share);
            }
            out = out * (1 / std::max(1e-9, length(out)));
            posed.push_back({float(at.x), float(at.y), float(at.z), float(out.x), float(out.y), float(out.z), c.tone < 0 ? -c.tone : float(c.tone * tone)});
        }
        for (const auto i : indices) {  // three corners a triangle and none shared, like the rest of what Life draws
            mesh.indices.push_back(unsigned(mesh.vertices.size()));
            mesh.vertices.push_back(posed[i]);
        }
    }

private:
    struct Frame {
        Vec3 from, along, side, up;  // as it stands
        Vec3 at, x, y, z;            // now
        double stretch, scale;
        Vec3 place(const Vec3& p) const { const Vec3 d = p - from; return at + x * (dot(d, along) * stretch) + (y * dot(d, side) + z * dot(d, up)) * scale; }
        Vec3 turn(const Vec3& n) const { return x * dot(n, along) + y * dot(n, side) + z * dot(n, up); }
    };
    Frame frame(int i, const Pose& now, double scale) const {
        Frame b;
        const Vec3 was = rest[i][1] - rest[i][0], is = now.to - now.from;
        b.from = rest[i][0];
        b.at = now.from;
        axes(was, {0, 1, 0}, b.along, b.side, b.up);
        axes(is, now.side, b.x, b.y, b.z);
        b.stretch = length(is) / length(was);
        b.scale = scale;
        return b;
    }
    static void axes(const Vec3& along, const Vec3& side, Vec3& x, Vec3& y, Vec3& z) {
        x = along * (1 / std::max(1e-9, length(along)));
        y = side - x * dot(side, x);
        y = y * (1 / std::max(1e-9, length(y)));
        z = cross(x, y);
    }
};

}  // namespace board
