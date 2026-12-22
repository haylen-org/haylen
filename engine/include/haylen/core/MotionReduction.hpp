// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `fce1c5117bdbb950f8f7638f390993b59c00f5d1f0e677579d7f70694dce13f9`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::core {
// What a tween or a scene transition does while the system asks for reduced motion: it keeps playing as it is, plays in a quarter of its time, or skips to its end.
enum class MotionReduction : std::uint32_t {
    Keep,
    Shorten,
    Skip,
};

template <> struct EnumNames<haylen::core::MotionReduction> : EnumTable<haylen::core::MotionReduction> {
    static constexpr std::array<Entry, 3> kNames{{{"keep", Value::Keep}, {"shorten", Value::Shorten}, {"skip", Value::Skip}}};
};

} // namespace haylen::core
