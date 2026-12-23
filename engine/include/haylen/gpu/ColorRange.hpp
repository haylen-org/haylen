// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `b021dd6de66e60098882803990c9bd78e53f5abedb749a2588af76315c2b3988`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// The span of the values of the luma and chroma of a frame of video.
enum class ColorRange : std::uint32_t {
    Unknown,
    Video,
    Full,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::ColorRange> : EnumTable<haylen::gpu::ColorRange> {
    static constexpr std::array<Entry, 3> kNames{{{"unknown", Value::Unknown}, {"video", Value::Video}, {"full", Value::Full}}};
};

} // namespace haylen::core
