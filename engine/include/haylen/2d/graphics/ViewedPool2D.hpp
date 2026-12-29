#pragma once

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/nodes/ComponentPool.hpp"

namespace haylen::graphics2d {

// The pool of a component type that follows where the nodes of its tree show on the screen, such as the one of `pointer2d`, which `NodeDrawer2D` tells every canvas of the screen that draws the tree. A tree that draws into a render target alone is on no screen.
class ViewedPool2D : public nodes::ComponentPool {
  public:
    using nodes::ComponentPool::ComponentPool;

    // Hears that the tree draws into the open canvas, at the place that the draws of its nodes take on the screen.
    virtual void see(const Renderer2D::ScreenPlacement& placement) = 0;
};

} // namespace haylen::graphics2d
