#pragma once

#include <algorithm>
#include <limits>

namespace cg {

constexpr double EPSILON     = 1e-6;
constexpr double SHADOW_BIAS = 1e-4;
constexpr double PI          = 3.14159265358979323846;
constexpr double INF         = std::numeric_limits<double>::infinity();

constexpr double degToRad(double degrees) {
    return degrees * (PI / 180.0);
}

constexpr double radToDeg(double radians) {
    return radians * (180.0 / PI);
}

inline double clamp(double value, double minVal, double maxVal) {
    return std::max(minVal, std::min(value, maxVal));
}

} // namespace cg
