#pragma once

#include <string_view>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

class Context;
class Painter;
class Popup;

// The field of a control that opens a popup of choices, such as a combo or a date picker: a field surface that follows the pointer and whether its popup is open, with the text it shows on one line and a chevron at its end.
class PopupField final {
  public:
    // The size of a field that holds a text as wide as `textWidth`, and the baseline of its text from its top.
    struct Measure {
        math::Vec2 size;
        float baseline = 0.0F;
    };

    [[nodiscard]] static Measure measure(Context& context, float textWidth);

    // Opens the popup with the sound of a press.
    static void open(Context& context, Popup& popup);

    // Follows whether the popup is open, and returns whether that changed since the last frame, so the owner paints its highlight again.
    bool follow(Context& context, const Popup& popup);

    [[nodiscard]] bool isOpen() const noexcept {
        return opened;
    }

    // Paints the text, in the muted color of a placeholder when `empty`, and the chevron over the field.
    static void paint(Painter& painter, Context& context, const math::Rect2D& content, std::string_view shown, bool empty);

    // Paints the surface of the field, which the pointer and an open popup change.
    void paintHighlight(Painter& painter, Context& context, const math::Rect2D& bounds, bool hovering) const;

  private:
    bool opened = false;
};

} // namespace haylen::ui
