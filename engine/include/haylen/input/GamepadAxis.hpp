#pragma once

#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::input {

enum class GamepadAxis : std::uint8_t {
    LeftX,
    LeftY,
    RightX,
    RightY,
    LeftTrigger,
    RightTrigger,
};

} // namespace haylen::input

namespace haylen::core {

template <> struct EnumNames<haylen::input::GamepadAxis> : EnumTable<haylen::input::GamepadAxis> {
    static constexpr std::array<Entry, 6> kNames{{{"leftX", Value::LeftX}, {"leftY", Value::LeftY}, {"rightX", Value::RightX}, {"rightY", Value::RightY}, {"leftTrigger", Value::LeftTrigger}, {"rightTrigger", Value::RightTrigger}}};
};

} // namespace haylen::core
