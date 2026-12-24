#pragma once

#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "ui/ScrollArbiter.hpp"

namespace haylen::ui {

class Context;
class Scroller;

// The finger that drags the content of an area that scrolls along one axis, as on a touch screen. A finger that lands on content that glides stops it and drags it from there at once, a finger that travels past the slop along the axis takes the area from the control it pressed, a flick that lifts before the area took it still takes it as it lifts, and the content flings on once the finger lets go. The area joins the chain of the nested areas along its axis, so the finger and the flings pass between them at their ends.
class ScrollFinger final {
  public:
    // Follows the press of the frame over the area `id` inside `bounds` and moves `scroller` with it, forward as the finger moves up or to the left, or to the right for a horizontal area laid out `rightToLeft`, whose content starts at its right end. Returns whether the finger took hold of the content in this frame, so a scroll that the app asked for ends.
    bool follow(Context& context, Scroller& scroller, ItemStack::Id id, const math::Rect2D& bounds, bool horizontal, bool underPointer, bool rightToLeft = false);

    [[nodiscard]] bool isDragging() const noexcept {
        return dragging;
    }

    // The room that the finger has along the axis of `scroller` before its content reaches an end, for content that moves the way the finger moves when `withFinger` and that takes a pull past its start when it `pulls`.
    [[nodiscard]] static ScrollArbiter::DragRoom getRoom(const Scroller& scroller, bool withFinger, bool pulls, double pulled = 0.0) noexcept;

    // The speed of the press along one axis, in UI units per second.
    [[nodiscard]] static double getSpeed(const ScrollArbiter::Press& press, bool horizontal) noexcept;

    // Turns a motion of the finger into a change of the offset, which grows as the finger moves up or to the left, or the way the finger moves when `withFinger`.
    [[nodiscard]] static double toOffset(double fingerMotion, bool withFinger) noexcept;

    // Goes on with the fling that an area inside `id` handed it as its fling reached its end, and hands on the fling of `scroller` that reaches its end within the next `seconds`.
    static void passFlings(ScrollArbiter& arbiter, Scroller& scroller, ItemStack::Id id, bool withFinger, float seconds);

  private:
    // The content catches up with the finger at once, and a field being edited keeps editing while the finger scrolls the area, while any other item lets the finger go.
    [[nodiscard]] bool take(Context& context, Scroller& scroller, ItemStack::Id id, const math::Rect2D& bounds, bool horizontal);

    bool pressed = false;
    bool dragging = false;
    bool mirrored = false;
};

} // namespace haylen::ui
