#include "cg/scene/Texture.h"

#include <cmath>
#include <utility>

namespace cg {

SolidColorTexture::SolidColorTexture(const Color& color)
    : m_color(color) {}

Color SolidColorTexture::sample(double /*u*/, double /*v*/, const Point3& /*worldPoint*/) const {
    return m_color;
}

CheckerTexture::CheckerTexture(const Color& evenColor,
                               const Color& oddColor,
                               double scaleU,
                               double scaleV,
                               bool useSpatial3D)
    : m_even(std::make_shared<SolidColorTexture>(evenColor)),
      m_odd(std::make_shared<SolidColorTexture>(oddColor)),
      m_scaleU(scaleU),
      m_scaleV(scaleV),
      m_useSpatial3D(useSpatial3D) {}

CheckerTexture::CheckerTexture(std::shared_ptr<const Texture> evenTex,
                               std::shared_ptr<const Texture> oddTex,
                               double scaleU,
                               double scaleV,
                               bool useSpatial3D)
    : m_even(std::move(evenTex)),
      m_odd(std::move(oddTex)),
      m_scaleU(scaleU),
      m_scaleV(scaleV),
      m_useSpatial3D(useSpatial3D) {}

Color CheckerTexture::sample(double u, double v, const Point3& worldPoint) const {
    if (!m_even || !m_odd) {
        return Color(1.0, 0.0, 1.0); // Magenta de diagnóstico se ponteiro nulo
    }

    int parity = 0;
    if (m_useSpatial3D) {
        const int ix = static_cast<int>(std::floor(worldPoint.x * m_scaleU));
        const int iy = static_cast<int>(std::floor(worldPoint.y * m_scaleU));
        const int iz = static_cast<int>(std::floor(worldPoint.z * m_scaleV));
        parity = (ix + iy + iz) & 1;
    } else {
        // Wrap cíclico em [0, 1) para suportar repetições de UV sem costura
        const double wrappedU = u - std::floor(u);
        const double wrappedV = v - std::floor(v);
        const int    iu       = static_cast<int>(std::floor(wrappedU * m_scaleU));
        const int    iv       = static_cast<int>(std::floor(wrappedV * m_scaleV));
        parity = (iu + iv) & 1;
    }

    return (parity == 0) ? m_even->sample(u, v, worldPoint)
                         : m_odd->sample(u, v, worldPoint);
}

} // namespace cg
