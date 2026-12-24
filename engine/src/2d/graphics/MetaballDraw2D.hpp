#pragma once

#include <cstdint>

#include "2d/graphics/GraphImage2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"

namespace haylen::graphics2d {

// One `drawMetaballs` call: the soft circles it splats into its field, an image of the render graph, the area its surface can cover in the coordinates of its draw, the transform from those coordinates to its canvas and how the surface shows.
struct MetaballDraw2D {
    std::uint32_t first = 0;
    std::uint32_t count = 0;
    math::Rect2D area{};
    math::Transform2D transform{};
    Renderer2D::MetaballStyle style{};
    GraphImage2D field{};
};

} // namespace haylen::graphics2d
