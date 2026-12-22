#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace haylen::platform {

// The frames of pixels that plugins hand the engine through the plugin contract, such as the frames of a video stream or the images of the camera of an XR session.
class PushedFrames final {
  public:
    // Throws `core::ContractError` with `invalid` for frames of RGBA pixels whose size is not positive, whose stride is shorter than a row or whose pixels end before the last row.
    static void checkPixels(std::span<const std::byte> pixels, std::uint32_t width, std::uint32_t height, std::uint32_t stride);
};

} // namespace haylen::platform
