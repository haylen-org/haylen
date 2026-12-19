// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `247333d7207efc9f934a4b781f61ad1764e8ec3cecb18a102900df93ed783920`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::tweens {
// How a tween plays its repeats.
enum class LoopMode : std::uint32_t {
    Restart,
    Yoyo,
    Incremental,
};

} // namespace haylen::tweens

namespace haylen::core {

template <> struct EnumNames<haylen::tweens::LoopMode> : EnumTable<haylen::tweens::LoopMode> {
    static constexpr std::array<Entry, 3> kNames{{{"restart", Value::Restart}, {"yoyo", Value::Yoyo}, {"incremental", Value::Incremental}}};
};

} // namespace haylen::core
