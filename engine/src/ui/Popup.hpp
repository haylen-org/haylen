#pragma once

#include <cstddef>
#include <optional>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/TargetId.hpp"
#include "ui/ClampedScroll.hpp"

namespace haylen::ui {

class Context;

// An overlay of a component, such as a menu or a picker, on the theme `menu` surface over its shadow next to the control that opened it, whose controls the focus navigator moves the focus into and through. It takes the size of its content a padding away from its edges, the placement keeps it inside the safe area above the on-screen keyboard, and content taller than the room it has scrolls with the wheel, a finger and the focus, and fades out along the edges where it continues. The popup is named by `name` among the items of the node that draws it.
class Popup final {
  public:
    explicit Popup(const char* overlayName) noexcept : name(overlayName) {}

    // Opens the popup over the overlays that are open, or closes it, from the node that draws it. The focus goes back to where it was once the popup closes.
    void open(Context& context);
    void close(Context& context);
    [[nodiscard]] bool isOpen(Context& context) const;

    // Whether the popup draws for the first time since it opened, which a list answers by focusing its current item.
    [[nodiscard]] bool isAppearing() const noexcept {
        return appearing;
    }

    // Opens the window of the popup when it is open and returns the box its content lays out in, scrolled, which is as large as the content, or nothing while it is closed. The popup hangs below the anchor, or above it when the room below is too short for the content and the room above is larger, lined up with the side of the anchor where the UI starts and as wide as the anchor and `minimumWidth` at least. An open popup ends with `end`.
    [[nodiscard]] std::optional<math::Rect2D> begin(Context& context, float padding, math::Vec2 content, const math::Rect2D& anchor, float minimumWidth);
    void end(Context& context);

    // The frame of the open popup, which its shadow and surface fill.
    [[nodiscard]] const math::Rect2D& getFrame() const noexcept {
        return frame;
    }

  private:
    static constexpr float kAnchorGap = 4.0F;

    [[nodiscard]] TargetId getKey(const Context& context) const;

    const char* name;
    ClampedScroll scroll;
    math::Rect2D frame;
    math::Rect2D box;
    TargetId key = 0;
    float padding = 0.0F;
    std::size_t firstTarget = 0;
    bool overflowing = false;
    bool faded = false;
    bool shown = false;
    bool appearing = false;
};

} // namespace haylen::ui
