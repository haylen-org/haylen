// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `509f006e2cba074b2e6e8036d892041b32bfeae7e4a144a59a94b5341494139b`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::scenes {
// Where a scene is in the life that every scene passes through. A scene that unloaded can load again.
enum class State : std::uint32_t {
    Created,
    Loading,
    Loaded,
    Entering,
    Active,
    Covered,
    Exiting,
    Exited,
    Unloaded,
};

} // namespace haylen::scenes

namespace haylen::core {

template <> struct EnumNames<haylen::scenes::State> : EnumTable<haylen::scenes::State> {
    static constexpr std::array<Entry, 9> kNames{{{"created", Value::Created}, {"loading", Value::Loading}, {"loaded", Value::Loaded}, {"entering", Value::Entering}, {"active", Value::Active}, {"covered", Value::Covered}, {"exiting", Value::Exiting}, {"exited", Value::Exited}, {"unloaded", Value::Unloaded}}};
};

} // namespace haylen::core
