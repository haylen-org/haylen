#pragma once

#include <cstddef>
#include <optional>
#include <string_view>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/TargetId.hpp"
#include "ui/ClampedScroll.hpp"

namespace haylen::ui {

class Component;
class ComponentStyle;
class Context;

// An overlay of a component, such as a menu or a picker, next to the control that opened it, whose controls the focus navigator moves the focus into and through. It takes the size of its content a padding away from its edges, the placement keeps it inside the safe area above the on-screen keyboard, and content taller than the room it has scrolls with the wheel, a finger and the focus, and fades out along the edges where it continues. The popup is named by `name` among the items of the node that draws it.
// The popup draws in the part `popup` of the kind of that node, whose box is its surface and whose opacity and transform move it: the node holds the state `expanded` while the popup is open, so the values of the part under `expanded` give its look at rest and its other values the look it grows from as it opens and fades to as it closes, through the transitions of the part. A popup that closed draws on, without input, focus or elements for screen readers, while its part moves to its closed look.
class Popup final {
  public:
    static constexpr std::string_view kPart = "popup";

    explicit Popup(const char* overlayName) noexcept : name(overlayName) {}

    // Writes the look of the part `popup` that a menu or a picker starts from: its surface, which grows from its anchor and fades in by the short duration of the theme as it opens and fades out as it closes.
    static void writeDefaultStyle(Context& context, ComponentStyle& style);

    // Writes the surface of the part `popup` alone, the theme `menu` surface on the raised color with the border and the radius of panels over a shadow, for a list that belongs to an edit and shows and goes with it at once.
    static void writeDefaultSurface(Context& context, ComponentStyle& style);

    // Opens the popup over the overlays that are open, or closes it, from the node that draws it. The focus goes back to where it was once the popup closes.
    void open(Context& context);
    void close(Context& context);
    [[nodiscard]] bool isOpen(Context& context) const;

    // Whether the popup draws for the first time since it opened, which a list answers by focusing its current item.
    [[nodiscard]] bool isAppearing() const noexcept {
        return appearing;
    }

    // Whether the popup is open, or closed and still draws while its part moves to its closed look, so a kind draws its content while this holds.
    [[nodiscard]] bool isShowing(Context& context) const {
        return shown || leaving || isOpen(context);
    }

    // Whether the popup closed and draws on while its part moves to its closed look.
    [[nodiscard]] bool isLeaving() const noexcept {
        return leaving;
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
    static constexpr float kClosedScale = 0.96F;

    static void writeTranslucency(Context& context, ComponentStyle& style);
    [[nodiscard]] TargetId getKey(const Context& context) const;
    [[nodiscard]] bool follow(Context& context, Component& node, bool open);
    void beginLook(Context& context, const Component& node, const math::Rect2D& anchor);
    void endLook(Context& context);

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
    bool leaving = false;
    bool reshaped = false;
    bool targetsSuspended = false;
};

} // namespace haylen::ui
