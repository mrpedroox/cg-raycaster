#pragma once

#include <memory>
#include <string>
#include "cg/geometry/Object3D.h"

namespace cg {

class Cone : public Object3D {
public:
    // Cone completo alinhado ao eixo Y: base em y = -height/2 (raio bottomRadius), ápice em y = +height/2
    Cone(uint32_t id,
         std::string name,
         std::shared_ptr<const Material> material,
         Transform transform = Transform::identity(),
         double bottomRadius = 1.0,
         double height = 1.0,
         bool hasBottomCap = true);

    // Tronco de cone (frustum): base em y = -height/2 (bottomRadius) e topo em y = +height/2 (topRadius)
    Cone(uint32_t id,
         std::string name,
         std::shared_ptr<const Material> material,
         Transform transform,
         double bottomRadius,
         double topRadius,
         double height,
         bool hasBottomCap = true,
         bool hasTopCap = true);

    // Fábricas semânticas
    static Cone complete(uint32_t id,
                         std::string name,
                         std::shared_ptr<const Material> material,
                         Transform transform = Transform::identity(),
                         double radius = 1.0,
                         double height = 1.0,
                         bool hasBottomCap = true);

    static Cone frustum(uint32_t id,
                        std::string name,
                        std::shared_ptr<const Material> material,
                        Transform transform = Transform::identity(),
                        double bottomRadius = 1.0,
                        double topRadius = 0.5,
                        double height = 1.0,
                        bool hasBottomCap = true,
                        bool hasTopCap = true);

    bool        intersectLocal(const Ray& localRay,
                               double tMin,
                               double tMax,
                               HitRecord& localRec) const override;
    AABB        localBounds() const override;
    const char* typeName() const override { return "Cone"; }

    double bottomRadius() const { return m_bottomRadius; }
    double topRadius() const { return m_topRadius; }
    double height() const { return m_height; }
    bool   isFrustum() const { return m_topRadius > 0.0; }
    bool   hasBottomCap() const { return m_hasBottomCap; }
    bool   hasTopCap() const { return m_hasTopCap; }

private:
    void intersectCap(const Ray& localRay,
                      double capY,
                      double capRadius,
                      double outwardNormalY,
                      double tMin,
                      double& closestT,
                      HitRecord& localRec,
                      bool& hitAnything) const;

    double m_bottomRadius;
    double m_topRadius;
    double m_height;
    bool   m_hasBottomCap;
    bool   m_hasTopCap;
};

} // namespace cg
