#pragma once

#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The turn of the normals of a surface that a matrix places. A matrix that squashes its space onto a plane has no inverse, so its cofactors turn the normals as the shaders of the surfaces do, onto the axis that it squashes, and leave the normals of the sides that it closes at zero.
class NormalTurn3D final {
  public:
    [[nodiscard]] static math::Mat3 of(const math::Mat4& transform) {
        const math::Mat3 linear = transform.getLinear();
        if (linear.isInvertible()) {
            return transform.getNormalMatrix();
        }

        const math::Vec3 x = linear.getColumn(0);
        const math::Vec3 y = linear.getColumn(1);
        const math::Vec3 z = linear.getColumn(2);
        return math::Mat3::fromColumns(math::Vec3::cross(y, z), math::Vec3::cross(z, x), math::Vec3::cross(x, y));
    }
};

} // namespace haylen::graphics3d
