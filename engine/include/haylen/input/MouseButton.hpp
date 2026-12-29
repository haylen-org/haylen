#pragma once

#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::input {

// The buttons of a mouse, `Back` and `Forward` at its side, which many mice have for the thumb.
enum class MouseButton : std::uint8_t {
    Left,
    Right,
    Middle,
    Back,
    Forward,
};

} // namespace haylen::input

namespace haylen::core {

template <> struct EnumNames<haylen::input::MouseButton> : EnumTable<haylen::input::MouseButton> {
    static constexpr std::array<Entry, 5> kNames{{{"left", Value::Left}, {"right", Value::Right}, {"middle", Value::Middle}, {"back", Value::Back}, {"forward", Value::Forward}}};
};

} // namespace haylen::core
