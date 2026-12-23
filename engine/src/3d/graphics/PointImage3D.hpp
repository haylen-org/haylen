#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// An image of four bytes a texel that the vertex stages of the point clouds read texel by texel, kept on the CPU too, so its changes reach the GPU in one write a frame, picking reads the points from it and a GPU device that replaces a lost one takes it again. `graphics::Device::follow` keeps it for as long as its owner does.
class PointImage3D final : public graphics::Device::Content {
  public:
    static constexpr std::size_t kTexelBytes = 4;
    using Texel = std::array<std::uint8_t, kTexelBytes>;

    // Makes an image of zeros. Throws `std::runtime_error` for a size that the textures of the device do not hold.
    PointImage3D(graphics::Device& device, int columns, int rows);

    // Changes texels along a row.
    void put(int x, int y, std::span<const std::uint8_t> texels);
    [[nodiscard]] Texel read(int x, int y) const noexcept;

    // Hands the changed part to the frame that draws next.
    void send(graphics::Device& device);

    // Hands the whole image to a GPU device that replaced a lost one.
    void write(graphics::Device& device) override;

    [[nodiscard]] const graphics::Texture& getTexture() const noexcept {
        return texture;
    }
    [[nodiscard]] std::size_t getBytes() const noexcept {
        return pixels.size();
    }

  private:
    [[nodiscard]] std::size_t getPlace(int x, int y) const noexcept;

    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> pixels;
    std::optional<graphics::Device::Region> changed;
    graphics::Texture texture;
};

} // namespace haylen::graphics3d
