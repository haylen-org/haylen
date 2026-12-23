#pragma once

#include <cstdint>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

// Places everything that floats next to something else, such as the list of a combo box, a menu, a context menu, a tooltip or a picker, inside the area the person can use. The popup keeps the side it prefers when its content fits there, moves to the opposite side when the content fits there, and otherwise takes the side with more room. It then shifts along that side to stay inside the area and shrinks to the area, so content taller than the room scrolls inside the popup.
class PopupPlacement final {
  public:
    // The side of the anchor the popup hangs from, on the screen.
    enum class Side : std::uint8_t {
        Bottom,
        Top,
        Right,
        Left,
    };

    // Where the popup lines up along its side: with the left or top edge of the anchor, its middle, or its right or bottom edge.
    enum class Align : std::uint8_t {
        Start,
        Center,
        End,
    };

    // The rectangle the popup hangs from, the size its content asks for, the area it must stay in, such as the safe area above the on-screen keyboard, and the gap between the anchor and the popup.
    struct Request {
        math::Rect2D anchor{};
        math::Vec2 size;
        math::Rect2D area;
        Side side = Side::Bottom;
        Align align = Align::Start;
        float gap = 0.0F;
    };

    // The frame of the popup, the side it took, and where along that side an arrow points at the middle of the anchor, from the start of the frame.
    struct Placement {
        math::Rect2D frame;
        Side side = Side::Bottom;
        float arrow = 0.0F;
    };

    [[nodiscard]] static Placement place(const Request& request) noexcept;
    [[nodiscard]] static Side getOpposite(Side side) noexcept;

  private:
    [[nodiscard]] static bool isVertical(Side side) noexcept;
    [[nodiscard]] static float getRoom(const Request& request, Side side) noexcept;
    [[nodiscard]] static Side chooseSide(const Request& request) noexcept;
    [[nodiscard]] static float alignAlong(float anchorStart, float anchorLength, float length, Align align) noexcept;
    [[nodiscard]] static float shiftInside(float start, float length, float areaStart, float areaLength) noexcept;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<ui::PopupPlacement::Side> : EnumTable<ui::PopupPlacement::Side> {
    static constexpr std::array<Entry, 4> kNames{{{"bottom", Value::Bottom}, {"top", Value::Top}, {"right", Value::Right}, {"left", Value::Left}}};
};

template <> struct EnumNames<ui::PopupPlacement::Align> : EnumTable<ui::PopupPlacement::Align> {
    static constexpr std::array<Entry, 3> kNames{{{"start", Value::Start}, {"center", Value::Center}, {"end", Value::End}}};
};

} // namespace haylen::core
