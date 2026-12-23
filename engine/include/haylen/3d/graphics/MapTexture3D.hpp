#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// Makes the map texture of a material, the texture array that holds the maps of the material, one image for each layer in order. Every layer takes the widest width and the tallest height of the images, so a smaller image stretches with bilinear filtering, as the maps of one material that a model file gives at several sizes do. Each layer keeps the values of its image as they are, so the colors of its maps stay in sRGB for the surface to decode.
class MapTexture3D final {
  public:
    // The pixels of every layer one after another, four bytes each, the first layer first.
    struct Layers {
        int width = 0;
        int height = 0;
        int count = 0;
        std::vector<std::uint8_t> pixels{};

        // The most samples of anisotropic filtering of the texture, as `graphics::Texture::Options` takes them.
        std::optional<int> anisotropy{};
    };

    // Throws `std::invalid_argument` for no images or an empty one.
    [[nodiscard]] static Layers pack(std::span<const graphics::Image* const> images);

    // Makes the texture array of the images with the linear filter, mipmaps and the color space `Linear`. Throws as `pack` does, and as the device does for more layers or a larger size than it holds.
    [[nodiscard]] static graphics::Texture create(graphics::Device& device, std::span<const graphics::Image* const> images);

    // Makes the texture array of layers that `pack` made off the frame thread, as `create` makes it of images.
    [[nodiscard]] static graphics::Texture create(graphics::Device& device, const Layers& layers);

  private:
    static void resample(const graphics::Image& image, int width, int height, std::span<std::uint8_t> target);
    [[nodiscard]] static float getChannel(std::span<const std::uint8_t> pixels, int width, int column, int row, int channel) noexcept;
    [[nodiscard]] static std::size_t getOffset(int width, int column, int row, int channel) noexcept;
};

} // namespace haylen::graphics3d
