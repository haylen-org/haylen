// The command "haylen engine contract" generates this file from `engine/contract/procedural2d.json`, and the digest of the rest of the file is `28d6ba2c7f9cf191e4d7114292e68c7a531a9fd23943e4a5db39dbcc78c6bb24`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::procedural2d {
// How a dungeon lays out its rooms.
enum class DungeonMethod2D : std::uint32_t {
    Bsp,
    Placement,
};

} // namespace haylen::procedural2d

namespace haylen::core {

template <> struct EnumNames<haylen::procedural2d::DungeonMethod2D> : EnumTable<haylen::procedural2d::DungeonMethod2D> {
    static constexpr std::array<Entry, 2> kNames{{{"bsp", Value::Bsp}, {"placement", Value::Placement}}};
};

} // namespace haylen::core
