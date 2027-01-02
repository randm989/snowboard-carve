// Models given from outside the repository. Run from the repository root: it tries the files in BoardSim/data/private that are there.
#include "../core/Models.h"
#include "../core/Regulars.h"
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

static std::vector<uint8_t> personOf(uint8_t bone, uint8_t part) {  // the same triangle in every level, held by one bone
    std::vector<uint8_t> d;
    const auto put = [&](const void* p, size_t n) { const uint8_t* b = static_cast<const uint8_t*>(p); d.insert(d.end(), b, b + n); };
    const uint32_t head[] = {3, 3, 3, 3, 3, 3, 3}, order[] = {0, 1, 2};
    put("PER1", 4);
    put(head, sizeof head);
    for (int i = 0; i < 9; ++i) {
        const rider::Person::Corner c{0.1f * float(i % 3 == 1), 0, 1.7f + 0.1f * float(i % 3 == 2), 0, 127, 0, part, {bone, 0, 0}, {255, 0, 0}, 128, 0};
        put(&c, sizeof c);
    }
    for (int i = 0; i < 3; ++i) put(order, sizeof order);
    return d;
}
static Shape drawn(const rider::Outfit& o, int detail) {
    rider::Animator body;
    body.scarf = false;
    Shape m;
    rider::drawRider(m, body, State{}, o, detail);
    return m;
}

