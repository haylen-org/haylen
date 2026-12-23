#pragma once

#include <optional>

#include "haylen/2d/graphics/BlurMap2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// A progressive blur as the frame draws it: its map with the radii in pixels of the image it blurs, the radius in those pixels of the blur that every pixel takes besides it, and the transform that takes the shares of its area to the units of the canvas, or nothing for a map that lies over the box of what a group drew.
struct BlurDraw2D {
    BlurMap2D map;
    float radius = 0.0F;
    std::optional<math::Transform2D> area{};

    // Returns the largest radius of a pixel, where the two blurs add up as Gaussian blurs do.
    [[nodiscard]] float getLargestRadius() const noexcept {
        return math::Vec2{map.getLargestRadius(), radius}.getLength();
    }
};

} // namespace haylen::graphics2d
