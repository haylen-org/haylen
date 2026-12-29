#pragma once

#include <memory>
#include <optional>

#include "2d/graphics/PointerTarget2D.hpp"
#include "haylen/2d/graphics/Pointer2D.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// The space of 2D for `nodes::PointerContacts`: a pointer aims at a point of the world, and a pinch lies on the one plane that there is.
struct PointerSpace2D {
    using Node = nodes2d::Node2D;
    using Point = math::Vec2;
    using Aim = math::Vec2;
    using Target = PointerTarget2D;
    using Event = Pointer2D::Event;

    // What a pointer met: the component, the node that it met and the point of the world.
    struct Hit {
        std::shared_ptr<PointerTarget2D> target{};
        nodes2d::Node2D node{};
        math::Vec2 point{};
    };

    // The direction in the world that a drag keeps to, or none for one that goes anywhere.
    struct Path {
        std::optional<math::Vec2> axis{};
    };

    struct Plane {};
};

} // namespace haylen::graphics2d
