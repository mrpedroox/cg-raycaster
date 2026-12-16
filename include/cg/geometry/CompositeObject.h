#pragma once

#include <memory>
#include <vector>
#include "cg/geometry/Object3D.h"

namespace cg {

class CompositeObject : public Object3D {
public:
    CompositeObject(uint32_t id,
                    std::string name,
                    Transform transform = Transform::identity());

    void addChild(std::shared_ptr<Object3D> child);
    void refreshBounds();
    const std::vector<std::shared_ptr<Object3D>>& children() const { return m_children; }

    // Testa AABB do grupo; itera filhos atualizando closestT e grava rec.rootObject = this
    bool        intersectLocal(const Ray& localRay, double tMin, double tMax, HitRecord& localRec) const override;
    AABB        localBounds() const override;
    const char* typeName() const override { return "CompositeObject"; }

private:
    std::vector<std::shared_ptr<Object3D>> m_children;
    AABB                                   m_cachedLocalBounds;
};

} // namespace cg
