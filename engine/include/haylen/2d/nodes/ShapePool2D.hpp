#pragma once

#include <cstddef>

#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/ComponentPool.hpp"

namespace haylen::nodes2d {

// The pool of a component type that gives a 2D node a shape of its own in the world, such as a rigid body, by which a `pointer2d` component with the shape `body` hears the pointers. The built-in types and the types of plugins take part alike.
class ShapePool2D : public nodes::ComponentPool {
  public:
    using nodes::ComponentPool::ComponentPool;

    // Whether the shape of the component at the index holds a point of the world, and false for a component that has none now.
    [[nodiscard]] virtual bool holdsPoint(std::size_t index, math::Vec2 point) const = 0;
};

} // namespace haylen::nodes2d
