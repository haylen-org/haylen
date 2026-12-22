#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::animation {

// How a layer of an animator puts its clip over the layers under it, in 2D and in 3D alike: it moves each part toward the clip, or adds the difference of the clip from its reference, as a wave over a walk. The reference of a 2D clip is the rest pose of its skeleton, which its turns, moves and scales already differ from, while a 3D clip holds whole values, which `animation3d::Clip3D::toAdditive` makes differences from the pose of another clip.
enum class LayerMode : std::uint8_t {
    Override,
    Additive,
};

} // namespace haylen::animation

namespace haylen::core {

template <> struct EnumNames<haylen::animation::LayerMode> : EnumTable<haylen::animation::LayerMode> {
    static constexpr std::array<Entry, 2> kNames{{{"override", Value::Override}, {"additive", Value::Additive}}};
};

} // namespace haylen::core
