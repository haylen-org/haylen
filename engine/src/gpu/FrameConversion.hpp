#pragma once

#include <array>
#include <cstddef>

#include "gpu/ImageRules.hpp"
#include "gpu/ProgramSlots.hpp"

namespace haylen::gpu {

// The conversion block of a stream frame, which the devices whose languages read the planes of a frame apart bind for the image that the frame samples: the rows of the matrix that turns the luma, the chroma and 1 of a frame of video into red, green and blue, with the offsets of its range in their last column, and the count of its planes, 2 for video and 1 for an image that holds its colors, whose rows go unread.
class FrameConversion final {
  public:
    using Block = std::array<std::byte, ProgramSlots::kPaddedConversionSize>;

    // The weights of red and blue in the luma of each matrix, whose rest is the weight of green.
    struct Weights {
        double red = 0.0;
        double blue = 0.0;
    };

    FrameConversion() = delete;

    [[nodiscard]] static Block make(const ImageRules::Description& image);

    [[nodiscard]] static constexpr Weights getWeights(ColorMatrix matrix) noexcept {
        switch (matrix) {
        case ColorMatrix::Bt601:
            return {.red = 0.299, .blue = 0.114};
        case ColorMatrix::Unknown:
        case ColorMatrix::Bt709:
            return {.red = 0.2126, .blue = 0.0722};
        case ColorMatrix::Bt2020:
            return {.red = 0.2627, .blue = 0.0593};
        }

        return {.red = 0.2126, .blue = 0.0722};
    }
};

} // namespace haylen::gpu
