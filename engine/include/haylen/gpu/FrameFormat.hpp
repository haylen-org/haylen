// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `f4c25249772e06982990c56e60ac5c79649af628c4c91335d2e14bd305ac5916`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// The pixel formats of the frames in buffers of the platform: colors of four bytes per pixel in one plane, or video in a luma plane and a chroma plane of half the width and height.
enum class FrameFormat : std::uint32_t {
    Rgba8,
    Bgra8,
    Nv12,
    P010,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::FrameFormat> : EnumTable<haylen::gpu::FrameFormat> {
    static constexpr std::array<Entry, 4> kNames{{{"rgba8", Value::Rgba8}, {"bgra8", Value::Bgra8}, {"nv12", Value::Nv12}, {"p010", Value::P010}}};
};

} // namespace haylen::core
