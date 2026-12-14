#include "cg/scene/SpotLight.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cg {

SpotLight::SpotLight(const Point3& position,
                     const Vec3& aimDirection,
                     const Color& intensity,
                     double outerCutoffRad,
                     double innerCutoffRad,
                     double c0,
                     double c1,
                     double c2,
                     std::string name)
    : m_position(position),
      m_intensity(intensity),
      m_c0(c0),
      m_c1(c1),
      m_c2(c2) {
    m_name = std::move(name);
    setDirection(aimDirection);
    setCutoffAnglesRadians(outerCutoffRad, innerCutoffRad);
}

SpotLight SpotLight::fromDegrees(const Point3& position,
                                 const Vec3& aimDirection,
                                 const Color& intensity,
                                 double outerCutoffDeg,
                                 double innerCutoffDeg,
                                 double c0,
                                 double c1,
                                 double c2,
                                 std::string name) {
    const double outerRad = degToRad(outerCutoffDeg);
    const double innerRad = (innerCutoffDeg >= 0.0) ? degToRad(innerCutoffDeg) : outerRad;
    return SpotLight(position, aimDirection, intensity, outerRad, innerRad, c0, c1, c2, std::move(name));
}

void SpotLight::setDirection(const Vec3& aimDirection) {
    const Vec3 unitDir = aimDirection.normalized();
    m_axisDir = (unitDir.lengthSquared() <= 1e-12) ? Vec3(0.0, -1.0, 0.0) : unitDir;
}

void SpotLight::setTarget(const Point3& targetPoint) {
    setDirection(targetPoint - m_position);
}

void SpotLight::setCutoffAnglesRadians(double outerCutoffRad, double innerCutoffRad) {
    const double clampedOuter = clamp(outerCutoffRad, 1e-4, PI * 0.5 - 1e-4);
    const double rawInner     = (innerCutoffRad < 0.0) ? clampedOuter : innerCutoffRad;
    const double clampedInner = clamp(rawInner, 0.0, clampedOuter);

    m_outerCutoffRad = clampedOuter;
    m_innerCutoffRad = clampedInner;
    // Nota trigonométrica: para θ em [0, π/2], cos(θ) é decrescente -> cosInner >= cosOuter!
    m_cosOuter = std::cos(m_outerCutoffRad);
    m_cosInner = std::cos(m_innerCutoffRad);
}

void SpotLight::setCutoffAnglesDegrees(double outerCutoffDeg, double innerCutoffDeg) {
    const double outerRad = degToRad(outerCutoffDeg);
    const double innerRad = (innerCutoffDeg < 0.0) ? outerRad : degToRad(innerCutoffDeg);
    setCutoffAnglesRadians(outerRad, innerRad);
}

void SpotLight::setAttenuation(double c0, double c1, double c2) {
    m_c0 = c0;
    m_c1 = c1;
    m_c2 = c2;
}

LightSample SpotLight::sampleLi(const Point3& hitPoint) const {
    LightSample sample;
    if (!m_enabled) {
        sample.directionToLight = Vec3(0.0, 1.0, 0.0);
        sample.radiance         = Color(0.0, 0.0, 0.0);
        sample.distance         = 0.0;
        return sample;
    }

    const Vec3   toLight = m_position - hitPoint;
    const double dist    = toLight.length();
    sample.distance      = dist;

    if (dist <= EPSILON) {
        sample.directionToLight = -m_axisDir;
        sample.radiance         = m_intensity;
        return sample;
    }

    const Vec3 dirToLight   = toLight / dist;
    sample.directionToLight = dirToLight;

    // Direção do raio que SAI do holofote rumo ao ponto = -dirToLight
    const Vec3   lightToPoint = -dirToLight;
    const double cosTheta     = dot(lightToPoint, m_axisDir);

    // Se cos(θ) < cos(outer), o ângulo θ é MAIOR que a abertura do cone -> fora do facho!
    if (cosTheta < m_cosOuter) {
        sample.radiance = Color(0.0, 0.0, 0.0);
        return sample;
    }

    // Cálculo da borda suave (penumbra) entre o cone interno e o externo (smoothstep quadrático/Hermite)
    double spotFactor = 1.0;
    const double coneSpan = m_cosInner - m_cosOuter;
    if (coneSpan > EPSILON && cosTheta < m_cosInner) {
        const double t = clamp((cosTheta - m_cosOuter) / coneSpan, 0.0, 1.0);
        spotFactor = t * t * (3.0 - 2.0 * t); // Suavização de Hermite (smoothstep)
    }

    const double denom       = std::max(EPSILON, m_c0 + m_c1 * dist + m_c2 * dist * dist);
    const double attenuation = 1.0 / denom;

    sample.radiance = m_intensity * (spotFactor * attenuation);
    return sample;
}

} // namespace cg
