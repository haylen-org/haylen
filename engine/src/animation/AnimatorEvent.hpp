#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::animation {

// What the components `animator2d` and `animator3d` tell, each with the `Event` of a clip: a named moment of the clip that plays, such as a footstep, and the end of a clip that does not loop.
enum class AnimatorEvent : std::uint8_t {
    Event,
    Complete,
};

} // namespace haylen::animation

namespace haylen::core {

template <> struct EnumNames<haylen::animation::AnimatorEvent> : EnumTable<haylen::animation::AnimatorEvent> {
    static constexpr std::array<Entry, 2> kNames{{{"event", Value::Event}, {"complete", Value::Complete}}};
};

} // namespace haylen::core
