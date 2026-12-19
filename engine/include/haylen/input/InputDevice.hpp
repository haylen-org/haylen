#pragma once

#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::input {

// The kind of device the player used last, which lets an app show matching prompts.
enum class InputDevice : std::uint8_t {
    KeyboardMouse,
    Touch,
    Gamepad,
};

} // namespace haylen::input

namespace haylen::core {

template <> struct EnumNames<input::InputDevice> : EnumTable<input::InputDevice> {
    static constexpr std::array<Entry, 3> kNames{{{"keyboardMouse", Value::KeyboardMouse}, {"touch", Value::Touch}, {"gamepad", Value::Gamepad}}};
};

} // namespace haylen::core
