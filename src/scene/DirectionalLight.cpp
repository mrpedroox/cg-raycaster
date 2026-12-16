#include "cg/scene/DirectionalLight.h"

#include <utility>
#include "cg/math/MathUtils.h"

namespace cg {

DirectionalLight::DirectionalLight(const Vec3& propagationDirection,
                                   const Color& intensity,
                                   std::string name)
    : m_intensity(intensity) {
    m_name = std::move(name);
    setDirection(propagationDirection);
}

void DirectionalLight::setDirection(const Vec3& propagationDirection) {
    const Vec3 unitDir = propagationDirection.normalized();
    if (unitDir.lengthSquared() <= 1e-12) {
        m_propagationDir = Vec3(0.0, -1.0, 0.0);
    } else {
        m_propagationDir = unitDir;
    }
    m_dirToLight = -m_propagationDir;
}

LightSample DirectionalLight::sampleLi(const Point3& /*hitPoint*/) const {
    LightSample sample;
    sample.directionToLight = m_dirToLight;
    sample.distance         = INF; // Fonte no infinito: qualquer obstáculo positivo gera sombra
    sample.radiance         = m_enabled ? m_intensity : Color(0.0, 0.0, 0.0);
    return sample;
}

} // namespace cg
