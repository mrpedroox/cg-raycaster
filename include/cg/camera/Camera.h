#pragma once

#include "cg/geometry/Ray.h"
#include "cg/math/Vec3.h"

namespace cg {

enum class ProjectionType { Perspective, Orthographic, Oblique };

class Camera {
public:
    Camera();

    // ATENÇÃO (Item 2.1.3): upPoint é um PONTO no mundo (v_up = upPoint - eye).
    void setLookAt(const Point3& eye, const Point3& at, const Point3& upPoint);
    void setLookAtWithUpVector(const Point3& eye, const Point3& at, const Vec3& upVector);

    // Itens 2.2.1 e 2.2.2
    void setWindow(double focalDistance, double xmin, double xmax, double ymin, double ymax);
    void setProjection(ProjectionType type);
    void setObliqueParams(double scaleL, double angleRad); // Cavalier: L=1.0; Cabinet: L=0.5

    // Itens 3.1.1.1 (factor < 1 -> zoom out) e 3.1.1.2 (factor > 1 -> zoom in)
    void zoom(double factor);

    // Navegação interativa 6-DOF (útil na apresentação ao vivo e na GUI)
    void moveLocal(double dRight, double dUp, double dForward);
    void pitch(double radians); // Rotação em torno do eixo local right
    void yaw(double radians);   // Rotação em torno do eixo local up
    void roll(double radians);  // Rotação em torno do eixo de visada

    // pixelX em [0, width], pixelY em [0, height] (origem no canto superior esquerdo)
    Ray generateRay(double pixelX, double pixelY, int imageWidth, int imageHeight) const;

    // Projeta um ponto 3D do mundo para coordenadas de pixel (pixelX, pixelY) em [0,W] x [0,H].
    // Retorna false se o ponto estiver atras do plano da camera (zFront <= 1e-4) ou dimensoes invalidas.
    bool projectPoint(const Point3& worldPoint,
                      int imageWidth,
                      int imageHeight,
                      double& outPixelX,
                      double& outPixelY) const;

    const Point3&  eye() const { return m_eye; }
    const Point3&  at() const { return m_at; }
    const Point3&  upPoint() const { return m_upPoint; }
    const Vec3&    right() const { return m_ic; }
    const Vec3&    up() const { return m_jc; }
    const Vec3&    back() const { return m_kc; } // Olha na direção -m_kc
    double         focalDistance() const { return m_focalDistance; }
    double         xmin() const { return m_xmin; }
    double         xmax() const { return m_xmax; }
    double         ymin() const { return m_ymin; }
    double         ymax() const { return m_ymax; }
    ProjectionType projection() const { return m_projection; }
    double         obliqueScaleL() const { return m_obliqueScaleL; }
    double         obliqueAngleRad() const { return m_obliqueAngleRad; }

private:
    Point3         m_eye{6.0, 5.0, 12.0};
    Point3         m_at{6.0, 3.0, 5.0};
    Point3         m_upPoint{6.0, 6.0, 12.0};
    Vec3           m_ic{1.0, 0.0, 0.0}; // +X da câmera (direita)
    Vec3           m_jc{0.0, 1.0, 0.0}; // +Y da câmera (cima)
    Vec3           m_kc{0.0, 0.0, 1.0}; // +Z da câmera (atrás; visada em -kc)

    double         m_focalDistance{1.0};
    double         m_xmin{-1.0};
    double         m_xmax{1.0};
    double         m_ymin{-1.0};
    double         m_ymax{1.0};

    ProjectionType m_projection{ProjectionType::Perspective};
    double         m_obliqueScaleL{0.5};
    double         m_obliqueAngleRad{0.7853981633974483}; // 45 graus
};

} // namespace cg
