#include "graphics/BasisTexture.hpp"

#include <basisu_transcoder.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

#include "gpu/ImageInfo.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::graphics {

// The tables of the transcoder are made once for the process, by the first texture that any thread transcodes.
void BasisTexture::initialize() {
    static std::once_flag once;
    std::call_once(once, &basist::basisu_transcoder_init);
}

// The formats come in the order of their quality for each kind, and the uncompressed format closes each list, which every device samples.
BasisTexture::Target BasisTexture::choose(const gpu::Device::Capabilities& device, Kind kind, bool srgb) {
    using Format = gpu::Device::PixelFormat;
    using Transcoder = basist::transcoder_texture_format;
    const auto target = [srgb](Format linear, Format encoded, Transcoder transcoder) { return Target{.format = srgb ? encoded : linear, .transcoderFormat = static_cast<std::uint32_t>(transcoder)}; };

    std::array<Target, 5> order{};
    std::size_t count = 0;
    switch (kind) {
    case Kind::Opaque:
    case Kind::Alpha: {
        const bool alpha = kind == Kind::Alpha;
        order[count++] = target(Format::Astc4x4, Format::Astc4x4Srgb, Transcoder::cTFASTC_LDR_4x4_RGBA);
        order[count++] = target(Format::Bc7, Format::Bc7Srgb, Transcoder::cTFBC7_RGBA);
        order[count++] = alpha ? target(Format::Etc2Rgba8, Format::Etc2Rgba8Srgb, Transcoder::cTFETC2_RGBA) : target(Format::Etc2Rgb8, Format::Etc2Rgb8Srgb, Transcoder::cTFETC1_RGB);
        order[count++] = alpha ? target(Format::Bc3, Format::Bc3Srgb, Transcoder::cTFBC3_RGBA) : target(Format::Bc1, Format::Bc1Srgb, Transcoder::cTFBC1_RGB);
        order[count++] = Target{.format = srgb ? Format::Rgba8Srgb : Format::Rgba8, .transcoderFormat = static_cast<std::uint32_t>(Transcoder::cTFRGBA32), .compressed = false};
        break;
    }
    case Kind::Hdr4x4:
        order[count++] = Target{.format = Format::Astc4x4Hdr, .transcoderFormat = static_cast<std::uint32_t>(Transcoder::cTFASTC_HDR_4x4_RGBA)};
        order[count++] = Target{.format = Format::Bc6hUfloat, .transcoderFormat = static_cast<std::uint32_t>(Transcoder::cTFBC6H)};
        order[count++] = Target{.format = Format::Rgba16Float, .transcoderFormat = static_cast<std::uint32_t>(Transcoder::cTFRGBA_HALF), .compressed = false};
        break;
    case Kind::Hdr6x6:
        order[count++] = Target{.format = Format::Astc6x6Hdr, .transcoderFormat = static_cast<std::uint32_t>(Transcoder::cTFASTC_HDR_6x6_RGBA)};
        order[count++] = Target{.format = Format::Bc6hUfloat, .transcoderFormat = static_cast<std::uint32_t>(Transcoder::cTFBC6H)};
        order[count++] = Target{.format = Format::Rgba16Float, .transcoderFormat = static_cast<std::uint32_t>(Transcoder::cTFRGBA_HALF), .compressed = false};
        break;
    }

    const auto end = order.begin() + static_cast<std::ptrdiff_t>(count);
    const auto sampled = std::ranges::find_if(order.begin(), end - 1, [&device](const Target& candidate) { return device.getFormat(candidate.format).sample; });
    return *sampled;
}

std::uint32_t BasisTexture::getBlockCount(std::uint32_t pixels, std::uint32_t blockPixels) noexcept {
    return (std::max(pixels, 1U) + blockPixels - 1U) / blockPixels;
}

