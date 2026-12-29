// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `ea6a4a27adf95f522f80adbd80816b9f2aeb088754314dbc882c7a53a3e4ac07`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// The layout of pixels in memory, red, green, blue and alpha in that order.
enum class PixelLayout : std::uint32_t {
    Rgba8,
    RgbaFloat,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::PixelLayout> : EnumTable<haylen::gpu::PixelLayout> {
    static constexpr std::array<Entry, 2> kNames{{{"rgba8", Value::Rgba8}, {"rgbaFloat", Value::RgbaFloat}}};
};

} // namespace haylen::core
