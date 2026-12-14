#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "scenes.hpp"

namespace {

void usage() {
    std::puts(
        "raytracer: a multithreaded path tracer\n\n"
        "usage: raytracer [options]\n"
        "  -s, --scene NAME     spheres | night        (default: spheres)\n"
        "  -w, --width N        image width            (default: 800)\n"
        "  -h, --height N       image height           (default: width * 9/16)\n"
        "  -n, --samples N      samples per pixel      (default: 64)\n"
        "  -d, --depth N        max bounces            (default: 16)\n"
        "  -t, --threads N      worker threads         (default: all cores)\n"
        "      --seed N         RNG seed               (default: 1)\n"
        "  -o, --out FILE       .png or .ppm           (default: render.png)\n"
        "  -q, --quiet          no progress output");
}

bool ends_with(const std::string& s, const std::string& suffix) {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

}  // namespace

int main(int argc, char** argv) {
    rt::RenderSettings cfg;
    std::string scene_name = "spheres", out = "render.png";
    bool height_set = false;

    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&]() -> const char* {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "missing value for %s\n", a.c_str());
                std::exit(2);
            }
            return argv[++i];
        };
        auto num = [&]() {
            const char* v = next();
            char* end = nullptr;
            long n = std::strtol(v, &end, 10);
            if (*end || n <= 0) {
                std::fprintf(stderr, "%s expects a positive integer, got '%s'\n", a.c_str(), v);
                std::exit(2);
            }
            return static_cast<int>(n);
        };
        if (a == "-s" || a == "--scene") scene_name = next();
        else if (a == "-w" || a == "--width") cfg.width = num();
        else if (a == "-h" || a == "--height") { cfg.height = num(); height_set = true; }
        else if (a == "-n" || a == "--samples") cfg.samples = num();
        else if (a == "-d" || a == "--depth") cfg.max_depth = num();
        else if (a == "-t" || a == "--threads") cfg.threads = static_cast<unsigned>(num());
        else if (a == "--seed") cfg.seed = static_cast<uint64_t>(num());
        else if (a == "-o" || a == "--out") out = next();
        else if (a == "-q" || a == "--quiet") cfg.progress = false;
        else if (a == "--help") { usage(); return 0; }
        else { std::fprintf(stderr, "unknown option %s\n\n", a.c_str()); usage(); return 2; }
    }
    if (!height_set) cfg.height = std::max(1, cfg.width * 9 / 16);

    rt::Scene scene;
    if (!rt::make_scene(scene_name, scene)) {
        std::fprintf(stderr, "unknown scene '%s'\n", scene_name.c_str());
        return 2;
    }

    std::fprintf(stderr, "Rendering '%s' at %dx%d, %d spp, %u threads\n", scene_name.c_str(), cfg.width,
                 cfg.height, cfg.samples, cfg.threads);
    auto t0 = std::chrono::steady_clock::now();
    rt::Image img = rt::render(scene, cfg);
    double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

    bool ok = ends_with(out, ".ppm") ? img.write_ppm(out) : img.write_png(out);
    if (!ok) {
        std::fprintf(stderr, "failed to write %s\n", out.c_str());
        return 1;
    }
    double mrays = static_cast<double>(cfg.width) * cfg.height * cfg.samples / secs / 1e6;
    std::fprintf(stderr, "Wrote %s in %.2fs (%.2f M camera rays/s)\n", out.c_str(), secs, mrays);
    return 0;
}
