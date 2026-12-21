// The command "haylen engine contract" generates this file from `engine/contract/procedural2d.json`, and the digest of the rest of the file is `dd4d2000386e37468c8d3c1ce1922d8ae6f9af2a4fe0b6325bdc628250f1112e`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::procedural2d {
// How a dungeon lays out its rooms.
enum class DungeonMethod : std::uint32_t {
    Bsp,
    Placement,
};

} // namespace haylen::procedural2d

namespace haylen::core {

template <> struct EnumNames<haylen::procedural2d::DungeonMethod> : EnumTable<haylen::procedural2d::DungeonMethod> {
    static constexpr std::array<Entry, 2> kNames{{{"bsp", Value::Bsp}, {"placement", Value::Placement}}};
};

} // namespace haylen::core
