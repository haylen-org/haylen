// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `2c72eb153e91b6a3a131c0f206baea889dc0ff1e9ab7bb9943904f9d73c9a7bd`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::navigation3d {
// How an agent crosses a link.
enum class LinkKind3D : std::uint32_t {
    Jump,
    Ladder,
    Teleport,
};

} // namespace haylen::navigation3d

namespace haylen::core {

template <> struct EnumNames<haylen::navigation3d::LinkKind3D> : EnumTable<haylen::navigation3d::LinkKind3D> {
    static constexpr std::array<Entry, 3> kNames{{{"jump", Value::Jump}, {"ladder", Value::Ladder}, {"teleport", Value::Teleport}}};
};

} // namespace haylen::core
