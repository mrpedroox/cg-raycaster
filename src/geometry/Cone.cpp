#include "cg/geometry/Cone.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace cg {

namespace {
constexpr double kPi  = 3.14159265358979323846;
constexpr double kEps = 1e-12;
} // namespace

Cone::Cone(uint32_t id,
           std::string name,
           std::shared_ptr<const Material> material,
           Transform transform,
           double bottomRadius,
           double height,
           bool hasBottomCap)
    : Cone(id, std::move(name), std::move(material), transform, bottomRadius, 0.0, height, hasBottomCap, false) {}

Cone::Cone(uint32_t id,
           std::string name,
           std::shared_ptr<const Material> material,
           Transform transform,
           double bottomRadius,
           double topRadius,
           double height,
           bool hasBottomCap,
           bool hasTopCap)
    : Object3D(id, std::move(name), std::move(material), transform),
      m_bottomRadius(bottomRadius),
      m_topRadius(topRadius),
      m_height(height),
      m_hasBottomCap(hasBottomCap),
      m_hasTopCap(hasTopCap && topRadius > 0.0) {
    if (m_bottomRadius <= 0.0) {
        throw std::invalid_argument("Cone: bottomRadius deve ser positivo");
    }
    if (m_topRadius < 0.0 || m_topRadius >= m_bottomRadius) {
        throw std::invalid_argument("Cone: topRadius deve estar em [0, bottomRadius)");
    }
    if (m_height <= 0.0) {
        throw std::invalid_argument("Cone: height deve ser positivo");
    }
}

Cone Cone::complete(uint32_t id,
                    std::string name,
                    std::shared_ptr<const Material> material,
                    Transform transform,
                    double radius,
                    double height,
                    bool hasBottomCap) {
    return Cone(id, std::move(name), std::move(material), transform, radius, 0.0, height, hasBottomCap, false);
}

Cone Cone::frustum(uint32_t id,
                   std::string name,
                   std::shared_ptr<const Material> material,
                   Transform transform,
                   double bottomRadius,
                   double topRadius,
                   double height,
                   bool hasBottomCap,
                   bool hasTopCap) {
    return Cone(id,
                std::move(name),
                std::move(material),
                transform,
                bottomRadius,
                topRadius,
                height,
                hasBottomCap,
                hasTopCap);
}

void Cone::intersectCap(const Ray& localRay,
                        double capY,
                        double capRadius,
                        double outwardNormalY,
                        double tMin,
                        double& closestT,
                        HitRecord& localRec,
                        bool& hitAnything) const {
    if (capRadius <= 0.0 || std::abs(localRay.direction.y) <= kEps) {
        return;
    }

    const double t = (capY - localRay.origin.y) / localRay.direction.y;
    if (t < tMin || t > closestT) {
        return;
    }

    const Point3 hitPoint = localRay.at(t);
    const double distSq   = hitPoint.x * hitPoint.x + hitPoint.z * hitPoint.z;
    if (distSq > capRadius * capRadius) {
        return;
    }

    closestT          = t;
    hitAnything       = true;
    localRec.t        = t;
    localRec.point    = hitPoint;
    localRec.normal   = Vec3(0.0, outwardNormalY, 0.0);

    const double diameter = 2.0 * capRadius;
    localRec.u            = (hitPoint.x / diameter) + 0.5;
    localRec.v            = (hitPoint.z / diameter) + 0.5;
}

bool Cone::intersectLocal(const Ray& localRay,
                          double tMin,
                          double tMax,
                          HitRecord& localRec) const {
    const double halfH       = 0.5 * m_height;
    const double yMin        = -halfH;
    const double yMax        =  halfH;
    double       closestT    = tMax;
    bool         hitAnything = false;

    // Raio em função de y: r(y) = m_bottomRadius + slope * (y - yMin)
    const double slope = (m_topRadius - m_bottomRadius) / m_height;

    const double ox = localRay.origin.x;
    const double oy = localRay.origin.y;
    const double oz = localRay.origin.z;
    const double dx = localRay.direction.x;
    const double dy = localRay.direction.y;
    const double dz = localRay.direction.z;

    const double alpha = m_bottomRadius + slope * (oy - yMin);
    const double beta  = slope * dy;

    const double a     = dx * dx + dz * dz - beta * beta;
    const double halfB = ox * dx + oz * dz - alpha * beta;
    const double c     = ox * ox + oz * oz - alpha * alpha;

    double candidates[2] = {-1.0, -1.0};
    int    numRoots      = 0;

    if (std::abs(a) <= kEps) {
        // Raio paralelo a uma geratriz do cone: equação degenera em linear (2*halfB*t + c = 0)
        if (std::abs(halfB) > kEps) {
            candidates[numRoots++] = -c / (2.0 * halfB);
        }
    } else {
        const double discr = halfB * halfB - a * c;
        if (discr >= 0.0) {
            const double sqrtD = std::sqrt(discr);
            const double invA  = 1.0 / a;
            candidates[numRoots++] = (-halfB - sqrtD) * invA;
            candidates[numRoots++] = (-halfB + sqrtD) * invA;
        }
    }

    const double invNormScale = 1.0 / std::sqrt(1.0 + slope * slope);

    for (int i = 0; i < numRoots; ++i) {
        const double t = candidates[i];
        if (t < tMin || t > closestT) {
            continue;
        }

        const Point3 hitPoint = localRay.at(t);
        if (hitPoint.y < yMin || hitPoint.y > yMax) {
            continue;
        }

        const double radialDist = std::sqrt(hitPoint.x * hitPoint.x + hitPoint.z * hitPoint.z);

        // Ignora interseção degenerada exatamente no vértice (ápice)
        if (radialDist <= kEps && m_topRadius == 0.0) {
            continue;
        }

        closestT        = t;
        hitAnything     = true;
        localRec.t      = t;
        localRec.point  = hitPoint;
        localRec.normal = Vec3(
            (hitPoint.x / radialDist) * invNormScale,
            -slope * invNormScale,
            (hitPoint.z / radialDist) * invNormScale
        );

        const double phi = std::atan2(-hitPoint.z, hitPoint.x) + kPi;
        localRec.u       = phi / (2.0 * kPi);
        localRec.v       = (hitPoint.y - yMin) / m_height;
    }

    // Tampa inferior (base)
    if (m_hasBottomCap) {
        intersectCap(localRay, yMin, m_bottomRadius, -1.0, tMin, closestT, localRec, hitAnything);
    }

    // Tampa superior (apenas em tronco de cone com topRadius > 0)
    if (m_hasTopCap) {
        intersectCap(localRay, yMax, m_topRadius, 1.0, tMin, closestT, localRec, hitAnything);
    }

    return hitAnything;
}

AABB Cone::localBounds() const {
    const double halfH  = 0.5 * m_height;
    const double maxRad = std::max(m_bottomRadius, m_topRadius);
    return AABB(
        Point3(-maxRad, -halfH, -maxRad),
        Point3( maxRad,  halfH,  maxRad)
    );
}

} // namespace cg
