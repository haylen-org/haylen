#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::animation {

// What a clip or a sprite animation does at its ends, in 2D and in 3D alike: it starts again from the other end, it stops there and reports that it ended, or it turns and plays the other way.
enum class Loop : std::uint8_t {
    Loop,
    Once,
    PingPong,
};

} // namespace haylen::animation

namespace haylen::core {

template <> struct EnumNames<haylen::animation::Loop> : EnumTable<haylen::animation::Loop> {
    static constexpr std::array<Entry, 3> kNames{{{"loop", Value::Loop}, {"once", Value::Once}, {"pingPong", Value::PingPong}}};
};

} // namespace haylen::core
