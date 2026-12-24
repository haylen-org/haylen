// The command "haylen engine contract" generates this file from `engine/contract/procedural2d.json`, and the digest of the rest of the file is `35eb4a3d38986400d27b9484658550a8738428710121a9711681c5be5933eb01`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::procedural2d {
// How a maze carves its passages. Every maze is perfect, so exactly one path joins any two cells.
enum class MazeAlgorithm2D : std::uint32_t {
    Backtracker,
    Prim,
    Kruskal,
};

} // namespace haylen::procedural2d

namespace haylen::core {

template <> struct EnumNames<haylen::procedural2d::MazeAlgorithm2D> : EnumTable<haylen::procedural2d::MazeAlgorithm2D> {
    static constexpr std::array<Entry, 3> kNames{{{"backtracker", Value::Backtracker}, {"prim", Value::Prim}, {"kruskal", Value::Kruskal}}};
};

} // namespace haylen::core
