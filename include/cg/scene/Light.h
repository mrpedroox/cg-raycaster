#pragma once

#include "cg/math/Vec3.h"

namespace cg {

struct LightSample {
    Vec3   directionToLight; // Vetor unitário L apontando do hitPoint para a luz
    Color  radiance;         // Intensidade já com atenuação / cutoff do Spot
    double distance{0.0};    // Finita para Point/Spot; +INF para Directional
};

class Light {
public:
    virtual ~Light() = default;
    virtual LightSample sampleLi(const Point3& hitPoint) const = 0;
    virtual const char* typeName() const = 0;
};

} // namespace cg
