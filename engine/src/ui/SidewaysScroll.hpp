#pragma once

#include <optional>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/FocusDirection.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/ScrollPhysics.hpp"
#include "ui/ScrollFinger.hpp"
#include "ui/Scroller.hpp"

namespace haylen::ui {

class Context;

// The scroll sideways of an area that paints its content itself, moved back by the offset, such as the lanes of a timeline, the columns of a data grid and the strip of tabs. The offset counts from the side the UI starts, so a right-to-left area starts at its right end. The wheel, a trackpad and a finger scroll it, and its pictures cannot stretch, so they stop at their ends where the physics stretches.
class SidewaysScroll final {
  public:
    // Sets how far the content scrolls and how long the view is, before anything else of the frame.
    void setRange(double maximum, double view) noexcept {
        motion.setRange(maximum, view);
    }

    // Moves the content of the area `id` inside `area` by the input of the frame with the curves of `physics`, or of the theme without it, and leaves the finger to the area while it drags something else with it.
    void follow(Context& context, ItemStack::Id id, const math::Rect2D& area, std::optional<ScrollPhysics> physics, bool withFinger = true);

    void jumpTo(double offset) noexcept {
        motion.jumpTo(offset);
    }

    // Glides to an offset within the range, or jumps there where the system reduces motion.
    void moveTo(Context& context, double offset);

    // Glides, or jumps without `gliding`, the least that shows a span of the content whole, or its start when it is longer than the view.
    void reveal(Context& context, double start, double length, double view, bool gliding = true);

    [[nodiscard]] double getOffset() const noexcept {
        return motion.getOffset();
    }

    [[nodiscard]] double getMaximum() const noexcept {
        return motion.getMaximum();
    }

    // Whether the content continues past the edge that a direction moves toward, once a glide under way ends.
    [[nodiscard]] bool canMove(FocusDirection direction) const noexcept;

    // Whether left or right moves toward the end of the content, in the direction of the UI when it last moved.
    [[nodiscard]] bool isForward(FocusDirection direction) const noexcept {
        return (direction == FocusDirection::Right) != mirrored;
    }

    // Glides by a step of the theme toward a direction, from where a glide under way ends.
    void step(Context& context, FocusDirection direction);

    [[nodiscard]] bool isGliding() const noexcept {
        return motion.isGliding();
    }

    [[nodiscard]] bool isDragging() const noexcept {
        return finger.isDragging();
    }

    // Returns the fade of a box along the edges past which the content continues, for a painter, or nothing while the content rests at both ends. What stays in place over the start of the content covers what scrolls under it, so that edge fades nothing while it is `startCovered`.
    [[nodiscard]] std::optional<graphics2d::Renderer2D::Fade> getFade(Context& context, const math::Rect2D& box, bool startCovered = false) const;

  private:
    Scroller motion;
    ScrollFinger finger;

    // Whether the content started at its right end when it last moved.
    bool mirrored = false;
};

} // namespace haylen::ui
