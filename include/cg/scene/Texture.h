#pragma once

#include <memory>
#include "cg/math/Vec3.h"

namespace cg {

class Texture {
public:
    virtual ~Texture() = default;
    virtual Color sample(double u, double v, const Point3& worldPoint) const = 0;
};

// Textura de cor constante (útil como base ou fallback)
class SolidColorTexture : public Texture {
public:
    explicit SolidColorTexture(const Color& color = Color(1.0, 1.0, 1.0));

    Color sample(double u, double v, const Point3& worldPoint) const override;

    const Color& color() const { return m_color; }
    void         setColor(const Color& color) { m_color = color; }

private:
    Color m_color;
};

// Textura procedural em tabuleiro de xadrez (UV 2D ou espacial 3D)
class CheckerTexture : public Texture {
public:
    CheckerTexture(const Color& evenColor,
                   const Color& oddColor,
                   double scaleU = 8.0,
                   double scaleV = 8.0,
                   bool useSpatial3D = false);

    CheckerTexture(std::shared_ptr<const Texture> evenTex,
                   std::shared_ptr<const Texture> oddTex,
                   double scaleU = 8.0,
                   double scaleV = 8.0,
                   bool useSpatial3D = false);

    Color sample(double u, double v, const Point3& worldPoint) const override;

private:
    std::shared_ptr<const Texture> m_even;
    std::shared_ptr<const Texture> m_odd;
    double                         m_scaleU{8.0};
    double                         m_scaleV{8.0};
    bool                           m_useSpatial3D{false};
};

} // namespace cg
