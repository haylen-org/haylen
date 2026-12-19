#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Display.hpp"

namespace haylen::platform {

// Where a desktop window opens or moves to, in desktop points: centered on a display, at a point of the desktop, or against a side or a corner of the whole area or the work area of a display, which the window can also fill along one or both axes. The position of the window section of `haylen.json` and `window.place` in Lua read it.
class WindowPlacement final {
  public:
    enum class Anchor : std::uint8_t {
        Center,
        Top,
        Bottom,
        Left,
        Right,
        TopLeft,
        TopRight,
        BottomLeft,
        BottomRight,
    };

    enum class Area : std::uint8_t {
        Work,
        Full,
    };

    enum class Fill : std::uint8_t {
        None,
        Width,
        Height,
        Both,
    };

    // Reads `"center"`, a point `{"x": 40, "y": 60}`, or an anchored placement such as `{"anchor": "bottom", "area": "work", "display": "primary", "offset": [0, -8], "fill": "width"}`, where the display is `"primary"`, a number from 1 in the order of the displays or the id of a display. Throws `std::invalid_argument` for anything else.
    [[nodiscard]] static WindowPlacement fromJson(const core::Json& value);
    [[nodiscard]] core::Json toJson() const;

    // Returns the frame of a window of the given size in desktop points. A number past the last display, or the id of a display that is not connected, places the window on the primary display.
    [[nodiscard]] math::Rect resolve(std::span<const Display> displays, math::Vec2 size) const;

    [[nodiscard]] bool operator==(const WindowPlacement&) const = default;

  private:
    template <typename T> [[nodiscard]] static T readName(const core::Json& object, const char* key, T fallback);
    [[nodiscard]] static float readNumber(const core::Json& value, const char* key);
    [[nodiscard]] const Display& findDisplay(std::span<const Display> displays) const;

    std::optional<math::Vec2> point;
    Anchor anchor = Anchor::Center;
    Area area = Area::Work;

    // The display by its number from 1 or by its id, and the primary display while the number is 0 and the id is empty.
    std::size_t number = 0;
    std::string display;
    math::Vec2 offset;
    Fill fill = Fill::None;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::WindowPlacement::Anchor> : EnumTable<haylen::platform::WindowPlacement::Anchor> {
    static constexpr std::array<Entry, 9> kNames{{
        {"center", Value::Center},
        {"top", Value::Top},
        {"bottom", Value::Bottom},
        {"left", Value::Left},
        {"right", Value::Right},
        {"topLeft", Value::TopLeft},
        {"topRight", Value::TopRight},
        {"bottomLeft", Value::BottomLeft},
        {"bottomRight", Value::BottomRight},
    }};
};

template <> struct EnumNames<haylen::platform::WindowPlacement::Area> : EnumTable<haylen::platform::WindowPlacement::Area> {
    static constexpr std::array<Entry, 2> kNames{{{"work", Value::Work}, {"full", Value::Full}}};
};

template <> struct EnumNames<haylen::platform::WindowPlacement::Fill> : EnumTable<haylen::platform::WindowPlacement::Fill> {
    static constexpr std::array<Entry, 4> kNames{{{"none", Value::None}, {"width", Value::Width}, {"height", Value::Height}, {"both", Value::Both}}};
};

} // namespace haylen::core
