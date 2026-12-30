#pragma once

#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Transform2D.hpp"

namespace haylen::graphics2d {

// Draws a list of a plugin as one thing of the open canvas, for a list that a plugin places itself and for one that a node of a tree shows.
class PlacedList2D final {
  public:
    // Draws the list under the transform and the tint in the order. A list that fails leaves the transform and the tint of the canvas as they were.
    static void draw(Renderer2D& renderer, const DrawList2D& list, const math::Transform2D& transform, math::Color tint, const DrawOrder2D& order);
};

} // namespace haylen::graphics2d
