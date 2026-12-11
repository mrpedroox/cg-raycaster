#pragma once

#include "cg/math/Vec3.h"

namespace cg {

struct Ray {
    Point3 origin;
    Vec3   direction; // Pode ser NÃO-unitária no espaço local do objeto!

    constexpr Ray() = default;
    constexpr Ray(const Point3& o, const Vec3& d) : origin(o), direction(d) {}

    constexpr Point3 at(double t) const { return origin + direction * t; }
};

} // namespace cg
