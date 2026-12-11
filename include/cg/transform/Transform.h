#pragma once

#include "cg/geometry/Ray.h"
#include "cg/math/Mat4.h"
#include "cg/math/Vec3.h"

namespace cg {

class Transform {
public:
    Transform(); // Identidade
    explicit Transform(const Mat4& matrix);
    Transform(const Mat4& matrix, const Mat4& inverse, bool flipsHandedness = false);

    // Obrigatórias (1.4.1 - 1.4.3)
    static Transform identity();
    static Transform translate(double dx, double dy, double dz);
    static Transform rotateX(double radians);
    static Transform rotateY(double radians);
    static Transform rotateZ(double radians);

    // 1.4.2 Rotação em torno de eixo arbitrário (ponto P0 + direção) via Quaternion:
    // M = T(P0) * R_quat(axisDir, radians) * T(-P0)
    static Transform rotateArbitraryAxis(const Point3& axisOrigin,
                                         const Vec3& axisDir,
                                         double radians);

    static Transform scale(double sx, double sy, double sz);
    static Transform scaleAround(const Point3& pivot, double sx, double sy, double sz);

    // Bônus (1.4.4 e 1.4.5)
    static Transform shear(double shXY, double shXZ,
                           double shYX, double shYZ,
                           double shZX, double shZY,
                           const Point3& pivot = {0.0, 0.0, 0.0});

    // Reflexão de Householder afim em relação a plano arbitrário (planePoint, planeNormal)
    static Transform mirror(const Point3& planePoint, const Vec3& planeNormal);

    // Composição: (A * B) aplica B primeiro e depois A
    Transform operator*(const Transform& rhs) const;

    Point3 transformPoint(const Point3& p) const;          // M * (p, 1)
    Vec3   transformVector(const Vec3& v) const;           // M * (v, 0)
    Vec3   transformNormal(const Vec3& localNormal) const; // normalize((M^-1)^T * (n, 0))

    // ATENÇÃO: NÃO normaliza direction no espaço local, preservando t_local == t_world!
    Ray inverseTransformRay(const Ray& worldRay) const;

    const Mat4& matrix() const { return m_matrix; }
    const Mat4& inverse() const { return m_inverse; }
    bool flipsHandedness() const { return m_flipsHandedness; } // det(M) < 0 (espelho)

private:
    Mat4 m_matrix;
    Mat4 m_inverse;
    Mat4 m_invTranspose;
    bool m_flipsHandedness{false};
};

} // namespace cg
