// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `82f6d59246e3f99ec6e9cd63df5085513e826419a03a7056b0a3f49a44613e6e`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// The colors of the primaries that the luma and chroma of a frame of video encode.
enum class ColorMatrix : std::uint32_t {
    Unknown,
    Bt601,
    Bt709,
    Bt2020,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::ColorMatrix> : EnumTable<haylen::gpu::ColorMatrix> {
    static constexpr std::array<Entry, 4> kNames{{{"unknown", Value::Unknown}, {"bt601", Value::Bt601}, {"bt709", Value::Bt709}, {"bt2020", Value::Bt2020}}};
};

} // namespace haylen::core
