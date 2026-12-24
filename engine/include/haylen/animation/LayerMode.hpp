// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `0688fc64cddff5dfe4ad6fee8d1b6ca1a86d7e1e0e2879099ebc6e1d0e6f1fa2`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::animation {
// How a layer of an animator puts its clip over the layers under it, in 2D and in 3D alike.
enum class LayerMode : std::uint32_t {
    Override,
    Additive,
};

} // namespace haylen::animation

namespace haylen::core {

template <> struct EnumNames<haylen::animation::LayerMode> : EnumTable<haylen::animation::LayerMode> {
    static constexpr std::array<Entry, 2> kNames{{{"override", Value::Override}, {"additive", Value::Additive}}};
};

} // namespace haylen::core
