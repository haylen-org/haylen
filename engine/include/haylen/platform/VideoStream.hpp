#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/ExternalTexture.hpp"

namespace haylen::platform {

// Video frames that native code, such as a camera or a video decoder, pushes from any thread, which reach the app through an external texture of the graphics. A frame comes as pixels, which the stream turns into RGBA8 rows without padding on the thread of its producer, or as a buffer of the platform on the GPU with its fence, which the graphics device samples without a copy. The external texture keeps only the newest frame and uploads or shows it at the start of a frame. Everything but `push` runs on the frame thread.
class VideoStream final {
  public:
    enum class Format : std::uint8_t {
        Rgba8,
        Bgra8,
    };

    // A stream opened with a size of 0 by 0 takes the size of its first frame. Throws `std::invalid_argument` for a negative size.
    VideoStream(Format format, int width, int height);

    [[nodiscard]] Format getFormat() const noexcept {
        return format;
    }

    // Copies a frame of `width` by `height` pixels in the format of the stream, whose rows start `stride` bytes apart, as RGBA8 into the external texture, from any thread. A newer frame replaces one that the app has not received yet. Throws `std::invalid_argument` for a size that is not positive or a stride shorter than a row.
    void push(const std::byte* pixels, int width, int height, std::size_t stride, double timestamp);

    // Hands the stream a frame of a buffer of the platform with its fence and its release, from any thread, which the graphics device samples without a copy. A newer frame replaces one that the app has not received yet, whose release runs at once. Throws `std::invalid_argument` as `graphics::ExternalTexture::push` does, such as for a kind of buffer that the graphics API of the app does not import.
    void push(gpu::Device::ExternalFrame&& frame, double timestamp);

    // The texture that shows the frames of the stream, which outlives every engine that draws it.
    [[nodiscard]] const std::shared_ptr<graphics::ExternalTexture>& getExternalTexture() const noexcept {
        return picture;
    }

  private:
    const Format format;
    const std::shared_ptr<graphics::ExternalTexture> picture;

    // The frame that the producer fills outside the lock, which comes back from the external texture with the storage of an older frame, so no frame allocates once the sizes settle.
    std::mutex mutex;
    graphics::ExternalTexture::Frame spare;
};

} // namespace haylen::platform
