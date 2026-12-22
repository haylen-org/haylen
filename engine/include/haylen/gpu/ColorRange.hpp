// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `9cb532c279ea8d6704ddcaf864fefa9538d39e87f73b2c7700b8947082d4fbb4`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// The span of the values of the luma and chroma of a frame of video.
enum class ColorRange : std::uint32_t {
    Video,
    Full,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::ColorRange> : EnumTable<haylen::gpu::ColorRange> {
    static constexpr std::array<Entry, 2> kNames{{{"video", Value::Video}, {"full", Value::Full}}};
};

} // namespace haylen::core
