#include "3d/graphics/RgbdLight3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

float RgbdLight3D::Range::getScale() const noexcept {
    return brightest > 0.0F ? std::min(brightest / kBrightest, mean) : 1.0F;
}

RgbdLight3D::Range RgbdLight3D::measure(std::span<const Pixels> images) {
    double sum = 0.0;
    std::size_t count = 0;
    Range range;
    for (const Pixels& image : images) {
        for (const math::Vec3& light : image) {
            const float strongest = std::max({light.x, light.y, light.z});
            sum += static_cast<double>(strongest);
            range.brightest = std::max(range.brightest, strongest);
        }

        count += image.size();
    }

    range.mean = count > 0 ? static_cast<float>(sum / static_cast<double>(count)) : 0.0F;
    return range;
}

// The alpha rounds down, so a color never passes 1.
graphics::Image RgbdLight3D::encode(int width, int height, Pixels light, float scale) {
    std::vector<std::uint8_t> pixels;
    pixels.reserve(light.size() * 4);
    for (const math::Vec3& pixel : light) {
        const math::Vec3 scaled = pixel / scale;
        const float strongest = std::max({scaled.x, scaled.y, scaled.z, 1.0F});
        const float alpha = std::clamp(std::floor(255.0F / strongest), 1.0F, 255.0F) / 255.0F;
        const math::Color color = math::Color::fromLinear({std::min(scaled.x * alpha, 1.0F), std::min(scaled.y * alpha, 1.0F), std::min(scaled.z * alpha, 1.0F), alpha});
        for (const float channel : {color.r, color.g, color.b, color.a}) {
            pixels.push_back(static_cast<std::uint8_t>(std::lround(channel * 255.0F)));
        }
    }

    return {width, height, std::move(pixels)};
}

std::vector<float> RgbdLight3D::decode(const graphics::Image& image) {
    std::array<float, 256> linear{};
    for (std::size_t value = 0; value < linear.size(); ++value) {
        linear[value] = math::Color{static_cast<float>(value) / 255.0F, 0.0F, 0.0F, 1.0F}.getLinear().r;
    }

    const std::span<const std::uint8_t> pixels = image.getPixels();
    std::vector<float> light(pixels.size());
    for (std::size_t pixel = 0; pixel < pixels.size(); pixel += 4) {
        const float divisor = static_cast<float>(pixels[pixel + 3]) / 255.0F;
        const float scale = divisor > 0.0F ? 1.0F / divisor : 0.0F;
        light[pixel] = linear[pixels[pixel]] * scale;
        light[pixel + 1] = linear[pixels[pixel + 1]] * scale;
        light[pixel + 2] = linear[pixels[pixel + 2]] * scale;
        light[pixel + 3] = 1.0F;
    }

    return light;
}

} // namespace haylen::graphics3d
