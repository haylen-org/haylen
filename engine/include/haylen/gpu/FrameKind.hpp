// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `0c0c36609314cf35ea2cb52f191a6c8e756e1c3fb504c8f36fa7f8bf0405d844`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// The buffers of the platforms that hold frames on the GPU, which a device samples without a copy of their pixels, such as the frames of a camera, a decoder of video or a renderer of a plugin.
enum class FrameKind : std::uint32_t {
    PixelBuffer,
    IoSurface,
    HardwareBuffer,
    VideoFrame,
    SharedHandle,
    DmaBuf,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::FrameKind> : EnumTable<haylen::gpu::FrameKind> {
    static constexpr std::array<Entry, 6> kNames{{{"pixelBuffer", Value::PixelBuffer}, {"ioSurface", Value::IoSurface}, {"hardwareBuffer", Value::HardwareBuffer}, {"videoFrame", Value::VideoFrame}, {"sharedHandle", Value::SharedHandle}, {"dmaBuf", Value::DmaBuf}}};
};

} // namespace haylen::core
