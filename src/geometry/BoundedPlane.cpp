#include "cg/geometry/BoundedPlane.h"

#include <cmath>
#include <stdexcept>
#include <utility>

namespace cg {

namespace {
constexpr double kPlaneEps  = 1e-12;
constexpr double kBoundsPad = 1e-4;
} // namespace

BoundedPlane::BoundedPlane(uint32_t id,
                           std::string name,
                           std::shared_ptr<const Material> material,
                           Shape shape,
                           double param1,
                           double param2,
                           Transform transform)
    : Object3D(id, std::move(name), std::move(material), transform),
      m_shape(shape) {
    if (m_shape == Shape::Rectangle) {
        if (param1 <= 0.0 || param2 <= 0.0) {
            throw std::invalid_argument("BoundedPlane(Rectangle): width e depth devem ser positivos");
        }
        m_width = param1;
        m_depth = param2;
    } else {
        if (param1 <= 0.0 || param2 < 0.0 || param2 >= param1) {
            throw std::invalid_argument("BoundedPlane(Disk): raios invalidos");
        }
        m_radius      = param1;
        m_innerRadius = param2;
    }
}

BoundedPlane BoundedPlane::rectangle(uint32_t id,
                                     std::string name,
                                     std::shared_ptr<const Material> material,
                                     double width,
                                     double depth,
                                     Transform transform) {
    return BoundedPlane(id, std::move(name), std::move(material), Shape::Rectangle, width, depth, transform);
}

BoundedPlane BoundedPlane::disk(uint32_t id,
                                std::string name,
                                std::shared_ptr<const Material> material,
                                double radius,
                                Transform transform,
                                double innerRadius) {
    return BoundedPlane(id, std::move(name), std::move(material), Shape::Disk, radius, innerRadius, transform);
}

bool BoundedPlane::intersectLocal(const Ray& localRay,
                                  double tMin,
                                  double tMax,
                                  HitRecord& localRec) const {
    if (std::abs(localRay.direction.y) < kPlaneEps) {
        return false;
    }

    const double t = -localRay.origin.y / localRay.direction.y;
    if (t < tMin || t > tMax) {
        return false;
    }

    const Point3 hitPoint = localRay.at(t);

    if (m_shape == Shape::Rectangle) {
        const double halfW = 0.5 * m_width;
        const double halfD = 0.5 * m_depth;
        if (std::abs(hitPoint.x) > halfW || std::abs(hitPoint.z) > halfD) {
            return false;
        }
        localRec.u = (hitPoint.x / m_width) + 0.5;
        localRec.v = (hitPoint.z / m_depth) + 0.5;
    } else {
        const double distSq   = hitPoint.x * hitPoint.x + hitPoint.z * hitPoint.z;
        const double maxRadSq = m_radius * m_radius;
        const double minRadSq = m_innerRadius * m_innerRadius;
        if (distSq > maxRadSq || distSq < minRadSq) {
            return false;
        }
        const double diameter = 2.0 * m_radius;
        localRec.u = (hitPoint.x / diameter) + 0.5;
        localRec.v = (hitPoint.z / diameter) + 0.5;
    }

    localRec.t      = t;
    localRec.point  = hitPoint;
    localRec.normal = Vec3(0.0, 1.0, 0.0);
    return true;
}

AABB BoundedPlane::localBounds() const {
    if (m_shape == Shape::Rectangle) {
        const double halfW = 0.5 * m_width;
        const double halfD = 0.5 * m_depth;
        return AABB(
            Point3(-halfW, -kBoundsPad, -halfD),
            Point3( halfW,  kBoundsPad,  halfD)
        );
    }
    return AABB(
        Point3(-m_radius, -kBoundsPad, -m_radius),
        Point3( m_radius,  kBoundsPad,  m_radius)
    );
}

} // namespace cg
