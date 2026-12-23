#include "graphics/KtxTexture.hpp"

#include <zstd.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <stdexcept>

#include "gpu/ImageInfo.hpp"
#include "graphics/BasisTexture.hpp"

namespace haylen::graphics {

bool KtxTexture::isKtx(std::span<const std::uint8_t> encoded) noexcept {
    return encoded.size() >= kIdentifier.size() && std::equal(kIdentifier.begin(), kIdentifier.end(), encoded.begin());
}

// The header names the format, the size, the layers, the faces, the levels and the supercompression, and the level index after it gives where each level lies and how long it is. A level holds every layer, then every face, then every slice, tightly packed in rows of blocks. A file of Basis Universal names no format, and its levels go to the transcoder once its size and shape are checked.
KtxTexture KtxTexture::read(std::span<const std::uint8_t> encoded, int maxSide, const gpu::Device::Capabilities& device, std::string_view file) {
    const std::string damaged = describe(file) + " is damaged, or it is not a KTX2 file.";
    if (!isKtx(encoded) || encoded.size() < kHeaderBytes) {
        throw std::runtime_error(damaged);
    }

    const std::uint32_t vulkanFormat = readWord(encoded, 12);
    const std::uint32_t pixelWidth = readWord(encoded, 20);
    const std::uint32_t pixelHeight = readWord(encoded, 24);
    const std::uint32_t pixelDepth = readWord(encoded, 28);
    const std::uint32_t layerCount = readWord(encoded, 32);
    const std::uint32_t faceCount = readWord(encoded, 36);
    const std::uint32_t levelCount = std::max(readWord(encoded, 40), 1U);
    const std::uint32_t supercompression = readWord(encoded, 44);

    checkSize(pixelWidth, pixelHeight, pixelDepth, maxSide, file);
    const bool cube = faceCount == 6;
    if ((faceCount != 1 && !cube) || (cube && (pixelWidth != pixelHeight || pixelDepth > 0)) || (pixelDepth > 0 && layerCount > 0) || layerCount > kMaxLayers) {
        throw std::runtime_error(damaged);
    }

    if (vulkanFormat == BasisTexture::kVulkanFormat) {
        return BasisTexture::transcode(encoded, device, file);
    }

    const std::optional<gpu::Device::PixelFormat> format = findFormat(vulkanFormat);
    if (!format) {
        throw std::runtime_error(describe(file) + " holds the Vulkan format " + std::to_string(vulkanFormat) + ", which no texture of Haylen takes. Save it in a format of 8, 16 or 32 bits for each channel, in a format of BC, ETC2, EAC or ASTC, or in Basis Universal.");
    }

    // A file of ASTC HDR, which UASTC HDR 4x4 and ASTC HDR 6x6 of Basis Universal are, goes to the transcoder on a device that does not sample its format.
    const bool astcHdr = *format == gpu::Device::PixelFormat::Astc4x4Hdr || *format == gpu::Device::PixelFormat::Astc6x6Hdr;
    if (astcHdr && !device.getFormat(*format).sample) {
        return BasisTexture::transcode(encoded, device, file);
    }

    if (supercompression != kNoSupercompression && supercompression != kZstandard) {
        throw std::runtime_error(describe(file) + " is supercompressed in a way that Haylen does not read. Save it without supercompression or with Zstandard.");
    }

    KtxTexture texture;
    texture.format = *format;
    texture.colorSpace = gpu::ImageInfo::isSrgb(texture.format) ? Texture::ColorSpace::Srgb : Texture::ColorSpace::Linear;
    texture.width = static_cast<int>(pixelWidth);
    texture.height = static_cast<int>(pixelHeight);
    const int arrayLayers = static_cast<int>(std::max(layerCount, 1U));
    if (pixelDepth > 0) {
        texture.type = gpu::Device::TextureType::Volume;
        texture.depth = static_cast<int>(pixelDepth);
    } else if (cube) {
        texture.type = layerCount > 0 ? gpu::Device::TextureType::CubeArray : gpu::Device::TextureType::Cube;
        texture.layers = arrayLayers * 6;
    } else {
        texture.type = layerCount > 0 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
        texture.layers = arrayLayers;
    }

    const gpu::Device::ImageDesc shape{.type = texture.type, .width = texture.width, .height = texture.height, .layers = texture.type == gpu::Device::TextureType::Volume ? texture.depth : texture.layers, .format = texture.format};
    if (levelCount > static_cast<std::uint32_t>(gpu::ImageInfo::getMaxMipLevels(shape)) || encoded.size() < kHeaderBytes + static_cast<std::size_t>(levelCount) * kLevelIndexBytes) {
        throw std::runtime_error(damaged);
    }

    // The first level is the largest, so a first level within the bound keeps the size of every level within the numbers of a 32-bit machine.
    const std::uint64_t firstLevel = static_cast<std::uint64_t>(gpu::ImageInfo::getRowBytes(texture.format, texture.width)) * static_cast<std::uint64_t>(gpu::ImageInfo::getRowCount(texture.format, texture.height)) * static_cast<std::uint64_t>(shape.layers);
    if (firstLevel > kMaxBytes) {
        throw std::runtime_error(describe(file) + " holds more than the " + std::to_string(kMaxBytes / (1024U * 1024U)) + " MiB that a texture of a KTX2 file may take.");
    }

    texture.levels.resize(levelCount);
    std::size_t total = 0;
    for (std::uint32_t level = 0; level < levelCount; ++level) {
        const std::size_t entry = kHeaderBytes + static_cast<std::size_t>(level) * kLevelIndexBytes;
        const std::uint64_t offset = readLong(encoded, entry);
        const std::uint64_t length = readLong(encoded, entry + 8);
        const std::uint64_t plainLength = readLong(encoded, entry + 16);
        const std::size_t expected = gpu::ImageInfo::getLevelBytes(shape, static_cast<int>(level));
        total += expected;
        if (offset > encoded.size() || length > encoded.size() - offset || plainLength != expected || (supercompression == kNoSupercompression && length != expected)) {
            throw std::runtime_error(damaged);
        }

        if (total > kMaxBytes) {
            throw std::runtime_error(describe(file) + " holds more than the " + std::to_string(kMaxBytes / (1024U * 1024U)) + " MiB that a texture of a KTX2 file may take.");
        }

        // A Zstandard level must name the size it holds before a byte is made for it, and decompress to exactly that size.
        const std::span<const std::uint8_t> stored = encoded.subspan(static_cast<std::size_t>(offset), static_cast<std::size_t>(length));
        if (supercompression == kZstandard && ZSTD_getFrameContentSize(stored.data(), stored.size()) != expected) {
            throw std::runtime_error(damaged);
        }

        std::vector<std::byte>& bytes = texture.levels[level];
        bytes.resize(expected);
        if (supercompression == kNoSupercompression) {
            std::memcpy(bytes.data(), stored.data(), expected);
            continue;
        }

        const std::unique_ptr<ZSTD_DCtx, decltype(&ZSTD_freeDCtx)> context(ZSTD_createDCtx(), &ZSTD_freeDCtx);
        if (context == nullptr) {
            throw std::bad_alloc();
        }

        const std::size_t written = ZSTD_decompressDCtx(context.get(), bytes.data(), bytes.size(), stored.data(), stored.size());
        if (ZSTD_isError(written) != 0 || written != expected) {
            throw std::runtime_error(damaged);
        }
    }

    return texture;
}

std::optional<gpu::Device::PixelFormat> KtxTexture::findFormat(std::uint32_t vulkanFormat) noexcept {
    const auto& formats = getFormats();
    const auto found = std::ranges::find(formats, vulkanFormat, &std::pair<std::uint32_t, gpu::Device::PixelFormat>::first);
    return found == formats.end() ? std::nullopt : std::optional(found->second);
}

void KtxTexture::checkSize(std::uint32_t width, std::uint32_t height, std::uint32_t depth, int maxSide, std::string_view file) {
    const auto longest = static_cast<std::uint32_t>(maxSide);
    if (width < 1 || height < 1 || width > longest || height > longest || depth > longest) {
        throw std::runtime_error(describe(file) + " of " + std::to_string(width) + " by " + std::to_string(height) + " pixels cannot be read. A texture of a KTX2 file has from 1 to " + std::to_string(maxSide) + " pixels on a side.");
    }
}

std::uint32_t KtxTexture::readWord(std::span<const std::uint8_t> encoded, std::size_t offset) noexcept {
    std::uint32_t value = 0;
    for (std::size_t index = 0; index < 4; ++index) {
        value |= static_cast<std::uint32_t>(encoded[offset + index]) << (8U * index);
    }

    return value;
}

std::uint64_t KtxTexture::readLong(std::span<const std::uint8_t> encoded, std::size_t offset) noexcept {
    const std::uint64_t low = readWord(encoded, offset);
    const std::uint64_t high = readWord(encoded, offset + 4);
    return low | (high << 32U);
}

const std::array<std::pair<std::uint32_t, gpu::Device::PixelFormat>, 79>& KtxTexture::getFormats() {
    using Format = gpu::Device::PixelFormat;
    static constexpr std::array<std::pair<std::uint32_t, Format>, 79> kFormats{{{9U, Format::R8}, {16U, Format::Rg8}, {37U, Format::Rgba8}, {43U, Format::Rgba8Srgb}, {44U, Format::Bgra8}, {64U, Format::Rgb10A2}, {76U, Format::R16Float}, {83U, Format::Rg16Float}, {97U, Format::Rgba16Float}, {100U, Format::R32Float}, {103U, Format::Rg32Float}, {109U, Format::Rgba32Float}, {122U, Format::Rg11B10Float}, {133U, Format::Bc1}, {134U, Format::Bc1Srgb}, {135U, Format::Bc2}, {136U, Format::Bc2Srgb}, {137U, Format::Bc3}, {138U, Format::Bc3Srgb}, {139U, Format::Bc4}, {140U, Format::Bc4Snorm}, {141U, Format::Bc5}, {142U, Format::Bc5Snorm}, {143U, Format::Bc6hUfloat}, {144U, Format::Bc6hFloat}, {145U, Format::Bc7}, {146U, Format::Bc7Srgb}, {147U, Format::Etc2Rgb8}, {148U, Format::Etc2Rgb8Srgb}, {149U, Format::Etc2Rgb8A1}, {150U, Format::Etc2Rgb8A1Srgb}, {151U, Format::Etc2Rgba8}, {152U, Format::Etc2Rgba8Srgb}, {153U, Format::EacR11}, {154U, Format::EacR11Snorm}, {155U, Format::EacRg11}, {156U, Format::EacRg11Snorm}, {157U, Format::Astc4x4}, {158U, Format::Astc4x4Srgb}, {159U, Format::Astc5x4}, {160U, Format::Astc5x4Srgb}, {161U, Format::Astc5x5}, {162U, Format::Astc5x5Srgb}, {163U, Format::Astc6x5}, {164U, Format::Astc6x5Srgb}, {165U, Format::Astc6x6}, {166U, Format::Astc6x6Srgb}, {167U, Format::Astc8x5}, {168U, Format::Astc8x5Srgb}, {169U, Format::Astc8x6}, {170U, Format::Astc8x6Srgb}, {171U, Format::Astc8x8}, {172U, Format::Astc8x8Srgb}, {173U, Format::Astc10x5}, {174U, Format::Astc10x5Srgb}, {175U, Format::Astc10x6}, {176U, Format::Astc10x6Srgb}, {177U, Format::Astc10x8}, {178U, Format::Astc10x8Srgb}, {179U, Format::Astc10x10}, {180U, Format::Astc10x10Srgb}, {181U, Format::Astc12x10}, {182U, Format::Astc12x10Srgb}, {183U, Format::Astc12x12}, {184U, Format::Astc12x12Srgb}, {1000066000U, Format::Astc4x4Hdr}, {1000066001U, Format::Astc5x4Hdr}, {1000066002U, Format::Astc5x5Hdr}, {1000066003U, Format::Astc6x5Hdr}, {1000066004U, Format::Astc6x6Hdr}, {1000066005U, Format::Astc8x5Hdr}, {1000066006U, Format::Astc8x6Hdr}, {1000066007U, Format::Astc8x8Hdr}, {1000066008U, Format::Astc10x5Hdr}, {1000066009U, Format::Astc10x6Hdr}, {1000066010U, Format::Astc10x8Hdr}, {1000066011U, Format::Astc10x10Hdr}, {1000066012U, Format::Astc12x10Hdr}, {1000066013U, Format::Astc12x12Hdr}}};
    return kFormats;
}

std::string KtxTexture::describe(std::string_view file) {
    return file.empty() ? std::string("The texture") : "The texture \"" + std::string(file) + "\"";
}

} // namespace haylen::graphics
