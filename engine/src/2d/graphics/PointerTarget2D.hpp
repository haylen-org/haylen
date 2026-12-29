#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "haylen/2d/graphics/Pointer2D.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/graphics/Gizmo.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// One `pointer2d` component, which is the values of it with the listeners of each kind of event. It lives in a shared pointer, so one that its own listener removes ends its event first.
struct PointerTarget2D {
    nodes2d::Node2D node{};

    // Whether it hears pointers, and whether it keeps them from the cameras and the gameplay, which one that drags or pinches does by itself.
    bool interactive = true;
    bool capture = false;

    // What a pointer meets, with the middle of a rectangle or a circle in the space of the node and its size, whose `x` is the diameter of a circle.
    Pointer2D::Shape shape = Pointer2D::Shape::Content;
    math::Vec2 offset{};
    math::Vec2 size{32.0F, 32.0F};

    // How a drag moves the node, along the direction in the space of the world or in that of the node as the drag starts, in steps of `snap` units of the world or freely for 0. A target that moves nothing only tells how far the drag travelled.
    Pointer2D::Drag drag = Pointer2D::Drag::None;
    math::Vec2 direction{1.0F, 0.0F};
    graphics::Gizmo::Space space = graphics::Gizmo::Space::World;
    float snap = 0.0F;
    bool moves = true;

    // Whether two fingers pinch it.
    bool pinch = false;

    std::array<core::Signal<const Pointer2D::Event&>, Pointer2D::kKindCount> signals{};

    // Whether the component is in its pool, whether its node was on when the pool ran last, and the frame of that run.
    bool alive = true;
    bool active = false;
    std::uint64_t frame = 0;

    static void describe(core::TypeBuilder<PointerTarget2D>& type);

    // Throws `std::invalid_argument` for a direction that is not finite or has no length, for steps that are not a finite number of 0 or more, for an offset that is not finite and for a size that is not finite and above 0.
    void check() const;

    [[nodiscard]] core::Signal<const Pointer2D::Event&>& getSignal(Pointer2D::Kind kind) noexcept {
        return signals[static_cast<std::size_t>(kind)];
    }
};

} // namespace haylen::graphics2d
