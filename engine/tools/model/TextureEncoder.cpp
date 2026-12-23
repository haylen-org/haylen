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
    type.field<&Options::quality>("quality", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 0.0, .max = 1.0}, .hint = "The quality of the encoding, from 0 for the smallest file or the fastest search to 1 for the closest image."});
    type.field<&Options::mipmaps>("mipmaps", {.flags = {.serialize = true, .inspect = true}, .hint = "Gives the texture its mip levels down to one pixel."});
    type.field<&Options::maxSize>("maxSize", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 1.0, .max = graphics::Image::kMaxSide, .step = 1.0}, .unit = "pixels", .hint = "The longest side of the texture, which a larger image halves to fit."});
    type.field<&Options::normalMap>("normalMap", {.flags = {.serialize = true, .inspect = true}, .hint = "Keeps the directions of a normal map, whose values are linear, through the levels and the encoding."});
    type.field<&Options::colorSpace>("colorSpace", {.flags = {.serialize = true, .inspect = true}, .hint = "The color space of the pixels of an image of 8 bits for each channel."});
    type.defaults();
}

TextureEncoder::Result TextureEncoder::encode(std::span<const std::uint8_t> image, std::span<const Format> formats, const Options& options, int maxSide, std::string_view file) {
    const TextureLevels levels = read(image, options, maxSide, file);
    const TextureLevels::Level& largest = levels.getLevels().front();
    Result result{.width = largest.width, .height = largest.height, .levels = levels.getLevels().size()};

    std::vector<std::vector<std::uint8_t>> blocks;
    KtxFileWriter::Format format;
    switch (choose(levels, formats, options, file)) {
    case Format::Uastc:
        result.encoding = levels.isHdr() ? "UASTC HDR 4x4" : "UASTC";
        result.file = BasisEncoder::encode(levels, BasisEncoder::Mode::Uastc, options.quality);
        return result;
    case Format::Etc1s:
        result.encoding = "ETC1S";
        result.file = BasisEncoder::encode(levels, BasisEncoder::Mode::Etc1s, options.quality);
        return result;
    case Format::Astc: {
        const int side = findAstcBlock(levels, options);
        format = KtxFileWriter::Format::astc(side, side, levels.isSrgb(), levels.isHdr());
        result.encoding = std::format("ASTC {}{}x{}", levels.isHdr() ? "HDR " : "", format.blockWidth, format.blockHeight);
        blocks = AstcEncoder::encode(levels, format, options.quality);
        break;
    }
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

TextureEncoder::Result TextureEncoder::write(const std::filesystem::path& input, const std::filesystem::path& output, std::span<const Format> formats, const Options& options) {
    const std::string name = input.generic_string();
    std::ifstream stream(input, std::ios::binary);
    if (!stream) {
        throw std::runtime_error(std::format("The image \"{}\" could not be read.", name));
    }

    const std::vector<std::uint8_t> image{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    Result result = encode(image, formats, options, graphics::Image::kMaxSide, name);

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

// An OpenEXR image reads through the reader of the tool, and every other image through the decoders of the engine. The transparent pixels of an image of colors take the color of what they touch, as a texture that blends its pixels takes them when it loads. An image of high dynamic range keeps its light whatever its color space says, and a normal map keeps linear values.
TextureLevels TextureEncoder::read(std::span<const std::uint8_t> image, const Options& options, int maxSide, std::string_view file) {
    std::optional<TextureLevels> levels;
    if (ExrConverter::isExr(image)) {
        levels = TextureLevels::fromLight(ExrConverter::decode(image, maxSide, file));
    } else {
        const graphics::ImageDecoders decoders;
        graphics::ImageDecoder::Decoded decoded = decoders.decodePixels(image, maxSide, file);
        if (decoded.light.empty()) {
            const bool srgb = options.colorSpace == ColorSpace::Srgb && !options.normalMap;
            if (srgb) {
                decoded.image.bleed();
            }

            levels = TextureLevels::fromImage(decoded.image, srgb);
        } else {
            levels = TextureLevels::fromLight(graphics::HdrImage(decoded.width, decoded.height, std::move(decoded.light)));
        }
    }

    levels->shrink(static_cast<int>(options.maxSize), options.mipmaps, options.normalMap);
    return std::move(*levels);
}

TextureEncoder::Format TextureEncoder::choose(const TextureLevels& levels, std::span<const Format> formats, const Options& options, std::string_view file) {
    for (const Format format : formats) {
        const bool blocks = format == Format::Astc ? findAstcBlock(levels, options) > 0 : holdsBlocks(levels, 4);
        if (format == Format::None || (blocks && !(format == Format::Etc1s && levels.isHdr()))) {
            return format;
        }
    }

    std::string names;
    for (const Format format : formats) {
        names += std::format("{}\"{}\"", names.empty() ? "" : ", ", core::EnumNames<Format>::name(format));
    }

    const TextureLevels::Level& largest = levels.getLevels().front();
    throw std::invalid_argument(std::format("The image \"{}\" makes a texture of {} by {} pixels{}, which none of the formats {} holds. A compressed texture needs sides that are multiples of 4 pixels, and \"etc1s\" holds no high dynamic range. Resize the image, or add \"none\" at the end of the formats.", file, largest.width, largest.height, levels.isHdr() ? " of high dynamic range" : "", names));
}

bool TextureEncoder::holdsBlocks(const TextureLevels& levels, int side) {
    const TextureLevels::Level& largest = levels.getLevels().front();
    return largest.width % side == 0 && largest.height % side == 0;
}

// The blocks grow as the quality falls, as far as the sides of the texture hold whole blocks, while a normal map keeps the blocks of 4 by 4 pixels, whose directions larger blocks bend. The answer is 0 when the texture holds no blocks of the quality.
int TextureEncoder::findAstcBlock(const TextureLevels& levels, const Options& options) {
    const bool close = options.quality >= 0.5 || options.normalMap;
    if (!close && options.quality < 0.25 && holdsBlocks(levels, 8)) {
        return 8;
    }

    if (!close && holdsBlocks(levels, 6)) {
        return 6;
    }

    return holdsBlocks(levels, 4) ? 4 : 0;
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
