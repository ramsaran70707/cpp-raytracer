#pragma once

#include <atomic>
#include <chrono>
#include <cstdio>
#include <functional>
#include <thread>
#include <vector>

#include "image.hpp"
#include "material.hpp"

namespace rt {

struct Camera {
    Point look_from{13, 2, 3};
    Point look_at{0, 0, 0};
    Vec3 up{0, 1, 0};
    double vfov = 20;           // vertical field of view, degrees
    double aperture = 0.1;      // lens diameter; 0 = pinhole (no depth of field)
    double focus_dist = 10;

    // Derived
    Point origin, lower_left;
    Vec3 horizontal, vertical, u, v, w;
    double lens_radius = 0;

    void setup(double aspect) {
        double h = std::tan(vfov * kPi / 180 / 2);
        double vh = 2 * h, vw = aspect * vh;
        w = normalize(look_from - look_at);
        u = normalize(cross(up, w));
        v = cross(w, u);
        origin = look_from;
        horizontal = focus_dist * vw * u;
        vertical = focus_dist * vh * v;
        lower_left = origin - horizontal / 2 - vertical / 2 - focus_dist * w;
        lens_radius = aperture / 2;
    }

    Ray ray(double s, double t, Rng& rng) const {
        Vec3 rd = lens_radius * rng.in_unit_disk();
        Vec3 offset = u * rd.x + v * rd.y;
        return {origin + offset, lower_left + s * horizontal + t * vertical - origin - offset};
    }
};

struct Scene {
    std::shared_ptr<Shape> world;
    Camera camera;
    // Background as a function of ray direction (sky gradient by default).
    std::function<Color(const Ray&)> background = [](const Ray& r) {
        double t = 0.5 * (normalize(r.dir).y + 1.0);
        return (1.0 - t) * Color{1, 1, 1} + t * Color{0.5, 0.7, 1.0};
    };
};

struct RenderSettings {
    int width = 800;
    int height = 450;
    int samples = 64;
    int max_depth = 16;
    unsigned threads = std::thread::hardware_concurrency();
    int tile = 32;
    uint64_t seed = 1;
    bool progress = true;
};

// Iterative path tracer with Russian roulette after a few bounces.
inline Color trace(Ray r, const Scene& scene, int max_depth, Rng& rng) {
    Color radiance{0, 0, 0};
    Color throughput{1, 1, 1};
    for (int depth = 0; depth < max_depth; depth++) {
        Hit h;
        if (!scene.world->hit(r, {1e-4, kInf}, h)) {
            radiance += throughput * scene.background(r);
            break;
        }
        radiance += throughput * h.material->emitted();
        Color att;
        Ray scattered;
        if (!h.material->scatter(r, h, rng, att, scattered)) break;
        throughput = throughput * att;
        if (depth > 3) {  // Russian roulette: unbiased early termination
            double p = std::max({throughput.x, throughput.y, throughput.z});
            if (rng.uniform() > p) break;
            throughput = throughput / p;
        }
        r = scattered;
    }
    return radiance;
}

inline uint8_t to_byte(double c) {
    if (c != c) c = 0;  // NaN guard
    c = std::sqrt(std::clamp(c, 0.0, 1.0));  // gamma 2
    return static_cast<uint8_t>(std::lround(c * 255.0));
}

// Renders with a pool of worker threads that pull tiles from an atomic counter.
// Each tile has its own seeded RNG, so output is identical for any thread count.
inline Image render(Scene& scene, const RenderSettings& s) {
    Image img(s.width, s.height);
    scene.camera.setup(static_cast<double>(s.width) / s.height);

    int tiles_x = (s.width + s.tile - 1) / s.tile;
    int tiles_y = (s.height + s.tile - 1) / s.tile;
    int total = tiles_x * tiles_y;
    std::atomic<int> next{0}, done{0};

    auto worker = [&] {
        for (int t; (t = next.fetch_add(1)) < total;) {
            int tx = t % tiles_x, ty = t / tiles_x;
            Rng rng(s.seed * 0x9E3779B97F4A7C15ULL + static_cast<uint64_t>(t));
            for (int y = ty * s.tile; y < std::min((ty + 1) * s.tile, s.height); y++) {
                for (int x = tx * s.tile; x < std::min((tx + 1) * s.tile, s.width); x++) {
                    Color c{0, 0, 0};
                    for (int k = 0; k < s.samples; k++) {
                        double u = (x + rng.uniform()) / (s.width - 1);
                        double v = (s.height - 1 - y + rng.uniform()) / (s.height - 1);
                        c += trace(scene.camera.ray(u, v, rng), scene, s.max_depth, rng);
                    }
                    c = c / s.samples;
                    img.set(x, y, to_byte(c.x), to_byte(c.y), to_byte(c.z));
                }
            }
            int d = done.fetch_add(1) + 1;
            if (s.progress) std::fprintf(stderr, "\r  tiles %d/%d (%3d%%)", d, total, 100 * d / total);
        }
    };

    unsigned n = std::max(1u, s.threads);
    std::vector<std::thread> pool;
    for (unsigned i = 0; i < n; i++) pool.emplace_back(worker);
    for (auto& th : pool) th.join();
    if (s.progress) std::fprintf(stderr, "\n");
    return img;
}

}  // namespace rt
