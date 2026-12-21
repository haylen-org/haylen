// The command "haylen engine contract" generates this file from `engine/contract/procedural2d.json`, and the digest of the rest of the file is `2eae07c329718db314b857522673d5937be609597c997a89df528c990dbf9ade`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::procedural2d {
// How a maze carves its passages. Every maze is perfect, so exactly one path joins any two cells.
enum class MazeAlgorithm : std::uint32_t {
    Backtracker,
    Prim,
    Kruskal,
};

} // namespace haylen::procedural2d

namespace haylen::core {

template <> struct EnumNames<haylen::procedural2d::MazeAlgorithm> : EnumTable<haylen::procedural2d::MazeAlgorithm> {
    static constexpr std::array<Entry, 3> kNames{{{"backtracker", Value::Backtracker}, {"prim", Value::Prim}, {"kruskal", Value::Kruskal}}};
};

} // namespace haylen::core
