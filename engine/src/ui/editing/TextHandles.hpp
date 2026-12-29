#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

// The handles that a finger drags to move the ends of the selection of the field being edited, or its caret, and the loupe that magnifies the text under the finger while it drags one, in the look and with the behavior of the system. On Apple platforms each end of a selection is a line with a knob above the start and below the end, and the caret has no handle. Elsewhere each end and the caret hang a drop under their line. Every position is in UI units.
class TextHandles final {
  public:
    enum class Style : std::uint8_t {
        Apple,
        Standard,
    };

    enum class Handle : std::uint8_t {
        Caret,
        Start,
        End,
    };

    // The field being edited: the carets at the start and the end of its selection, which are the same without one, the caret at the end that moves, and the area that shows its text.
    struct Field {
        math::Rect2D start;
        math::Rect2D end;
        math::Rect2D moving;
        math::Rect2D clip;
    };

    // A handle as it shows: the line along its end, empty in the standard style, the knob, a circle whose drop in the standard style points at the end from below, and the area that a finger presses, a touch target around the knob, which starts at the end of the line in the standard style, so a tap on the line reaches the text.
    struct Shape {
        Handle handle = Handle::Caret;
        math::Rect2D stem{};
        math::Vec2 center{};
        float radius = 0.0F;
        math::Rect2D area{};
    };

    // The loupe: its frame, the rounding of its corners, the point of the text that its center shows and how much it magnifies it.
    struct Loupe {
        math::Rect2D frame;
        float radius = 0.0F;
        math::Vec2 focus;
        float zoom = 1.0F;
    };

    // Where the field moves the end of a dragged handle: the handle, the point of the text it names and whether the drag starts with it, when the other end of the selection becomes the end that stays.
    struct Target {
        Handle handle = Handle::Caret;
        math::Vec2 point;
        bool first = false;
    };

    // The side of the square that a finger presses around a knob, the touch target of both systems.
    static constexpr float kTouchTarget = 44.0F;

    static constexpr float kAppleKnobRadius = 5.0F;
    static constexpr float kAppleStemWidth = 2.0F;
    static constexpr float kStandardKnobRadius = 11.0F;

    static constexpr math::Vec2 kLoupeSize{120.0F, 48.0F};
    static constexpr float kLoupeZoom = 1.25F;
    static constexpr float kLoupeGap = 12.0F;
    static constexpr float kStandardLoupeRadius = 8.0F;

    [[nodiscard]] Style getStyle() const noexcept {
        return style;
    }
    void setStyle(Style value) noexcept {
        style = value;
    }

    // Shows the handles of the field that a finger placed the caret or the selection of, and hides them once the field edits by other means, such as typing, a key or the mouse.
    void show() noexcept {
        shown = true;
    }
    void hide() noexcept;
    [[nodiscard]] bool isShown() const noexcept {
        return shown;
    }

    // Places the handles at the ends of the field as it shows in this frame.
    void place(const Field& field);
    [[nodiscard]] std::span<const Shape> getShapes() const noexcept {
        return std::span(shapes).first(count);
    }

    // The handle whose area holds a point, the nearest knob when two areas overlap.
    [[nodiscard]] std::optional<Handle> hitTest(math::Vec2 point) const;

    // A finger presses a handle, drags it and lets it go. The point that the finger drags stays where it pressed in relation to the line of the end, so the end never jumps to the finger.
    void press(Handle handle, math::Vec2 finger);
    void drag(math::Vec2 finger);
    void release() noexcept;

    // The finger lifts from the handle that it dragged, which the field hears once through `takeLetGo` for a handle of a selection, since its edit menu then comes back.
    void letGo() noexcept;
    [[nodiscard]] bool takeLetGo() noexcept;
    [[nodiscard]] std::optional<Handle> getDragged() const noexcept {
        return dragged;
    }

    // Takes where the field moves the end of the dragged handle, once for each move of the finger.
    [[nodiscard]] std::optional<Target> takeTarget() noexcept;

    // The loupe over the line of the end that moves while a handle drags, kept inside `screen` and above the line where it fits.
    [[nodiscard]] std::optional<Loupe> getLoupe(const math::Rect2D& screen) const;

  private:
    void add(Handle handle, const math::Rect2D& caret);
    [[nodiscard]] Shape makeShape(Handle handle, const math::Rect2D& caret) const;

    Style style = Style::Standard;
    bool shown = false;
    Field placed;
    std::array<Shape, 2> shapes{};
    std::size_t count = 0;
    std::optional<Handle> dragged;
    math::Vec2 grab;
    math::Vec2 finger;
    bool moved = false;
    bool started = false;
    bool lifted = false;
};

} // namespace haylen::ui
