#pragma once

#include <cmath>

#include "haylen/math/Vec3.hpp"

namespace haylen::math {

struct Mat4;
struct Plane3D;

// A 3D point in numbers of 64 bits, which keep steps of about a millimeter over the whole width of a solar system, such as a place in a world of many kilometers, whose nodes, bodies and cameras are `Vec3` near an origin of this type.
struct DVec3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;

    [[nodiscard]] static constexpr DVec3 fromVec3(Vec3 value) noexcept {
        return {value.x, value.y, value.z};
    }

    // Returns the nearest `Vec3`, which is exact to well below a millimeter only within some kilometers of zero, so a caller first subtracts the point that the result is relative to.
    [[nodiscard]] constexpr Vec3 toVec3() const noexcept {
        return {static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)};
    }

    [[nodiscard]] constexpr DVec3 operator-() const noexcept {
        return {-x, -y, -z};
    }
    [[nodiscard]] constexpr DVec3 operator+(DVec3 other) const noexcept {
        return {x + other.x, y + other.y, z + other.z};
    }
    [[nodiscard]] constexpr DVec3 operator-(DVec3 other) const noexcept {
        return {x - other.x, y - other.y, z - other.z};
    }
    [[nodiscard]] constexpr DVec3 operator*(double scalar) const noexcept {
        return {x * scalar, y * scalar, z * scalar};
    }
    [[nodiscard]] constexpr bool operator==(const DVec3&) const noexcept = default;

    constexpr DVec3& operator+=(DVec3 other) noexcept {
        return *this = *this + other;
    }
    constexpr DVec3& operator-=(DVec3 other) noexcept {
        return *this = *this - other;
    }

    [[nodiscard]] double getLength() const noexcept {
        return std::sqrt(x * x + y * y + z * z);
    }
    [[nodiscard]] constexpr bool isZero() const noexcept {
        return x == 0.0 && y == 0.0 && z == 0.0;
    }
    [[nodiscard]] bool isFinite() const noexcept {
        return std::isfinite(x) && std::isfinite(y) && std::isfinite(z);
    }

    // A point, a transform and a plane as they stand from an origin that moved by this offset, so each one lies where it was in the world.
    [[nodiscard]] constexpr Vec3 rebase(Vec3 position) const noexcept {
        return (fromVec3(position) - *this).toVec3();
    }
    [[nodiscard]] Mat4 rebase(const Mat4& transform) const noexcept;
    [[nodiscard]] Plane3D rebase(const Plane3D& plane) const noexcept;

    [[nodiscard]] static constexpr double dot(DVec3 lhs, DVec3 rhs) noexcept {
        return lhs.x * rhs.x + lhs.y * rhs.y + lhs.z * rhs.z;
    }

    // Returns the vector perpendicular to both, which follows the right hand as `Vec3::cross` does.
    [[nodiscard]] static constexpr DVec3 cross(DVec3 lhs, DVec3 rhs) noexcept {
        return {lhs.y * rhs.z - lhs.z * rhs.y, lhs.z * rhs.x - lhs.x * rhs.z, lhs.x * rhs.y - lhs.y * rhs.x};
    }

    [[nodiscard]] static double distance(DVec3 lhs, DVec3 rhs) noexcept {
        return (lhs - rhs).getLength();
    }
    [[nodiscard]] static constexpr DVec3 lerp(DVec3 from, DVec3 to, double amount) noexcept {
        return from * (1.0 - amount) + to * amount;
    }
};

} // namespace haylen::math
