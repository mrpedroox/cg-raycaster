#pragma once

#include <cmath>
#include <cstddef>
#include <stdexcept>
#include "cg/math/MathUtils.h"

namespace cg {

// Vetor 3D (coordenada homogênea implícita w = 0)
struct Vec3 {
    double x{0.0};
    double y{0.0};
    double z{0.0};

    constexpr Vec3() = default;
    constexpr Vec3(double x_, double y_, double z_) : x(x_), y(y_), z(z_) {}

    double operator[](std::size_t idx) const {
        switch (idx) {
            case 0: return x;
            case 1: return y;
            case 2: return z;
            default: throw std::out_of_range("Vec3 index out of range");
        }
    }

    double& operator[](std::size_t idx) {
        switch (idx) {
            case 0: return x;
            case 1: return y;
            case 2: return z;
            default: throw std::out_of_range("Vec3 index out of range");
        }
    }

    constexpr Vec3 operator-() const { return Vec3(-x, -y, -z); }
    constexpr Vec3 operator+(const Vec3& rhs) const { return Vec3(x + rhs.x, y + rhs.y, z + rhs.z); }
    constexpr Vec3 operator-(const Vec3& rhs) const { return Vec3(x - rhs.x, y - rhs.y, z - rhs.z); }
    constexpr Vec3 operator*(double scalar) const { return Vec3(x * scalar, y * scalar, z * scalar); }
    constexpr Vec3 operator/(double scalar) const { return Vec3(x / scalar, y / scalar, z / scalar); }

    Vec3& operator+=(const Vec3& rhs) {
        x += rhs.x;
        y += rhs.y;
        z += rhs.z;
        return *this;
    }

    Vec3& operator-=(const Vec3& rhs) {
        x -= rhs.x;
        y -= rhs.y;
        z -= rhs.z;
        return *this;
    }

    Vec3& operator*=(double scalar) {
        x *= scalar;
        y *= scalar;
        z *= scalar;
        return *this;
    }

    constexpr double lengthSquared() const { return x * x + y * y + z * z; }
    double length() const { return std::sqrt(lengthSquared()); }

    Vec3 normalized() const {
        const double len = length();
        if (len <= 1e-12) {
            return Vec3(0.0, 0.0, 0.0);
        }
        return Vec3(x / len, y / len, z / len);
    }
};

// Ponto 3D (coordenada homogênea implícita w = 1)
// Decisão anti-bug: Point3 + Point3 é proibido em tempo de compilação!
struct Point3 {
    double x{0.0};
    double y{0.0};
    double z{0.0};

    constexpr Point3() = default;
    constexpr Point3(double x_, double y_, double z_) : x(x_), y(y_), z(z_) {}

    double operator[](std::size_t idx) const {
        switch (idx) {
            case 0: return x;
            case 1: return y;
            case 2: return z;
            default: throw std::out_of_range("Point3 index out of range");
        }
    }

    double& operator[](std::size_t idx) {
        switch (idx) {
            case 0: return x;
            case 1: return y;
            case 2: return z;
            default: throw std::out_of_range("Point3 index out of range");
        }
    }

    constexpr Point3 operator+(const Vec3& displacement) const {
        return Point3(x + displacement.x, y + displacement.y, z + displacement.z);
    }

    constexpr Point3 operator-(const Vec3& displacement) const {
        return Point3(x - displacement.x, y - displacement.y, z - displacement.z);
    }

    constexpr Vec3 operator-(const Point3& other) const {
        return Vec3(x - other.x, y - other.y, z - other.z);
    }
};

// Cor RGB linear
struct Color {
    double r{0.0};
    double g{0.0};
    double b{0.0};

    constexpr Color() = default;
    constexpr Color(double r_, double g_, double b_) : r(r_), g(g_), b(b_) {}

    constexpr Color operator+(const Color& rhs) const {
        return Color(r + rhs.r, g + rhs.g, b + rhs.b);
    }

    constexpr Color operator*(double scalar) const {
        return Color(r * scalar, g * scalar, b * scalar);
    }

    Color& operator+=(const Color& rhs) {
        r += rhs.r;
        g += rhs.g;
        b += rhs.b;
        return *this;
    }
};

constexpr Vec3 operator*(double scalar, const Vec3& v) {
    return Vec3(v.x * scalar, v.y * scalar, v.z * scalar);
}

constexpr Color operator*(double scalar, const Color& c) {
    return Color(c.r * scalar, c.g * scalar, c.b * scalar);
}

constexpr double dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

constexpr Vec3 cross(const Vec3& a, const Vec3& b) {
    return Vec3(
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    );
}

constexpr Vec3 reflect(const Vec3& incident, const Vec3& unitNormal) {
    return incident - unitNormal * (2.0 * dot(incident, unitNormal));
}

constexpr Color hadamard(const Color& a, const Color& b) {
    return Color(a.r * b.r, a.g * b.g, a.b * b.b);
}

inline Color clampColor(const Color& c) {
    return Color(clamp(c.r, 0.0, 1.0), clamp(c.g, 0.0, 1.0), clamp(c.b, 0.0, 1.0));
}

} // namespace cg
