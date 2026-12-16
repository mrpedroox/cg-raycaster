#include "cg/transform/Transform.h"

#include <cmath>
#include <stdexcept>
#include "cg/math/Quaternion.h"

namespace cg {

Transform::Transform()
    : m_matrix(Mat4::identity()),
      m_inverse(Mat4::identity()),
      m_invTranspose(Mat4::identity()),
      m_flipsHandedness(false) {}

Transform::Transform(const Mat4& matrix)
    : m_matrix(matrix),
      m_inverse(matrix.inverse()),
      m_invTranspose(m_inverse.transpose()),
      m_flipsHandedness(matrix.determinant() < 0.0) {}

Transform::Transform(const Mat4& matrix, const Mat4& inverse, bool flipsHandedness)
    : m_matrix(matrix),
      m_inverse(inverse),
      m_invTranspose(inverse.transpose()),
      m_flipsHandedness(flipsHandedness) {}

Transform Transform::identity() {
    return Transform();
}

Transform Transform::translate(double dx, double dy, double dz) {
    Mat4 m   = Mat4::identity();
    Mat4 inv = Mat4::identity();
    m.m[0][3]   = dx;
    m.m[1][3]   = dy;
    m.m[2][3]   = dz;
    inv.m[0][3] = -dx;
    inv.m[1][3] = -dy;
    inv.m[2][3] = -dz;
    return Transform(m, inv, false);
}

Transform Transform::rotateX(double radians) {
    const double c = std::cos(radians);
    const double s = std::sin(radians);
    Mat4 m = Mat4::identity();
    m.m[1][1] = c;
    m.m[1][2] = -s;
    m.m[2][1] = s;
    m.m[2][2] = c;
    return Transform(m, m.transpose(), false);
}

Transform Transform::rotateY(double radians) {
    const double c = std::cos(radians);
    const double s = std::sin(radians);
    Mat4 m = Mat4::identity();
    m.m[0][0] = c;
    m.m[0][2] = s;
    m.m[2][0] = -s;
    m.m[2][2] = c;
    return Transform(m, m.transpose(), false);
}

Transform Transform::rotateZ(double radians) {
    const double c = std::cos(radians);
    const double s = std::sin(radians);
    Mat4 m = Mat4::identity();
    m.m[0][0] = c;
    m.m[0][1] = -s;
    m.m[1][0] = s;
    m.m[1][1] = c;
    return Transform(m, m.transpose(), false);
}

Transform Transform::rotateArbitraryAxis(const Point3& axisOrigin,
                                         const Vec3& axisDir,
                                         double radians) {
    // M = T(P0) * R_quat(axisDir, radians) * T(-P0)
    const Quaternion q   = Quaternion::fromAxisAngle(axisDir, radians);
    const Mat4       rot = q.toMat4();
    const Transform  rTransform(rot, rot.transpose(), false);
    return translate(axisOrigin.x, axisOrigin.y, axisOrigin.z) *
           rTransform *
           translate(-axisOrigin.x, -axisOrigin.y, -axisOrigin.z);
}

Transform Transform::scale(double sx, double sy, double sz) {
    if (std::abs(sx) <= 1e-12 || std::abs(sy) <= 1e-12 || std::abs(sz) <= 1e-12) {
        throw std::invalid_argument("Transform::scale: fatores de escala nao podem ser zero");
    }
    Mat4 m   = Mat4::identity();
    Mat4 inv = Mat4::identity();
    m.m[0][0]   = sx;
    m.m[1][1]   = sy;
    m.m[2][2]   = sz;
    inv.m[0][0] = 1.0 / sx;
    inv.m[1][1] = 1.0 / sy;
    inv.m[2][2] = 1.0 / sz;
    const bool flips = (sx * sy * sz) < 0.0;
    return Transform(m, inv, flips);
}

Transform Transform::scaleAround(const Point3& pivot, double sx, double sy, double sz) {
    return translate(pivot.x, pivot.y, pivot.z) *
           scale(sx, sy, sz) *
           translate(-pivot.x, -pivot.y, -pivot.z);
}

Transform Transform::shear(double shXY,
                           double shXZ,
                           double shYX,
                           double shYZ,
                           double shZX,
                           double shZY,
                           const Point3& pivot) {
    // Convenção clássica de cisalhamento 3D em torno do ponto de referência pivot:
    // x' = x + shXY*y + shXZ*z
    // y' = shYX*x + y + shYZ*z
    // z' = shZX*x + shZY*y + z
    Mat4 s = Mat4::identity();
    s.m[0][1] = shXY;
    s.m[0][2] = shXZ;
    s.m[1][0] = shYX;
    s.m[1][2] = shYZ;
    s.m[2][0] = shZX;
    s.m[2][1] = shZY;

    const Transform linearShear(s);
    return translate(pivot.x, pivot.y, pivot.z) *
           linearShear *
           translate(-pivot.x, -pivot.y, -pivot.z);
}

Transform Transform::mirror(const Point3& planePoint, const Vec3& planeNormal) {
    // Reflexão de Householder afim em relação a plano arbitrário (P0, n):
    // H = I - 2 * n * n^T,  t = 2 * (n · P0) * n.
    // Propriedade: M^-1 == M (involução) e det(M) == -1 (flipsHandedness = true).
    const double len = planeNormal.length();
    if (len <= 1e-12) {
        throw std::invalid_argument("Transform::mirror: normal do plano nao pode ser nula");
    }
    const Vec3   n = planeNormal / len;
    const double d = n.x * planePoint.x + n.y * planePoint.y + n.z * planePoint.z;
    const double nv[3] = {n.x, n.y, n.z};

    Mat4 m = Mat4::identity();
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            m.m[r][c] -= 2.0 * nv[r] * nv[c];
        }
        m.m[r][3] = 2.0 * d * nv[r];
    }
    return Transform(m, m, true);
}

Transform Transform::operator*(const Transform& rhs) const {
    return Transform(
        m_matrix * rhs.m_matrix,
        rhs.m_inverse * m_inverse,
        m_flipsHandedness != rhs.m_flipsHandedness
    );
}

Point3 Transform::transformPoint(const Point3& p) const {
    return m_matrix.transformPoint(p);
}

Vec3 Transform::transformVector(const Vec3& v) const {
    return m_matrix.transformVector(v);
}

Vec3 Transform::transformNormal(const Vec3& localNormal) const {
    return m_invTranspose.transformVector(localNormal).normalized();
}

Ray Transform::inverseTransformRay(const Ray& worldRay) const {
    // NÃO normalizar direction: mantém t_local == t_world sob scale e shear!
    return Ray(
        m_inverse.transformPoint(worldRay.origin),
        m_inverse.transformVector(worldRay.direction)
    );
}

} // namespace cg
