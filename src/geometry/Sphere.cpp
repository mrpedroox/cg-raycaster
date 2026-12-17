#include "cg/geometry/Sphere.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace cg {

namespace {
constexpr double kPi = 3.14159265358979323846;
} // namespace

Sphere::Sphere(uint32_t id,
               std::string name,
               std::shared_ptr<const Material> material,
               Transform transform,
               double radius)
    : Sphere(id, std::move(name), std::move(material), transform, radius, -radius, radius) {}

Sphere::Sphere(uint32_t id,
               std::string name,
               std::shared_ptr<const Material> material,
               Transform transform,
               double radius,
               double yMin,
               double yMax)
    : Object3D(id, std::move(name), std::move(material), transform),
      m_radius(radius),
      m_yMin(std::max(-radius, yMin)),
      m_yMax(std::min(radius, yMax)) {
    if (m_radius <= 0.0) {
        throw std::invalid_argument("Sphere: radius deve ser positivo");
    }
    if (m_yMin >= m_yMax) {
        throw std::invalid_argument("Sphere: intervalo [yMin, yMax] invalido");
    }
}

Sphere Sphere::hemisphere(uint32_t id,
                          std::string name,
                          std::shared_ptr<const Material> material,
                          Transform transform,
                          double radius) {
    return Sphere(id, std::move(name), std::move(material), transform, radius, 0.0, radius);
}

void Sphere::computeUV(const Vec3& unitNormal, double& u, double& v) {
    const double clampedY = std::clamp(unitNormal.y, -1.0, 1.0);
    const double theta    = std::acos(-clampedY); // [0, pi] de -Y para +Y
    const double phi      = std::atan2(-unitNormal.z, unitNormal.x) + kPi; // [0, 2pi]

    u = phi / (2.0 * kPi);
    v = theta / kPi;
}

bool Sphere::intersectLocal(const Ray& localRay,
                            double tMin,
                            double tMax,
                            HitRecord& localRec) const {
    
    const Vec3 oc = localRay.origin - Point3(0.0, 0.0, 0.0);
    const double a      = dot(localRay.direction, localRay.direction);
    const double halfB  = dot(oc, localRay.direction);
    const double c      = dot(oc, oc) - m_radius * m_radius;
    const double discr  = halfB * halfB - a * c;

    if (discr < 0.0 || a <= 0.0) {
        return false;
    }

    const double sqrtD = std::sqrt(discr);
    const double invA  = 1.0 / a;

    // Testa primeiro a raiz mais próxima; se estiver fora do intervalo ou recortada em Y,
    // testa a segunda raiz (necessário para interiores e faces internas de semiesferas).
    const double roots[2] = {
        (-halfB - sqrtD) * invA,
        (-halfB + sqrtD) * invA
    };

    for (double t : roots) {
        if (t < tMin || t > tMax) {
            continue;
        }
        const Point3 hitPoint = localRay.at(t);
        if (hitPoint.y < m_yMin || hitPoint.y > m_yMax) {
            continue;
        }

        const Vec3 outwardNormal = (hitPoint - Point3(0.0, 0.0, 0.0)) / m_radius;
        localRec.t      = t;
        localRec.point  = hitPoint;
        localRec.normal = outwardNormal;
        computeUV(outwardNormal, localRec.u, localRec.v);
        return true;
    }

    return false;
}

bool Sphere::occludedLocal(const Ray& localRay,
                           double tMin,
                           double maxDist) const {
    const Vec3   oc    = localRay.origin - Point3(0.0, 0.0, 0.0);
    const double a     = dot(localRay.direction, localRay.direction);
    const double halfB = dot(oc, localRay.direction);
    const double c     = dot(oc, oc) - m_radius * m_radius;
    const double discr = halfB * halfB - a * c;

    if (discr < 0.0 || a <= 0.0) {
        return false;
    }

    const double sqrtD    = std::sqrt(discr);
    const double invA     = 1.0 / a;
    const double roots[2] = {
        (-halfB - sqrtD) * invA,
        (-halfB + sqrtD) * invA
    };

    for (double t : roots) {
        if (t < tMin || t > maxDist) {
            continue;
        }
        const double hitY = localRay.origin.y + t * localRay.direction.y;
        if (hitY >= m_yMin && hitY <= m_yMax) {
            return true;
        }
    }

    return false;
}

AABB Sphere::localBounds() const {
    return AABB(
        Point3(-m_radius, m_yMin, -m_radius),
        Point3( m_radius, m_yMax,  m_radius)
    );
}

} // namespace cg
