#include "cg/scene/Scene.h"

#include <sstream>
#include <utility>

namespace cg {

void Scene::addObject(std::shared_ptr<Object3D> object) {
    if (object) {
        m_objects.push_back(std::move(object));
        m_boundsCacheValid = false;
    }
}

bool Scene::removeObject(std::size_t index) {
    if (index >= m_objects.size()) {
        return false;
    }
    m_objects.erase(m_objects.begin() + static_cast<std::ptrdiff_t>(index));
    m_boundsCacheValid = false;
    return true;
}

void Scene::addLight(std::shared_ptr<Light> light) {
    if (light) {
        m_lights.push_back(std::move(light));
    }
}

bool Scene::removeLight(std::size_t index) {
    if (index >= m_lights.size()) {
        return false;
    }
    m_lights.erase(m_lights.begin() + static_cast<std::ptrdiff_t>(index));
    return true;
}

void Scene::rebuildBoundsCache() const {
    m_cachedObjectBounds.resize(m_objects.size());
    for (std::size_t i = 0; i < m_objects.size(); ++i) {
        m_cachedObjectBounds[i] = m_objects[i]->worldBounds();
    }
    m_boundsCacheValid = true;
}

void Scene::clearBoundsCache() const {
    m_boundsCacheValid = false;
}

bool Scene::intersect(const Ray& ray, double tMin, double tMax, HitRecord& rec) const {
    bool      hitAnything  = false;
    double    closestSoFar = tMax;
    HitRecord tempRec;

    if (m_boundsCacheValid && m_cachedObjectBounds.size() == m_objects.size()) {
        const RayAccel ra(ray);
        for (std::size_t i = 0; i < m_objects.size(); ++i) {
            if (m_cachedObjectBounds[i].isValid() && !m_cachedObjectBounds[i].hit(ra, tMin, closestSoFar)) {
                continue;
            }
            if (m_objects[i]->intersect(ray, tMin, closestSoFar, tempRec)) {
                hitAnything  = true;
                closestSoFar = tempRec.t;
                rec          = tempRec;
            }
        }
        return hitAnything;
    }

    for (const auto& obj : m_objects) {
        if (obj->intersect(ray, tMin, closestSoFar, tempRec)) {
            hitAnything  = true;
            closestSoFar = tempRec.t;
            rec          = tempRec;
        }
    }
    return hitAnything;
}

bool Scene::occluded(const Ray& shadowRay, double tMin, double maxDist) const {
    if (m_boundsCacheValid && m_cachedObjectBounds.size() == m_objects.size()) {
        const RayAccel ra(shadowRay);
        for (std::size_t i = 0; i < m_objects.size(); ++i) {
            if (m_cachedObjectBounds[i].isValid() && !m_cachedObjectBounds[i].hit(ra, tMin, maxDist)) {
                continue;
            }
            if (m_objects[i]->occluded(shadowRay, tMin, maxDist)) {
                return true;
            }
        }
        return false;
    }

    for (const auto& obj : m_objects) {
        if (obj->occluded(shadowRay, tMin, maxDist)) {
            return true;
        }
    }
    return false;
}

bool Scene::validateFirstOctant(std::string* errorReport) const {
    bool               allValid = true;
    std::ostringstream oss;

    for (const auto& obj : m_objects) {
        const AABB bounds = obj->worldBounds();
        if (!bounds.isStrictlyInFirstOctant()) {
            allValid = false;
            oss << "Object '" << obj->name() << "' (" << obj->typeName()
                << ") violates 1st octant: min=("
                << bounds.min.x << ", " << bounds.min.y << ", " << bounds.min.z << ")\n";
        }
    }

    if (errorReport != nullptr) {
        *errorReport = oss.str();
    }
    return allValid;
}

} // namespace cg
