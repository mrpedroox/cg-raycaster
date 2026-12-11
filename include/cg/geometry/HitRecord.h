#pragma once

#include "cg/geometry/Ray.h"
#include "cg/math/Vec3.h"

namespace cg {

class Object3D;
struct Material;

struct HitRecord {
    double          t{0.0};
    Point3          point;               // Ponto de interseção em coordenadas do MUNDO
    Vec3            normal;              // Normal unitária no MUNDO voltada contra o raio
    Vec3            viewDir;             // Direção unitária V = -normalize(worldRay.direction)
    double          u{0.0};              // Coordenada de textura U em [0, 1]
    double          v{0.0};              // Coordenada de textura V em [0, 1]
    bool            frontFace{true};
    const Object3D* object{nullptr};     // Primitiva folha atingida (ex.: Cylinder)
    const Object3D* rootObject{nullptr}; // Objeto raiz semântico (ex.: CompositeObject)
    const Material* material{nullptr};

    // Garante normal contra o raio incidente e preenche viewDir (evita especular zerado)
    void setFaceNormal(const Ray& worldRay, const Vec3& outwardWorldNormal) {
        viewDir   = (-worldRay.direction).normalized();
        frontFace = dot(worldRay.direction, outwardWorldNormal) < 0.0;
        normal    = frontFace ? outwardWorldNormal : -outwardWorldNormal;
    }
};

} // namespace cg
