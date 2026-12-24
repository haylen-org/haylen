#pragma once

#include <span>
#include <vector>

#include "haylen/graphics/Image.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Linear light of high dynamic range in an image of 8 bits for each channel, as the faces of the cubes of a glTF file hold it: RGBD, the color in the curve of sRGB, which the alpha divides, so a pixel holds light up to 255.
class RgbdLight3D final {
  public:
    static constexpr float kBrightest = 255.0F;

    // The light of the pixels of an image, the top row first.
    using Pixels = std::span<const math::Vec3>;

    // The strongest channel of the pixels of images, the greatest one and the mean.
    struct Range {
        float brightest = 0.0F;
        float mean = 0.0F;

        // What the light is divided by before it is encoded, which keeps the brightest pixel whole. Light past 255 times the mean, such as that of a sun in the sky, is cut there, since the steps of the darker pixels grow with the scale.
        [[nodiscard]] float getScale() const noexcept;
    };

    RgbdLight3D() = delete;

    [[nodiscard]] static Range measure(std::span<const Pixels> images);

    // Encodes the light over the scale. Light that is still past 255 is cut there.
    [[nodiscard]] static graphics::Image encode(int width, int height, Pixels light, float scale);

    // The light of an image, four floats for each pixel with an alpha of 1.
    [[nodiscard]] static std::vector<float> decode(const graphics::Image& image);
};

} // namespace haylen::graphics3d
