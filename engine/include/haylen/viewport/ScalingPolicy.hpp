// The command "haylen engine contract" generates this file from `engine/contract/viewport.json`, and the digest of the rest of the file is `c40a8b9322477dbb51c7232204b2fc5be774a3c2e1deb1ace7f1db048730b138`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::viewport {
// How the design space maps onto the framebuffer.
enum class ScalingPolicy : std::uint32_t {
    Fit,
    Fill,
    Stretch,
    Expand,
    PixelPerfect,
    FitWidth,
    None,
};

} // namespace haylen::viewport

namespace haylen::core {

template <> struct EnumNames<haylen::viewport::ScalingPolicy> : EnumTable<haylen::viewport::ScalingPolicy> {
    static constexpr std::array<Entry, 7> kNames{{{"fit", Value::Fit}, {"fill", Value::Fill}, {"stretch", Value::Stretch}, {"expand", Value::Expand}, {"pixelPerfect", Value::PixelPerfect}, {"fitWidth", Value::FitWidth}, {"none", Value::None}}};
};

} // namespace haylen::core
