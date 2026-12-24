#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Mat3.hpp"

namespace haylen::io {
class PackageReader;
}

namespace haylen::graphics {

class TextureStream;

// An image prepared off the frame thread for a texture with the options of the texture, which `Device::createTexture` takes as it is: the RGBA8 pixels of the image with the mipmaps that the options keep, for an image of the color space `DisplayP3` its colors brought to the primaries of sRGB as RGBA half floats whose curve of sRGB continues past 0 and 1, with their mipmaps, so the colors that sRGB cannot show keep their values, for an image of high dynamic range, such as a Radiance `.hdr` file, its linear light as RGBA half floats, with mipmaps that average the light, or for a KTX2 file the data of its levels in its own format and kind of texture, which the GPU takes as it is.
class TextureImage final {
  public:
    // How the colors of a KTX2 file in a format of sRGB reach the shaders: `Encoded` with the curve of sRGB, as the pixels of every other image do and as 2D draws them, or `Decoded` into linear light by the sampler of the GPU, for a renderer of 3D that filters light.
    enum class Sampling : std::uint8_t {
        Encoded,
        Decoded,
    };

    TextureImage() = default;

    // Reads the levels of a KTX2 file, transcoding a file of Basis Universal to the best format that the device samples, or decodes any other image through the decoders, bleeding the colors of an image of RGBA8 into its transparent pixels for a linear filter and keeping the linear light of an image of high dynamic range, such as a Radiance `.hdr` file, and prepares it. Throws as `ImageDecoders::decodePixels` does, `std::runtime_error` for a KTX2 file that is damaged or holds what Haylen does not read, and `std::invalid_argument` for an image of high dynamic range whose options name another color space than `Linear`.
    [[nodiscard]] static TextureImage decode(std::span<const std::uint8_t> encoded, Texture::Options options, const gpu::Device::Capabilities& device, const ImageDecoders& decoders, std::string_view file = {}, Sampling sampling = Sampling::Encoded);

    // Prepares the small levels of a KTX2 file that lies in a range of a reader, whose larger levels a texture made of the image reads from it as draws ask for them, so the load reads no byte of them. Returns nothing for a file of another format, for a KTX2 file without levels larger than the small ones and for options without mipmaps, which `decode` reads whole. Throws `std::runtime_error` as `decode` does, and `std::invalid_argument` for options that keep the lookups within levels of their own, since the levels that the texture holds change.
    [[nodiscard]] static std::optional<TextureImage> stream(std::shared_ptr<io::PackageReader> source, std::uint64_t offset, std::uint64_t length, Texture::Options options, const gpu::Device::Capabilities& device, std::string_view file = {}, Sampling sampling = Sampling::Encoded);

    // Prepares a decoded image for the options, making its mipmaps when the options keep them and it lacks them.
    [[nodiscard]] static TextureImage prepare(Image image, Texture::Options options);

    // Prepares linear light of high dynamic range, four floats for each pixel from the top row, as RGBA half floats with mipmaps that average the light when the options keep them, such as the light that a tool or a file format decoded itself. Throws `std::invalid_argument` for a side that is not positive or past `Image::kMaxSide`, light of another count than four floats for each pixel, and options that name another color space than `Linear`.
    [[nodiscard]] static TextureImage fromLight(int width, int height, std::vector<float> light, Texture::Options options);

    [[nodiscard]] int getWidth() const noexcept {
        return width;
    }
    [[nodiscard]] int getHeight() const noexcept {
        return height;
    }

    // The format the pixels reach the GPU in: `Rgba8` for the pixels of the image, `Rgba16Float` for the half floats of an image of Display P3 or of high dynamic range, and the format of a KTX2 file for its levels, which for colors of sRGB is the one that the sampling asks for, such as `Bc7` or `Bc7Srgb`.
    [[nodiscard]] gpu::Device::PixelFormat getFormat() const noexcept {
        return format;
    }

    // The kind of texture, the layers, which are the faces of a cube, and the slices of a volume that the levels of a KTX2 file hold, which are flat and 1 for an image.
    [[nodiscard]] gpu::Device::TextureType getType() const noexcept {
        return type;
    }
    [[nodiscard]] int getLayers() const noexcept {
        return layers;
    }
    [[nodiscard]] int getDepth() const noexcept {
        return depth;
    }

    // The image with its mipmaps, which is empty when the image holds half floats.
    [[nodiscard]] const Image& getImage() const noexcept {
        return image;
    }

    // The half floats of each mip level from the largest, four for each pixel, which are empty when the image holds bytes.
    [[nodiscard]] std::span<const std::vector<std::uint16_t>> getHalfLevels() const noexcept {
        return halves;
    }

    // The levels of a KTX2 file from the largest, each with every layer, face and slice of it, which are empty for an image.
    [[nodiscard]] std::span<const std::vector<std::byte>> getFileLevels() const noexcept {
        return fileLevels;
    }

    // The color space of the half floats or of the levels of a file: `Srgb` for the colors of an image of Display P3 and of a KTX2 file in a format of sRGB, and `Linear` for the light of an image of high dynamic range and every other KTX2 file.
    [[nodiscard]] Texture::ColorSpace getColorSpace() const noexcept {
        return colorSpace;
    }

    // Whether every pixel is opaque, as the format of a KTX2 file or the pixels of any other image tell, which the work off the frame thread finds out. A file in a format with alpha counts as one that may be transparent.
    [[nodiscard]] bool isOpaque() const noexcept {
        return opaque;
    }

    // Where a streamed texture takes its larger levels from, or null for an image that holds every level of its texture.
    [[nodiscard]] const std::shared_ptr<const TextureStream>& getStream() const noexcept {
        return levelStream;
    }

  private:
    friend class TextureStream;

    [[nodiscard]] static TextureImage prepareLight(int width, int height, std::vector<float> light, Texture::Options options, std::string_view subject);
    [[nodiscard]] static TextureImage prepareKtx(std::span<const std::uint8_t> encoded, const gpu::Device::Capabilities& device, std::string_view file, Sampling sampling);
    [[nodiscard]] static bool isOpaque(std::span<const float> light) noexcept;
    [[nodiscard]] static std::vector<std::uint16_t> toExtendedSrgb(const Image& level);
    [[nodiscard]] static const std::array<float, 256>& getDecodedBytes();
    [[nodiscard]] static std::array<float, 256> decodeBytes();
    [[nodiscard]] static math::Mat3 getDisplayP3ToSrgb() noexcept;

    Image image;
    std::vector<std::vector<std::uint16_t>> halves;
    std::vector<std::vector<std::byte>> fileLevels;
    std::shared_ptr<const TextureStream> levelStream;
    gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba8;
    gpu::Device::TextureType type = gpu::Device::TextureType::Flat;
    Texture::ColorSpace colorSpace = Texture::ColorSpace::Srgb;
    bool opaque = false;
    int layers = 1;
    int depth = 1;
    int width = 0;
    int height = 0;
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::TextureImage::Sampling> : EnumTable<haylen::graphics::TextureImage::Sampling> {
    static constexpr std::array<Entry, 2> kNames{{{"encoded", Value::Encoded}, {"decoded", Value::Decoded}}};
};

} // namespace haylen::core
