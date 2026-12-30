#pragma once

#include <cstddef>
#include <cstdint>

#include "2d/graphics/GraphImage2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// One `drawMetaballs` call: the soft circles it splats into its field, the area its surface can cover in the coordinates of its draw, the transform from those coordinates to its canvas, how the surface shows, and the field, the texels that it holds of a field as large as the canvas with their place on a page of the image of the render graph that it shares with other fields.
struct MetaballDraw2D {
    std::uint32_t first = 0;
    std::uint32_t count = 0;
    math::Rect2D area{};
    math::Transform2D transform{};
    Renderer2D::MetaballStyle style{};
    math::Rect2D texels{};
    math::Vec2 place{};
    std::size_t page = 0;
    GraphImage2D field{};
};

} // namespace haylen::graphics2d
