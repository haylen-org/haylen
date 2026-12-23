#pragma once

#include <array>
#include <optional>

#include "haylen/3d/graphics/Water3D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics {

class Device;

} // namespace haylen::graphics

namespace haylen::graphics3d {

// The current of a `Water3D` on the GPU: its velocity everywhere and the texture of its flow map, which the surface and the wake of the water read.
class WaterFlow3D final {
  public:
    // Throws `std::invalid_argument` with a sentence that says what a current takes, whose map has at most as many velocities along a side as a texture of the device has texels.
    static void check(const Water3D::Flow& flow, int maxTextureSize);

    WaterFlow3D() = default;
    WaterFlow3D(graphics::Device& device, const Water3D::Flow& flow);

    [[nodiscard]] math::Vec2 getVelocity() const noexcept {
        return velocity;
    }
    [[nodiscard]] bool isFlowing() const noexcept {
        return map.has_value() || velocity != math::Vec2{};
    }

    // The flow map with the velocities along `x` and `z` of the world, or nothing.
    [[nodiscard]] const std::optional<graphics::Texture>& getMap() const noexcept {
        return map;
    }

    // The scale and the offset along both axes that turn a place of the world into the coordinates of the map, whose outer velocities lie on the edges of its area, as in the physics.
    [[nodiscard]] const std::array<float, 4>& getPlace() const noexcept {
        return place;
    }

  private:
    // The fastest velocity in meters per second that a half float of the map holds.
    static constexpr float kMaxSpeed = 65504.0F;

    math::Vec2 velocity{};
    std::optional<graphics::Texture> map;
    std::array<float, 4> place{};
};

} // namespace haylen::graphics3d
