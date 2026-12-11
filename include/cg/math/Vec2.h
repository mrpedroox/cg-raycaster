#pragma once

namespace cg {

struct Vec2 {
    double u{0.0};
    double v{0.0};

    constexpr Vec2() = default;
    constexpr Vec2(double u_, double v_) : u(u_), v(v_) {}
};

} // namespace cg
