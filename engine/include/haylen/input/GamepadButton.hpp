#pragma once

#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::input {

// A gamepad button named by its position, so `South` is A on an Xbox pad and Cross on a PlayStation pad.
enum class GamepadButton : std::uint8_t {
    South,
    East,
    West,
    North,
    LeftShoulder,
    RightShoulder,
    Back,
    Start,
    Guide,
    LeftStick,
    RightStick,
    DpadUp,
    DpadDown,
    DpadLeft,
    DpadRight,
};

} // namespace haylen::input

namespace haylen::core {

template <> struct EnumNames<haylen::input::GamepadButton> : EnumTable<haylen::input::GamepadButton> {
    static constexpr std::array<Entry, 15> kNames{{{"south", Value::South}, {"east", Value::East}, {"west", Value::West}, {"north", Value::North}, {"leftShoulder", Value::LeftShoulder}, {"rightShoulder", Value::RightShoulder}, {"back", Value::Back}, {"start", Value::Start}, {"guide", Value::Guide}, {"leftStick", Value::LeftStick}, {"rightStick", Value::RightStick}, {"dpadUp", Value::DpadUp}, {"dpadDown", Value::DpadDown}, {"dpadLeft", Value::DpadLeft}, {"dpadRight", Value::DpadRight}}};
};

} // namespace haylen::core
