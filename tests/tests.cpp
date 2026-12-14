// Minimal self-contained test runner (no framework dependency).
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "../src/scenes.hpp"

using namespace rt;

static int failures = 0;
static std::vector<std::pair<const char*, std::function<void()>>>& registry() {
    static std::vector<std::pair<const char*, std::function<void()>>> r;
    return r;
}
struct Register {
    Register(const char* name, std::function<void()> fn) { registry().emplace_back(name, std::move(fn)); }
};
#define TEST(name) \
    static void name(); \
    static Register reg_##name(#name, name); \
    static void name()
#define CHECK(cond) \
    do { \
        if (!(cond)) { \
            std::fprintf(stderr, "    FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            failures++; \
        } \
    } while (0)
#define NEAR(a, b) CHECK(std::fabs((a) - (b)) < 1e-9)

TEST(vector_algebra) {
    Vec3 a{1, 2, 3}, b{4, 5, 6};
    NEAR(dot(a, b), 32);
    Vec3 c = cross(a, b);
    NEAR(c.x, -3); NEAR(c.y, 6); NEAR(c.z, -3);
    NEAR(dot(c, a), 0);  // cross product is perpendicular
    NEAR(normalize(Vec3{3, 4, 0}).length(), 1);
    Vec3 r = reflect(Vec3{1, -1, 0}, Vec3{0, 1, 0});
    NEAR(r.x, 1); NEAR(r.y, 1);
}

TEST(refraction_obeys_snell) {
    Vec3 n{0, 1, 0};
    Vec3 in = normalize(Vec3{1, -1, 0});  // 45 degrees
    double eta = 1.0 / 1.5;
    Vec3 out = refract(in, n, eta);
    double sin_in = std::sqrt(1 - std::pow(dot(-in, n), 2));
    double sin_out = std::sqrt(1 - std::pow(dot(-normalize(out), n), 2));
    NEAR(sin_in * 1.0, sin_out * 1.5);
}

TEST(schlick_bounds) {
    NEAR(Dielectric::schlick(1.0, 1.0 / 1.5), 0.04);  // head-on glass reflects ~4%
    CHECK(Dielectric::schlick(0.0, 1.0 / 1.5) > 0.99);  // grazing -> mirror
}

TEST(sphere_intersection) {
    auto m = std::make_shared<Lambertian>(Color{1, 1, 1});
    Sphere s({0, 0, -5}, 1, m);
    Hit h;
    CHECK(s.hit({{0, 0, 0}, {0, 0, -1}}, {0.001, kInf}, h));
    NEAR(h.t, 4);
    CHECK(h.front_face);
    NEAR(h.normal.z, 1);
    CHECK(!s.hit({{0, 0, 0}, {0, 1, 0}}, {0.001, kInf}, h));         // miss
    CHECK(!s.hit({{0, 0, 0}, {0, 0, -1}}, {0.001, 3.0}, h));         // beyond t_max
    CHECK(s.hit({{0, 0, -5}, {0, 0, -1}}, {0.001, kInf}, h));        // from inside
    CHECK(!h.front_face);
    NEAR(h.normal.z, 1);  // flipped to face the ray
}

TEST(aabb_slab_test) {
    AABB box{{-1, -1, -1}, {1, 1, 1}};
    CHECK(box.hit({{0, 0, -5}, {0, 0, 1}}, {0, kInf}));
    CHECK(!box.hit({{0, 5, -5}, {0, 0, 1}}, {0, kInf}));
    CHECK(box.hit({{-5, -5, -5}, {1, 1, 1}}, {0, kInf}));  // diagonal
    CHECK(!box.hit({{0, 0, -5}, {0, 0, 1}}, {0, 3}));       // interval ends before box
}

TEST(bvh_matches_brute_force) {
    Rng rng(7);
    std::vector<std::shared_ptr<Shape>> shapes;
    auto m = std::make_shared<Lambertian>(Color{1, 1, 1});
    for (int i = 0; i < 300; i++)
        shapes.push_back(std::make_shared<Sphere>(
            Point{rng.uniform(-10, 10), rng.uniform(-10, 10), rng.uniform(-10, 10)}, rng.uniform(0.1, 1), m));
    BVH bvh(shapes);
    ShapeList list(shapes);
    CHECK(bvh.node_count() > 100);
    int hits = 0;
    for (int i = 0; i < 5000; i++) {
        Ray r{{rng.uniform(-15, 15), rng.uniform(-15, 15), rng.uniform(-15, 15)}, rng.unit_vector()};
        Hit a, b;
        bool ha = bvh.hit(r, {1e-4, kInf}, a);
        bool hb = list.hit(r, {1e-4, kInf}, b);
        CHECK(ha == hb);
        if (ha && hb) {
            NEAR(a.t, b.t);
            hits++;
        }
    }
    CHECK(hits > 500);  // make sure the test exercises real intersections
}

TEST(rng_is_deterministic_and_uniform) {
    Rng a(123), b(123);
    double sum = 0;
    for (int i = 0; i < 100000; i++) {
        double x = a.uniform();
        CHECK(x == b.uniform());
        CHECK(x >= 0 && x < 1);
        sum += x;
    }
    CHECK(std::fabs(sum / 100000 - 0.5) < 0.01);
}

TEST(png_encoder_structure) {
    NEAR(crc32(reinterpret_cast<const uint8_t*>("123456789"), 9), 0xCBF43926u);
    NEAR(adler32(reinterpret_cast<const uint8_t*>("Wikipedia"), 9), 0x11E60398u);
    Image img(300, 300);  // > 64 KiB of pixel data, forces multiple deflate blocks
    auto png = img.encode_png();
    const uint8_t sig[] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    CHECK(std::memcmp(png.data(), sig, 8) == 0);
    CHECK(std::memcmp(png.data() + 12, "IHDR", 4) == 0);
    CHECK(std::memcmp(png.data() + png.size() - 8, "IEND", 4) == 0);
}

TEST(render_is_deterministic_across_thread_counts) {
    RenderSettings s;
    s.width = 64; s.height = 36; s.samples = 4; s.max_depth = 6; s.tile = 16; s.progress = false;
    Scene a = spheres_scene(), b = spheres_scene();
    s.threads = 1;
    Image one = render(a, s);
    s.threads = 4;
    Image four = render(b, s);
    CHECK(one.rgb == four.rgb);
    long brightness = 0;
    for (auto c : one.rgb) brightness += c;
    CHECK(brightness > 0);  // not a black image
}

int main() {
    for (auto& [name, fn] : registry()) {
        int before = failures;
        fn();
        std::printf("%s %s\n", failures == before ? "  ok  " : "  FAIL", name);
    }
    std::printf("\n%zu tests, %d failed checks\n", registry().size(), failures);
    return failures ? 1 : 0;
}
