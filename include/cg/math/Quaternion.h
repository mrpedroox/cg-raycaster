#pragma once

#include "cg/math/Mat4.h"
#include "cg/math/Vec3.h"

namespace cg {

// Quatérnio unitário q = w + x*i + y*j + z*k para rotações 3D em eixo arbitrário (Item 1.4.2).
// Alinhado à dedução matricial/sanduíche v' = q * v * q* (M_q = L_q * R_{q*}).
struct Quaternion {
    double w{1.0};
    double x{0.0};
    double y{0.0};
    double z{0.0};

    constexpr Quaternion() = default;
    constexpr Quaternion(double w_, double x_, double y_, double z_)
        : w(w_), x(x_), y(y_), z(z_) {}

    static Quaternion identity() { return Quaternion(1.0, 0.0, 0.0, 0.0); }
    static Quaternion fromAxisAngle(const Vec3& axisDir, double radians);

    double     norm() const;
    Quaternion normalized() const;
    Quaternion conjugate() const { return Quaternion(w, -x, -y, -z); }

    Quaternion operator*(const Quaternion& rhs) const;

    // Aplica rotação v' = q * (0, v) * q* assumindo quatérnio unitário
    Vec3 rotate(const Vec3& v) const;

    // Converte quatérnio unitário para matriz de rotação homogênea 4x4 (M_q = L_q * R_{q*})
    Mat4 toMat4() const;
};

} // namespace cg
