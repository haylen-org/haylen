#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Mat3.hpp"

namespace haylen::graphics {

// An image prepared off the frame thread for a texture with the options of the texture, which `Device::createTexture` takes as it is: the RGBA8 pixels of the image with the mipmaps that the options keep, for an image of the color space `DisplayP3` its colors brought to the primaries of sRGB as RGBA half floats whose curve of sRGB continues past 0 and 1, with their mipmaps, so the colors that sRGB cannot show keep their values, or for a Radiance `.hdr` file its linear light as RGBA half floats, with mipmaps that average the light.
class TextureImage final {
  public:
    TextureImage() = default;

    // Decodes an image as `Image::decode` does, bleeds its colors into its transparent pixels for a linear filter, and prepares it, or decodes the linear light of a Radiance `.hdr` file. Throws as `Image::decode` does, and `std::invalid_argument` for a Radiance file whose options name another color space than `Linear`.
    [[nodiscard]] static TextureImage decode(std::span<const std::uint8_t> encoded, Texture::Options options, std::string_view file = {});

    // Prepares a decoded image for the options, making its mipmaps when the options keep them and it lacks them.
    [[nodiscard]] static TextureImage prepare(Image image, Texture::Options options);

    [[nodiscard]] int getWidth() const noexcept {
        return width;
    }
    [[nodiscard]] int getHeight() const noexcept {
        return height;
    }

    // The format the pixels reach the GPU in: `Rgba8` for the pixels of the image, and `Rgba16Float` for the half floats of an image of Display P3 or of high dynamic range.
    [[nodiscard]] gpu::Device::PixelFormat getFormat() const noexcept {
        return halves.empty() ? gpu::Device::PixelFormat::Rgba8 : gpu::Device::PixelFormat::Rgba16Float;
    }

    // The image with its mipmaps, which is empty when the image holds half floats.
    [[nodiscard]] const Image& getImage() const noexcept {
        return image;
    }

    // The half floats of each mip level from the largest, four for each pixel, which are empty when the image holds bytes.
    [[nodiscard]] std::span<const std::vector<std::uint16_t>> getHalfLevels() const noexcept {
        return halves;
    }

    // The color space of the half floats: `Srgb` for the colors of an image of Display P3, and `Linear` for the light of an image of high dynamic range.
    [[nodiscard]] Texture::ColorSpace getHalfColorSpace() const noexcept {
        return halfColorSpace;
    }

  private:
    [[nodiscard]] static TextureImage prepareHdr(std::span<const std::uint8_t> encoded, Texture::Options options, std::string_view file);
    [[nodiscard]] static std::vector<std::uint16_t> toExtendedSrgb(const Image& level);
    [[nodiscard]] static const std::array<float, 256>& getDecodedBytes();
    [[nodiscard]] static std::array<float, 256> decodeBytes();
    [[nodiscard]] static math::Mat3 getDisplayP3ToSrgb() noexcept;

    Image image;
    std::vector<std::vector<std::uint16_t>> halves;
    Texture::ColorSpace halfColorSpace = Texture::ColorSpace::Srgb;
    int width = 0;
    int height = 0;
};

} // namespace haylen::graphics
