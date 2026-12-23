#pragma once

#include "haylen/math/Vec3.hpp"

namespace haylen::math {

// A triangle whose front side sees its corners run counter-clockwise from `a` to `b` to `c`.
struct Triangle3D {
    Vec3 a;
    Vec3 b;
    Vec3 c;

    [[nodiscard]] constexpr bool operator==(const Triangle3D&) const noexcept = default;

    [[nodiscard]] float getArea() const noexcept {
        return Vec3::cross(b - a, c - a).getLength() * 0.5F;
    }

    // Returns the unit normal of the front side. Throws `std::invalid_argument` for a triangle without area, which has no normal.
    [[nodiscard]] Vec3 getNormal() const;

    // Returns the point of the triangle closest to `point`, on its face, an edge or a corner.
    [[nodiscard]] Vec3 getClosestPoint(Vec3 point) const noexcept;

    // Returns the weights of `a`, `b` and `c` at a point of the triangle, which add up to one and mix what the corners hold there, such as their colors or their texture coordinates. A point off the plane of the triangle takes those of the place on the plane straight below it, and a triangle without area gives all the weight to `a`.
    [[nodiscard]] Vec3 getBarycentric(Vec3 point) const noexcept;
};

} // namespace haylen::math