int main() {
    {
        using rider::Person;
        rider::Outfit o;
        o.hat = rider::Outfit::Hood; o.hatTone = 0.55; o.self = Person::Isa;
        const Shape made = drawn(o, 2);
        const auto good = personOf(rider::Head, Person::Hat), bone = personOf(200, Person::Hat), part = personOf(rider::Head, 9);
        CHECK(!Person::give(Person::Isa, bone.data(), bone.size()) && !Person::give(Person::Isa, part.data(), part.size()) && !Person::give(Person::Isa, good.data(), good.size() - 1) && !Person::of(Person::Isa), "a person with the wrong bones, parts or length is turned down");
        CHECK(Person::give(Person::Isa, good.data(), good.size()) && Person::of(Person::Isa), "a good one is taken");
        const Shape near = drawn(o, 3), far = drawn(o, 0);
        bool hat = false;
        for (const auto& v : near.vertices) hat |= std::fabs(v.tone - 0.55f) < 1e-6 && std::fabs(v.z - 1.8f) < 1e-3;
        CHECK(hat && near.vertices.size() < made.vertices.size(), "it is drawn on its bones, in the grey of the outfit");
        o.self = -1;
        CHECK(drawn(o, 2).vertices.size() == made.vertices.size() && far.vertices.size() > 9, "others, and those far off, are still made in code");
        Person::forget();
    }
    CHECK(Regulars::named("Rook", Manner::Mellow, 0).outfit.model() == rider::Person::Rook && Regulars::pupil(1).outfit.model() == rider::Person::Child && Regulars::named("Nobody", Manner::Mellow, 0).outfit.self < 0, "those with a name wear their own model, and children a child's");
    CHECK(Regulars::named("Joey", Manner::Learner, 1).outfit.model() == rider::Person::Child, "Joey is a child");
    {   // on skis: they face the way they go, the tips of a wedge come together and don't cross, and nothing is under the snow
        for (const double tall : {1.0, 0.7}) for (const double pizza : {0.0, 1.0}) {
            State s;
            s.heading = {1, 0, 0}; s.up = {0, 0, 1}; s.vel = {5, 0, 0};
            rider::Animator a;
            a.lively = a.scarf = false; a.bodyScale = tall; a.skis.on = true; a.skis.pizza = pizza;
            const State turned = rider::Animator::across(s, a.skis);
            for (int i = 0; i < 60; ++i) a.update(turned, {}, Tuning{}, 1 / 30.0);
            const auto at = [&](const Vec3& p) { return (turned.heading * p.x + cross(turned.up, turned.heading) * p.y + turned.up * p.z) * tall; };
            const auto tip = [&](int foot, double along) { const auto& b = a.pose[size_t(foot)]; return at(b.pos + b.turn * Vec3{0, along, 0}); };
            const double longs = tall < 0.8 ? rider::Animator::Skis::childs : 1;
            const Vec3 l = tip(rider::FootL, 0.9 * longs), r = tip(rider::FootR, 0.9 * longs), tl = tip(rider::FootL, -0.74 * longs), tr = tip(rider::FootR, -0.74 * longs);
            CHECK(l.x > 0.5 * tall && r.x > 0.5 * tall && l.y < r.y && (pizza > 0 ? r.y - l.y < 0.2 && tr.y - tl.y > 0.7 * tall : std::fabs((r.y - l.y) - (tr.y - tl.y)) < 0.05),
                "%s on skis: tips %.2f m apart, tails %.2f m", tall < 0.8 ? "a child" : "a grown-up", r.y - l.y, tr.y - tl.y);
            rider::Outfit o;
            o.tall = tall; o.skis = rider::Outfit::WithPoles;
            Shape m;
            rider::drawRider(m, a, turned, o, 2);
            double low = 1;
            for (const auto& v : m.vertices) low = std::min(low, double(v.z));
            CHECK(low > -0.03, "and nothing of them is under the snow (%.3f m)", low);
        }
    }
    {   // in a chair a child's hips are on the seat like anybody's
        double hips[2];
        for (const int k : {0, 1}) {
            State s;
            s.heading = {1, 0, 0}; s.up = {0, 0, 1}; s.seated = true; s.airborne = true;
            rider::Animator a;
            a.lively = a.scarf = false;
            for (int i = 0; i < 90; ++i) a.update(s, {}, Tuning{}, 1 / 30.0);
            rider::Outfit o;
            o.tall = k ? 0.7 : 1;
            hips[k] = a.pose[rider::Pelvis].pos.z * o.tall + rider::FigurePainter::seated(s, false, o.tall).z;
        }
        CHECK(std::fabs(hips[0] - hips[1]) < 0.06, "a child sits as high in a chair as a grown-up: %.2f and %.2f m above the board", hips[1], hips[0]);
    }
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
    for (int w = 0; w < rider::Person::WhoCount; ++w) {
        const rider::Person* who = rider::Person::of(w);
        if (!who) continue;
        double through = -1;  // how far the boot comes out through its strap
        for (const auto& k : who->level[0].corners) {
            const int e = k.y > 0.025 && k.y < 0.055 ? 0 : k.y >= 0.06 && k.y < 0.09 ? 1 : -1;
            if (k.part != rider::Person::Boot || k.z > 0.28 || e < 0) continue;
            for (int i = 0; i < 5; ++i) {
                const double *p = who->boot.strap[e][i], *q = who->boot.strap[e][i + 1], x = q[0] - p[0], z = q[1] - p[1];
                through = std::max(through, ((std::fabs(k.x) - 0.26 - p[0]) * -z + (k.z - p[1]) * x) / std::hypot(x, z));
            }
        }
        CHECK(through < 0 && through > -0.02, "the strap goes round the boot of model %d, %.1f mm off it", w, -1000 * through);
    }
    Course c(CourseId::TreeRun);
    Scenery s(c);
    double most = 1e9;  // the tunnel through the hollow giant: nothing in the way of a rider's head
    const Shape& hollow = s.shapes[Scenery::Hollow];
    for (const auto& v : hollow.vertices) if (v.z > 0.4) most = std::min(most, std::hypot(v.y, v.z - 0.9));
    CHECK(most > 2.1, "the hollow giant is open for %.2f m around", most);
    double top = -9;
    int level = 0;
    for (const auto& v : s.shapes[Scenery::Stump].vertices) { top = std::max(top, double(v.z)); level += v.nz > 0.99 && std::fabs(v.z - 1.4) < 0.01; }
    CHECK(level > 100 && top < 1.45, "the great stump is level on top, and nothing on it is higher than %.2f m", top);
    std::printf(failed ? "%d failed\n" : "all good\n", failed);
    return failed != 0;
}
