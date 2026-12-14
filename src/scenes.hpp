#pragma once

#include <string>

#include "renderer.hpp"

namespace rt {

// The classic "many spheres" scene: a field of random small spheres around
// three large ones (glass, diffuse, metal).
inline Scene spheres_scene(uint64_t seed = 42) {
    std::vector<std::shared_ptr<Shape>> objs;
    objs.push_back(std::make_shared<Sphere>(Point{0, -1000, 0}, 1000,
                                            std::make_shared<Lambertian>(Color{0.5, 0.5, 0.5})));
    Rng rng(seed);
    for (int a = -11; a < 11; a++) {
        for (int b = -11; b < 11; b++) {
            double choose = rng.uniform();
            Point c{a + 0.9 * rng.uniform(), 0.2, b + 0.9 * rng.uniform()};
            if ((c - Point{4, 0.2, 0}).length() <= 0.9) continue;
            std::shared_ptr<Material> m;
            if (choose < 0.75) {
                Color albedo = Color{rng.uniform(), rng.uniform(), rng.uniform()} *
                               Color{rng.uniform(), rng.uniform(), rng.uniform()};
                m = std::make_shared<Lambertian>(albedo);
            } else if (choose < 0.92) {
                m = std::make_shared<Metal>(Color{rng.uniform(.5, 1), rng.uniform(.5, 1), rng.uniform(.5, 1)},
                                            rng.uniform(0, 0.4));
            } else {
                m = std::make_shared<Dielectric>(1.5);
            }
            objs.push_back(std::make_shared<Sphere>(c, 0.2, m));
        }
    }
    objs.push_back(std::make_shared<Sphere>(Point{0, 1, 0}, 1.0, std::make_shared<Dielectric>(1.5)));
    objs.push_back(std::make_shared<Sphere>(Point{-4, 1, 0}, 1.0,
                                            std::make_shared<Lambertian>(Color{0.4, 0.2, 0.1})));
    objs.push_back(std::make_shared<Sphere>(Point{4, 1, 0}, 1.0,
                                            std::make_shared<Metal>(Color{0.7, 0.6, 0.5}, 0.0)));
    Scene s;
    s.world = std::make_shared<BVH>(std::move(objs));
    return s;
}

// A dark room lit only by glowing spheres, showing emissive materials.
inline Scene night_scene() {
    std::vector<std::shared_ptr<Shape>> objs;
    auto floor = std::make_shared<Metal>(Color{0.6, 0.6, 0.65}, 0.15);
    objs.push_back(std::make_shared<Sphere>(Point{0, -1000, 0}, 1000, floor));
    objs.push_back(std::make_shared<Sphere>(Point{0, 1, 0}, 1, std::make_shared<Dielectric>(1.5)));
    objs.push_back(std::make_shared<Sphere>(Point{0, 1, 0}, -0.9, std::make_shared<Dielectric>(1.5)));  // hollow glass
    objs.push_back(std::make_shared<Sphere>(Point{-2.2, 0.7, 0.8}, 0.7,
                                            std::make_shared<Lambertian>(Color{0.8, 0.3, 0.3})));
    objs.push_back(std::make_shared<Sphere>(Point{2.2, 0.7, -0.6}, 0.7,
                                            std::make_shared<Metal>(Color{0.9, 0.85, 0.6}, 0.05)));
    objs.push_back(std::make_shared<Sphere>(Point{-1.6, 3.4, 1.2}, 0.9, std::make_shared<Emissive>(Color{10, 7, 3.5})));
    objs.push_back(std::make_shared<Sphere>(Point{2.4, 2.4, 1.6}, 0.45, std::make_shared<Emissive>(Color{3, 7, 18})));
    Scene s;
    s.world = std::make_shared<BVH>(std::move(objs));
    s.camera.look_from = {0, 1.6, 9};
    s.camera.look_at = {0, 1.1, 0};
    s.camera.vfov = 30;
    s.camera.aperture = 0.05;
    s.camera.focus_dist = 9;
    s.background = [](const Ray&) { return Color{0.02, 0.02, 0.04}; };
    return s;
}

inline bool make_scene(const std::string& name, Scene& out) {
    if (name == "spheres") { out = spheres_scene(); return true; }
    if (name == "night") { out = night_scene(); return true; }
    return false;
}

}  // namespace rt
