#pragma once

#include <memory>
#include <string>
#include "cg/geometry/Object3D.h"

namespace cg {

class Cylinder : public Object3D {
public:
    // Cilindro canônico alinhado ao eixo Y, centrado em y in [-height/2, +height/2]
    Cylinder(uint32_t id,
             std::string name,
             std::shared_ptr<const Material> material,
             Transform transform = Transform::identity(),
             double radius = 1.0,
             double height = 1.0,
             bool hasBottomCap = true,
             bool hasTopCap = true,
             double innerRadius = 0.0);

    // Fábricas semânticas
    static Cylinder solid(uint32_t id,
                          std::string name,
                          std::shared_ptr<const Material> material,
                          Transform transform = Transform::identity(),
                          double radius = 1.0,
                          double height = 1.0);

    // Cilindro oco aberto (casca fina sem tampas superior/inferior)
    static Cylinder open(uint32_t id,
                         std::string name,
                         std::shared_ptr<const Material> material,
                         Transform transform = Transform::identity(),
                         double radius = 1.0,
                         double height = 1.0);

    // Cilindro oco com espessura de parede (innerRadius > 0) e tampas anulares opcionais
    static Cylinder hollow(uint32_t id,
                           std::string name,
                           std::shared_ptr<const Material> material,
                           Transform transform = Transform::identity(),
                           double outerRadius = 1.0,
                           double innerRadius = 0.5,
                           double height = 1.0,
                           bool hasBottomCap = true,
                           bool hasTopCap = true);

    bool        intersectLocal(const Ray& localRay,
                               double tMin,
                               double tMax,
                               HitRecord& localRec) const override;
    AABB        localBounds() const override;
    const char* typeName() const override { return "Cylinder"; }

    double radius() const { return m_radius; }
    double innerRadius() const { return m_innerRadius; }
    double height() const { return m_height; }
    bool   hasBottomCap() const { return m_hasBottomCap; }
    bool   hasTopCap() const { return m_hasTopCap; }

private:
    void intersectWall(const Ray& localRay,
                       double wallRadius,
                       bool isInnerWall,
                       double yMin,
                       double yMax,
                       double tMin,
                       double& closestT,
                       HitRecord& localRec,
                       bool& hitAnything) const;

    void intersectCap(const Ray& localRay,
                      double capY,
                      double outwardNormalY,
                      double tMin,
                      double& closestT,
                      HitRecord& localRec,
                      bool& hitAnything) const;

    double m_radius;
    double m_innerRadius;
    double m_height;
    bool   m_hasBottomCap;
    bool   m_hasTopCap;
};

} // namespace cg
