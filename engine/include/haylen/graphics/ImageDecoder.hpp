#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/gpu/PixelLayout.hpp"
#include "haylen/graphics/Image.hpp"

namespace haylen::graphics {

// Decodes the files of one image format, such as PNG or a format that a plugin adds, which `ImageDecoders` holds. Any thread may call a decoder, so it keeps no state of a file.
class ImageDecoder {
  public:
    // The size that the header of a file declares, with the layout of its pixels: `Rgba8` for colors of sRGB with straight alpha, or `RgbaFloat` for the linear light of an image of high dynamic range, which only a texture keeps.
    struct Size {
        int width = 0;
        int height = 0;
        gpu::PixelLayout layout = gpu::PixelLayout::Rgba8;
    };

    // The pixels of a decoded image: the image of an image of `Rgba8`, or for an image of `RgbaFloat` its light, four floats for each pixel from the top row, with the size of either.
    struct Decoded {
        Image image{};
        std::vector<float> light{};
        int width = 0;
        int height = 0;
    };

    ImageDecoder() = default;
    virtual ~ImageDecoder() = default;

    ImageDecoder(const ImageDecoder&) = delete;
    ImageDecoder& operator=(const ImageDecoder&) = delete;

    // The extensions of the files of the format in lowercase with their dot, such as `.png`.
    [[nodiscard]] virtual std::span<const std::string_view> getExtensions() const noexcept = 0;

    // Tells from the first bytes of a file whether it belongs to the format.
    [[nodiscard]] virtual bool recognizes(std::span<const std::uint8_t> encoded) const = 0;

    // Reads the size that the header of a file that the decoder recognized declares, without decoding a pixel. Throws `std::runtime_error` for a header that does not read, naming the file.
    [[nodiscard]] virtual Size measure(std::span<const std::uint8_t> encoded, std::string_view file) const = 0;

    // Decodes a file of the size that `measure` read, which `ImageDecoders` checked against the largest side of the caller first. Throws `std::runtime_error` for data that does not decode, naming the file.
    [[nodiscard]] virtual Decoded decode(std::span<const std::uint8_t> encoded, const Size& size, std::string_view file) const = 0;
};

} // namespace haylen::graphics
