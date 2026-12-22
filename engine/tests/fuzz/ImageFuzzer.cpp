#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "graphics/HdrImage.hpp"
#include "graphics/KtxTexture.hpp"
#include "haylen/graphics/Image.hpp"

// The entry point libFuzzer calls with each input it generates. The first byte picks a format, PNG, JPEG, GIF, BMP, WebP, Radiance, KTX2 or TGA, and the bytes after it follow the signature of that format, which TGA lacks, so every decoder reads past its signature. The decoder must either make an image of at most 1024 pixels on a side, which bleeds and halves into mipmaps, or the half floats of a Radiance image with its mipmaps, or the levels of a KTX2 file, or fail with the error of data that is not such an image.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    static constexpr std::array<std::string_view, 8> kSignatures = {std::string_view("\x89PNG\r\n\x1A\n", 8), "\xFF\xD8\xFF", "GIF89a", "BM", std::string_view("RIFF\xFF\xFF\xFF\x00WEBP", 12), "#?RADIANCE\n", std::string_view("\xABKTX 20\xBB\r\n\x1A\n", 12), ""};

    if (size == 0) {
        return 0;
    }

    const std::string_view signature = kSignatures[data[0] % kSignatures.size()];
    std::vector<std::uint8_t> encoded(signature.begin(), signature.end());
    encoded.insert(encoded.end(), data + 1, data + size);
    try {
        if (haylen::graphics::HdrImage::isHdr(encoded)) {
            static_cast<void>(haylen::graphics::HdrImage::decode(encoded, 1024).toHalfLevels(true));
            return 0;
        }

        if (haylen::graphics::KtxTexture::isKtx(encoded)) {
            static_cast<void>(haylen::graphics::KtxTexture::read(encoded, 1024, haylen::gpu::Device::Capabilities{}));
            return 0;
        }

        haylen::graphics::Image image = haylen::graphics::Image::decode(encoded, 1024);
        image.bleed();
        image.buildMipmaps();
    } catch (const std::runtime_error&) {}
    return 0;
}
