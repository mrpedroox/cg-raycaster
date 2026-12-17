#pragma once

#include <memory>
#include <string>
#include "cg/geometry/Object3D.h"

namespace cg {

class Sphere : public Object3D {
public:
    // Esfera completa centrada na origem com raio R (padrão R = 1.0)
    Sphere(uint32_t id,
           std::string name,
           std::shared_ptr<const Material> material,
           Transform transform = Transform::identity(),
           double radius = 1.0);

    // Esfera recortada em Y: y in [yMin, yMax] (permite semiesferas e calotas)
    Sphere(uint32_t id,
           std::string name,
           std::shared_ptr<const Material> material,
           Transform transform,
           double radius,
           double yMin,
           double yMax);

    // Fábrica semântica para semiesfera superior (y in [0, R])
    static Sphere hemisphere(uint32_t id,
                             std::string name,
                             std::shared_ptr<const Material> material,
                             Transform transform = Transform::identity(),
                             double radius = 1.0);

    bool        intersectLocal(const Ray& localRay,
                               double tMin,
                               double tMax,
                               HitRecord& localRec) const override;
    bool        occludedLocal(const Ray& localRay,
                              double tMin,
                              double maxDist) const override;
    AABB        localBounds() const override;
    const char* typeName() const override { return "Sphere"; }

    double radius() const { return m_radius; }
    double yMin() const { return m_yMin; }
    double yMax() const { return m_yMax; }
    bool   isHemisphere() const { return m_yMin > -m_radius || m_yMax < m_radius; }

private:
    static void computeUV(const Vec3& unitNormal, double& u, double& v);

    double m_radius;
    double m_yMin;
    double m_yMax;
};

} // namespace cg
