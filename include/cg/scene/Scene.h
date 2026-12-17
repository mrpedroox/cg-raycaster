#pragma once

#include <memory>
#include <string>
#include <vector>
#include "cg/geometry/HitRecord.h"
#include "cg/geometry/Object3D.h"
#include "cg/geometry/Ray.h"
#include "cg/math/Vec3.h"
#include "cg/scene/Light.h"

namespace cg {

class Scene {
public:
    void addObject(std::shared_ptr<Object3D> object);
    bool removeObject(std::size_t index);
    void addLight(std::shared_ptr<Light> light);
    bool removeLight(std::size_t index);

    void setAmbientLight(const Color& ambient) { m_ambientLight = ambient; }
    void setBackgroundColor(const Color& bg) { m_backgroundColor = bg; }

    const std::vector<std::shared_ptr<Object3D>>& objects() const { return m_objects; }
    const std::vector<std::shared_ptr<Light>>&    lights() const { return m_lights; }
    const Color&                                  ambientLight() const { return m_ambientLight; }
    const Color&                                  backgroundColor() const { return m_backgroundColor; }

    bool intersect(const Ray& ray, double tMin, double tMax, HitRecord& rec) const;
    bool occluded(const Ray& shadowRay, double tMin, double maxDist) const; // Early-exit
    bool validateFirstOctant(std::string* errorReport = nullptr) const;

    // Cache temporário de AABBs de topo preparado na thread principal antes do OpenMP em Renderer::render
    void rebuildBoundsCache() const;
    void clearBoundsCache() const;

private:
    std::vector<std::shared_ptr<Object3D>> m_objects;
    std::vector<std::shared_ptr<Light>>    m_lights;
    Color                                  m_ambientLight{0.1, 0.1, 0.1};
    Color                                  m_backgroundColor{0.05, 0.05, 0.08};
    mutable std::vector<AABB>              m_cachedObjectBounds;
    mutable bool                           m_boundsCacheValid{false};
};

} // namespace cg
