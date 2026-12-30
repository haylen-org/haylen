#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "graphics/KtxTexture.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::graphics {

// The texture of a KTX2 file of Basis Universal, in ETC1S, UASTC, UASTC HDR 4x4, ASTC HDR 6x6 or UASTC HDR 6x6, transcoded to the best format that the device samples: ASTC, BC7, ETC2, or BC3 and BC1 for the textures of low dynamic range, and ASTC HDR or BC6H for those of high dynamic range. A device that samples none of them takes the pixels uncompressed in RGBA8 or in half floats, which the log reports with the memory that the texture takes.
class BasisTexture final {
  public:
    // The Vulkan format of a KTX2 file whose levels hold Basis Universal, which names no format of the GPU.
    static constexpr std::uint32_t kVulkanFormat = 0;

    // What a texture of Basis Universal holds, which decides the formats it transcodes to.
    enum class Kind : std::uint8_t {
        Opaque,
        Alpha,
        Hdr4x4,
        Hdr6x6,
    };

    // A format of the GPU that a kind transcodes to on a device, with the format of the transcoder that writes it.
    struct Target {
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba8;
        std::uint32_t transcoderFormat = 0;
        bool compressed = true;
    };

    // Transcodes every level, layer and face of the file. Throws `std::runtime_error` for a file that is damaged or that the transcoder refuses, with the name of the file in the message when the data comes from one.
    [[nodiscard]] static KtxTexture transcode(std::span<const std::uint8_t> encoded, const gpu::Device::Capabilities& device, std::string_view file);

    // The format that a texture of the kind takes on the device, the first that it samples in the order of quality.
    [[nodiscard]] static Target choose(const gpu::Device::Capabilities& device, Kind kind, bool srgb);

  private:
    // The bytes of a block of UASTC and of ASTC, whatever pixels it covers.
    static constexpr std::uint64_t kBlockBytes = 16;

    static void initialize();

    // The blocks along a side of a level, whose last block may reach past the image.
    [[nodiscard]] static std::uint32_t getBlockCount(std::uint32_t pixels, std::uint32_t blockPixels) noexcept;
};

} // namespace haylen::graphics
