#pragma once

#include <cstddef>
#include <optional>

#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "ui/ClampedScroll.hpp"

namespace haylen::ui {

class Context;

// The window of a menu or a picker on the theme `menu` surface over its shadow, next to the control that opened it, whose controls the focus navigator moves the focus into and through. It takes the size of its content a padding away from its edges and stays inside the display, and content taller than the room it has scrolls with the wheel, a finger and the focus, and fades out along the edges where it continues.
class Popup final {
  public:
    // Opens the popup when it is open and returns the box its content lays out in, scrolled, which is as large as the content, or nothing while it is closed. The popup hangs below the anchor, or above it when the room below is too short for the content and the room above is larger, lined up with the side of the anchor where the UI starts and as wide as the anchor and `minimumWidth` at least. An open popup ends with `end`.
    [[nodiscard]] std::optional<math::Rect> begin(Context& context, const char* name, float padding, math::Vec2 content, const math::Rect& anchor, float minimumWidth);
    void end(Context& context);

    // The frame of the open popup, which its shadow and surface fill.
    [[nodiscard]] const math::Rect& getFrame() const noexcept {
        return frame;
    }

  private:
    static constexpr float kAnchorGap = 4.0F;

    ClampedScroll scroll;
    math::Rect frame;
    math::Rect box;
    math::Vec2 contentStart;
    float padding = 0.0F;
    std::size_t firstTarget = 0;
    bool overflowing = false;
    bool faded = false;
};

} // namespace haylen::ui
