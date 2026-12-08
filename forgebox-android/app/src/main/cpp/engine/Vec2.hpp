#pragma once

#include <algorithm>
#include <cmath>

namespace forgebox {

inline constexpr double kPi = 3.14159265358979323846;
inline constexpr double kTwoPi = 2.0 * kPi;

struct Vec2 {
    double x{0.0};
    double y{0.0};

    constexpr Vec2() noexcept = default;
    constexpr Vec2(double x_, double y_) noexcept : x(x_), y(y_) {}

    constexpr Vec2 operator+(const Vec2& o) const noexcept { return {x + o.x, y + o.y}; }
    constexpr Vec2 operator-(const Vec2& o) const noexcept { return {x - o.x, y - o.y}; }
    constexpr Vec2 operator-() const noexcept { return {-x, -y}; }
    constexpr Vec2 operator*(double s) const noexcept { return {x * s, y * s}; }
    constexpr Vec2 operator/(double s) const noexcept { return {x / s, y / s}; }

    constexpr Vec2& operator+=(const Vec2& o) noexcept { x += o.x; y += o.y; return *this; }
    constexpr Vec2& operator-=(const Vec2& o) noexcept { x -= o.x; y -= o.y; return *this; }
    constexpr Vec2& operator*=(double s) noexcept { x *= s; y *= s; return *this; }

    constexpr double dot(const Vec2& o) const noexcept { return x * o.x + y * o.y; }
    constexpr double cross(const Vec2& o) const noexcept { return x * o.y - y * o.x; }
    constexpr double lengthSq() const noexcept { return x * x + y * y; }
    double length() const noexcept { return std::hypot(x, y); }

    Vec2 normalized() const noexcept {
        const double l = length();
        return (l > 1e-12) ? Vec2{x / l, y / l} : Vec2{0.0, 0.0};
    }

    Vec2 rotated(double rad) const noexcept {
        const double c = std::cos(rad), s = std::sin(rad);
        return {x * c - y * s, x * s + y * c};
    }
};

inline constexpr Vec2 operator*(double s, const Vec2& v) noexcept { return {v.x * s, v.y * s}; }

// Cross product between scalar angular velocity w (along Z) and 2D vector r: w x r = {-w * r.y, w * r.x}
inline constexpr Vec2 crossScalarVec(double w, const Vec2& r) noexcept {
    return {-w * r.y, w * r.x};
}

inline double normalizeAngle(double rad) noexcept {
    double a = std::fmod(rad + kPi, kTwoPi);
    if (a < 0.0) a += kTwoPi;
    return a - kPi;
}

struct AABB2D {
    Vec2 min{};
    Vec2 max{};

    constexpr bool overlaps(const AABB2D& o) const noexcept {
        return !(max.x < o.min.x || min.x > o.max.x || max.y < o.min.y || min.y > o.max.y);
    }
};

}  // namespace forgebox
