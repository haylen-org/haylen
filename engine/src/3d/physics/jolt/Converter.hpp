#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Geometry/AABox.h>

#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d::jolt {

// Converts the vectors, rotations, matrices and boxes of the engine to those of Jolt and back. Both measure in meters with `y` up, so a conversion only copies.
class Converter final {
  public:
    [[nodiscard]] static JPH::Vec3 toJolt(math::Vec3 value) noexcept {
        return {value.x, value.y, value.z};
    }
    [[nodiscard]] static JPH::Quat toJolt(const math::Quat& value) noexcept {
        return {value.x, value.y, value.z, value.w};
    }
    [[nodiscard]] static JPH::Mat44 toJolt(const math::Mat4& value) noexcept {
        const math::Vec4 x = value.getColumn(0);
        const math::Vec4 y = value.getColumn(1);
        const math::Vec4 z = value.getColumn(2);
        const math::Vec4 w = value.getColumn(3);
        return {JPH::Vec4(x.x, x.y, x.z, x.w), JPH::Vec4(y.x, y.y, y.z, y.w), JPH::Vec4(z.x, z.y, z.z, z.w), JPH::Vec4(w.x, w.y, w.z, w.w)};
    }
    [[nodiscard]] static math::Vec3 fromJolt(JPH::Vec3Arg value) noexcept {
        return {value.GetX(), value.GetY(), value.GetZ()};
    }
    [[nodiscard]] static math::Quat fromJolt(JPH::QuatArg value) noexcept {
        return {value.GetX(), value.GetY(), value.GetZ(), value.GetW()};
    }
    [[nodiscard]] static math::Box3D fromJolt(const JPH::AABox& value) noexcept {
        return {fromJolt(value.mMin), fromJolt(value.mMax)};
    }
};

} // namespace haylen::physics3d::jolt
