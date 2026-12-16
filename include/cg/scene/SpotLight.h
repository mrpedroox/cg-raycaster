#pragma once

#include <string>
#include "cg/math/MathUtils.h"
#include "cg/scene/Light.h"

namespace cg {

// Requisito 1.5.2 (Bônus +1.0): Fonte luminosa Spot (holofote cônico com borda suave opcional)
class SpotLight : public Light {
public:
    // outerCutoffRad: semi-ângulo total de abertura do cone (fora dele -> luz zero).
    // innerCutoffRad: semi-ângulo do núcleo de brilho máximo (entre inner e outer -> penumbra suave).
    // Se innerCutoffRad == outerCutoffRad, o recorte do cone é abrupto (hard cutoff).
    SpotLight(const Point3& position,
              const Vec3& aimDirection,
              const Color& intensity,
              double outerCutoffRad,
              double innerCutoffRad = -1.0,
              double c0 = 1.0,
              double c1 = 0.0,
              double c2 = 0.0,
              std::string name = "SpotLight");

    // Auxiliar conveniente com ângulos em graus (ex.: outerDeg = 25.0, innerDeg = 18.0)
    static SpotLight fromDegrees(const Point3& position,
                                 const Vec3& aimDirection,
                                 const Color& intensity,
                                 double outerCutoffDeg,
                                 double innerCutoffDeg = -1.0,
                                 double c0 = 1.0,
                                 double c1 = 0.0,
                                 double c2 = 0.0,
                                 std::string name = "SpotLight");

    LightSample sampleLi(const Point3& hitPoint) const override;
    const char* typeName() const override { return "SpotLight"; }

    const Point3& position() const { return m_position; }
    void          setPosition(const Point3& position) { m_position = position; }

    // Conveniência para apontar o holofote para um alvo (At) ao vivo na GUI
    void setTarget(const Point3& targetPoint);

    const Vec3& direction() const { return m_axisDir; }
    void        setDirection(const Vec3& aimDirection);

    const Color& intensity() const { return m_intensity; }
    void         setIntensity(const Color& intensity) { m_intensity = intensity; }

    double outerCutoffRadians() const { return m_outerCutoffRad; }
    double innerCutoffRadians() const { return m_innerCutoffRad; }
    void   setCutoffAnglesRadians(double outerCutoffRad, double innerCutoffRad = -1.0);
    void   setCutoffAnglesDegrees(double outerCutoffDeg, double innerCutoffDeg = -1.0);

    double c0() const { return m_c0; }
    double c1() const { return m_c1; }
    double c2() const { return m_c2; }
    void   setAttenuation(double c0, double c1, double c2);

private:
    Point3 m_position;
    Vec3   m_axisDir{0.0, -1.0, 0.0};
    Color  m_intensity;
    double m_outerCutoffRad{degToRad(30.0)};
    double m_innerCutoffRad{degToRad(22.0)};
    double m_cosOuter{0.8660254037844386};
    double m_cosInner{0.9271838545667874};
    double m_c0{1.0};
    double m_c1{0.0};
    double m_c2{0.0};
};

} // namespace cg
