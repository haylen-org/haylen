#include "graphics/RadianceImageDecoder.hpp"

#include <algorithm>
#include <utility>

#include "graphics/HdrImage.hpp"

namespace haylen::graphics {

bool RadianceImageDecoder::recognizes(std::span<const std::uint8_t> encoded) const {
    return HdrImage::isHdr(encoded);
}

ImageDecoder::Size RadianceImageDecoder::measure(std::span<const std::uint8_t> encoded, std::string_view file) const {
    const HdrImage::Size size = HdrImage::measure(encoded, file);
    return {.width = size.width, .height = size.height, .layout = gpu::PixelLayout::RgbaFloat};
}

ImageDecoder::Decoded RadianceImageDecoder::decode(std::span<const std::uint8_t> encoded, const Size& size, std::string_view file) const {
    HdrImage image = HdrImage::decode(encoded, std::max(size.width, size.height), file);
    const int width = image.getWidth();
    const int height = image.getHeight();
    return {.light = std::move(image).takeLight(), .width = width, .height = height};
}

} // namespace haylen::graphics
