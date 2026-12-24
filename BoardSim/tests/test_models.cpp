// Models given from outside the repository. Run from the repository root: it tries the files in BoardSim/data/private that are there.
#include "../core/Models.h"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
using namespace board;

static int failed = 0;
#define CHECK(c, ...) do { bool ok = (c); if (!ok) ++failed; std::printf("%s  ", ok ? "pass" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static std::vector<uint8_t> skinOf(uint32_t bones, float bone) {  // one triangle, half on the body and half on `bone`
    std::vector<uint8_t> d;
    const auto put = [&](const void* p, size_t n) { const uint8_t* b = static_cast<const uint8_t*>(p); d.insert(d.end(), b, b + n); };
    const uint32_t head[] = {3, 3, bones}, order[] = {0, 1, 2};
    put("SKN1", 4);
    put(head, sizeof head);
    for (uint32_t i = 0; i < bones; ++i) { const float ends[] = {0, 0, 0, 1, 0, 0}; put(ends, sizeof ends); }
    for (int i = 0; i < 3; ++i) { const float c[] = {float(i == 1), float(i == 2), 0, 0, 0, 1, i ? 1.f : -0.3f, 0, bone, i ? 0.5f : 0.f}; put(c, sizeof c); }
    put(order, sizeof order);
    return d;
}

int main() {
    {
        Skin s;
        const std::vector<uint8_t> good = skinOf(Skin::BoneCount, 1), few = skinOf(3, 1), far = skinOf(Skin::BoneCount, 40);
        CHECK(!s.read(few.data(), few.size()) && !s.read(far.data(), far.size()) && !s.read(good.data(), good.size() - 1) && s.corners.empty(), "a skin with the wrong bones or length is turned down");
        CHECK(s.read(good.data(), good.size()), "a good one is taken");
        Skin::Pose now[Skin::BoneCount];
        for (auto& p : now) p = {{5, 0, 0}, {5, 2, 0}, {-1, 0, 0}};  // turned a quarter to the right, and twice as long
        Shape m;
        s.draw(m, now, 1, 0.5);
        CHECK(m.vertices.size() == 3 && m.indices.size() == 3 && std::fabs(m.vertices[1].y - 2) < 1e-6 && std::fabs(m.vertices[2].x - 4) < 1e-6 && std::fabs(m.vertices[1].nz - 1) < 1e-6,
            "it turns with its bones and stretches only along them");
        CHECK(std::fabs(m.vertices[0].tone - 0.3f) < 1e-6 && std::fabs(m.vertices[1].tone - 0.5f) < 1e-6, "a tone of its own stays, the others follow the animal");
    }
    int found = 0;
    for (int i = 0; i < Models::count; ++i) {
        std::ifstream in(std::string("BoardSim/data/private/") + Models::files[i], std::ios::binary);
        const std::vector<uint8_t> d{std::istreambuf_iterator<char>(in), {}};
        if (d.empty()) continue;
        ++found;
        CHECK(Models::give(i, d.data(), d.size()), "%s can be used", Models::files[i]);
    }
    std::printf("      %d of %d models are here\n", found, Models::count);
    Course c(CourseId::TreeRun);
    Scenery s(c);
    double most = 1e9;  // the tunnel through the hollow giant: nothing in the way of a rider's head
    const Shape& hollow = s.shapes[Scenery::Hollow];
    for (const auto& v : hollow.vertices) if (v.z > 0.4) most = std::min(most, std::hypot(v.y, v.z - 0.9));
    CHECK(most > 2.1, "the hollow giant is open for %.2f m around", most);
    double top = -9, flat = 9;
    for (const auto& v : s.shapes[Scenery::Stump].vertices) { top = std::max(top, double(v.z)); if (std::hypot(v.x, v.y) < 1.5 && v.z > 0) flat = std::min(flat, double(v.z)); }
    CHECK(top < 1.5 && flat > 1.35, "the great stump is level on top, from %.2f to %.2f m", flat, top);
    std::printf(failed ? "%d failed\n" : "all good\n", failed);
    return failed != 0;
}
