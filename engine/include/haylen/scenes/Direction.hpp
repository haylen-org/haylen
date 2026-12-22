// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `fef37d0465057a979b5831969aa08ee7352bd429cd45f5a1e48d628e5c90a83f`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::scenes {
// The direction that an effect of a transition moves in, such as the side that a slide leaves through.
enum class Direction : std::uint32_t {
    Left,
    Right,
    Up,
    Down,
    UpLeft,
    UpRight,
    DownLeft,
    DownRight,
};

} // namespace haylen::scenes

namespace haylen::core {

template <> struct EnumNames<haylen::scenes::Direction> : EnumTable<haylen::scenes::Direction> {
    static constexpr std::array<Entry, 8> kNames{{{"left", Value::Left}, {"right", Value::Right}, {"up", Value::Up}, {"down", Value::Down}, {"upLeft", Value::UpLeft}, {"upRight", Value::UpRight}, {"downLeft", Value::DownLeft}, {"downRight", Value::DownRight}}};
};

} // namespace haylen::core
