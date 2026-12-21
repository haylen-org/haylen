#pragma once

#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/style/Effects.hpp"

namespace haylen::ui {

// The effects of a node around the node and every node inside it, where the transforms around it place them on the screen: the clip of its box, by its rectangle or through a mask of the shape of the box, and the group that its opacity, filter, blend mode and mask draw it as. The node keeps one and updates it in place, so the effects of a node drawn every frame allocate nothing.
struct NodeEffect {
    Effects::Clip clip = Effects::Clip::None;
    math::Rect2D bounds;
    graphics2d::Box2D shape;
    bool grouped = false;
    graphics2d::Renderer2D::GroupOptions group;
};

} // namespace haylen::ui
