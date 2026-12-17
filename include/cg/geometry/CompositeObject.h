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
    bool removeChild(const Object3D* target);
    void refreshBounds();
    const std::vector<std::shared_ptr<Object3D>>& children() const { return m_children; }

    // Testa AABB do grupo; percorre BVH dos filhos atualizando closestT e grava rec.rootObject = this
    bool        intersectLocal(const Ray& localRay, double tMin, double tMax, HitRecord& localRec) const override;
    bool        occludedLocal(const Ray& localRay, double tMin, double maxDist) const override;
    AABB        localBounds() const override;
    const char* typeName() const override { return "CompositeObject"; }

private:
    struct BvhNode {
        AABB bounds;
        int  leftFirst{-1};
        int  rightChild{-1};
        int  count{0}; // > 0: folha em m_bvhIndices[leftFirst .. leftFirst + count)
    };

    void rebuildBvh();
    int  buildBvhNode(int first, int count);

    std::vector<std::shared_ptr<Object3D>> m_children;
    std::vector<AABB>                      m_childBounds;
    std::vector<std::size_t>               m_bvhIndices;
    std::vector<BvhNode>                   m_bvhNodes;
    AABB                                   m_cachedLocalBounds;
};

} // namespace cg
