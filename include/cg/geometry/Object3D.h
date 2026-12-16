#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include "cg/geometry/HitRecord.h"
#include "cg/geometry/Ray.h"
#include "cg/math/AABB.h"
#include "cg/math/Vec3.h"
#include "cg/transform/Transform.h"

namespace cg {

struct Material;

enum class PivotAnchor {
    Center, // Origem transformada do objeto (padrão)
    Bottom, // Base em min.y (escala em Y e cisalhamento sem atravessar o chão)
    Top,    // Topo em max.y
    Left,   // Face min.x (estica apenas para +X)
    Right,  // Face max.x (estica apenas para -X)
    Back,   // Face min.z (estica apenas para +Z)
    Front,  // Face max.z (estica apenas para -Z)
    Custom  // Ponto arbitrário definido pelo usuário ou pelo Picker
};

class Object3D {
public:
    Object3D(uint32_t id,
             std::string name,
             std::shared_ptr<const Material> material,
             Transform transform = Transform::identity());
    virtual ~Object3D() = default;

    // Template Method: transforma worldRay -> localRay (sem normalizar d),
    // chama intersectLocal e reconverte ponto (M) e normal ((M^-1)^T) para o mundo.
    bool intersect(const Ray& worldRay, double tMin, double tMax, HitRecord& rec) const;

    // Subclasses implementam apenas no espaço canônico local
    virtual bool intersectLocal(const Ray& localRay,
                                double tMin,
                                double tMax,
                                HitRecord& localRec) const = 0;

    virtual AABB        localBounds() const = 0;
    virtual const char* typeName() const = 0;

    AABB worldBounds() const; // Transforma os 8 cantos da AABB local por M

    uint32_t                        id() const { return m_id; }
    const std::string&              name() const { return m_name; }
    const Transform&                transform() const { return m_transform; }
    void                            setTransform(const Transform& t) { m_transform = t; }
    std::shared_ptr<const Material> material() const { return m_material; }
    void                            setMaterial(std::shared_ptr<const Material> material) { m_material = std::move(material); }

    Point3 worldOrigin() const { return m_transform.transformPoint(Point3(0.0, 0.0, 0.0)); }

    // Seleção de pivô (padrão, âncoras da AABB ou ponto customizado)
    PivotAnchor pivotAnchor() const { return m_pivotAnchor; }
    void        setPivotAnchor(PivotAnchor anchor) { m_pivotAnchor = anchor; }

    Point3 customPivot() const { return m_customPivot; }
    void   setCustomPivot(const Point3& worldPoint) {
        m_customPivot = worldPoint;
        m_pivotAnchor = PivotAnchor::Custom;
    }
    void setCustomPivot(double x, double y, double z) {
        setCustomPivot(Point3(x, y, z));
    }
    void clearCustomPivot() {
        m_pivotAnchor = PivotAnchor::Center;
    }

    Point3 anchorPoint(PivotAnchor anchor) const;
    Point3 activePivot() const { return anchorPoint(m_pivotAnchor); }

    // Aplicação de transformações no espaço do mundo e em torno de pivô
    void applyWorldTransform(const Transform& t) { m_transform = t * m_transform; }
    void applyWorldTransformAround(const Point3& worldPivot, const Transform& linearTransform);
    void applyWorldTransformAroundActivePivot(const Transform& linearTransform);

    // Escala nos eixos locais do próprio objeto (preserva proporções de objetos já inclinados)
    void applyLocalScaleAround(const Point3& localPivot, double sx, double sy, double sz);

protected:
    uint32_t                        m_id;
    std::string                     m_name;
    std::shared_ptr<const Material> m_material;
    Transform                       m_transform;
    PivotAnchor                     m_pivotAnchor{PivotAnchor::Center};
    Point3                          m_customPivot{0.0, 0.0, 0.0};
};

} // namespace cg
