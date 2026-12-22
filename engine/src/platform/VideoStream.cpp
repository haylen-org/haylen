#include "haylen/platform/VideoStream.hpp"

#include <cstring>
#include <stdexcept>
#include <utility>

namespace haylen::platform {

VideoStream::VideoStream(Format value, int width, int height) : format(value), picture(std::make_shared<graphics::ExternalTexture>(width, height)) {}

// The copy runs on the thread of the producer and outside the lock, so the frame thread only ever waits for the swap of two frames.
void VideoStream::push(const std::byte* pixels, int width, int height, std::size_t stride, double timestamp) {
    if (width <= 0 || height <= 0) {
        throw std::invalid_argument("A video frame needs a positive width and height.");
    }

    const std::size_t row = static_cast<std::size_t>(width) * 4;
    if (stride < row) {
        throw std::invalid_argument("The rows of a video frame are shorter than its width.");
    }

    graphics::ExternalTexture::Frame frame;
    {
        const std::scoped_lock lock(mutex);
        frame = std::move(spare);
    }

    frame.pixels.resize(row * static_cast<std::size_t>(height));

    for (std::size_t line = 0; line < static_cast<std::size_t>(height); ++line) {
        const std::byte* source = pixels + line * stride;
        std::uint8_t* target = frame.pixels.data() + line * row;
        if (format == Format::Rgba8) {
            std::memcpy(target, source, row);
            continue;
        }

        for (std::size_t offset = 0; offset < row; offset += 4) {
            target[offset] = std::to_integer<std::uint8_t>(source[offset + 2]);
            target[offset + 1] = std::to_integer<std::uint8_t>(source[offset + 1]);
            target[offset + 2] = std::to_integer<std::uint8_t>(source[offset]);
            target[offset + 3] = std::to_integer<std::uint8_t>(source[offset + 3]);
        }
    }

    frame.width = width;
    frame.height = height;
    frame.timestamp = timestamp;
    picture->push(frame);

    const std::scoped_lock lock(mutex);
    spare = std::move(frame);
}

void VideoStream::push(gpu::Device::ExternalFrame&& frame, double timestamp) {
    picture->push(graphics::ExternalTexture::BufferFrame{.frame = std::move(frame), .timestamp = timestamp});
}

} // namespace haylen::platform
