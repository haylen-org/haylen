// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `430c1cc5954b0ccfc2a22a5c12e11d8c04ca07de65d8cce8a9241772a89b7beb`.
#pragma once

#include <cstdint>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/gpu/ColorMatrix.hpp"
#include "haylen/gpu/ColorRange.hpp"
#include "haylen/gpu/FrameFormat.hpp"
#include "haylen/gpu/FrameKind.hpp"

namespace haylen::gpu {

// A frame in a buffer of the platform on the GPU, which the device samples without a copy of its pixels. The producer keeps the buffer as it is, and its fence open, until the engine tells that it let go of the frame.
struct PlatformFrame {
    FrameKind kind{};
    std::uint64_t handle{};
    std::uint32_t width{};
    std::uint32_t height{};
    FrameFormat format{};
    ColorMatrix matrix{};
    ColorRange range{};
    std::uint32_t stride{};
    std::uint32_t offset{};
    std::int64_t chromaHandle{};
    std::uint32_t chromaStride{};
    std::uint32_t chromaOffset{};
    std::uint64_t modifier{};
    std::int64_t fence{};
    std::uint64_t fenceValue{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenGpuPlatformFrame toC(const PlatformFrame& value) noexcept {
        HaylenGpuPlatformFrame result{};
        result.header.type = HAYLEN_GPU_PLATFORM_FRAME_TYPE;
        result.header.next = value.next;
        result.kind = static_cast<std::uint32_t>(value.kind);
        result.handle = value.handle;
        result.width = value.width;
        result.height = value.height;
        result.format = static_cast<std::uint32_t>(value.format);
        result.matrix = static_cast<std::uint32_t>(value.matrix);
        result.range = static_cast<std::uint32_t>(value.range);
        result.stride = value.stride;
        result.offset = value.offset;
        result.chromaHandle = value.chromaHandle;
        result.chromaStride = value.chromaStride;
        result.chromaOffset = value.chromaOffset;
        result.modifier = value.modifier;
        result.fence = value.fence;
        result.fenceValue = value.fenceValue;
        return result;
    }
    [[nodiscard]] static PlatformFrame fromC(const HaylenGpuPlatformFrame& value) noexcept {
        PlatformFrame result;
        result.kind = static_cast<FrameKind>(value.kind);
        result.handle = value.handle;
        result.width = value.width;
        result.height = value.height;
        result.format = static_cast<FrameFormat>(value.format);
        result.matrix = static_cast<ColorMatrix>(value.matrix);
        result.range = static_cast<ColorRange>(value.range);
        result.stride = value.stride;
        result.offset = value.offset;
        result.chromaHandle = value.chromaHandle;
        result.chromaStride = value.chromaStride;
        result.chromaOffset = value.chromaOffset;
        result.modifier = value.modifier;
        result.fence = value.fence;
        result.fenceValue = value.fenceValue;
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::gpu
