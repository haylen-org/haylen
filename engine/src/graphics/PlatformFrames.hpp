#pragma once

#include "haylen/core/InplaceFunction.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/FrameFormat.hpp"
#include "haylen/gpu/FrameKind.hpp"
#include "haylen/gpu/PlatformFrame.hpp"
#include "haylen/graphics/ExternalTexture.hpp"

namespace haylen::graphics {

// The frames in buffers of the platform that plugins hand the engine through the plugin contract, such as the frames of a video stream, the images of the camera of an XR session and the frames that a texture of a plugin shows.
class PlatformFrames final {
  public:
    // Makes the frame of the GPU device that runs `release` once the device lets go of its buffer. Runs `release` and throws `core::ContractError` with `invalid` for a kind, a format, a matrix or a range that this version of Haylen does not know, or for a size that is not positive.
    [[nodiscard]] static gpu::Device::ExternalFrame make(const gpu::PlatformFrame& frame, core::InplaceFunction<void()> release);

    // Whether the graphics API of the engine that drew the texture last imports buffers of the kind and the format, `false` for a kind or a format that this version of Haylen does not know.
    [[nodiscard]] static bool imports(const ExternalTexture& texture, gpu::FrameKind kind, gpu::FrameFormat format) noexcept;
};

} // namespace haylen::graphics
