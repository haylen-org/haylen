#pragma once

#include <cstdint>
#include <vector>

#include "model/TextureLevels.hpp"

namespace haylen::tools::model {

// Encodes the levels of a texture in Basis Universal with its encoder, which writes the KTX2 file that every device transcodes into a format it samples: ETC1S, the smallest, or UASTC, closer to the image, for an image of 8 bits for each channel, and UASTC HDR 4x4 for an image of high dynamic range, each supercompressed.
class BasisEncoder final {
  public:
    enum class Mode : std::uint8_t {
        Etc1s,
        Uastc,
    };

    // Writes the KTX2 file of the levels at a quality from 0 for the smallest file to 1 for the closest image, which weighs the error that the eye sees for an image of sRGB and the error of each value for every other image. ETC1S takes no image of high dynamic range, which `TextureEncoder` gives another format. Throws `std::runtime_error` when the encoder fails.
    [[nodiscard]] static std::vector<std::uint8_t> encode(const TextureLevels& levels, Mode mode, double quality);

  private:
    static void initialize();
};

} // namespace haylen::tools::model
