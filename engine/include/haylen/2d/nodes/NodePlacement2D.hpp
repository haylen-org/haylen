#pragma once

#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::nodes2d {

// A 2D transform split into the place, turn and scale that sprites, text and particles take, which leaves out any shear. A mirrored transform keeps its mirror on the scale along `y`.
struct NodePlacement2D {
    math::Vec2 position{};
    float rotation = 0.0F;
    math::Vec2 scale{1.0F, 1.0F};

    [[nodiscard]] static NodePlacement2D of(const math::Transform2D& transform) noexcept;

    [[nodiscard]] constexpr bool operator==(const NodePlacement2D&) const noexcept = default;

    // Interpolates the position and the scale in a straight line and the rotation along the shorter way. A scale that changes its sign is a mirror, which switches at once, so a character that turns around never thins to a line on the way.
    [[nodiscard]] static NodePlacement2D lerp(const NodePlacement2D& from, const NodePlacement2D& to, float t) noexcept;
};

} // namespace haylen::nodes2d
