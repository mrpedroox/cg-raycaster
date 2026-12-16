#pragma once

#include <string>
#include "cg/scene/Light.h"

namespace cg {

// Requisito 1.5.1 (Obrigatório): Fonte luminosa Pontual
class PointLight : public Light {
public:
    PointLight(const Point3& position,
               const Color& intensity,
               double c0 = 1.0,
               double c1 = 0.0,
               double c2 = 0.0,
               std::string name = "PointLight");

    LightSample sampleLi(const Point3& hitPoint) const override;
    const char* typeName() const override { return "PointLight"; }

    // Getters & Setters para edição interativa ao vivo na apresentação / GUI
    const Point3& position() const { return m_position; }
    void          setPosition(const Point3& position) { m_position = position; }

    const Color& intensity() const { return m_intensity; }
    void         setIntensity(const Color& intensity) { m_intensity = intensity; }

    double c0() const { return m_c0; }
    double c1() const { return m_c1; }
    double c2() const { return m_c2; }
    void   setAttenuation(double c0, double c1, double c2);

private:
    Point3 m_position;
    Color  m_intensity;
    double m_c0{1.0};
    double m_c1{0.0};
    double m_c2{0.0};
};

} // namespace cg
