#include "cg/math/Mat4.h"

#include <cmath>
#include <stdexcept>

namespace cg {

Mat4::Mat4() {
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            m[r][c] = (r == c) ? 1.0 : 0.0;
        }
    }
}

Mat4 Mat4::identity() {
    return Mat4();
}

Mat4 Mat4::operator*(const Mat4& rhs) const {
    Mat4 result;
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            double sum = 0.0;
            for (int k = 0; k < 4; ++k) {
                sum += m[r][k] * rhs.m[k][c];
            }
            result.m[r][c] = sum;
        }
    }
    return result;
}

Mat4 Mat4::transpose() const {
    Mat4 result;
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            result.m[r][c] = m[c][r];
        }
    }
    return result;
}

Point3 Mat4::transformPoint(const Point3& p) const {
    const double x = m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z + m[0][3];
    const double y = m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z + m[1][3];
    const double z = m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z + m[2][3];
    const double w = m[3][0] * p.x + m[3][1] * p.y + m[3][2] * p.z + m[3][3];
    if (std::abs(w - 1.0) > 1e-12 && std::abs(w) > 1e-12) {
        return Point3(x / w, y / w, z / w);
    }
    return Point3(x, y, z);
}

Vec3 Mat4::transformVector(const Vec3& v) const {
    return Vec3(
        m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z,
        m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z,
        m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z
    );
}

double Mat4::determinant() const {
    // TODO(Membro A - M1): implementar determinante 4x4 completo
    throw std::logic_error("Mat4::determinant() not implemented yet (TODO M1 - Membro A)");
}

Mat4 Mat4::inverse() const {
    // TODO(Membro A - M1): implementar inversa analítica 4x4
    throw std::logic_error("Mat4::inverse() not implemented yet (TODO M1 - Membro A)");
}

} // namespace cg
