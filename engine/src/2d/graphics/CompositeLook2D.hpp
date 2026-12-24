#pragma once

#include "2d/graphics/BlendDraw2D.hpp"
#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// How one image of a group composites: the color matrix of its filter, the image of the group it reads, its offset in units of the canvas, which moves a drop shadow, and whether it is that shadow.
struct CompositeLook2D {
    Filter2D::ColorMatrix colors{};
    BlendDraw2D::Source source = BlendDraw2D::Source::Image;
    math::Vec2 offset{};
    bool dropShadow = false;
};

} // namespace haylen::graphics2d
