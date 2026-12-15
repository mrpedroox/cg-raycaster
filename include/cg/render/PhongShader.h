#pragma once

#include "cg/geometry/HitRecord.h"
#include "cg/math/Vec3.h"
#include "cg/scene/Scene.h"

namespace cg {

// Modelo de Iluminação de Phong (Ambiente + Difusa de Lambert + Especular de Phong)
// com suporte a Texturas UV e Sombras Duras (Shadow Rays com SHADOW_BIAS).
// Cobertura direta dos requisitos: 1.3.2, 1.3.3, 1.5.1–1.5.4 e 4 (Sombra).
class PhongShader {
public:
    static Color shade(const HitRecord& rec,
                       const Scene& scene,
                       bool enableShadows = true);
};

} // namespace cg
