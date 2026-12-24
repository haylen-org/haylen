#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics2d {

// What the canvases of the screen show in place of their picture: how many draws cover each pixel, which is what a screen of large layers pays for.
enum class DebugView2D : std::uint8_t {
    None,
    Overdraw,
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::DebugView2D> : EnumTable<haylen::graphics2d::DebugView2D> {
    static constexpr std::array<Entry, 2> kNames{{{"none", Value::None}, {"overdraw", Value::Overdraw}}};
};

} // namespace haylen::core
