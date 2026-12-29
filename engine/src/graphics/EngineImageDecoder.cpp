#include "graphics/EngineImageDecoder.hpp"

#include <algorithm>
#include <utility>

#include "haylen/graphics/Image.hpp"

namespace haylen::graphics {

bool EngineImageDecoder::recognizes(std::span<const std::uint8_t> encoded) const {
    return Image::recognizes(encoded);
}

ImageDecoder::Size EngineImageDecoder::measure(std::span<const std::uint8_t> encoded, std::string_view file) const {
    const Image::Area area = Image::measure(encoded, file);
    return {.width = area.width, .height = area.height, .layout = gpu::PixelLayout::Rgba8};
}

// The decode reads the header again and caps the buffers of the decoder at what the measured size needs.
ImageDecoder::Decoded EngineImageDecoder::decode(std::span<const std::uint8_t> encoded, const Size& size, std::string_view file) const {
    Image image = Image::decode(encoded, std::max(size.width, size.height), file);
    const int width = image.getWidth();
    const int height = image.getHeight();
    return {.image = std::move(image), .width = width, .height = height};
}

} // namespace haylen::graphics
