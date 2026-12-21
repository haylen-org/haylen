#pragma once

#include <imgui.h>

#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/ItemStack.hpp"

namespace haylen::ui {

class Context;
class Scroller;

// The finger that drags the content of an area that scrolls along one axis, as on a touch screen. A finger that lands on content that glides stops it and drags it from there at once, a finger that travels past the slop along the axis takes the area from the control it pressed, a flick that lifts before the area took it still takes it as it lifts, and the content flings on once the finger lets go.
class ScrollFinger final {
  public:
    // Follows the press of the frame over the area `id` inside `bounds` and moves `scroller` with it, forward as the finger moves up or to the left, or to the right for a horizontal area laid out `rightToLeft`, whose content starts at its right end. Returns whether the finger took hold of the content in this frame, so a scroll that the app asked for ends.
    bool follow(Context& context, Scroller& scroller, ItemStack::Id id, const math::Rect2D& bounds, bool horizontal, bool underPointer, bool rightToLeft = false);

    [[nodiscard]] bool isDragging() const noexcept {
        return dragging;
    }

  private:
    // The content catches up with the finger at once, and a field being edited keeps editing while the finger scrolls the area, while any other item lets the finger go.
    [[nodiscard]] bool take(Context& context, Scroller& scroller, ItemStack::Id id, const math::Rect2D& bounds, bool horizontal);
    [[nodiscard]] double toOffset(float fingerMotion) const noexcept;

    bool pressed = false;
    bool dragging = false;
    bool mirrored = false;
};

} // namespace haylen::ui
