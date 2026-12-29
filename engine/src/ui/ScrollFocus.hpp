#pragma once

#include <cstddef>

#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "ui/Scroller.hpp"

namespace haylen::ui {

class Context;

// Lets the directions of the keyboard, a gamepad or a remote scroll an area whose next control lies farther than what it shows, so the text above, between and below its controls reads without a pointer, and lets a screen reader page through it. An area without a control inside is a stop of the focus of its own.
class ScrollFocus final {
  public:
    // An area that scrolls: its id, the view its content shows through, how many targets the frame held before its content drew and its axis, whose offset counts from the right in a mirrored area.
    struct Area {
        ItemStack::Id id = 0;
        math::Rect2D view;
        std::size_t firstTarget = 0;
        bool horizontal = false;
        bool mirrored = false;
    };

    // Scrolls the content by the step that a direction or the page that a screen reader asked of the area in this frame, before the motion of the frame, and returns whether one did.
    static bool follow(Context& context, Scroller& scroller, ItemStack::Id area, bool mirrored);

    // Scrolls the content that drew to the element that a screen reader brings into view, and returns whether the area holds it out of view.
    static bool reveal(Context& context, Scroller& scroller, const Area& area);

    // Adds the area to the focus and to the pages of a screen reader once its content drew.
    static void add(Context& context, const Scroller& scroller, const Area& area);
};

} // namespace haylen::ui
