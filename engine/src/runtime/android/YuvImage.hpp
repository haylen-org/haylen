#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/gpu/ColorMatrix.hpp"
#include "haylen/gpu/ColorRange.hpp"

namespace haylen::platform::android {

// A picture in the YUV 4:2:0 that the image readers of Android hand out, as three planes, each with the distance between its rows and between its samples, and the crop of what shows, which turns into RGBA8 with the matrix and the range of the video. Planar pictures have chroma samples next to each other, and semi-planar ones interleave U and V, two bytes apart. It compiles on every platform, so the tests of every host check it.
struct YuvImage {
    struct Plane {
        const std::uint8_t* data = nullptr;
        std::size_t size = 0;
        int rowStride = 0;
        int pixelStride = 1;
    };

    // The planes of Y, U and V.
    std::array<Plane, 3> planes{};
    int left = 0;
    int top = 0;
    int width = 0;
    int height = 0;
    gpu::ColorMatrix matrix = gpu::ColorMatrix::Unknown;
    gpu::ColorRange range = gpu::ColorRange::Unknown;

    // Converts the part that shows into rows of RGBA8 without padding. Throws `std::invalid_argument` for planes that are shorter than the crop needs.
    void toRgba(std::vector<std::uint8_t>& pixels) const;

  private:
    // The integers that turn the samples of a pixel into its colors, scaled by 256.
    struct Coefficients {
        int black = 0;
        int luma = 0;
        int redFromRed = 0;
        int greenFromBlue = 0;
        int greenFromRed = 0;
        int blueFromBlue = 0;
    };

    // The rows from which on a video that names no matrix counts as high definition.
    static constexpr int kHighDefinitionRows = 720;

    [[nodiscard]] Coefficients getCoefficients() const noexcept;

    // Whether the last sample that the crop reads lies inside the plane, at the given step of the picture per sample of the plane.
    [[nodiscard]] bool covers(const Plane& plane, int step) const noexcept;
};

} // namespace haylen::platform::android
