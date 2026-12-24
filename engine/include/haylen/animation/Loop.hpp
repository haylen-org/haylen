// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `64e344adabcf28d7bc9071ea687a95952fabbae50e86cae0a92e4a34873d66cf`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::animation {
// What a clip or a sprite animation does at its ends, in 2D and in 3D alike.
enum class Loop : std::uint32_t {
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
