#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace rt {

constexpr double kInf = std::numeric_limits<double>::infinity();
constexpr double kPi = 3.14159265358979323846;

struct Vec3 {
    double x = 0, y = 0, z = 0;

    constexpr Vec3() = default;
    constexpr Vec3(double x_, double y_, double z_) : x(x_), y(y_), z(z_) {}

    constexpr Vec3 operator-() const { return {-x, -y, -z}; }
    constexpr Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3 operator*(const Vec3& o) const { return {x * o.x, y * o.y, z * o.z}; }
    constexpr Vec3 operator*(double s) const { return {x * s, y * s, z * s}; }
    constexpr Vec3 operator/(double s) const { return {x / s, y / s, z / s}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator*=(double s) { x *= s; y *= s; z *= s; return *this; }

    double operator[](int i) const { return i == 0 ? x : (i == 1 ? y : z); }

    constexpr double length_squared() const { return x * x + y * y + z * z; }
    double length() const { return std::sqrt(length_squared()); }
    bool near_zero() const { return std::fabs(x) < 1e-8 && std::fabs(y) < 1e-8 && std::fabs(z) < 1e-8; }
};

constexpr Vec3 operator*(double s, const Vec3& v) { return v * s; }
constexpr double dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline Vec3 normalize(const Vec3& v) { return v / v.length(); }
inline Vec3 reflect(const Vec3& v, const Vec3& n) { return v - 2 * dot(v, n) * n; }
inline Vec3 refract(const Vec3& uv, const Vec3& n, double eta_ratio) {
    double cos_theta = std::min(dot(-uv, n), 1.0);
    Vec3 perp = eta_ratio * (uv + cos_theta * n);
    Vec3 parallel = -std::sqrt(std::fabs(1.0 - perp.length_squared())) * n;
    return perp + parallel;
}

using Color = Vec3;
using Point = Vec3;

struct Ray {
    Point origin;
    Vec3 dir;
    Point at(double t) const { return origin + t * dir; }
};

struct Interval {
    double min = kInf, max = -kInf;
    bool surrounds(double t) const { return min < t && t < max; }
};

// xoshiro256+ : small, fast, high-quality PRNG. One per thread, seeded per tile,
// so renders are deterministic regardless of thread scheduling.
class Rng {
public:
    explicit Rng(uint64_t seed) {
        for (auto& s : s_) {  // splitmix64 to expand the seed
            seed += 0x9E3779B97F4A7C15ULL;
            uint64_t z = seed;
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
            s = z ^ (z >> 31);
        }
    }
    uint64_t next() {
        uint64_t result = s_[0] + s_[3];
        uint64_t t = s_[1] << 17;
        s_[2] ^= s_[0]; s_[3] ^= s_[1]; s_[1] ^= s_[2]; s_[0] ^= s_[3];
        s_[2] ^= t;
        s_[3] = (s_[3] << 45) | (s_[3] >> 19);
        return result;
    }
    double uniform() { return (next() >> 11) * 0x1.0p-53; }  // [0, 1)
    double uniform(double lo, double hi) { return lo + (hi - lo) * uniform(); }

    Vec3 in_unit_sphere() {
        for (;;) {
            Vec3 p{uniform(-1, 1), uniform(-1, 1), uniform(-1, 1)};
            if (p.length_squared() < 1) return p;
        }
    }
    Vec3 unit_vector() { return normalize(in_unit_sphere()); }
    Vec3 in_unit_disk() {
        for (;;) {
            Vec3 p{uniform(-1, 1), uniform(-1, 1), 0};
            if (p.length_squared() < 1) return p;
        }
    }

private:
    uint64_t s_[4];
};

}  // namespace rt
