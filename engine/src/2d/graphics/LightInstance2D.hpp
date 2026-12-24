#pragma once

#include <array>

#include "2d/graphics/LightDraw2D.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics2d {

// One light as the light program reads it from the light buffer, where the lights of a canvas that share a blend mode and a shape draw as instances of one call.
struct LightInstance2D {
    std::array<float, 4> area;
    std::array<float, 4> color;
    std::array<float, 4> shape;
    std::array<float, 4> cone;
    std::array<float, 4> origin;
    std::array<float, 4> range;
    std::array<float, 4> shadowColor;
    std::array<float, 4> shadowMap;
    std::array<float, 4> shadowAxis;

    // Packs a light of a canvas whose world bounds a directional light covers.
    [[nodiscard]] static LightInstance2D make(const LightDraw2D& draw, const math::Rect2D& bounds) noexcept;

  private:
    // Returns how many taps of the shadow map a filter takes.
    [[nodiscard]] static int getShadowTaps(lighting2d::Light2D::ShadowFilter filter) noexcept;
};

} // namespace haylen::graphics2d
