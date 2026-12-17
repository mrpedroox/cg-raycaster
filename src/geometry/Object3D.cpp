#include "cg/geometry/Object3D.h"

#include <utility>

namespace cg {

Object3D::Object3D(uint32_t id,
                   std::string name,
                   std::shared_ptr<const Material> material,
                   Transform transform)
    : m_id(id),
      m_name(std::move(name)),
      m_material(std::move(material)),
      m_transform(transform) {}

bool Object3D::intersect(const Ray& worldRay, double tMin, double tMax, HitRecord& rec) const {
    const Ray localRay = m_transform.inverseTransformRay(worldRay);

    HitRecord localRec;
    if (!intersectLocal(localRay, tMin, tMax, localRec)) {
        return false;
    }

    rec       = localRec;
    rec.point = m_transform.transformPoint(localRec.point);
    const Vec3 worldNormal = m_transform.transformNormal(localRec.normal);
    rec.setFaceNormal(worldRay, worldNormal);

    if (rec.object == nullptr) {
        rec.object = this;
    }
    if (rec.rootObject == nullptr) {
        rec.rootObject = this;
    }
    if (rec.material == nullptr) {
        rec.material = m_material.get();
    }
    return true;
}

bool Object3D::occluded(const Ray& worldRay, double tMin, double maxDist) const {
    const Ray localRay = m_transform.inverseTransformRay(worldRay);
    return occludedLocal(localRay, tMin, maxDist);
}

bool Object3D::occludedLocal(const Ray& localRay, double tMin, double maxDist) const {
    HitRecord dummy;
    return intersectLocal(localRay, tMin, maxDist, dummy);
}

AABB Object3D::worldBounds() const {
    const AABB local = localBounds();
    if (!local.isValid()) {
        return AABB::empty();
    }

    AABB world = AABB::empty();
    for (int ix = 0; ix < 2; ++ix) {
        for (int iy = 0; iy < 2; ++iy) {
            for (int iz = 0; iz < 2; ++iz) {
                const Point3 corner(
                    ix == 0 ? local.min.x : local.max.x,
                    iy == 0 ? local.min.y : local.max.y,
                    iz == 0 ? local.min.z : local.max.z
                );
                world.expand(m_transform.transformPoint(corner));
            }
        }
    }
    return world;
}

} // namespace cg
