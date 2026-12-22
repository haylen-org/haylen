// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `870c5e2845c6b07f137bfd9cb73a1a81ec76bd3a4ec784e271b7fc6eacaa6ede`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::navigation2d {
// How an agent crosses a link.
enum class LinkKind2D : std::uint32_t {
    Jump,
    Ladder,
    Teleport,
};

} // namespace haylen::navigation2d

namespace haylen::core {

template <> struct EnumNames<haylen::navigation2d::LinkKind2D> : EnumTable<haylen::navigation2d::LinkKind2D> {
    static constexpr std::array<Entry, 3> kNames{{{"jump", Value::Jump}, {"ladder", Value::Ladder}, {"teleport", Value::Teleport}}};
};

} // namespace haylen::core
