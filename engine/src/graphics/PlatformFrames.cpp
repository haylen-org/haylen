#include "graphics/PlatformFrames.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <limits>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/ColorMatrix.hpp"
#include "haylen/gpu/ColorRange.hpp"

namespace haylen::graphics {

gpu::Device::ExternalFrame PlatformFrames::make(const gpu::PlatformFrame& frame, core::InplaceFunction<void()> release) {
    const bool known = core::EnumNames<gpu::FrameKind>::indexOf(frame.kind) && core::EnumNames<gpu::FrameFormat>::indexOf(frame.format) && core::EnumNames<gpu::ColorMatrix>::indexOf(frame.matrix) && core::EnumNames<gpu::ColorRange>::indexOf(frame.range);
    if (!known) {
        release();
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A frame in a buffer of the platform names a kind of buffer, a pixel format, a color matrix or a color range that this version of Haylen does not know.");
    }

    if (frame.width == 0 || frame.height == 0) {
        release();
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A frame in a buffer of the platform needs a size of at least one pixel.");
    }

    const bool video = gpu::Device::ExternalFrame::isVideo(frame.format);
    const bool colorless = frame.matrix == gpu::ColorMatrix::Unknown || frame.range == gpu::ColorRange::Unknown;
    if (video && colorless && frame.kind != gpu::FrameKind::HardwareBuffer) {
        release();
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A frame of video in a buffer of the kind \"{}\" needs the matrix and the range of its colors. Only a hardware buffer of Android may leave them unknown, whose driver picks them.", core::EnumNames<gpu::FrameKind>::name(frame.kind)));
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
        .chromaHandle = frame.chromaHandle,
        .chromaStride = frame.chromaStride,
        .chromaOffset = frame.chromaOffset,
        .modifier = frame.modifier,
        .fence = frame.fence,
        .fenceValue = frame.fenceValue,
        .release = std::move(release),
    };
    // clang-format on
}

bool PlatformFrames::imports(const ExternalTexture& texture, gpu::FrameKind kind, gpu::FrameFormat format) noexcept {
    const bool known = core::EnumNames<gpu::FrameKind>::indexOf(kind) && core::EnumNames<gpu::FrameFormat>::indexOf(format);
    return known && texture.importsFrames(kind, format);
}

} // namespace haylen::graphics
