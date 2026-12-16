#pragma once

#include <memory>
#include <string>
#include "cg/geometry/Object3D.h"

namespace cg {

class BoundedPlane : public Object3D {
public:
    enum class Shape {
        Rectangle,
        Disk
    };

    // Construtor geral (para Rectangle: param1 = width, param2 = depth;
    // para Disk: param1 = radius, param2 = innerRadius)
    BoundedPlane(uint32_t id,
                 std::string name,
                 std::shared_ptr<const Material> material,
                 Shape shape,
                 double param1 = 1.0,
                 double param2 = 1.0,
                 Transform transform = Transform::identity());

    // Fábrica para retângulo centrado na origem no plano XZ (normal +Y)
    static BoundedPlane rectangle(uint32_t id,
                                  std::string name,
                                  std::shared_ptr<const Material> material,
                                  double width = 1.0,
                                  double depth = 1.0,
                                  Transform transform = Transform::identity());

    // Fábrica para disco (ou anel se innerRadius > 0) no plano XZ (normal +Y)
    static BoundedPlane disk(uint32_t id,
                             std::string name,
                             std::shared_ptr<const Material> material,
                             double radius = 1.0,
                             Transform transform = Transform::identity(),
                             double innerRadius = 0.0);

    bool        intersectLocal(const Ray& localRay,
                               double tMin,
                               double tMax,
                               HitRecord& localRec) const override;
    AABB        localBounds() const override;
    const char* typeName() const override { return "BoundedPlane"; }

    Shape  shape() const { return m_shape; }
    double width() const { return m_width; }
    double depth() const { return m_depth; }
    double radius() const { return m_radius; }
    double innerRadius() const { return m_innerRadius; }

private:
    Shape  m_shape;
    double m_width{1.0};
    double m_depth{1.0};
    double m_radius{1.0};
    double m_innerRadius{0.0};
};

} // namespace cg
