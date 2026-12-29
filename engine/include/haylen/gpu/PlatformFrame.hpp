// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `99c38bb258e5c0f09c0a6e9fd92d103b24c448053b49ab581de366b24c1aad7f`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/gpu/ColorMatrix.hpp"
#include "haylen/gpu/ColorRange.hpp"
#include "haylen/gpu/FrameFormat.hpp"
#include "haylen/gpu/FrameKind.hpp"

namespace haylen::gpu {

// A frame in a buffer of the platform on the GPU, which the device samples without a copy of its pixels. The producer keeps the buffer as it is, and its fence open, until the engine tells that it let go of the frame.
struct PlatformFrame {
    static constexpr std::uint64_t kType = HAYLEN_GPU_PLATFORM_FRAME_TYPE;
    static constexpr std::string_view kTypeName = "haylen.gpu.PlatformFrame";

    FrameKind kind{};
    std::uint64_t handle{};
    std::uint32_t width{};
    std::uint32_t height{};
    FrameFormat format{};
    ColorMatrix matrix{};
    ColorRange range{};
    std::uint32_t stride{};
    std::uint32_t offset{};
    bool hasChromaHandle{};
    std::int64_t chromaHandle{};
    std::uint32_t chromaStride{};
    std::uint32_t chromaOffset{};
    std::uint64_t modifier{};
    bool hasFence{};
    std::int64_t fence{};
    std::uint64_t fenceValue{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenGpuPlatformFrame toC(const PlatformFrame& value) noexcept {
        HaylenGpuPlatformFrame result{};
        result.header.type = kType;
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
        result.hasChromaHandle = value.hasChromaHandle;
        result.chromaHandle = value.chromaHandle;
        result.chromaStride = value.chromaStride;
        result.chromaOffset = value.chromaOffset;
        result.modifier = value.modifier;
        result.hasFence = value.hasFence;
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
        result.hasChromaHandle = value.hasChromaHandle;
        result.chromaHandle = value.chromaHandle;
        result.chromaStride = value.chromaStride;
        result.chromaOffset = value.chromaOffset;
        result.modifier = value.modifier;
        result.hasFence = value.hasFence;
        result.fence = value.fence;
        result.fenceValue = value.fenceValue;
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::gpu
