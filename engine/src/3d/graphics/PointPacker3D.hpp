#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "3d/graphics/PointOctree3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The bytes that a point of a cloud takes on its way to the GPU, 12 for each: its place in the cube of its node in two bytes for each axis, the high one first, its normal folded into the square of an octahedron, and its color in sRGB with its alpha. `pointcloud3d.glsl` reads them.
class PointPacker3D final {
  public:
    static constexpr std::size_t kPointBytes = 12;
    using Packed = std::array<std::uint8_t, kPointBytes>;

    // Packs the points of a node, whose colors, in sRGB, and normals have one entry for each point, or none for white points and for points without a normal. A place outside the cube moves to its nearest side, and one that is no number to its corner.
    static void pack(const PointOctree3D::Node& node, std::span<const math::Vec3> points, std::span<const math::Color> colors, std::span<const math::Vec3> normals, std::span<std::uint8_t> into) noexcept;

    // The place of a packed point in the cube of its node, from 0 to 1 along each axis.
    [[nodiscard]] static math::Vec3 getPlace(const Packed& packed) noexcept;
    [[nodiscard]] static float getAlpha(const Packed& packed) noexcept {
        return static_cast<float>(packed.back()) / kColorSteps;
    }

  private:
    // The numbers of the last step of a place along an axis and of a channel of a color.
    static constexpr float kSteps = 65535.0F;
    static constexpr float kColorSteps = 255.0F;

    // A normal takes the steps of a byte around this one, so the first byte of each axis stays free, and both of them tell a point without a normal.
    static constexpr float kMiddle = 127.0F;

    [[nodiscard]] static std::uint32_t toStep(float share, float steps) noexcept;
    [[nodiscard]] static std::array<std::uint8_t, 2> foldNormal(math::Vec3 normal) noexcept;
};

} // namespace haylen::graphics3d
