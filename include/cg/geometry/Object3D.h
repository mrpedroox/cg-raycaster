#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include "cg/geometry/HitRecord.h"
#include "cg/geometry/Ray.h"
#include "cg/math/AABB.h"
#include "cg/transform/Transform.h"

namespace cg {

struct Material;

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

    // Caminho rápido para raios de sombra: evita reconverter ponto/normal para o mundo
    bool occluded(const Ray& worldRay, double tMin, double maxDist) const;

    // Subclasses implementam apenas no espaço canônico local
    virtual bool intersectLocal(const Ray& localRay,
                                double tMin,
                                double tMax,
                                HitRecord& localRec) const = 0;

    virtual bool occludedLocal(const Ray& localRay,
                               double tMin,
                               double maxDist) const;

    virtual AABB        localBounds() const = 0;
    virtual const char* typeName() const = 0;

    AABB worldBounds() const; // Transforma os 8 cantos da AABB local por M

    uint32_t                        id() const { return m_id; }
    const std::string&              name() const { return m_name; }
    const Transform&                transform() const { return m_transform; }
    void                            setTransform(const Transform& t) { m_transform = t; }
    std::shared_ptr<const Material> material() const { return m_material; }
    void                            setMaterial(std::shared_ptr<const Material> material) { m_material = std::move(material); }

protected:
    uint32_t                        m_id;
    std::string                     m_name;
    std::shared_ptr<const Material> m_material;
    Transform                       m_transform;
};

} // namespace cg
