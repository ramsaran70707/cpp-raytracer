# Ray Tracer

A multithreaded **Monte Carlo path tracer** in modern C++17, with **zero dependencies**. It includes a BVH acceleration structure, physically based materials, depth of field, and a PNG encoder written from scratch.

![Spheres scene](docs/spheres.png)
*`spheres` scene: ~480 spheres, 800×450, 128 samples per pixel, about 19s on 2 cores*

![Night scene](docs/night.png)
*`night` scene: lit only by emissive spheres, with a hollow glass sphere, fuzzy metal floor and depth of field*

## Features

- **Path tracing** with an iterative bounce loop and **Russian roulette** termination (unbiased early exit for low-energy paths)
- **Materials**: Lambertian diffuse, metal with adjustable roughness, dielectric glass (Snell's law, total internal reflection, Schlick Fresnel), and emissive area lights
- **BVH acceleration**: top-down median split on the longest centroid axis, stored as a **flat node array** and traversed with an explicit stack instead of recursion
- **Thin-lens camera** with configurable field of view, aperture and focus distance
- **Parallel rendering**: a thread pool pulls tiles from an atomic counter. Each tile has its own seeded **xoshiro256+** RNG, so **output is bit-identical regardless of thread count** (verified by a test)
- **Dependency-free PNG writer**: CRC-32 and Adler-32 are implemented by hand, and image data goes in uncompressed deflate blocks. PPM output is also available.

## Build and run

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j

./build/raytracer --scene spheres -w 1280 -n 256 -o spheres.png
./build/raytracer --scene night   -w 800  -n 600 -d 24 -o night.png
./build/raytracer --help
```

| Option | Default | |
|---|---|---|
| `-s, --scene` | `spheres` | `spheres` or `night` |
| `-w, --width` / `-h, --height` | 800 / 16:9 | Output size |
| `-n, --samples` | 64 | Samples per pixel (more = less noise) |
| `-d, --depth` | 16 | Maximum bounces |
| `-t, --threads` | all cores | Worker threads |
| `-o, --out` | `render.png` | `.png` or `.ppm` |

## Tests

```bash
cd build && ctest --output-on-failure
```

A small built-in test runner (no framework dependency) covers:

- Vector algebra; refraction checked against **Snell's law**; Schlick limits (4% head-on reflectance for glass, a mirror at grazing angles)
- Sphere intersection: front and back faces, normal flipping, and interval clipping
- AABB slab test
- **BVH vs brute force**: 5,000 random rays against 300 random spheres must produce identical hits and distances
- RNG determinism and uniformity
- PNG structure, plus CRC-32 and Adler-32 against known test vectors
- **Rendering with 1 thread and with 4 threads gives byte-identical images**

## Architecture

```
src/
├── math.hpp       # Vec3, Ray, Interval, xoshiro256+ RNG
├── geometry.hpp   # Hit record, AABB, Sphere, BVH, ShapeList
├── material.hpp   # Lambertian, Metal, Dielectric, Emissive
├── renderer.hpp   # Camera, path tracing integrator, tiled thread pool
├── image.hpp      # Image buffer, PPM + PNG encoders
├── scenes.hpp     # built-in scenes
└── main.cpp       # CLI
```

## Ideas for extension

- Triangle meshes (OBJ loading) and Möller–Trumbore intersection
- Surface-area-heuristic (SAH) BVH construction
- Next-event estimation / multiple importance sampling for faster convergence with small lights
- Textures, HDR environment maps, and a denoiser

Inspired by Peter Shirley's *Ray Tracing in One Weekend* series. This project adds the BVH flattening, parallel deterministic rendering, Russian roulette, emissive lights and the PNG encoder.

## License

MIT
