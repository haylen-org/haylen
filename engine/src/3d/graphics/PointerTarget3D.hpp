#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "haylen/3d/graphics/Pointer3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/graphics/Gizmo.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// One `pointer3d` component, which is the values of it with the listeners of each kind of event. It lives in a shared pointer, so one that its own listener removes ends its event first.
struct PointerTarget3D {
    nodes3d::Node3D node{};

    // Whether it hears pointers, and whether it keeps them from the cameras and the gameplay, which one that drags or pinches does by itself.
    bool interactive = true;
    bool capture = false;

    // How a drag moves the node, along or across the direction in the space of the world or in that of the node as the drag starts, in steps of `snap` meters or freely for 0. A target that moves nothing only tells how far the drag travelled.
    Pointer3D::Drag drag = Pointer3D::Drag::None;
    math::Vec3 direction = math::Vec3::up();
    graphics::Gizmo::Space space = graphics::Gizmo::Space::World;
    float snap = 0.0F;
    bool moves = true;

    // Whether two fingers pinch it, and whether its clicks and hovers reach the behavior graph of the copy of a model that holds the node.
    bool pinch = false;
    bool feedsBehavior = true;

    std::array<core::Signal<const Pointer3D::Event&>, Pointer3D::kKindCount> signals{};

    // Whether the component is in its pool, whether its node was on when the pool ran last, and the frame of that run.
    bool alive = true;
    bool active = false;
    std::uint64_t frame = 0;

    static void describe(core::TypeBuilder<PointerTarget3D>& type);

    // Throws `std::invalid_argument` for a direction that is not finite or has no length and for steps that are not a finite number of 0 or more.
    void check() const;

    [[nodiscard]] core::Signal<const Pointer3D::Event&>& getSignal(Pointer3D::Kind kind) noexcept {
        return signals[static_cast<std::size_t>(kind)];
    }
};

} // namespace haylen::graphics3d
