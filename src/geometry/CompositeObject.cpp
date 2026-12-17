#include "cg/geometry/CompositeObject.h"

#include <algorithm>
#include <numeric>
#include <utility>

namespace cg {

CompositeObject::CompositeObject(uint32_t id, std::string name, Transform transform)
    : Object3D(id, std::move(name), nullptr, transform),
      m_cachedLocalBounds(AABB::empty()) {}

void CompositeObject::addChild(std::shared_ptr<Object3D> child) {
    if (!child) {
        return;
    }
    const AABB cb = child->worldBounds();
    m_cachedLocalBounds.expand(cb);
    m_childBounds.push_back(cb);
    m_children.push_back(std::move(child));
    rebuildBvh();
}

bool CompositeObject::removeChild(const Object3D* target) {
    if (target == nullptr) {
        return false;
    }
    for (auto it = m_children.begin(); it != m_children.end(); ++it) {
        if (it->get() == target) {
            m_children.erase(it);
            refreshBounds();
            return true;
        }
        if (auto* subComp = dynamic_cast<CompositeObject*>(it->get())) {
            if (subComp->removeChild(target)) {
                refreshBounds();
                return true;
            }
        }
    }
    return false;
}

void CompositeObject::refreshBounds() {
    m_cachedLocalBounds = AABB::empty();
    m_childBounds.clear();
    m_childBounds.reserve(m_children.size());

    for (const auto& child : m_children) {
        if (!child) {
            m_childBounds.push_back(AABB::empty());
            continue;
        }
        if (auto* subComp = dynamic_cast<CompositeObject*>(child.get())) {
            subComp->refreshBounds();
        }
        const AABB cb = child->worldBounds();
        m_childBounds.push_back(cb);
        m_cachedLocalBounds.expand(cb);
    }
    rebuildBvh();
}

void CompositeObject::rebuildBvh() {
    m_bvhNodes.clear();
    m_bvhIndices.clear();

    const std::size_t n = m_children.size();
    if (n < 4 || m_childBounds.size() != n) {
        return;
    }
    for (std::size_t i = 0; i < n; ++i) {
        if (!m_children[i] || !m_childBounds[i].isValid()) {
            return;
        }
    }

    m_bvhIndices.resize(n);
    std::iota(m_bvhIndices.begin(), m_bvhIndices.end(), static_cast<std::size_t>(0));
    m_bvhNodes.reserve(2 * n);
    buildBvhNode(0, static_cast<int>(n));
}

int CompositeObject::buildBvhNode(int first, int count) {
    const int nodeIdx = static_cast<int>(m_bvhNodes.size());
    m_bvhNodes.push_back(BvhNode{});

    AABB nodeBounds     = AABB::empty();
    AABB centroidBounds = AABB::empty();
    for (int i = 0; i < count; ++i) {
        const AABB& cb = m_childBounds[m_bvhIndices[static_cast<std::size_t>(first + i)]];
        nodeBounds.expand(cb);
        centroidBounds.expand(Point3(
            0.5 * (cb.min.x + cb.max.x),
            0.5 * (cb.min.y + cb.max.y),
            0.5 * (cb.min.z + cb.max.z)
        ));
    }
    m_bvhNodes[static_cast<std::size_t>(nodeIdx)].bounds = nodeBounds;

    const double ex = centroidBounds.max.x - centroidBounds.min.x;
    const double ey = centroidBounds.max.y - centroidBounds.min.y;
    const double ez = centroidBounds.max.z - centroidBounds.min.z;

    int    axis   = 0;
    double extent = ex;
    if (ey > extent) {
        axis   = 1;
        extent = ey;
    }
    if (ez > extent) {
        axis   = 2;
        extent = ez;
    }

    if (count <= 2 || extent < 1e-9) {
        m_bvhNodes[static_cast<std::size_t>(nodeIdx)].leftFirst = first;
        m_bvhNodes[static_cast<std::size_t>(nodeIdx)].count     = count;
        return nodeIdx;
    }

    const int mid = first + count / 2;
    auto beginIt  = m_bvhIndices.begin() + first;
    auto midIt    = m_bvhIndices.begin() + mid;
    auto endIt    = m_bvhIndices.begin() + first + count;

    std::nth_element(beginIt, midIt, endIt, [&](std::size_t a, std::size_t b) {
        const AABB& ba = m_childBounds[a];
        const AABB& bb = m_childBounds[b];
        return (ba.min[axis] + ba.max[axis]) < (bb.min[axis] + bb.max[axis]);
    });

    const int leftChild  = buildBvhNode(first, mid - first);
    const int rightChild = buildBvhNode(mid, first + count - mid);

    m_bvhNodes[static_cast<std::size_t>(nodeIdx)].leftFirst  = leftChild;
    m_bvhNodes[static_cast<std::size_t>(nodeIdx)].rightChild = rightChild;
    m_bvhNodes[static_cast<std::size_t>(nodeIdx)].count      = 0;
    return nodeIdx;
}

bool CompositeObject::intersectLocal(const Ray& localRay,
                                     double tMin,
                                     double tMax,
                                     HitRecord& localRec) const {
    const RayAccel ra(localRay);
    if (m_children.empty() || !m_cachedLocalBounds.hit(ra, tMin, tMax)) {
        return false;
    }

    bool      hitAnything  = false;
    double    closestSoFar = tMax;
    HitRecord tempRec;

    if (m_bvhNodes.empty()) {
        for (std::size_t i = 0; i < m_children.size(); ++i) {
            if (i < m_childBounds.size() && m_childBounds[i].isValid() &&
                !m_childBounds[i].hit(ra, tMin, closestSoFar)) {
                continue;
            }
            if (m_children[i]->intersect(localRay, tMin, closestSoFar, tempRec)) {
                hitAnything         = true;
                closestSoFar        = tempRec.t;
                localRec            = tempRec;
                localRec.rootObject = this;
            }
        }
        return hitAnything;
    }

    int stack[64];
    int sp = 0;
    stack[sp++] = 0;

    while (sp > 0) {
        const BvhNode& node = m_bvhNodes[static_cast<std::size_t>(stack[--sp])];
        if (node.count > 0) {
            for (int k = 0; k < node.count; ++k) {
                const std::size_t idx = m_bvhIndices[static_cast<std::size_t>(node.leftFirst + k)];
                if (!m_childBounds[idx].hit(ra, tMin, closestSoFar)) {
                    continue;
                }
                if (m_children[idx]->intersect(localRay, tMin, closestSoFar, tempRec)) {
                    hitAnything         = true;
                    closestSoFar        = tempRec.t;
                    localRec            = tempRec;
                    localRec.rootObject = this;
                }
            }
        } else {
            double     tL   = 0.0;
            double     tR   = 0.0;
            const bool hitL = m_bvhNodes[static_cast<std::size_t>(node.leftFirst)].bounds.hit(ra, tMin, closestSoFar, &tL);
            const bool hitR = m_bvhNodes[static_cast<std::size_t>(node.rightChild)].bounds.hit(ra, tMin, closestSoFar, &tR);
            if (hitL && hitR) {
                if (tL <= tR) {
                    if (sp < 63) { stack[sp++] = node.rightChild; }
                    if (sp < 63) { stack[sp++] = node.leftFirst; }
                } else {
                    if (sp < 63) { stack[sp++] = node.leftFirst; }
                    if (sp < 63) { stack[sp++] = node.rightChild; }
                }
            } else if (hitL) {
                if (sp < 63) { stack[sp++] = node.leftFirst; }
            } else if (hitR) {
                if (sp < 63) { stack[sp++] = node.rightChild; }
            }
        }
    }

    return hitAnything;
}

bool CompositeObject::occludedLocal(const Ray& localRay,
                                    double tMin,
                                    double maxDist) const {
    const RayAccel ra(localRay);
    if (m_children.empty() || !m_cachedLocalBounds.hit(ra, tMin, maxDist)) {
        return false;
    }

    if (m_bvhNodes.empty()) {
        for (std::size_t i = 0; i < m_children.size(); ++i) {
            if (i < m_childBounds.size() && m_childBounds[i].isValid() &&
                !m_childBounds[i].hit(ra, tMin, maxDist)) {
                continue;
            }
            if (m_children[i]->occluded(localRay, tMin, maxDist)) {
                return true;
            }
        }
        return false;
    }

    int stack[64];
    int sp = 0;
    stack[sp++] = 0;

    while (sp > 0) {
        const BvhNode& node = m_bvhNodes[static_cast<std::size_t>(stack[--sp])];
        if (node.count > 0) {
            for (int k = 0; k < node.count; ++k) {
                const std::size_t idx = m_bvhIndices[static_cast<std::size_t>(node.leftFirst + k)];
                if (!m_childBounds[idx].hit(ra, tMin, maxDist)) {
                    continue;
                }
                if (m_children[idx]->occluded(localRay, tMin, maxDist)) {
                    return true;
                }
            }
        } else {
            const bool hitL = m_bvhNodes[static_cast<std::size_t>(node.leftFirst)].bounds.hit(ra, tMin, maxDist);
            const bool hitR = m_bvhNodes[static_cast<std::size_t>(node.rightChild)].bounds.hit(ra, tMin, maxDist);
            if (hitL && sp < 63) { stack[sp++] = node.leftFirst; }
            if (hitR && sp < 63) { stack[sp++] = node.rightChild; }
        }
    }

    return false;
}

AABB CompositeObject::localBounds() const {
    return m_cachedLocalBounds;
}

} // namespace cg
