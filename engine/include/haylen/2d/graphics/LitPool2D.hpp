#pragma once

#include <cstddef>

#include "haylen/2d/nodes/WorldState2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/nodes/ComponentPool.hpp"

namespace haylen::graphics2d {

class Renderer2D;

// The pool of a component type that takes part in the light of a lit canvas, such as a light or an occluder, which `NodeDrawer2D` draws in the order of the tree beside what the nodes show. A canvas without ambient light takes none of them, and a node holds one component of each type, so a torch is a sprite with a light. The built-in types and the types of plugins light alike.
class LitPool2D : public nodes::ComponentPool {
  public:
    using nodes::ComponentPool::ComponentPool;

    // Draws the component at the index into the open lit canvas at the world state of its node, and returns whether it drew, which a light that reaches nothing in the view does not.
    virtual bool draw(Renderer2D& renderer, std::size_t index, const nodes2d::WorldState2D& world, const math::Rect2D& view) = 0;
};

} // namespace haylen::graphics2d
