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

AABB Object3D::worldBounds() const {
    const AABB local = localBounds();
    if (!local.isValid()) {
        return AABB::empty();
    }

    AABB bounds = AABB::empty();
    for (int i = 0; i < 8; ++i) {
        const Point3 corner(
            (i & 1) ? local.max.x : local.min.x,
            (i & 2) ? local.max.y : local.min.y,
            (i & 4) ? local.max.z : local.min.z
        );
        bounds.expand(m_transform.transformPoint(corner));
    }
    return bounds;
}

bool Object3D::intersect(const Ray& worldRay, double tMin, double tMax, HitRecord& rec) const {
    if (!worldBounds().hit(worldRay, tMin, tMax)) {
        return false;
    }

    // Mantém ||localRay.direction|| sem normalizar para preservar t_local == t_world
    const Ray localRay = m_transform.inverseTransformRay(worldRay);

    HitRecord localRec;
    if (!intersectLocal(localRay, tMin, tMax, localRec)) {
        return false;
    }

    rec       = localRec;
    rec.point = m_transform.transformPoint(localRec.point);

    const Vec3 worldNormal = m_transform.transformNormal(localRec.normal).normalized();
    rec.setFaceNormal(worldRay, worldNormal);

    if (rec.object == nullptr) {
        rec.object = this;
    }
    if (rec.rootObject == nullptr) {
        rec.rootObject = this;
    }
    if (rec.material == nullptr && m_material) {
        rec.material = m_material.get();
    }

    return true;
}


Point3 Object3D::anchorPoint(PivotAnchor anchor) const {
    if (anchor == PivotAnchor::Custom) {
        return m_customPivot;
    }
    if (anchor == PivotAnchor::Center) {
        return worldOrigin();
    }

    const AABB b = worldBounds();
    if (!b.isValid()) {
        return worldOrigin();
    }

    const double cx = 0.5 * (b.min.x + b.max.x);
    const double cy = 0.5 * (b.min.y + b.max.y);
    const double cz = 0.5 * (b.min.z + b.max.z);

    switch (anchor) {
        case PivotAnchor::Bottom: return Point3(cx, b.min.y, cz);
        case PivotAnchor::Top:    return Point3(cx, b.max.y, cz);
        case PivotAnchor::Left:   return Point3(b.min.x, cy, cz);
        case PivotAnchor::Right:  return Point3(b.max.x, cy, cz);
        case PivotAnchor::Back:   return Point3(cx, cy, b.min.z);
        case PivotAnchor::Front:  return Point3(cx, cy, b.max.z);
        case PivotAnchor::Center:
        case PivotAnchor::Custom:
        default:                  return worldOrigin();
    }
}

void Object3D::applyWorldTransformAround(const Point3& worldPivot, const Transform& linearTransform) {
    const Transform toOrigin   = Transform::translate(-worldPivot.x, -worldPivot.y, -worldPivot.z);
    const Transform fromOrigin = Transform::translate(worldPivot.x, worldPivot.y, worldPivot.z);
    m_transform = fromOrigin * linearTransform * toOrigin * m_transform;
}

void Object3D::applyWorldTransformAroundActivePivot(const Transform& linearTransform) {
    applyWorldTransformAround(activePivot(), linearTransform);
}

void Object3D::applyLocalScaleAround(const Point3& localPivot, double sx, double sy, double sz) {
    m_transform = m_transform * Transform::scaleAround(localPivot, sx, sy, sz);
}

} // namespace cg
