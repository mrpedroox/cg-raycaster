#pragma once

#include <cmath>
#include <stdexcept>
#include "cg/math/Mat4.h"
#include "cg/math/Vec3.h"

namespace cg {

// Quatérnio de Hamilton: q = w + x*i + y*j + z*k
struct Quaternion {
    double w{1.0};
    double x{0.0};
    double y{0.0};
    double z{0.0};

    constexpr Quaternion() = default;
    constexpr Quaternion(double w_, double x_, double y_, double z_)
        : w(w_), x(x_), y(y_), z(z_) {}

    static constexpr Quaternion identity() {
        return Quaternion(1.0, 0.0, 0.0, 0.0);
    }

    // Constrói quatérnio unitário de rotação em torno de eixo arbitrário (regra da mão direita)
    static Quaternion fromAxisAngle(const Vec3& axis, double radians) {
        if (axis.lengthSquared() <= 1e-12) {
            throw std::invalid_argument("Quaternion::fromAxisAngle: eixo de rotacao nulo");
        }
        const Vec3   u       = axis.normalized();
        const double halfAng = 0.5 * radians;
        const double s       = std::sin(halfAng);
        return Quaternion(std::cos(halfAng), u.x * s, u.y * s, u.z * s);
    }

    constexpr Quaternion operator-() const {
        return Quaternion(-w, -x, -y, -z);
    }

    constexpr Quaternion operator+(const Quaternion& rhs) const {
        return Quaternion(w + rhs.w, x + rhs.x, y + rhs.y, z + rhs.z);
    }

    constexpr Quaternion operator-(const Quaternion& rhs) const {
        return Quaternion(w - rhs.w, x - rhs.x, y - rhs.y, z - rhs.z);
    }

    constexpr Quaternion operator*(double scalar) const {
        return Quaternion(w * scalar, x * scalar, y * scalar, z * scalar);
    }

    constexpr Quaternion operator/(double scalar) const {
        return Quaternion(w / scalar, x / scalar, y / scalar, z / scalar);
    }

    // Produto de Hamilton (composição de rotações: (q1 * q2) aplica q2 primeiro e depois q1)
    constexpr Quaternion operator*(const Quaternion& rhs) const {
        return Quaternion(
            w * rhs.w - x * rhs.x - y * rhs.y - z * rhs.z,
            w * rhs.x + x * rhs.w + y * rhs.z - z * rhs.y,
            w * rhs.y - x * rhs.z + y * rhs.w + z * rhs.x,
            w * rhs.z + x * rhs.y - y * rhs.x + z * rhs.w
        );
    }

    constexpr double normSquared() const {
        return w * w + x * x + y * y + z * z;
    }

    double norm() const {
        return std::sqrt(normSquared());
    }

    Quaternion normalized() const {
        const double n = norm();
        if (n <= 1e-12) {
            return identity();
        }
        return (*this) / n;
    }

    constexpr Quaternion conjugate() const {
        return Quaternion(w, -x, -y, -z);
    }

    Quaternion inverse() const {
        const double nSq = normSquared();
        if (nSq <= 1e-12) {
            throw std::runtime_error("Quaternion::inverse: quatérnio de norma nula");
        }
        return conjugate() / nSq;
    }

    // Rotaciona vetor 3D via fórmula expandida de Hamilton/Rodrigues (evita montar Mat4)
    Vec3 rotate(const Vec3& v) const {
        const Quaternion q = normalized();
        const Vec3       u(q.x, q.y, q.z);
        const Vec3       t = 2.0 * cross(u, v);
        return v + q.w * t + cross(u, t);
    }

    // Rotaciona ponto 3D em torno de um pivô arbitrário
    Point3 rotatePoint(const Point3& p, const Point3& pivot = Point3(0.0, 0.0, 0.0)) const {
        return pivot + rotate(p - pivot);
    }

    // Converte para matriz homogênea 4x4 row-major (convenção vetor-coluna M * p)
    Mat4 toMat4() const {
        const Quaternion q = normalized();

        const double xx = q.x * q.x;
        const double yy = q.y * q.y;
        const double zz = q.z * q.z;
        const double xy = q.x * q.y;
        const double xz = q.x * q.z;
        const double yz = q.y * q.z;
        const double wx = q.w * q.x;
        const double wy = q.w * q.y;
        const double wz = q.w * q.z;

        Mat4 rot = Mat4::identity();
        rot.m[0][0] = 1.0 - 2.0 * (yy + zz);
        rot.m[0][1] = 2.0 * (xy - wz);
        rot.m[0][2] = 2.0 * (xz + wy);

        rot.m[1][0] = 2.0 * (xy + wz);
        rot.m[1][1] = 1.0 - 2.0 * (xx + zz);
        rot.m[1][2] = 2.0 * (yz - wx);

        rot.m[2][0] = 2.0 * (xz - wy);
        rot.m[2][1] = 2.0 * (yz + wx);
        rot.m[2][2] = 1.0 - 2.0 * (xx + yy);

        return rot;
    }
};

constexpr Quaternion operator*(double scalar, const Quaternion& q) {
    return Quaternion(q.w * scalar, q.x * scalar, q.y * scalar, q.z * scalar);
}

constexpr double dot(const Quaternion& a, const Quaternion& b) {
    return a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z;
}

// Interpolação esférica (SLERP) pelo menor arco entre duas orientações
inline Quaternion slerp(const Quaternion& a, const Quaternion& b, double t) {
    Quaternion qa = a.normalized();
    Quaternion qb = b.normalized();

    double cosTheta = dot(qa, qb);
    if (cosTheta < 0.0) {
        qb       = -qb;
        cosTheta = -cosTheta;
    }

    if (cosTheta > 0.9995) {
        return (qa + t * (qb - qa)).normalized();
    }

    const double theta    = std::acos(cosTheta);
    const double sinTheta = std::sin(theta);
    const double w0       = std::sin((1.0 - t) * theta) / sinTheta;
    const double w1       = std::sin(t * theta) / sinTheta;
    return (w0 * qa + w1 * qb).normalized();
}

} // namespace cg
