#pragma once

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// One `drawDistanceField` call: the area of the field, the size of its cells and how it shows.
struct DistanceFieldDraw2D {
    math::Rect2D area{};
    math::Vec2 cellSize{};
    Renderer2D::DistanceFieldStyle style{};
};

} // namespace haylen::graphics2d
