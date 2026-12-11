#pragma once

#include "cg/math/Vec3.h"

namespace cg {

class Texture {
public:
    virtual ~Texture() = default;
    virtual Color sample(double u, double v, const Point3& worldPoint) const = 0;
};

} // namespace cg
