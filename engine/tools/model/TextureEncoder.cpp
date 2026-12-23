#include "model/TextureEncoder.hpp"

#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <utility>

#include "graphics/HdrImage.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "math/HalfFloat.hpp"
#include "model/AstcEncoder.hpp"
#include "model/BasisEncoder.hpp"
#include "model/BcEncoder.hpp"
#include "model/ExrConverter.hpp"

namespace haylen::tools::model {

void TextureEncoder::Options::describe(core::TypeBuilder<Options>& type) {
    type.name("TextureEncoding");
    type.field<&Options::format>("format", {.flags = {.serialize = true, .inspect = true}, .hint = "The format of the texture on the GPU, where \"none\" keeps the plain values of the image."});
    type.field<&Options::quality>("quality", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 0.0, .max = 1.0}, .hint = "The quality of the encoding, from 0 for the smallest file or the fastest search to 1 for the closest image."});
    type.field<&Options::mipmaps>("mipmaps", {.flags = {.serialize = true, .inspect = true}, .hint = "Gives the texture its mip levels down to one pixel."});
    type.field<&Options::maxSize>("maxSize", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 1.0, .max = graphics::Image::kMaxSide, .step = 1.0}, .unit = "pixels", .hint = "The longest side of the texture, which a larger image halves to fit."});
    type.field<&Options::normalMap>("normalMap", {.flags = {.serialize = true, .inspect = true}, .hint = "Keeps the directions of a normal map, whose values are linear, through the levels and the encoding."});
    type.field<&Options::colorSpace>("colorSpace", {.flags = {.serialize = true, .inspect = true}, .hint = "The color space of the pixels of an image of 8 bits for each channel."});
    type.defaults();
}

TextureEncoder::Result TextureEncoder::encode(std::span<const std::uint8_t> image, const Options& options, int maxSide, std::string_view file) {
    const TextureLevels levels = read(image, options, maxSide, file);
    const TextureLevels::Level& largest = levels.getLevels().front();
    Result result{.width = largest.width, .height = largest.height, .levels = levels.getLevels().size()};

    std::vector<std::vector<std::uint8_t>> blocks;
    KtxFileWriter::Format format;
    switch (options.format) {
    case Format::Uastc:
        result.encoding = levels.isHdr() ? "UASTC HDR 4x4" : "UASTC";
        result.file = BasisEncoder::encode(levels, BasisEncoder::Mode::Uastc, options.quality);
        return result;
    case Format::Etc1s:
        result.encoding = "ETC1S";
        result.file = BasisEncoder::encode(levels, BasisEncoder::Mode::Etc1s, options.quality);
        return result;
    case Format::Astc:
        format = chooseAstc(levels, options);
        result.encoding = std::format("ASTC {}{}x{}", levels.isHdr() ? "HDR " : "", format.blockWidth, format.blockHeight);
        blocks = AstcEncoder::encode(levels, format, options.quality);
        break;
    case Format::Bc:
        format = levels.isHdr() ? KtxFileWriter::Format::bc6h() : KtxFileWriter::Format::bc7(levels.isSrgb());
        result.encoding = levels.isHdr() ? "BC6H" : "BC7";
        blocks = BcEncoder::encode(levels, options.quality);
        break;
    case Format::None:
        format = levels.isHdr() ? KtxFileWriter::Format::rgba16Float() : KtxFileWriter::Format::rgba8(levels.isSrgb());
        result.encoding = levels.isHdr() ? "half floats" : "8 bits for each channel";
        for (std::size_t level = 0; level < levels.getLevels().size(); ++level) {
            blocks.push_back(levels.isHdr() ? toBytes(levels.toHalves(level, -math::HalfFloat::kLargest)) : levels.toBytes(level));
        }
        break;
    }

    result.file = KtxFileWriter::write(format, result.width, result.height, blocks);
    return result;
}

TextureEncoder::Result TextureEncoder::write(const std::filesystem::path& input, const std::filesystem::path& output, const Options& options) {
    const std::string name = input.generic_string();
    std::ifstream stream(input, std::ios::binary);
    if (!stream) {
        throw std::runtime_error(std::format("The image \"{}\" could not be read.", name));
    }

    const std::vector<std::uint8_t> image{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    Result result = encode(image, options, graphics::Image::kMaxSide, name);

    const std::filesystem::path temporary = output.parent_path() / (output.filename().string() + ".encoding");
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        file.write(reinterpret_cast<const char*>(result.file.data()), static_cast<std::streamsize>(result.file.size()));
        if (!file) {
            throw std::runtime_error(std::format("The texture \"{}\" could not be written.", output.generic_string()));
        }
    }

    std::filesystem::rename(temporary, output);
    return result;
}

// An OpenEXR image reads through the reader of the tool, and every other image through the decoders of the engine. An image of high dynamic range keeps its light whatever its color space says, and a normal map keeps linear values.
TextureLevels TextureEncoder::read(std::span<const std::uint8_t> image, const Options& options, int maxSide, std::string_view file) {
    std::optional<TextureLevels> levels;
    if (ExrConverter::isExr(image)) {
        levels = TextureLevels::fromLight(ExrConverter::decode(image, maxSide, file));
    } else {
        const graphics::ImageDecoders decoders;
        graphics::ImageDecoder::Decoded decoded = decoders.decodePixels(image, maxSide, file);
        if (decoded.light.empty()) {
            levels = TextureLevels::fromImage(decoded.image, options.colorSpace == ColorSpace::Srgb && !options.normalMap);
        } else {
            levels = TextureLevels::fromLight(graphics::HdrImage(decoded.width, decoded.height, std::move(decoded.light)));
        }
    }

    levels->shrink(static_cast<int>(options.maxSize), options.mipmaps, options.normalMap);
    return std::move(*levels);
}

// The blocks grow as the quality falls, while a normal map keeps the blocks of 4 by 4 pixels, whose directions larger blocks bend.
KtxFileWriter::Format TextureEncoder::chooseAstc(const TextureLevels& levels, const Options& options) {
    int side = 8;
    if (options.quality >= 0.5 || options.normalMap) {
        side = 4;
    } else if (options.quality >= 0.25) {
        side = 6;
    }

    return KtxFileWriter::Format::astc(side, side, levels.isSrgb(), levels.isHdr());
}

// The half floats go into the file in little-endian order on every machine.
std::vector<std::uint8_t> TextureEncoder::toBytes(std::span<const std::uint16_t> halves) {
    std::vector<std::uint8_t> bytes;
    bytes.reserve(halves.size() * 2U);
    for (const std::uint16_t half : halves) {
        bytes.push_back(static_cast<std::uint8_t>(half & 0xFFU));
        bytes.push_back(static_cast<std::uint8_t>(half >> 8U));
    }

    return bytes;
}

} // namespace haylen::tools::model
