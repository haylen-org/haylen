#pragma once

#include "2d/graphics/BlendDraw.hpp"
#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// How one image of a group composites: the color matrix of its filter, the image of the group it reads, and its offset in units of the canvas, which moves a drop shadow.
struct CompositeLook {
    Filter2D::ColorMatrix colors{};
    BlendDraw::Source source = BlendDraw::Source::Image;
    math::Vec2 offset{};
};

} // namespace haylen::graphics2d
