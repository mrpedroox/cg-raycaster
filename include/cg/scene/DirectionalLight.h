#pragma once

#include <string>
#include "cg/scene/Light.h"

namespace cg {

// Requisito 1.5.3 (Bônus +0.5): Fonte luminosa Direcional (raios paralelos vindos do infinito, ex.: Sol)
class DirectionalLight : public Light {
public:
    // propagationDirection: sentido em que os raios viajam no mundo (ex.: (-1, -2, -1) descendo sobre a cena).
    // Internamente L = normalize(-propagationDirection) aponta do ponto para a fonte.
    DirectionalLight(const Vec3& propagationDirection,
                     const Color& intensity,
                     std::string name = "DirectionalLight");

    LightSample sampleLi(const Point3& hitPoint) const override;
    const char* typeName() const override { return "DirectionalLight"; }

    const Vec3& direction() const { return m_propagationDir; }
    void        setDirection(const Vec3& propagationDirection);

    const Color& intensity() const { return m_intensity; }
    void         setIntensity(const Color& intensity) { m_intensity = intensity; }

private:
    Vec3  m_propagationDir{0.0, -1.0, 0.0}; // Unitário: da luz -> para a cena
    Vec3  m_dirToLight{0.0, 1.0, 0.0};      // Unitário: do ponto -> para a luz (-m_propagationDir)
    Color m_intensity;
};

} // namespace cg
