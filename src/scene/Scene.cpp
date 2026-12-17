#include "cg/scene/Scene.h"

#include <sstream>
#include <utility>

namespace cg {

void Scene::addObject(std::shared_ptr<Object3D> object) {
    if (object) {
        m_objects.push_back(std::move(object));
    }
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

bool Scene::intersect(const Ray& ray, double tMin, double tMax, HitRecord& rec) const {
    bool      hitAnything  = false;
    double    closestSoFar = tMax;
    HitRecord tempRec;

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
    HitRecord tempRec;
    for (const auto& obj : m_objects) {
        if (obj->intersect(shadowRay, tMin, maxDist, tempRec)) {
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
