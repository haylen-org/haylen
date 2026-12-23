#pragma once

#include <optional>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// A light of a world as the lens of a view sees it, for the effects of the lens that draw from the lights themselves, such as lens flares and light shafts.
class ViewLight3D final {
  public:
    // Where a light lies on a view: its place in clip space divided by w, and its distance along the camera, or 0 for a light at infinity.
    struct Placement {
        math::Vec2 device;
        float along = 0.0F;
        bool directional = false;
    };

    // Whether a light is a visible directional, spot or point light that gives light, the lights that have a place on a view.
    [[nodiscard]] static bool isPlaceable(const lighting3d::Light3D& light) noexcept;

    // The place of a light on a view, a light at infinity along the opposite of its direction and a light with a place at its place, or nothing for a light behind the camera.
    [[nodiscard]] static std::optional<Placement> place(const lighting3d::Light3D& light, const math::Mat4& viewMatrix, const math::Mat4& projection);

    // The light that reaches the camera from a light: the illuminance of a directional light, and the luminous intensity of a point or spot light over the square of its distance, which fades to 0 at its range, inside the cone of a spot light.
    [[nodiscard]] static float findLightAtCamera(const lighting3d::Light3D& light, math::Vec3 camera);
};

} // namespace haylen::graphics3d
