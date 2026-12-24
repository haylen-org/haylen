#pragma once

#include <optional>

#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/ScrollPhysics.hpp"
#include "ui/ScrollFinger.hpp"
#include "ui/ScrollFocus.hpp"
#include "ui/Scroller.hpp"

namespace haylen::ui {

class Context;

// The scroll along one axis of an area whose content never shows past its ends, such as the lines of a text area, a popup and the body of a dialog, which draws its content moved by the offset inside its clip. The steps of a wheel glide to their place, a trackpad moves the content at once and the momentum that the system adds once its fingers left moves it on, and a finger drags the content and flings it.
class ClampedScroll final {
  public:
    // Moves the content of the area `id` inside `bounds` by the input of the frame with the curves of `physics`, or of the theme without it, and returns how far it shows from its top, or from its left edge when it is `horizontal`, out of `maximum`, for a view `view` long.
    double update(Context& context, ItemStack::Id id, const math::Rect2D& bounds, double maximum, double view, bool hovered, std::optional<ScrollPhysics> physics, bool horizontal = false);

    // Takes how far the content scrolls after it changed since the last update, such as the line that a key just added, so a jump reaches all of it.
    void setRange(double maximum, double view) noexcept {
        motion.setRange(maximum, view);
    }

    // Adds the area to the focus once its content drew, so the directions scroll it.
    void addFocus(Context& context, ItemStack::Id id, const math::Rect2D& view, std::size_t firstTarget) const {
        ScrollFocus::add(context, motion, {.id = id, .view = view, .firstTarget = firstTarget});
    }

    // Jumps to an offset that something else asks for, such as the caret of a field or a scroll bar.
    void jumpTo(double offset) noexcept {
        motion.jumpTo(offset);
    }

    // Moves the offset and the motion together without stopping it, as the lines above the view of an editor do when they take their measured heights.
    void shift(double delta) noexcept {
        motion.shift(delta);
    }

    [[nodiscard]] double getOffset() const noexcept {
        return motion.getOffset();
    }
    [[nodiscard]] double getMaximum() const noexcept {
        return motion.getMaximum();
    }
    [[nodiscard]] bool isGliding() const noexcept {
        return motion.isGliding();
    }

  private:
    Scroller motion;
    ScrollFinger finger;
};

} // namespace haylen::ui
