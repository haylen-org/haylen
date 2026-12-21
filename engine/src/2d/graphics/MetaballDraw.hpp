#pragma once

#include <cstddef>
#include <cstdint>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"

namespace haylen::graphics2d {

// One `drawMetaballs` call: the soft circles it splats into its field target, the area its surface can cover in the coordinates of its draw, the transform from those coordinates to its canvas and how the surface shows.
struct MetaballDraw {
    std::uint32_t first = 0;
    std::uint32_t count = 0;
    math::Rect2D area{};
    math::Transform2D transform{};
    Renderer2D::MetaballStyle style{};
    std::size_t field = 0;
};

} // namespace haylen::graphics2d
