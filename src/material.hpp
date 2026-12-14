#pragma once

#include "geometry.hpp"

namespace rt {

class Material {
public:
    virtual ~Material() = default;
    // Returns true and sets attenuation/scattered if the ray continues.
    virtual bool scatter(const Ray& in, const Hit& h, Rng& rng, Color& attenuation, Ray& scattered) const = 0;
    virtual Color emitted() const { return {0, 0, 0}; }
};

// Ideal diffuse surface (cosine-weighted scattering).
class Lambertian final : public Material {
public:
    explicit Lambertian(Color albedo) : albedo_(albedo) {}
    bool scatter(const Ray&, const Hit& h, Rng& rng, Color& att, Ray& out) const override {
        Vec3 dir = h.normal + rng.unit_vector();
        if (dir.near_zero()) dir = h.normal;
        out = {h.p, dir};
        att = albedo_;
        return true;
    }

private:
    Color albedo_;
};

// Reflective surface; `fuzz` in [0,1] blurs the reflection.
class Metal final : public Material {
public:
    Metal(Color albedo, double fuzz) : albedo_(albedo), fuzz_(std::min(fuzz, 1.0)) {}
    bool scatter(const Ray& in, const Hit& h, Rng& rng, Color& att, Ray& out) const override {
        Vec3 reflected = normalize(reflect(in.dir, h.normal)) + fuzz_ * rng.unit_vector();
        out = {h.p, reflected};
        att = albedo_;
        return dot(reflected, h.normal) > 0;
    }

private:
    Color albedo_;
    double fuzz_;
};

// Glass-like material with Snell refraction, total internal reflection and
// Schlick's approximation for Fresnel reflectance.
class Dielectric final : public Material {
public:
    explicit Dielectric(double ior) : ior_(ior) {}
    bool scatter(const Ray& in, const Hit& h, Rng& rng, Color& att, Ray& out) const override {
        att = {1, 1, 1};
        double ri = h.front_face ? 1.0 / ior_ : ior_;
        Vec3 unit = normalize(in.dir);
        double cos_t = std::min(dot(-unit, h.normal), 1.0);
        double sin_t = std::sqrt(1.0 - cos_t * cos_t);
        bool cannot_refract = ri * sin_t > 1.0;
        Vec3 dir = (cannot_refract || schlick(cos_t, ri) > rng.uniform()) ? reflect(unit, h.normal)
                                                                         : refract(unit, h.normal, ri);
        out = {h.p, dir};
        return true;
    }
    static double schlick(double cosine, double ri) {
        double r0 = (1 - ri) / (1 + ri);
        r0 *= r0;
        return r0 + (1 - r0) * std::pow(1 - cosine, 5);
    }

private:
    double ior_;
};

// Area light.
class Emissive final : public Material {
public:
    explicit Emissive(Color c) : color_(c) {}
    bool scatter(const Ray&, const Hit&, Rng&, Color&, Ray&) const override { return false; }
    Color emitted() const override { return color_; }

private:
    Color color_;
};

}  // namespace rt
