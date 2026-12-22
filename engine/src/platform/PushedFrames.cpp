#include "platform/PushedFrames.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>

#include "haylen/core/ContractError.hpp"

namespace haylen::platform {

void PushedFrames::checkPixels(std::span<const std::byte> pixels, std::uint32_t width, std::uint32_t height, std::uint32_t stride) {
    const std::size_t row = std::size_t{width} * 4;
    if (width == 0 || height == 0 || stride < row) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A video frame needs a size of at least one pixel and a stride of at least four bytes for each pixel of a row.");
    }

    const std::size_t needed = std::size_t{stride} * (height - 1) + row;
    if (pixels.size() < needed) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The pixels of a video frame end before its last row.");
    }
}

gpu::Device::ExternalFrame PushedFrames::make(const VideoStreamClient::GpuFrame& frame, core::InplaceFunction<void()> release) {
    const auto kind = static_cast<std::size_t>(frame.kind);
    if (kind >= kBufferKinds.size()) {
        release();
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A video frame in a buffer of the platform names a kind of buffer that this version of Haylen does not know.");
    }

    // The formats, matrices and ranges of the contract follow the order of those of the graphics device.
    const bool known = frame.format <= VideoStreamClient::BufferFormat::P010 && frame.matrix <= VideoStreamClient::ColorMatrix::Bt2020 && frame.range <= VideoStreamClient::ColorRange::Full;
    if (!known) {
        release();
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A video frame in a buffer of the platform names a pixel format, a color matrix or a color range that this version of Haylen does not know.");
    }

    if (frame.width == 0 || frame.height == 0) {
        release();
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A video frame in a buffer of the platform needs a size of at least one pixel.");
    }

    // clang-format off
    return {
        .kind = kBufferKinds[kind],
        .handle = frame.handle,
        .width = static_cast<int>(std::min<std::uint32_t>(frame.width, std::numeric_limits<int>::max())),
        .height = static_cast<int>(std::min<std::uint32_t>(frame.height, std::numeric_limits<int>::max())),
        .format = static_cast<gpu::Device::ExternalFrame::Format>(frame.format),
        .matrix = static_cast<gpu::Device::ExternalFrame::Matrix>(frame.matrix),
        .range = static_cast<gpu::Device::ExternalFrame::Range>(frame.range),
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

bool PushedFrames::imports(const graphics::ExternalTexture& texture, VideoStreamClient::BufferKind kind, VideoStreamClient::BufferFormat format) noexcept {
    const auto index = static_cast<std::size_t>(kind);
    const bool known = index < kBufferKinds.size() && format <= VideoStreamClient::BufferFormat::P010;
    return known && texture.importsFrames(kBufferKinds[index], static_cast<gpu::Device::ExternalFrame::Format>(format));
}

} // namespace haylen::platform
