#pragma once

#include <optional>

#include "3d/graphics/ModelReach3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Moves the models of an atlas along the view, which changes no picture, so that their origins stand on one plane across the sun, and measures the room that the shadow of each one takes there. Models whose rooms lie apart in the view never shade each other.
class SunShift3D final {
  public:
    // How far a room reaches from the origin of its model along the right and the up axis of the camera, in meters.
    struct Room {
        float left = 0.0F;
        float right = 0.0F;
        float bottom = 0.0F;
        float top = 0.0F;

        [[nodiscard]] bool contains(const Room& other) const noexcept;
    };

    // The plane for a camera without perspective and the direction that the light of the sun travels, or nothing for a sun that shines nearly across the view, whose plane the view sees from its edge.
    [[nodiscard]] static std::optional<SunShift3D> find(const Camera3D& camera, const math::Vec3& direction) noexcept;

    // How far an origin at a place along the right and the up axis of the camera moves along the view, in meters.
    [[nodiscard]] float getDepth(const math::Vec2& place) const noexcept;

    // The room of a model of a scale, which also holds its rooms for every sun that turned by up to `turn` radians.
    [[nodiscard]] Room measure(const ModelReach3D::Reach& reach, float scale, float turn = 0.0F) const noexcept;

  private:
    // The least cosine between the view and the sun. The plane spreads the models over a map of the sun that grows by one over it.
    static constexpr float kLeastFacing = 0.25F;

    SunShift3D() = default;

    [[nodiscard]] math::Vec2 measureAxis(const math::Vec3& axis, const ModelReach3D::Reach& reach) const noexcept;

    math::Vec3 sun;
    math::Vec3 right;
    math::Vec3 up;
    float facing = 1.0F;
};

} // namespace haylen::graphics3d
