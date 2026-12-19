#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::input {

// A recognized gesture in design coordinates. A swipe carries its movement in `delta`, and a pinch carries its center, the movement of the center in `delta`, its scale and its rotation in radians since exactly two fingers touched the screen.
struct Gesture {
    enum class Type : std::uint8_t {
        Tap,
        DoubleTap,
        LongPress,
        Swipe,
        Pinch,
    };

    Type type = Type::Tap;
    math::Vec2 position;
    math::Vec2 delta{};
    float scale = 1.0F;
    float rotation = 0.0F;

    // Returns `tap`, `doubleTap`, `longPress`, `swipe` or `pinch`.
    [[nodiscard]] static std::string_view typeName(Type value) noexcept;
};

} // namespace haylen::input

namespace haylen::core {

template <> struct EnumNames<haylen::input::Gesture::Type> : EnumTable<haylen::input::Gesture::Type> {
    static constexpr std::array<Entry, 5> kNames{{
        {"tap", Value::Tap},
        {"doubleTap", Value::DoubleTap},
        {"longPress", Value::LongPress},
        {"swipe", Value::Swipe},
        {"pinch", Value::Pinch},
    }};
};

} // namespace haylen::core
