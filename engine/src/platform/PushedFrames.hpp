#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/core/InplaceFunction.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/ExternalTexture.hpp"
#include "haylen/platform/VideoStreamClient.hpp"

namespace haylen::platform {

// The frames that plugins hand the engine through the plugin contract, in pixels or in buffers of the platform, such as the frames of a video stream or the images of the camera of an XR session.
class PushedFrames final {
  public:
    // The kinds of the buffers of the graphics device, in the order of `VideoStreamClient::BufferKind`.
    static constexpr std::array<gpu::Device::ExternalFrame::Kind, 5> kBufferKinds{gpu::Device::ExternalFrame::Kind::PixelBuffer, gpu::Device::ExternalFrame::Kind::HardwareBuffer, gpu::Device::ExternalFrame::Kind::VideoFrame, gpu::Device::ExternalFrame::Kind::SharedHandle, gpu::Device::ExternalFrame::Kind::DmaBuf};

    // Throws `core::ContractError` with `invalid` for frames of RGBA pixels whose size is not positive, whose stride is shorter than a row or whose pixels end before the last row.
    static void checkPixels(std::span<const std::byte> pixels, std::uint32_t width, std::uint32_t height, std::uint32_t stride);

    // Makes the frame of the graphics device that runs `release` once the device lets go of its buffer. Runs `release` and throws `core::ContractError` with `invalid` for a kind, a format, a matrix or a range that this version of Haylen does not know, or for a size that is not positive.
    [[nodiscard]] static gpu::Device::ExternalFrame make(const VideoStreamClient::GpuFrame& frame, core::InplaceFunction<void()> release);

    // Whether the graphics API of the engine that drew the texture last imports buffers of the kind and the format, `false` for a kind or a format that this version of Haylen does not know.
    [[nodiscard]] static bool imports(const graphics::ExternalTexture& texture, VideoStreamClient::BufferKind kind, VideoStreamClient::BufferFormat format) noexcept;
};

} // namespace haylen::platform
