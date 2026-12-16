#include "cg/geometry/Cylinder.h"

#include <cmath>
#include <stdexcept>
#include <utility>

namespace cg {

namespace {
constexpr double kPi  = 3.14159265358979323846;
constexpr double kEps = 1e-12;
} // namespace

Cylinder::Cylinder(uint32_t id,
                   std::string name,
                   std::shared_ptr<const Material> material,
                   Transform transform,
                   double radius,
                   double height,
                   bool hasBottomCap,
                   bool hasTopCap,
                   double innerRadius)
    : Object3D(id, std::move(name), std::move(material), transform),
      m_radius(radius),
      m_innerRadius(innerRadius),
      m_height(height),
      m_hasBottomCap(hasBottomCap),
      m_hasTopCap(hasTopCap) {
    if (m_radius <= 0.0) {
        throw std::invalid_argument("Cylinder: radius deve ser positivo");
    }
    if (m_height <= 0.0) {
        throw std::invalid_argument("Cylinder: height deve ser positivo");
    }
    if (m_innerRadius < 0.0 || m_innerRadius >= m_radius) {
        throw std::invalid_argument("Cylinder: innerRadius deve estar em [0, radius)");
    }
}

Cylinder Cylinder::solid(uint32_t id,
                         std::string name,
                         std::shared_ptr<const Material> material,
                         Transform transform,
                         double radius,
                         double height) {
    return Cylinder(id, std::move(name), std::move(material), transform, radius, height, true, true, 0.0);
}

Cylinder Cylinder::open(uint32_t id,
                        std::string name,
                        std::shared_ptr<const Material> material,
                        Transform transform,
                        double radius,
                        double height) {
    return Cylinder(id, std::move(name), std::move(material), transform, radius, height, false, false, 0.0);
}

Cylinder Cylinder::hollow(uint32_t id,
                          std::string name,
                          std::shared_ptr<const Material> material,
                          Transform transform,
                          double outerRadius,
                          double innerRadius,
                          double height,
                          bool hasBottomCap,
                          bool hasTopCap) {
    return Cylinder(id,
                    std::move(name),
                    std::move(material),
                    transform,
                    outerRadius,
                    height,
                    hasBottomCap,
                    hasTopCap,
                    innerRadius);
}

void Cylinder::intersectWall(const Ray& localRay,
                             double wallRadius,
                             bool isInnerWall,
                             double yMin,
                             double yMax,
                             double tMin,
                             double& closestT,
                             HitRecord& localRec,
                             bool& hitAnything) const {
    const double ox = localRay.origin.x;
    const double oz = localRay.origin.z;
    const double dx = localRay.direction.x;
    const double dz = localRay.direction.z;

    const double a     = dx * dx + dz * dz;
    if (a <= kEps) {
        return;
    }

    const double halfB = ox * dx + oz * dz;
    const double c     = ox * ox + oz * oz - wallRadius * wallRadius;
    const double discr = halfB * halfB - a * c;

    if (discr < 0.0) {
        return;
    }

    const double sqrtD    = std::sqrt(discr);
    const double invA     = 1.0 / a;
    const double roots[2] = {
        (-halfB - sqrtD) * invA,
        (-halfB + sqrtD) * invA
    };

    for (double t : roots) {
        if (t < tMin || t > closestT) {
            continue;
        }
        const Point3 hitPoint = localRay.at(t);
        if (hitPoint.y < yMin || hitPoint.y > yMax) {
            continue;
        }

        closestT    = t;
        hitAnything = true;

        const double sign = isInnerWall ? -1.0 : 1.0;
        localRec.t        = t;
        localRec.point    = hitPoint;
        localRec.normal   = Vec3(sign * hitPoint.x / wallRadius, 0.0, sign * hitPoint.z / wallRadius);

        const double phi = std::atan2(-hitPoint.z, hitPoint.x) + kPi;
        localRec.u       = phi / (2.0 * kPi);
        localRec.v       = (hitPoint.y - yMin) / m_height;
    }
}

void Cylinder::intersectCap(const Ray& localRay,
                            double capY,
                            double outwardNormalY,
                            double tMin,
                            double& closestT,
                            HitRecord& localRec,
                            bool& hitAnything) const {
    if (std::abs(localRay.direction.y) <= kEps) {
        return;
    }

    const double t = (capY - localRay.origin.y) / localRay.direction.y;
    if (t < tMin || t > closestT) {
        return;
    }

    const Point3 hitPoint = localRay.at(t);
    const double distSq   = hitPoint.x * hitPoint.x + hitPoint.z * hitPoint.z;
    const double maxRadSq = m_radius * m_radius;
    const double minRadSq = m_innerRadius * m_innerRadius;

    if (distSq > maxRadSq || distSq < minRadSq) {
        return;
    }

    closestT          = t;
    hitAnything       = true;
    localRec.t        = t;
    localRec.point    = hitPoint;
    localRec.normal   = Vec3(0.0, outwardNormalY, 0.0);

    const double diameter = 2.0 * m_radius;
    localRec.u            = (hitPoint.x / diameter) + 0.5;
    localRec.v            = (hitPoint.z / diameter) + 0.5;
}

bool Cylinder::intersectLocal(const Ray& localRay,
                              double tMin,
                              double tMax,
                              HitRecord& localRec) const {
    const double halfH       = 0.5 * m_height;
    const double yMin        = -halfH;
    const double yMax        =  halfH;
    double       closestT    = tMax;
    bool         hitAnything = false;

    // Parede lateral externa
    intersectWall(localRay, m_radius, false, yMin, yMax, tMin, closestT, localRec, hitAnything);

    // Parede lateral interna (caso seja cilindro oco com espessura)
    if (m_innerRadius > 0.0) {
        intersectWall(localRay, m_innerRadius, true, yMin, yMax, tMin, closestT, localRec, hitAnything);
    }

    // Tampas inferior e superior
    if (m_hasBottomCap) {
        intersectCap(localRay, yMin, -1.0, tMin, closestT, localRec, hitAnything);
    }
    if (m_hasTopCap) {
        intersectCap(localRay, yMax, 1.0, tMin, closestT, localRec, hitAnything);
    }

    return hitAnything;
}

AABB Cylinder::localBounds() const {
    const double halfH = 0.5 * m_height;
    return AABB(
        Point3(-m_radius, -halfH, -m_radius),
        Point3( m_radius,  halfH,  m_radius)
    );
}

} // namespace cg
