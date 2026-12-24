// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `f5dba652be36d5bd82724bedd266d0547f2e1952b7178cc62bed9d420b46f08e`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// The layout of the pixels of a copy of an image, red, green, blue and alpha in that order.
enum class ReadbackLayout : std::uint32_t {
    Rgba8,
    RgbaFloat,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::ReadbackLayout> : EnumTable<haylen::gpu::ReadbackLayout> {
    static constexpr std::array<Entry, 2> kNames{{{"rgba8", Value::Rgba8}, {"rgbaFloat", Value::RgbaFloat}}};
};

} // namespace haylen::core
