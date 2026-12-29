#include "gpu/PlatformFrames.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <limits>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/ColorMatrix.hpp"
#include "haylen/gpu/ColorRange.hpp"

namespace haylen::gpu {

Device::ExternalFrame PlatformFrames::make(const PlatformFrame& frame, core::InplaceFunction<void()> release) {
    const bool known = core::EnumNames<FrameKind>::indexOf(frame.kind) && core::EnumNames<FrameFormat>::indexOf(frame.format) && core::EnumNames<ColorMatrix>::indexOf(frame.matrix) && core::EnumNames<ColorRange>::indexOf(frame.range);
    if (!known) {
        release();
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A frame in a buffer of the platform names a kind of buffer, a pixel format, a color matrix or a color range that this version of Haylen does not know.");
    }

    if (frame.width == 0 || frame.height == 0) {
        release();
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A frame in a buffer of the platform needs a size of at least one pixel.");
    }

    const bool video = Device::ExternalFrame::isVideo(frame.format);
    const bool colorless = frame.matrix == ColorMatrix::Unknown || frame.range == ColorRange::Unknown;
    if (video && colorless && frame.kind != FrameKind::HardwareBuffer) {
        release();
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A frame of video in a buffer of the kind \"{}\" needs the matrix and the range of its colors. Only a hardware buffer of Android may leave them unknown, whose driver picks them.", core::EnumNames<FrameKind>::name(frame.kind)));
    }

    // clang-format off
    return {
        .kind = frame.kind,
        .handle = frame.handle,
        .width = static_cast<int>(std::min<std::uint32_t>(frame.width, std::numeric_limits<int>::max())),
        .height = static_cast<int>(std::min<std::uint32_t>(frame.height, std::numeric_limits<int>::max())),
        .format = frame.format,
        .matrix = frame.matrix,
        .range = frame.range,
        .stride = frame.stride,
        .offset = frame.offset,
        .chromaHandle = frame.hasChromaHandle ? frame.chromaHandle : -1,
        .chromaStride = frame.chromaStride,
        .chromaOffset = frame.chromaOffset,
        .modifier = frame.modifier,
        .fence = frame.hasFence ? frame.fence : -1,
        .fenceValue = frame.fenceValue,
        .release = std::move(release),
    };
    // clang-format on
}

PlatformFrame PlatformFrames::describe(const Device::ExternalFrame& frame) noexcept {
    return {
        .kind = frame.kind,
        .handle = frame.handle,
        .width = static_cast<std::uint32_t>(frame.width),
        .height = static_cast<std::uint32_t>(frame.height),
        .format = frame.format,
        .matrix = frame.matrix,
        .range = frame.range,
        .stride = frame.stride,
        .offset = frame.offset,
        .hasChromaHandle = frame.chromaHandle != -1,
        .chromaHandle = frame.chromaHandle,
        .chromaStride = frame.chromaStride,
        .chromaOffset = frame.chromaOffset,
        .modifier = frame.modifier,
        .hasFence = frame.fence != -1,
        .fence = frame.fence,
        .fenceValue = frame.fenceValue,
    };
}

} // namespace haylen::gpu
