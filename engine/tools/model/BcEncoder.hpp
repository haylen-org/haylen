#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "model/TextureLevels.hpp"

namespace haylen::tools::model {

// Encodes the levels of a texture in the formats of BC that the desktops sample, with the encoders of Basis Universal: BC7 for an image of 8 bits for each channel, of sRGB or of linear values, and BC6H without sign for an image of high dynamic range, whose light below 0 keeps 0.
class BcEncoder final {
  public:
    // The blocks of each level, at a quality from 0 for the fastest search to 1 for the most thorough one.
    [[nodiscard]] static std::vector<std::vector<std::uint8_t>> encode(const TextureLevels& levels, double quality);

  private:
    // The pixels of one block and the bytes of one block of BC.
    static constexpr std::size_t kBlockPixels = 16;
    static constexpr std::size_t kBlockBytes = 16;

    [[nodiscard]] static std::vector<std::uint8_t> encodeBc7(std::span<const std::uint8_t> pixels, int width, int height, bool perceptual, double quality);
    [[nodiscard]] static std::vector<std::uint8_t> encodeBc6h(std::span<const std::uint16_t> halves, int width, int height, double quality);
    // Runs the rows of blocks of a level on every thread of the machine.
    static void encodeRows(int rows, const std::function<void(int row)>& encodeRow);
    static void initialize();
};

} // namespace haylen::tools::model
