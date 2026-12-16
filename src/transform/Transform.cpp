#include "cg/transform/Transform.h"
#include <cmath>
#include <stdexcept>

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
    Mat4 matrix  = Mat4::identity();
    Mat4 inverse = Mat4::identity();

    // Última coluna (coluna 3) armazena o vetor de translação para vetores-coluna
    matrix.m[0][3] = dx;
    matrix.m[1][3] = dy;
    matrix.m[2][3] = dz;

    // Inversa analítica: deslocamento oposto (-dx, -dy, -dz), sem precisar inverter 4x4
    inverse.m[0][3] = -dx;
    inverse.m[1][3] = -dy;
    inverse.m[2][3] = -dz;

    // det(T) = 1 > 0, portanto não inverte a orientação (flipsHandedness = false)
    return Transform(matrix, inverse, false);
}

namespace {

Mat4 transposeLinear3x3(const Mat4& r) {
    Mat4 inv = Mat4::identity();
    for (std::size_t row = 0; row < 3; ++row) {
        for (std::size_t col = 0; col < 3; ++col) {
            inv.m[row][col] = r.m[col][row];
        }
    }
    return inv;
}
}
Transform Transform::rotateX(double radians) {
    const double c = std::cos(radians);
    const double s = std::sin(radians);

    Mat4 matrix  = Mat4::identity();
    matrix.m[1][1] =  c;
    matrix.m[1][2] = -s;
    matrix.m[2][1] =  s;
    matrix.m[2][2] =  c;

    return Transform(matrix, transposeLinear3x3(matrix), false);
}


Transform Transform::rotateY(double radians) {
    const double c = std::cos(radians);
    const double s = std::sin(radians);

    Mat4 matrix  = Mat4::identity();
    matrix.m[0][0] =  c;
    matrix.m[0][2] =  s;
    matrix.m[2][0] = -s;
    matrix.m[2][2] =  c;

    return Transform(matrix, transposeLinear3x3(matrix), false);
}


Transform Transform::rotateZ(double radians) {
    const double c = std::cos(radians);
    const double s = std::sin(radians);

    Mat4 matrix  = Mat4::identity();
    matrix.m[0][0] =  c;
    matrix.m[0][1] = -s;
    matrix.m[1][0] =  s;
    matrix.m[1][1] =  c;

    return Transform(matrix, transposeLinear3x3(matrix), false);
}

Transform Transform::rotateArbitraryAxis(const Point3& axisOrigin,
                                         const Vec3& axisDir,
                                         double radians) {
    if (axisDir.lengthSquared() <= 1e-12) {
        throw std::invalid_argument("Transform::rotateArbitraryAxis: eixo nulo");
    }

    const Vec3   u        = axisDir.normalized();
    const double halfAng  = 0.5 * radians;
    const double w        = std::cos(halfAng);
    const double sinHalf  = std::sin(halfAng);
    const double x        = u.x * sinHalf;
    const double y        = u.y * sinHalf;
    const double z        = u.z * sinHalf;

    Mat4 rot = Mat4::identity();
    rot.m[0][0] = 1.0 - 2.0 * (y * y + z * z);
    rot.m[0][1] = 2.0 * (x * y - w * z);
    rot.m[0][2] = 2.0 * (x * z + w * y);

    rot.m[1][0] = 2.0 * (x * y + w * z);
    rot.m[1][1] = 1.0 - 2.0 * (x * x + z * z);
    rot.m[1][2] = 2.0 * (y * z - w * x);

    rot.m[2][0] = 2.0 * (x * z - w * y);
    rot.m[2][1] = 2.0 * (y * z + w * x);
    rot.m[2][2] = 1.0 - 2.0 * (x * x + y * y);

    const Transform rotationOnly(rot, transposeLinear3x3(rot), false);
    const Transform toOrigin   = Transform::translate(-axisOrigin.x, -axisOrigin.y, -axisOrigin.z);
    const Transform fromOrigin = Transform::translate(axisOrigin.x, axisOrigin.y, axisOrigin.z);

    return fromOrigin * rotationOnly * toOrigin;
}

