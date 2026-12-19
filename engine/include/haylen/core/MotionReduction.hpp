#pragma once

#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::core {

// What a tween or a scene transition does while the system asks for reduced motion: it keeps playing as it is, plays in a quarter of its time, or skips to its end.
enum class MotionReduction : std::uint8_t {
    Keep,
    Shorten,
    Skip,
};

template <> struct EnumNames<MotionReduction> : EnumTable<MotionReduction> {
    static constexpr std::array<Entry, 3> kNames{{{"keep", Value::Keep}, {"shorten", Value::Shorten}, {"skip", Value::Skip}}};
};

} // namespace haylen::core
