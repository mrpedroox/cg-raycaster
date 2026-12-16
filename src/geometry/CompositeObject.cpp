#include "cg/geometry/CompositeObject.h"

#include <utility>

namespace cg {

CompositeObject::CompositeObject(uint32_t id, std::string name, Transform transform)
    : Object3D(id, std::move(name), nullptr, transform),
      m_cachedLocalBounds(AABB::empty()) {}

void CompositeObject::addChild(std::shared_ptr<Object3D> child) {
    if (!child) {
        return;
    }
    m_cachedLocalBounds.expand(child->worldBounds());
    m_children.push_back(std::move(child));
}

void CompositeObject::refreshBounds() {
    m_cachedLocalBounds = AABB::empty();
    for (const auto& child : m_children) {
        if (!child) {
            continue;
        }
        if (auto* subComp = dynamic_cast<CompositeObject*>(child.get())) {
            subComp->refreshBounds();
        }
        m_cachedLocalBounds.expand(child->worldBounds());
    }
}

bool CompositeObject::intersectLocal(const Ray& localRay,
                                     double tMin,
                                     double tMax,
                                     HitRecord& localRec) const {
    if (m_children.empty() || !m_cachedLocalBounds.hit(localRay, tMin, tMax)) {
        return false;
    }

    bool   hitAnything = false;
    double closestSoFar = tMax;
    HitRecord tempRec;

    for (const auto& child : m_children) {
        if (child->intersect(localRay, tMin, closestSoFar, tempRec)) {
            hitAnything       = true;
            closestSoFar      = tempRec.t;
            localRec          = tempRec;
            localRec.rootObject = this;
        }
    }

    return hitAnything;
}

AABB CompositeObject::localBounds() const {
    return m_cachedLocalBounds;
}

} // namespace cg
