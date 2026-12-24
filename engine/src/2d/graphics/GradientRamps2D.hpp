#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Gradient.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics2d {

// Keeps the colors of the gradients that boxes draw in the rows of one texture, a ramp of `kWidth` texels from the first stop to the last for each gradient, which the box program reads at the position of each pixel along its gradient. A gradient keeps its row from frame to frame while it draws, so a frame that draws the gradients of the frame before it writes nothing, and a row that no draw of the frame takes goes to the next new gradient.
class GradientRamps2D final {
  public:
    static constexpr int kWidth = 256;
    static constexpr int kRows = 128;

    explicit GradientRamps2D(graphics::Device& graphicsDevice);

    // Returns the row of the gradient for a draw of the frame, painting it when no row holds its stops. Throws `std::length_error` when the draws of one frame take more than `kRows` gradients.
    [[nodiscard]] int find(const graphics::Gradient& gradient, std::uint64_t frame);

    // Returns the texture of the ramps, which exists once a gradient took a row.
    [[nodiscard]] const graphics::Texture& getTexture() const noexcept {
        return texture;
    }

    // Returns the coordinate of the middle of a row in the texture.
    [[nodiscard]] static float getRowCenter(int row) noexcept;

    // Hands the rows painted since the last upload to the device, which sends them with the next upload.
    void stage();

  private:
    struct Row {
        std::vector<graphics::Gradient::Stop> stops;
        std::uint64_t hash = 0;
        std::uint64_t frame = 0;
        bool used = false;
    };

    [[nodiscard]] static std::uint64_t hashOf(const graphics::Gradient& gradient) noexcept;
    [[nodiscard]] static bool holds(const Row& row, const graphics::Gradient& gradient) noexcept;
    [[nodiscard]] int takeRow(std::uint64_t frame) const;
    void paint(int row, const graphics::Gradient& gradient);

    // Hands every row to the device again, for a GPU device that replaced a lost one.
    void refill();

    graphics::Device& device;
    graphics::Texture texture;
    std::vector<Row> rows;
    std::vector<std::uint8_t> pixels;
    std::optional<graphics::Device::Region> changed;
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics2d
