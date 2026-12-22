#pragma once

#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::input {

// One of the two thumb sticks of a gamepad.
enum class GamepadStick : std::uint8_t {
    Left,
    Right,
};

} // namespace haylen::input

namespace haylen::core {

template <> struct EnumNames<haylen::input::GamepadStick> : EnumTable<haylen::input::GamepadStick> {
    static constexpr std::array<Entry, 2> kNames{{{"left", Value::Left}, {"right", Value::Right}}};
};

} // namespace haylen::core
