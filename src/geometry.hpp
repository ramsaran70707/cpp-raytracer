#pragma once

#include <algorithm>
#include <memory>
#include <vector>

#include "math.hpp"

namespace rt {

class Material;

struct Hit {
    Point p;
    Vec3 normal;  // always faces against the incoming ray
    double t = 0;
    bool front_face = true;
    const Material* material = nullptr;

    void set_face_normal(const Ray& r, const Vec3& outward) {
        front_face = dot(r.dir, outward) < 0;
        normal = front_face ? outward : -outward;
    }
};

struct AABB {
    Point lo{kInf, kInf, kInf}, hi{-kInf, -kInf, -kInf};

    static AABB merge(const AABB& a, const AABB& b) {
        return {{std::min(a.lo.x, b.lo.x), std::min(a.lo.y, b.lo.y), std::min(a.lo.z, b.lo.z)},
                {std::max(a.hi.x, b.hi.x), std::max(a.hi.y, b.hi.y), std::max(a.hi.z, b.hi.z)}};
    }
    Point centroid() const { return (lo + hi) * 0.5; }

    // Slab test (Kay & Kajiya).
    bool hit(const Ray& r, Interval ray_t) const {
        for (int a = 0; a < 3; a++) {
            double inv = 1.0 / r.dir[a];
            double t0 = (lo[a] - r.origin[a]) * inv;
            double t1 = (hi[a] - r.origin[a]) * inv;
            if (inv < 0) std::swap(t0, t1);
            ray_t.min = std::max(t0, ray_t.min);
            ray_t.max = std::min(t1, ray_t.max);
            if (ray_t.max <= ray_t.min) return false;
        }
        return true;
    }
};

class Shape {
public:
    virtual ~Shape() = default;
    virtual bool hit(const Ray& r, Interval ray_t, Hit& rec) const = 0;
    virtual AABB bounds() const = 0;
};

class Sphere final : public Shape {
public:
    Sphere(Point c, double r, std::shared_ptr<Material> m) : center_(c), radius_(r), mat_(std::move(m)) {}

    bool hit(const Ray& r, Interval ray_t, Hit& rec) const override {
        Vec3 oc = center_ - r.origin;
        double a = r.dir.length_squared();
        double h = dot(r.dir, oc);
        double c = oc.length_squared() - radius_ * radius_;
        double disc = h * h - a * c;
        if (disc < 0) return false;
        double sq = std::sqrt(disc);
        double root = (h - sq) / a;
        if (!ray_t.surrounds(root)) {
            root = (h + sq) / a;
            if (!ray_t.surrounds(root)) return false;
        }
        rec.t = root;
        rec.p = r.at(root);
        rec.set_face_normal(r, (rec.p - center_) / radius_);
        rec.material = mat_.get();
        return true;
    }

    AABB bounds() const override {
        Vec3 rv{radius_, radius_, radius_};
        return {center_ - rv, center_ + rv};
    }

private:
    Point center_;
    double radius_;
    std::shared_ptr<Material> mat_;
};

// Bounding volume hierarchy, built top-down by splitting on the longest axis
// at the centroid median. Nodes live in a flat vector for cache locality.
class BVH final : public Shape {
public:
    explicit BVH(std::vector<std::shared_ptr<Shape>> shapes) : shapes_(std::move(shapes)) {
        if (!shapes_.empty()) build(0, shapes_.size());
    }

    bool hit(const Ray& r, Interval ray_t, Hit& rec) const override {
        if (nodes_.empty()) return false;
        // Iterative traversal with an explicit stack avoids recursion overhead.
        int stack[64];
        int sp = 0;
        stack[sp++] = 0;
        bool any = false;
        while (sp) {
            const Node& n = nodes_[stack[--sp]];
            if (!n.box.hit(r, ray_t)) continue;
            if (n.count) {
                for (int i = 0; i < n.count; i++) {
                    if (shapes_[n.first + i]->hit(r, ray_t, rec)) {
                        any = true;
                        ray_t.max = rec.t;
                    }
                }
            } else {
                stack[sp++] = n.left;
                stack[sp++] = n.right;
            }
        }
        return any;
    }

    AABB bounds() const override { return nodes_.empty() ? AABB{} : nodes_[0].box; }
    size_t node_count() const { return nodes_.size(); }

private:
    struct Node {
        AABB box;
        int left = -1, right = -1;  // children (internal nodes)
        int first = 0, count = 0;   // shape range (leaves)
    };

    int build(size_t lo, size_t hi) {
        int idx = static_cast<int>(nodes_.size());
        nodes_.push_back({});
        AABB box, cbox;
        for (size_t i = lo; i < hi; i++) {
            AABB b = shapes_[i]->bounds();
            box = AABB::merge(box, b);
            Point c = b.centroid();
            cbox = AABB::merge(cbox, {c, c});
        }
        nodes_[idx].box = box;
        size_t n = hi - lo;
        if (n <= 2) {
            nodes_[idx].first = static_cast<int>(lo);
            nodes_[idx].count = static_cast<int>(n);
            return idx;
        }
        Vec3 ext = cbox.hi - cbox.lo;
        int axis = ext.x > ext.y && ext.x > ext.z ? 0 : (ext.y > ext.z ? 1 : 2);
        size_t mid = lo + n / 2;
        std::nth_element(shapes_.begin() + lo, shapes_.begin() + mid, shapes_.begin() + hi,
                         [axis](const auto& a, const auto& b) {
                             return a->bounds().centroid()[axis] < b->bounds().centroid()[axis];
                         });
        int l = build(lo, mid);
        int r = build(mid, hi);
        nodes_[idx].left = l;
        nodes_[idx].right = r;
        return idx;
    }

    std::vector<std::shared_ptr<Shape>> shapes_;
    std::vector<Node> nodes_;
};

// Brute-force list; kept as a reference implementation for testing the BVH.
class ShapeList final : public Shape {
public:
    explicit ShapeList(std::vector<std::shared_ptr<Shape>> s) : shapes_(std::move(s)) {}
    bool hit(const Ray& r, Interval ray_t, Hit& rec) const override {
        bool any = false;
        for (const auto& s : shapes_) {
            if (s->hit(r, ray_t, rec)) {
                any = true;
                ray_t.max = rec.t;
            }
        }
        return any;
    }
    AABB bounds() const override {
        AABB b;
        for (const auto& s : shapes_) b = AABB::merge(b, s->bounds());
        return b;
    }

private:
    std::vector<std::shared_ptr<Shape>> shapes_;
};

}  // namespace rt
