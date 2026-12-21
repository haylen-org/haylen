#pragma once

#include "haylen/math/Color.hpp"
#include "haylen/math/Transform2D.hpp"

namespace haylen::nodes2d {

// The state of a 2D node in the world, which a tree computes from the local state of the node and of its ancestors, and which the parts that draw nodes read: the transform, the color that multiplies the colors of the chain, the layer that adds the layers of the chain, the depth and sort offset of the node itself, whether the node and every ancestor are on and whether they are also visible.
struct WorldState2D {
    math::Transform2D transform{};
    math::Color color = math::Color::white();
    int layer = 0;
    float depth = 0.0F;
    float sortOffset = 0.0F;
    bool enabled = true;
    bool visible = true;
};

} // namespace haylen::nodes2d
