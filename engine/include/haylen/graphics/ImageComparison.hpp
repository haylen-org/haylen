#pragma once

#include <cstddef>
#include <cstdint>

#include "haylen/graphics/Image.hpp"

namespace haylen::graphics {

// Compares an image with the reference that a test keeps of it, such as the capture of an app with the picture that the app must draw. Colors compare as they show, scaled by their alpha, so the color of a pixel that nobody sees never differs, and the tolerance leaves room for what GPUs round apart.
class ImageComparison final {
  public:
    // How far a channel of a pixel may lie from the reference, in steps from 0 to 255, and the share of the pixels, from 0 to 1, that may lie further, such as the few pixels of an edge that two GPUs cover apart.
    struct Tolerance {
        int channel = 2;
        float share = 0.0F;
    };

    // Whether the image matches the reference, how many pixels lie further than the tolerance of a channel and their share of all pixels, the largest difference of any channel, and the smallest area that holds every pixel that lies further, which is empty without one. Images of different sizes differ in every pixel.
    struct Result {
        bool matches = false;
        std::size_t differing = 0;
        float share = 0.0F;
        int largest = 0;
        Image::Area area{};
    };

    ImageComparison() = delete;

    // Throws `std::invalid_argument` for a tolerance of a channel outside 0 to 255 or a share outside 0 to 1.
    [[nodiscard]] static Result compare(const Image& actual, const Image& reference, Tolerance tolerance);

    // Returns an opaque image that shows each pixel in the gray of its largest difference, so a pixel that differs stands out on black. Throws `std::invalid_argument` for images of different sizes.
    [[nodiscard]] static Image makeDifference(const Image& actual, const Image& reference);

  private:
    // The largest difference of a channel of a pixel of four bytes, with the colors scaled by their alpha.
    [[nodiscard]] static int measure(const std::uint8_t* actual, const std::uint8_t* reference) noexcept;
    [[nodiscard]] static bool isSameSize(const Image& actual, const Image& reference) noexcept;
};

} // namespace haylen::graphics
