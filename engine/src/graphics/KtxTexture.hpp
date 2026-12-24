#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics {

// The texture of a KTX2 file: flat, an array, a cube, an array of cubes or a volume, in the format its Vulkan format names or, for a file of Basis Universal, in the format it transcodes to, with the mip levels it holds, each with every layer, face and slice of it, decompressed from Zstandard where the file holds it so.
class KtxTexture final {
  public:
    // The signature that starts a KTX2 file.
    static constexpr std::array<std::uint8_t, 12> kIdentifier{0xAB, 'K', 'T', 'X', ' ', '2', '0', 0xBB, '\r', '\n', 0x1A, '\n'};

    // The bytes of the identifier, the header and the index before the level index, and of each entry of the level index.
    static constexpr std::size_t kHeaderBytes = 80;
    static constexpr std::size_t kLevelIndexBytes = 24;
    static constexpr std::uint32_t kNoSupercompression = 0;
    static constexpr std::uint32_t kZstandard = 2;

    // The most bytes that the levels of a file may decompress to, so a small file never makes a texture larger than any app draws.
    static constexpr std::size_t kMaxBytes = std::size_t{1024} * 1024U * 1024U;

    // Tells whether the data starts with the signature of a KTX2 file.
    [[nodiscard]] static bool isKtx(std::span<const std::uint8_t> encoded) noexcept;

    // Reads the data, checking every offset, length and count against the data and the size of each level against its format before it copies a byte, and transcodes a file of Basis Universal to the best format that the device samples. Throws `std::runtime_error` for a file that is damaged, holds a format or a supercompression that Haylen does not read or declares a side longer than the largest side, with the name of the file in the message when the data comes from one.
    [[nodiscard]] static KtxTexture read(std::span<const std::uint8_t> encoded, int maxSide, const gpu::Device::Capabilities& device, std::string_view file = {});

    // The format of the GPU that a Vulkan format of a KTX2 file holds, or none for one that no texture of Haylen takes.
    [[nodiscard]] static std::optional<gpu::Device::PixelFormat> findFormat(std::uint32_t vulkanFormat) noexcept;

    // Throws `std::runtime_error` for a size that is empty or longer than the largest side, with the name of the file.
    static void checkSize(std::uint32_t width, std::uint32_t height, std::uint32_t depth, int maxSide, std::string_view file);

    // The little-endian words of the header and the level index, at offsets that the caller checked against the data, and the words that name a file in a message.
    [[nodiscard]] static std::uint32_t readWord(std::span<const std::uint8_t> encoded, std::size_t offset) noexcept;
    [[nodiscard]] static std::uint64_t readLong(std::span<const std::uint8_t> encoded, std::size_t offset) noexcept;
    [[nodiscard]] static std::string describe(std::string_view file);

    gpu::Device::TextureType type = gpu::Device::TextureType::Flat;
    int width = 0;
    int height = 0;
    int layers = 1;
    int depth = 1;
    gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba8;

    // The color space of its values: `Srgb` for a format of sRGB, and `Linear` for every other format, since a KTX2 file names an encoded format by the sRGB of its Vulkan format.
    Texture::ColorSpace colorSpace = Texture::ColorSpace::Linear;

    // Whether every pixel of the levels is opaque, as the format or the header of a file of Basis Universal tells. A format with alpha counts as one that may be transparent.
    bool opaque = false;

    std::vector<std::vector<std::byte>> levels;

  private:
    // The Vulkan formats that a KTX2 file names and the formats of the GPU they hold.
    static const std::array<std::pair<std::uint32_t, gpu::Device::PixelFormat>, 79>& getFormats();

    // The most layers of an array that a file may declare, far past what any GPU samples, so a damaged count never sizes a level.
    static constexpr std::uint32_t kMaxLayers = 2048;
};

} // namespace haylen::graphics
