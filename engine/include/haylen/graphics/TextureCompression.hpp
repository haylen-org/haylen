#pragma once

#include <optional>
#include <string>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics {

// How `Device::compressTexture` compresses the pixels of a texture on the GPU while the app runs, such as a painting of the person or a terrain that was edited, into blocks, which take a quarter of the memory of the colors of a texture or less.
struct TextureCompression {
    // Whether the device compresses the texture this way, with the format that the compressed texture takes, or the sentence that says why it does not.
    struct Support {
        std::optional<gpu::Device::PixelFormat> format{};
        std::string reason{};
    };

    // The format of the blocks, one of `bc1`, `bc3`, `bc4`, `bc5`, `bc6hUfloat`, `bc7`, `etc2Rgb8`, `etc2Rgba8`, `eacR11`, `eacRg11` and `astc4x4`, in the form of sRGB for a texture whose format decodes sRGB. Unset, the best one of the device for the channels and the range of the texture.
    std::optional<gpu::Device::PixelFormat> format{};

    // Whether the blocks keep the alpha, which a texture without transparent pixels leaves out for more precise colors.
    bool alpha = true;

    // A texture that a compression made before, of the shape of the source, which takes the new blocks in place of its own at once, with its format and its sampling. Unset, the compression makes a texture.
    Texture target{};

    // The sampling of the texture that the compression makes, which keeps every mip level of the source unless `mipmaps` is `false`, and the color space of the source unless it names one. Unset, the texture samples as its source does.
    std::optional<Texture::Options> sampling{};

    // The sampling that a compressed texture takes from its source.
    [[nodiscard]] static Texture::Options getSampling(const Texture& source) noexcept {
        Texture::Options sampling = source.getOptions();
        sampling.mipmaps.reset();
        sampling.colorSpace.reset();
        sampling.keepContent = true;
        sampling.announcesLoss = true;
        return sampling;
    }
};

} // namespace haylen::graphics
