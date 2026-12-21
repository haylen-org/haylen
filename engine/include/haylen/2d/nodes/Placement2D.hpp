#pragma once

#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::nodes2d {

// A 2D transform split into the place, turn and scale that sprites, text and particles take, which leaves out any shear. A mirrored transform keeps its mirror on the scale along `y`.
struct Placement2D {
    math::Vec2 position{};
    float rotation = 0.0F;
    math::Vec2 scale{1.0F, 1.0F};

    [[nodiscard]] static Placement2D of(const math::Transform2D& transform) noexcept;
};

} // namespace haylen::nodes2d
