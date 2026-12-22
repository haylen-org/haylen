// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `7b50062888e4698bec42052e3b25996b9c311f3b8c5a8c71cb6869ce50ecbf5e`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// The colors of the primaries that the luma and chroma of a frame of video encode.
enum class ColorMatrix : std::uint32_t {
    Bt601,
    Bt709,
    Bt2020,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::ColorMatrix> : EnumTable<haylen::gpu::ColorMatrix> {
    static constexpr std::array<Entry, 3> kNames{{{"bt601", Value::Bt601}, {"bt709", Value::Bt709}, {"bt2020", Value::Bt2020}}};
};

} // namespace haylen::core