Transform Transform::scale(double sx, double sy, double sz) {
    if (std::abs(sx) <= 1e-12 || std::abs(sy) <= 1e-12 || std::abs(sz) <= 1e-12) {
        throw std::invalid_argument("Transform::scale: fatores de escala devem ser nao nulos");
    }

    Mat4 matrix  = Mat4::identity();
    Mat4 inverse = Mat4::identity();

    matrix.m[0][0] = sx;
    matrix.m[1][1] = sy;
    matrix.m[2][2] = sz;

    inverse.m[0][0] = 1.0 / sx;
    inverse.m[1][1] = 1.0 / sy;
    inverse.m[2][2] = 1.0 / sz;

    const bool flips = (sx * sy * sz) < 0.0;
    return Transform(matrix, inverse, flips);
}

Transform Transform::scaleAround(const Point3& pivot, double sx, double sy, double sz) {
    const Transform s          = Transform::scale(sx, sy, sz);
    const Transform toOrigin   = Transform::translate(-pivot.x, -pivot.y, -pivot.z);
    const Transform fromOrigin = Transform::translate(pivot.x, pivot.y, pivot.z);

    return fromOrigin * s * toOrigin;
}


Transform Transform::shear(double shXY, double shXZ,
                           double shYX, double shYZ,
                           double shZX, double shZY,
                           const Point3& pivot) {
    Mat4 matrix = Mat4::identity();

    // Linha 0: x' = x + shXY * y + shXZ * z
    matrix.m[0][1] = shXY;
    matrix.m[0][2] = shXZ;

    // Linha 1: y' = shYX * x + y + shYZ * z
    matrix.m[1][0] = shYX;
    matrix.m[1][2] = shYZ;

    // Linha 2: z' = shZX * x + shZY * y + z
    matrix.m[2][0] = shZX;
    matrix.m[2][1] = shZY;

    const double det = matrix.determinant();
    if (std::abs(det) <= 1e-12) {
        throw std::invalid_argument("Transform::shear: matriz de cisalhamento singular");
    }

    const Transform shearOnly(matrix, matrix.inverse(), det < 0.0);
    const Transform toOrigin   = Transform::translate(-pivot.x, -pivot.y, -pivot.z);
    const Transform fromOrigin = Transform::translate(pivot.x, pivot.y, pivot.z);

    return fromOrigin * shearOnly * toOrigin;
}


Transform Transform::mirror(const Point3& planePoint, const Vec3& planeNormal) {
    if (planeNormal.lengthSquared() <= 1e-12) {
        throw std::invalid_argument("Transform::mirror: normal do plano nao pode ser nula");
    }

    const Vec3 n = planeNormal.normalized();

    Mat4 refl = Mat4::identity();
    refl.m[0][0] = 1.0 - 2.0 * n.x * n.x;
    refl.m[0][1] = -2.0 * n.x * n.y;
    refl.m[0][2] = -2.0 * n.x * n.z;

    refl.m[1][0] = -2.0 * n.y * n.x;
    refl.m[1][1] = 1.0 - 2.0 * n.y * n.y;
    refl.m[1][2] = -2.0 * n.y * n.z;

    refl.m[2][0] = -2.0 * n.z * n.x;
    refl.m[2][1] = -2.0 * n.z * n.y;
    refl.m[2][2] = 1.0 - 2.0 * n.z * n.z;

    // A reflexão é sua própria inversa (H_ref^-1 = H_ref) e inverte a orientação (det = -1)
    const Transform reflectionOnly(refl, refl, true);
    const Transform toOrigin   = Transform::translate(-planePoint.x, -planePoint.y, -planePoint.z);
    const Transform fromOrigin = Transform::translate(planePoint.x, planePoint.y, planePoint.z);

    return fromOrigin * reflectionOnly * toOrigin;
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