// The transcoder reads the header, the level index and the descriptor of the format itself, and every size that the levels take is checked against the largest texture before a byte is made for them.
KtxTexture BasisTexture::transcode(std::span<const std::uint8_t> encoded, const gpu::Device::Capabilities& device, std::string_view file) {
    const std::string name = file.empty() ? std::string("The texture") : std::format("The texture \"{}\"", file);
    const std::string damaged = name + " is damaged, or it holds what Basis Universal does not transcode.";
    if (encoded.size() > std::numeric_limits<std::uint32_t>::max()) {
        throw std::runtime_error(damaged);
    }

    initialize();
    basist::ktx2_transcoder transcoder;
    if (!transcoder.init(encoded.data(), static_cast<std::uint32_t>(encoded.size()))) {
        throw std::runtime_error(damaged);
    }

    Kind kind = transcoder.get_has_alpha() != 0 ? Kind::Alpha : Kind::Opaque;
    if (transcoder.is_hdr_4x4()) {
        kind = Kind::Hdr4x4;
    } else if (transcoder.is_hdr_6x6()) {
        kind = Kind::Hdr6x6;
    } else if (!transcoder.is_etc1s() && !transcoder.is_uastc()) {
        throw std::runtime_error(name + " holds a format of Basis Universal that Haylen does not transcode. Encode it in ETC1S, UASTC, UASTC HDR 4x4, ASTC HDR 6x6 or UASTC HDR 6x6.");
    }

    if (!transcoder.start_transcoding()) {
        throw std::runtime_error(damaged);
    }

    const Target target = choose(device, kind, transcoder.is_ldr() && transcoder.is_srgb());
    const std::uint32_t faces = transcoder.get_faces();
    const std::uint32_t arrayLayers = std::max(transcoder.get_layers(), 1U);
    KtxTexture texture;
    texture.format = target.format;
    texture.opaque = transcoder.get_has_alpha() == 0;
    texture.colorSpace = gpu::ImageInfo::isSrgb(target.format) ? Texture::ColorSpace::Srgb : Texture::ColorSpace::Linear;
    texture.width = static_cast<int>(transcoder.get_width());
    texture.height = static_cast<int>(transcoder.get_height());
    if (faces == 6) {
        texture.type = transcoder.get_layers() > 0 ? gpu::Device::TextureType::CubeArray : gpu::Device::TextureType::Cube;
        texture.layers = static_cast<int>(arrayLayers) * 6;
    } else {
        texture.type = transcoder.get_layers() > 0 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
        texture.layers = static_cast<int>(arrayLayers);
    }

    const gpu::Device::ImageDesc shape{.type = texture.type, .width = texture.width, .height = texture.height, .layers = texture.layers, .format = texture.format};
    const std::uint32_t levelCount = transcoder.get_levels();
    if (levelCount > static_cast<std::uint32_t>(gpu::ImageInfo::getMaxMipLevels(shape))) {
        throw std::runtime_error(damaged);
    }

    std::size_t total = 0;
    for (std::uint32_t level = 0; level < levelCount; ++level) {
        total += gpu::ImageInfo::getLevelBytes(shape, static_cast<int>(level));
        if (total > KtxTexture::kMaxBytes) {
            throw std::runtime_error(std::format("{} holds more than the {} MiB that a texture of a KTX2 file may take.", name, KtxTexture::kMaxBytes / (1024U * 1024U)));
        }
    }

    // The transcoder makes room for the size that a level of Zstandard claims to unpack to before it reads the level, so a level that claims another size than its blocks take fails here.
    if (transcoder.get_header().m_supercompression_scheme == basist::KTX2_SS_ZSTANDARD) {
        for (std::uint32_t level = 0; level < levelCount; ++level) {
            const std::uint64_t columns = getBlockCount(transcoder.get_width() >> level, transcoder.get_block_width());
            const std::uint64_t rows = getBlockCount(transcoder.get_height() >> level, transcoder.get_block_height());
            if (transcoder.get_level_index()[level].m_uncompressed_byte_length.get_uint64() != columns * rows * static_cast<std::uint64_t>(texture.layers) * kBlockBytes) {
                throw std::runtime_error(damaged);
            }
        }
    }

    // A level holds every layer and then every face, as the levels of every KTX2 file do, so each image of the transcoder lands at its place in the level.
    const auto format = static_cast<basist::transcoder_texture_format>(target.transcoderFormat);
    const std::uint32_t unitBytes = basist::basis_get_bytes_per_block_or_pixel(format);
    texture.levels.resize(levelCount);
    for (std::uint32_t level = 0; level < levelCount; ++level) {
        std::vector<std::byte>& bytes = texture.levels[level];
        bytes.resize(gpu::ImageInfo::getLevelBytes(shape, static_cast<int>(level)));
        const std::size_t imageBytes = bytes.size() / static_cast<std::size_t>(texture.layers);
        for (std::uint32_t layer = 0; layer < arrayLayers; ++layer) {
            for (std::uint32_t face = 0; face < faces; ++face) {
                std::byte* image = bytes.data() + (static_cast<std::size_t>(layer) * faces + face) * imageBytes;
                const auto units = static_cast<std::uint32_t>(imageBytes / unitBytes);
                if (!transcoder.transcode_image_level(level, layer, face, image, units, format)) {
                    throw std::runtime_error(damaged);
                }
            }
        }
    }

    // Whoever reads the pixels on the processor names no format that a device samples, so its pixels are uncompressed by choice.
    if (!target.compressed && device.getFormat(target.format).sample) {
        core::Log::info("{} takes {:.1f} MiB uncompressed, since the device samples none of the compressed formats that Basis Universal transcodes it to.", name, static_cast<double>(total) / (1024.0 * 1024.0));
    }

    return texture;
}

} // namespace haylen::graphics
