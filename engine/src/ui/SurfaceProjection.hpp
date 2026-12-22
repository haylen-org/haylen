#pragma once

#include <array>
#include <optional>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

// The perspective map from the area of a surface onto the four corners where the app shows its target on the screen, which takes a box of the GUIs of the surface to the box on the screen that it covers there, as a panel of a 3D world shows it through a camera.
class SurfaceProjection final {
  public:
    // Maps an area of `size` onto the corners from its top left corner clockwise, or returns nothing for corners that make no convex shape, such as a panel seen edge on.
    [[nodiscard]] static std::optional<SurfaceProjection> make(math::Vec2 size, const std::array<math::Vec2, 4>& corners) noexcept;

    [[nodiscard]] math::Vec2 map(math::Vec2 point) const noexcept;

    // Returns the smallest box on the screen that holds the corners of a box of the area.
    [[nodiscard]] math::Rect2D map(const math::Rect2D& box) const noexcept;

  private:
    SurfaceProjection() = default;

    // The coefficients of the map from the unit square, with the size that turns the area into it.
    math::Vec2 size;
    float a = 0.0F;
    float b = 0.0F;
    float c = 0.0F;
    float d = 0.0F;
    float e = 0.0F;
    float f = 0.0F;
    float g = 0.0F;
    float h = 0.0F;
};

} // namespace haylen::ui
