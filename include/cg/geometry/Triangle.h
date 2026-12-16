#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include "cg/geometry/Object3D.h"
#include "cg/math/Vec3.h"

namespace cg {

class Triangle : public Object3D {
public:
    using UV = std::array<double, 2>;

    // Triângulo plano com normal geométrica única e UVs padrão (0,0), (1,0), (0,1)
    Triangle(uint32_t id,
             std::string name,
             std::shared_ptr<const Material> material,
             const Point3& v0,
             const Point3& v1,
             const Point3& v2,
             Transform transform = Transform::identity());

    // Triângulo com normais e coordenadas UV por vértice
    Triangle(uint32_t id,
             std::string name,
             std::shared_ptr<const Material> material,
             const Point3& v0,
             const Point3& v1,
             const Point3& v2,
             const Vec3& n0,
             const Vec3& n1,
             const Vec3& n2,
             UV uv0 = {0.0, 0.0},
             UV uv1 = {1.0, 0.0},
             UV uv2 = {0.0, 1.0},
             Transform transform = Transform::identity());

    bool intersectLocal(const Ray& localRay,
                        double tMin,
                        double tMax,
                        HitRecord& localRec) const override;

    AABB        localBounds() const override;
    const char* typeName() const override { return "Triangle"; }

    const Point3& v0() const { return m_v0; }
    const Point3& v1() const { return m_v1; }
    const Point3& v2() const { return m_v2; }

private:
    Point3 m_v0;
    Point3 m_v1;
    Point3 m_v2;
    Vec3   m_n0;
    Vec3   m_n1;
    Vec3   m_n2;
    UV     m_uv0{0.0, 0.0};
    UV     m_uv1{1.0, 0.0};
    UV     m_uv2{0.0, 1.0};
    bool   m_hasVertexNormals{false};
};

} // namespace cg
