// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `8d573760f6f57087103c3ed0e80aa12c1266b85d00fa06df4412025b8a0ead12`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::tweens {
// How a tween plays its repeats.
enum class LoopMode : std::uint32_t {
    Restart,
    PingPong,
    Incremental,
};

} // namespace haylen::tweens

namespace haylen::core {

template <> struct EnumNames<haylen::tweens::LoopMode> : EnumTable<haylen::tweens::LoopMode> {
    static constexpr std::array<Entry, 3> kNames{{{"restart", Value::Restart}, {"pingPong", Value::PingPong}, {"incremental", Value::Incremental}}};
};

} // namespace haylen::core
