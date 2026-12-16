#include "cg/scene/PointLight.h"

#include <algorithm>
#include <utility>
#include "cg/math/MathUtils.h"

namespace cg {

PointLight::PointLight(const Point3& position,
                       const Color& intensity,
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
}

void PointLight::setAttenuation(double c0, double c1, double c2) {
    m_c0 = c0;
    m_c1 = c1;
    m_c2 = c2;
}

LightSample PointLight::sampleLi(const Point3& hitPoint) const {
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
        sample.directionToLight = Vec3(0.0, 1.0, 0.0);
        sample.radiance         = m_intensity;
        return sample;
    }

    sample.directionToLight  = toLight / dist;
    const double denom       = std::max(EPSILON, m_c0 + m_c1 * dist + m_c2 * dist * dist);
    const double attenuation = 1.0 / denom;
    sample.radiance          = m_intensity * attenuation;
    return sample;
}

} // namespace cg
