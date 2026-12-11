#pragma once

#include "cg/math/Vec3.h"

namespace cg {

// Matriz 4x4 row-major usando convenção de vetor coluna (M * p)
struct Mat4 {
    double m[4][4];

    Mat4();
    static Mat4 identity();

    Mat4 operator*(const Mat4& rhs) const;
    Mat4 transpose() const;

    Point3 transformPoint(const Point3& p) const;  // M * (p, 1)
    Vec3   transformVector(const Vec3& v) const;   // M * (v, 0)

    // TODO(Membro A - M1): implementar determinante e inversa analítica 4x4
    double determinant() const;
    Mat4   inverse() const;
};

} // namespace cg
