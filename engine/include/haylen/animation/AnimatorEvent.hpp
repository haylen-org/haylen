// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `516b74ede1df789f82f4f9823326138d82068ffc3d02755af5476a4441d3d5c9`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::animation {
// What an animator reports, in 2D and in 3D alike.
enum class AnimatorEvent : std::uint32_t {
    Event,
    Complete,
};

} // namespace haylen::animation

namespace haylen::core {

template <> struct EnumNames<haylen::animation::AnimatorEvent> : EnumTable<haylen::animation::AnimatorEvent> {
    static constexpr std::array<Entry, 2> kNames{{{"event", Value::Event}, {"complete", Value::Complete}}};
};

} // namespace haylen::core
