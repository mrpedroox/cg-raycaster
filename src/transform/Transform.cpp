#include "cg/transform/Transform.h"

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

Transform Transform::translate(double, double, double) {
    // TODO(Membro A - M1): implementar matriz de translação e sua inversa
    throw std::logic_error("Transform::translate() not implemented yet (TODO M1 - Membro A)");
}

Transform Transform::rotateX(double) {
    // TODO(Membro A - M2): implementar rotação em torno do eixo X
    throw std::logic_error("Transform::rotateX() not implemented yet (TODO M2 - Membro A)");
}

Transform Transform::rotateY(double) {
    // TODO(Membro A - M2): implementar rotação em torno do eixo Y
    throw std::logic_error("Transform::rotateY() not implemented yet (TODO M2 - Membro A)");
}

Transform Transform::rotateZ(double) {
    // TODO(Membro A - M2): implementar rotação em torno do eixo Z
    throw std::logic_error("Transform::rotateZ() not implemented yet (TODO M2 - Membro A)");
}

Transform Transform::rotateArbitraryAxis(const Point3&, const Vec3&, double) {
    // TODO(Membro A - M2): implementar rotação em eixo arbitrário via Quaternion
    throw std::logic_error("Transform::rotateArbitraryAxis() not implemented yet (TODO M2 - Membro A)");
}

Transform Transform::scale(double, double, double) {
    // TODO(Membro A - M1): implementar escala e sua inversa
    throw std::logic_error("Transform::scale() not implemented yet (TODO M1 - Membro A)");
}

Transform Transform::scaleAround(const Point3&, double, double, double) {
    // TODO(Membro A - M1): implementar escala em torno de pivô
    throw std::logic_error("Transform::scaleAround() not implemented yet (TODO M1 - Membro A)");
}

Transform Transform::shear(double, double, double, double, double, double, const Point3&) {
    // TODO(Membro A - M3): implementar cisalhamento (+0.5)
    throw std::logic_error("Transform::shear() not implemented yet (TODO M3 - Membro A)");
}

Transform Transform::mirror(const Point3&, const Vec3&) {
    // TODO(Membro A - M3): implementar espelho em plano arbitrário via Householder (+0.5)
    throw std::logic_error("Transform::mirror() not implemented yet (TODO M3 - Membro A)");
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
