#pragma once

#include "haylen/core/InplaceFunction.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/PlatformFrame.hpp"

namespace haylen::gpu {

// The frames in buffers of the platform that plugins hand the engine through the plugin contract, such as the frames of a video stream, the images of the camera of an XR session and the frames that a texture of a plugin shows.
class PlatformFrames final {
  public:
    // Makes the frame of the GPU device that runs `release` once the device lets go of its buffer. Runs `release` and throws `core::ContractError` with `invalid` for a kind, a format, a matrix or a range that this version of Haylen does not know, or for a size that is not positive.
    [[nodiscard]] static Device::ExternalFrame make(const PlatformFrame& frame, core::InplaceFunction<void()> release);

    // Describes the frame of the GPU device in the words of the contract, for a device of a plugin that imports it.
    [[nodiscard]] static PlatformFrame describe(const Device::ExternalFrame& frame) noexcept;
};

} // namespace haylen::gpu
