#include "haylen/graphics/TextureImage.hpp"

#include <array>
#include <cstddef>
#include <format>
#include <utility>

#include <stdexcept>

#include "gpu/ImageInfo.hpp"
#include "graphics/HdrImage.hpp"
#include "graphics/KtxTexture.hpp"
#include "graphics/TextureStream.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/ColorSpace.hpp"
#include "math/HalfFloat.hpp"

namespace haylen::graphics {

TextureImage TextureImage::decode(std::span<const std::uint8_t> encoded, Texture::Options options, const gpu::Device::Capabilities& device, const ImageDecoders& decoders, std::string_view file, Sampling sampling) {
    if (KtxTexture::isKtx(encoded)) {
        return prepareKtx(encoded, device, file, sampling);
    }

    ImageDecoder::Decoded decoded = decoders.decodePixels(encoded, Image::kMaxSide, file);
    if (!decoded.light.empty()) {
        return prepareLight(decoded.width, decoded.height, std::move(decoded.light), options, "A texture of an image of high dynamic range");
    }

    if (options.blendsPixels()) {
        decoded.image.bleed();
    }

    return prepare(std::move(decoded.image), options);
}

std::optional<TextureImage> TextureImage::stream(std::shared_ptr<io::PackageReader> source, std::uint64_t offset, std::uint64_t length, Texture::Options options, const gpu::Device::Capabilities& device, std::string_view file, Sampling sampling) {
    if (!options.mipmaps.value_or(true)) {
        return std::nullopt;
    }

    const Texture::Options whole;
    if (options.minLod != whole.minLod || options.maxLod != whole.maxLod) {
        throw std::invalid_argument("A texture that streams its levels takes neither \"minLod\" nor \"maxLod\", since the levels that it holds change as it draws. Load it without \"stream\", or leave the two options out.");
    }

    const std::shared_ptr<const TextureStream> opened = TextureStream::open(std::move(source), offset, length, device, file, sampling);
    if (opened == nullptr) {
        return std::nullopt;
    }

    TextureImage small = opened->getSmallLevels();
    small.levelStream = opened;
    return small;
}

TextureImage TextureImage::fromLight(int width, int height, std::vector<float> light, Texture::Options options) {
    if (width <= 0 || height <= 0 || width > Image::kMaxSide || height > Image::kMaxSide) {
        throw std::invalid_argument(std::format("A texture of light needs a width and a height from 1 to {} pixels.", Image::kMaxSide));
    }

    if (light.size() != static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4) {
        throw std::invalid_argument("A texture of light needs four numbers for each of its pixels, red, green, blue and alpha.");
    }

    return prepareLight(width, height, std::move(light), options, "A texture of light");
}

// Linear light, which no curve of sRGB encodes, makes a texture of `Linear` values.
TextureImage TextureImage::prepareLight(int width, int height, std::vector<float> light, Texture::Options options, std::string_view subject) {
    if (options.colorSpace.value_or(Texture::ColorSpace::Linear) != Texture::ColorSpace::Linear) {
        throw std::invalid_argument(std::format("{} holds linear light, so its color space is \"linear\".", subject));
    }

    TextureImage prepared;
    prepared.opaque = isOpaque(light);
    const HdrImage image(width, height, std::move(light));
    prepared.width = width;
    prepared.height = height;
    prepared.halves = image.toHalfLevels(options.hasMipmaps());
    prepared.format = gpu::Device::PixelFormat::Rgba16Float;
    prepared.colorSpace = Texture::ColorSpace::Linear;
    return prepared;
}

bool TextureImage::isOpaque(std::span<const float> light) noexcept {
    for (std::size_t index = 3; index < light.size(); index += 4) {
        if (!(light[index] >= 1.0F)) {
            return false;
        }
    }

    return true;
}

// A KTX2 file holds what the GPU takes, so its levels reach the texture as they are, and a texture whose options keep mipmaps and whose file holds one level takes the others from the GPU.
TextureImage TextureImage::prepareKtx(std::span<const std::uint8_t> encoded, const gpu::Device::Capabilities& device, std::string_view file, Sampling sampling) {
    KtxTexture texture = KtxTexture::read(encoded, Image::kMaxSide, device, file);
    TextureImage prepared;
    prepared.width = texture.width;
    prepared.height = texture.height;
    prepared.type = texture.type;
    prepared.layers = texture.layers;
    prepared.depth = texture.depth;
    prepared.format = sampling == Sampling::Decoded ? texture.format : gpu::ImageInfo::getEncoded(texture.format);
    prepared.colorSpace = texture.colorSpace;
    prepared.opaque = texture.opaque || !gpu::ImageInfo::hasAlpha(texture.format);
    prepared.fileLevels = std::move(texture.levels);
    return prepared;
}

// The mipmaps of an image of Display P3 average its encoded bytes, as those of an image of sRGB do, before each level moves to the primaries of sRGB.
TextureImage TextureImage::prepare(Image image, Texture::Options options) {
    if (options.hasMipmaps() && image.getMipmaps().empty()) {
        image.buildMipmaps();
    }

    TextureImage prepared;
    prepared.opaque = image.isOpaque();
    prepared.width = image.getWidth();
    prepared.height = image.getHeight();
    if (options.colorSpace != Texture::ColorSpace::DisplayP3) {
        prepared.image = std::move(image);
        return prepared;
    }

    prepared.format = gpu::Device::PixelFormat::Rgba16Float;
    prepared.halves.reserve(image.getMipmaps().size() + 1);
    prepared.halves.push_back(toExtendedSrgb(image));
    for (const Image& level : image.getMipmaps()) {
        prepared.halves.push_back(toExtendedSrgb(level));
    }

    return prepared;
}

// Each channel decodes from the curve of sRGB, which Display P3 shares, the color moves to the primaries of sRGB, where a color that sRGB cannot show takes a channel below 0 or above 1, and the curve encodes it again, mirrored below 0. Alpha stays straight.
std::vector<std::uint16_t> TextureImage::toExtendedSrgb(const Image& level) {
    const std::array<float, 256>& decoded = getDecodedBytes();
    const math::Mat3 toSrgb = getDisplayP3ToSrgb();
    const std::span<const std::uint8_t> pixels = level.getPixels();
    std::vector<std::uint16_t> halves(pixels.size());
    for (std::size_t index = 0; index < pixels.size(); index += 4) {
        const math::Vec3 light = toSrgb * math::Vec3{decoded[pixels[index]], decoded[pixels[index + 1]], decoded[pixels[index + 2]]};
        halves[index] = math::HalfFloat::fromFloat(math::ColorSpace::encodeSrgb(light.x));
        halves[index + 1] = math::HalfFloat::fromFloat(math::ColorSpace::encodeSrgb(light.y));
        halves[index + 2] = math::HalfFloat::fromFloat(math::ColorSpace::encodeSrgb(light.z));
        halves[index + 3] = math::HalfFloat::fromFloat(static_cast<float>(pixels[index + 3]) / 255.0F);
    }

    return halves;
}

// The light of every byte of the curve of sRGB, which the table keeps once for every image.
const std::array<float, 256>& TextureImage::getDecodedBytes() {
    static const std::array<float, 256> table = decodeBytes();
    return table;
}

std::array<float, 256> TextureImage::decodeBytes() {
    std::array<float, 256> values{};
    for (std::size_t index = 0; index < values.size(); ++index) {
        values[index] = math::ColorSpace::decodeSrgb(static_cast<float>(index) / 255.0F);
    }

    return values;
}

// The columns are the primaries of Display P3 seen in the primaries of sRGB.
math::Mat3 TextureImage::getDisplayP3ToSrgb() noexcept {
    const math::Color red = math::ColorSpace::convert({1.0F, 0.0F, 0.0F, 1.0F}, math::ColorSpace::Kind::DisplayP3, math::ColorSpace::Kind::Srgb);
    const math::Color green = math::ColorSpace::convert({0.0F, 1.0F, 0.0F, 1.0F}, math::ColorSpace::Kind::DisplayP3, math::ColorSpace::Kind::Srgb);
    const math::Color blue = math::ColorSpace::convert({0.0F, 0.0F, 1.0F, 1.0F}, math::ColorSpace::Kind::DisplayP3, math::ColorSpace::Kind::Srgb);
    return math::Mat3::fromColumns({red.r, red.g, red.b}, {green.r, green.g, green.b}, {blue.r, blue.g, blue.b});
}

} // namespace haylen::graphics
