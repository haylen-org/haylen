#pragma once

#include <array>
#include <cstdint>
#include <memory>

#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/PointerWorld.hpp"
#include "haylen/ui/input/PointerEvent.hpp"

namespace haylen::nodes {

// A view of the last frame on the screen that shows something that hears pointers, such as a canvas of 2D that drew a tree or a view of 3D. `ScreenPointers` casts the pointers of the screen through it. Every point is in the design units of the screen.
class PointerView {
  public:
    // What a pointer that rests on the screen meets first in the view: the world, the thing of it with a part, and the point of the world.
    struct Sight {
        const PointerWorld* world = nullptr;
        std::uint64_t thing = 0;
        std::uint32_t part = 0;
        math::Vec3 point{};

        friend bool operator==(const Sight&, const Sight&) = default;
    };

    // Where a pointer aims in the world: the origin and the direction of its ray, or its point with zeros.
    using Aim = std::array<float, 6>;

    virtual ~PointerView() = default;

    // The world that the view shows, or null once it is gone.
    [[nodiscard]] virtual std::shared_ptr<PointerWorld> getWorld() const = 0;

    // The order of the view among the canvases and views of the frame, of which a higher one draws over a lower one.
    [[nodiscard]] virtual int getOrder() const noexcept = 0;

    // Whether the view draws at the point.
    [[nodiscard]] virtual bool covers(math::Vec2 point) const = 0;

    [[nodiscard]] virtual Aim getAim(math::Vec2 point) const = 0;

    // Hands the world the pointer at the point, and returns whether something of it took the pointer. The point may lie outside the view for a pointer that the world holds.
    virtual bool cast(const ui::PointerEvent& event, math::Vec2 point) = 0;

    // What a pointer that hovers at the point meets, by the world alone where it meets nothing.
    [[nodiscard]] virtual Sight look(math::Vec2 point) const = 0;

    // Follows what the world moved under the view since the frame drew, such as its origin. The default follows nothing.
    virtual void follow();
};

} // namespace haylen::nodes
