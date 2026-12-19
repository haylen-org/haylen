#pragma once

#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::input {

enum class MouseButton : std::uint8_t {
    Left,
    Right,
    Middle,
};

} // namespace haylen::input

namespace haylen::core {

template <> struct EnumNames<haylen::input::MouseButton> : EnumTable<haylen::input::MouseButton> {
    static constexpr std::array<Entry, 3> kNames{{{"left", Value::Left}, {"right", Value::Right}, {"middle", Value::Middle}}};
};

} // namespace haylen::core
