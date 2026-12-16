#include "cg/geometry/Triangle.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace cg {

namespace {
constexpr double kEpsilon       = 1e-9;
constexpr double kBoundsPadding = 1e-5;
} // namespace

Triangle::Triangle(uint32_t id,
                   std::string name,
                   std::shared_ptr<const Material> material,
                   const Point3& v0,
                   const Point3& v1,
                   const Point3& v2,
                   Transform transform)
    : Object3D(id, std::move(name), std::move(material), transform),
      m_v0(v0),
      m_v1(v1),
      m_v2(v2),
      m_hasVertexNormals(false) {
    const Vec3 geomNormal = cross(m_v1 - m_v0, m_v2 - m_v0).normalized();
    if (geomNormal.lengthSquared() <= 1e-12) {
        throw std::invalid_argument("Triangle: vertices colineares ou degenerados");
    }
    m_n0 = m_n1 = m_n2 = geomNormal;
}

Triangle::Triangle(uint32_t id,
                   std::string name,
                   std::shared_ptr<const Material> material,
                   const Point3& v0,
                   const Point3& v1,
                   const Point3& v2,
                   const Vec3& n0,
                   const Vec3& n1,
                   const Vec3& n2,
                   UV uv0,
                   UV uv1,
                   UV uv2,
                   Transform transform)
    : Object3D(id, std::move(name), std::move(material), transform),
      m_v0(v0),
      m_v1(v1),
      m_v2(v2),
      m_n0(n0.normalized()),
      m_n1(n1.normalized()),
      m_n2(n2.normalized()),
      m_uv0(uv0),
      m_uv1(uv1),
      m_uv2(uv2),
      m_hasVertexNormals(true) {
    const Vec3 geomNormal = cross(m_v1 - m_v0, m_v2 - m_v0).normalized();
    if (geomNormal.lengthSquared() <= 1e-12) {
        throw std::invalid_argument("Triangle: vertices colineares ou degenerados");
    }
}

bool Triangle::intersectLocal(const Ray& localRay,
                              double tMin,
                              double tMax,
                              HitRecord& localRec) const {
    const Vec3   e1  = m_v1 - m_v0;
    const Vec3   e2  = m_v2 - m_v0;
    const Vec3   h   = cross(localRay.direction, e2);
    const double det = dot(e1, h);

    if (std::abs(det) < kEpsilon) {
        return false; // Raio paralelo ao plano do triângulo
    }

    const double invDet = 1.0 / det;
    const Vec3   s      = localRay.origin - m_v0;
    const double u      = invDet * dot(s, h);
    if (u < 0.0 || u > 1.0) {
        return false;
    }

    const Vec3   q = cross(s, e1);
    const double v = invDet * dot(localRay.direction, q);
    if (v < 0.0 || (u + v) > 1.0) {
        return false;
    }

    const double t = invDet * dot(e2, q);
    if (t < tMin || t > tMax) {
        return false;
    }

    const double w = 1.0 - u - v;

    localRec.t     = t;
    localRec.point = localRay.at(t);
    localRec.u     = w * m_uv0[0] + u * m_uv1[0] + v * m_uv2[0];
    localRec.v     = w * m_uv0[1] + u * m_uv1[1] + v * m_uv2[1];

    const Vec3 geomNormal = cross(e1, e2).normalized();
    if (m_hasVertexNormals) {
        Vec3 interp = (m_n0 * w + m_n1 * u + m_n2 * v).normalized();
        if (interp.lengthSquared() <= 1e-12) {
            interp = geomNormal;
        } else if (dot(interp, geomNormal) < 0.0) {
            interp = -interp;
        }
        localRec.normal = interp;
    } else {
        localRec.normal = geomNormal;
    }

    return true;
}

AABB Triangle::localBounds() const {
    const Point3 minPt(
        std::min({m_v0.x, m_v1.x, m_v2.x}) - kBoundsPadding,
        std::min({m_v0.y, m_v1.y, m_v2.y}) - kBoundsPadding,
        std::min({m_v0.z, m_v1.z, m_v2.z}) - kBoundsPadding
    );
    const Point3 maxPt(
        std::max({m_v0.x, m_v1.x, m_v2.x}) + kBoundsPadding,
        std::max({m_v0.y, m_v1.y, m_v2.y}) + kBoundsPadding,
        std::max({m_v0.z, m_v1.z, m_v2.z}) + kBoundsPadding
    );
    return AABB(minPt, maxPt);
}

} // namespace cg
