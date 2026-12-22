// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `8812f4307842538579a90255984f249c6b533a0e0961a6e7419a716aecf27240`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::navigation3d {
// How a bake splits the walkable cells of a tile into regions.
enum class Partition3D : std::uint32_t {
    Watershed,
    Monotone,
    Layers,
};

} // namespace haylen::navigation3d

namespace haylen::core {

template <> struct EnumNames<haylen::navigation3d::Partition3D> : EnumTable<haylen::navigation3d::Partition3D> {
    static constexpr std::array<Entry, 3> kNames{{{"watershed", Value::Watershed}, {"monotone", Value::Monotone}, {"layers", Value::Layers}}};
};

} // namespace haylen::core
