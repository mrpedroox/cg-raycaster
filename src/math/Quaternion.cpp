#include "cg/math/Quaternion.h"

#include <cmath>
#include <stdexcept>

namespace cg {

Quaternion Quaternion::fromAxisAngle(const Vec3& axisDir, double radians) {
    const double len = axisDir.length();
    if (len <= 1e-12) {
        throw std::invalid_argument("Quaternion::fromAxisAngle: eixo de rotacao nulo");
    }
    const Vec3   u    = axisDir / len;
    const double half = 0.5 * radians;
    const double s    = std::sin(half);
    const double c    = std::cos(half);
    return Quaternion(c, u.x * s, u.y * s, u.z * s).normalized();
}

double Quaternion::norm() const {
    return std::sqrt(w * w + x * x + y * y + z * z);
}

Quaternion Quaternion::normalized() const {
    const double n = norm();
    if (n <= 1e-12) {
        return Quaternion::identity();
    }
    return Quaternion(w / n, x / n, y / n, z / n);
}

Quaternion Quaternion::operator*(const Quaternion& r) const {
    return Quaternion(
        w * r.w - x * r.x - y * r.y - z * r.z,
        w * r.x + x * r.w + y * r.z - z * r.y,
        w * r.y - x * r.z + y * r.w + z * r.x,
        w * r.z + x * r.y - y * r.x + z * r.w
    );
}

Vec3 Quaternion::rotate(const Vec3& v) const {
    const Quaternion q   = normalized();
    const Quaternion p(0.0, v.x, v.y, v.z);
    const Quaternion res = (q * p) * q.conjugate();
    return Vec3(res.x, res.y, res.z);
}

Mat4 Quaternion::toMat4() const {
    const Quaternion q  = normalized();
    const double     xx = q.x * q.x;
    const double     yy = q.y * q.y;
    const double     zz = q.z * q.z;
    const double     xy = q.x * q.y;
    const double     xz = q.x * q.z;
    const double     yz = q.y * q.z;
    const double     wx = q.w * q.x;
    const double     wy = q.w * q.y;
    const double     wz = q.w * q.z;

    Mat4 mat = Mat4::identity();
    mat.m[0][0] = 1.0 - 2.0 * (yy + zz);
    mat.m[0][1] = 2.0 * (xy - wz);
    mat.m[0][2] = 2.0 * (xz + wy);

    mat.m[1][0] = 2.0 * (xy + wz);
    mat.m[1][1] = 1.0 - 2.0 * (xx + zz);
    mat.m[1][2] = 2.0 * (yz - wx);

    mat.m[2][0] = 2.0 * (xz - wy);
    mat.m[2][1] = 2.0 * (yz + wx);
    mat.m[2][2] = 1.0 - 2.0 * (xx + yy);
    return mat;
}

} // namespace cg
