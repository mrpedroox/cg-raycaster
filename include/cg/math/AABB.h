#pragma once

#include <algorithm>
#include <cmath>
#include "cg/geometry/Ray.h"
#include "cg/math/MathUtils.h"
#include "cg/math/Vec3.h"

namespace cg {

struct RayAccel {
    Point3 origin;
    double invDir[3]{0.0, 0.0, 0.0};
    bool   parallel[3]{false, false, false};

    explicit RayAccel(const Ray& r) : origin(r.origin) {
        for (std::size_t axis = 0; axis < 3; ++axis) {
            const double d = r.direction[axis];
            if (std::abs(d) < 1e-12) {
                parallel[axis] = true;
                invDir[axis]   = 0.0;
            } else {
                parallel[axis] = false;
                invDir[axis]   = 1.0 / d;
            }
        }
    }
};

struct AABB {
    Point3 min{INF, INF, INF};
    Point3 max{-INF, -INF, -INF};

    constexpr AABB() = default;
    constexpr AABB(const Point3& min_, const Point3& max_) : min(min_), max(max_) {}

    static constexpr AABB empty() { return AABB(); }

    bool isValid() const {
        return min.x <= max.x && min.y <= max.y && min.z <= max.z;
    }

    void expand(const Point3& p) {
        min.x = std::min(min.x, p.x);
        min.y = std::min(min.y, p.y);
        min.z = std::min(min.z, p.z);
        max.x = std::max(max.x, p.x);
        max.y = std::max(max.y, p.y);
        max.z = std::max(max.z, p.z);
    }

    void expand(const AABB& other) {
        if (!other.isValid()) {
            return;
        }
        expand(other.min);
        expand(other.max);
    }

    bool isStrictlyInFirstOctant() const {
        return isValid() && min.x > 0.0 && min.y > 0.0 && min.z > 0.0;
    }

    bool hit(const RayAccel& ra, double tMin, double tMax, double* outTEntry = nullptr) const {
        if (!isValid()) {
            return false;
        }
        for (std::size_t axis = 0; axis < 3; ++axis) {
            const double o = ra.origin[axis];
            if (ra.parallel[axis]) {
                if (o < min[axis] || o > max[axis]) {
                    return false;
                }
                continue;
            }
            const double invD = ra.invDir[axis];
            double t0 = (min[axis] - o) * invD;
            double t1 = (max[axis] - o) * invD;
            if (invD < 0.0) {
                std::swap(t0, t1);
            }
            tMin = t0 > tMin ? t0 : tMin;
            tMax = t1 < tMax ? t1 : tMax;
            if (tMax < tMin) {
                return false;
            }
        }
        if (outTEntry != nullptr) {
            *outTEntry = tMin;
        }
        return true;
    }

    bool hit(const Ray& ray, double tMin, double tMax) const {
        if (!isValid()) {
            return false;
        }
        for (std::size_t axis = 0; axis < 3; ++axis) {
            const double d = ray.direction[axis];
            const double o = ray.origin[axis];
            if (std::abs(d) < 1e-12) {
                if (o < min[axis] || o > max[axis]) {
                    return false;
                }
                continue;
            }
            const double invD = 1.0 / d;
            double t0 = (min[axis] - o) * invD;
            double t1 = (max[axis] - o) * invD;
            if (invD < 0.0) {
                std::swap(t0, t1);
            }
            tMin = t0 > tMin ? t0 : tMin;
            tMax = t1 < tMax ? t1 : tMax;
            if (tMax < tMin) {
                return false;
            }
        }
        return true;
    }
};

} // namespace cg
