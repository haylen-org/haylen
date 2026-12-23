#include "model/TextureLevels.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "haylen/math/Color.hpp"
#include "math/HalfFloat.hpp"

namespace haylen::tools::model {

TextureLevels TextureLevels::fromImage(const graphics::Image& image, bool srgb) {
    const std::span<const std::uint8_t> bytes = image.getPixels();
    Level level{.width = image.getWidth(), .height = image.getHeight(), .values = std::vector<float>(bytes.size())};
    for (std::size_t pixel = 0; pixel + 3 < bytes.size(); pixel += 4) {
        const math::Color encoded = math::Color::fromRgba8(bytes[pixel], bytes[pixel + 1], bytes[pixel + 2], bytes[pixel + 3]);
        const math::Color color = srgb ? encoded.getLinear() : encoded;
        level.values[pixel] = color.r;
        level.values[pixel + 1] = color.g;
        level.values[pixel + 2] = color.b;
        level.values[pixel + 3] = color.a;
    }

    return {std::move(level), false, srgb};
}

TextureLevels TextureLevels::fromLight(graphics::HdrImage image) {
    const int width = image.getWidth();
    const int height = image.getHeight();
    return {{.width = width, .height = height, .values = std::move(image).takeLight()}, true, false};
}

void TextureLevels::shrink(int maxSize, bool mipmaps, bool normalMap) {
    if (normalMap) {
        normalize(levels.front().values);
    }

    while (std::max(levels.front().width, levels.front().height) > maxSize) {
        levels.front() = halve(levels.front(), normalMap);
    }

    while (mipmaps && (levels.back().width > 1 || levels.back().height > 1)) {
        levels.push_back(halve(levels.back(), normalMap));
    }
}

std::vector<std::uint8_t> TextureLevels::toBytes(std::size_t level) const {
    const std::vector<float>& values = levels[level].values;
    std::vector<std::uint8_t> bytes(values.size());
    for (std::size_t pixel = 0; pixel + 3 < values.size(); pixel += 4) {
        const math::Color linear{values[pixel], values[pixel + 1], values[pixel + 2], values[pixel + 3]};
        const math::Color color = srgb ? math::Color::fromLinear(linear) : linear;
        const std::array channels{color.r, color.g, color.b, color.a};
        for (std::size_t channel = 0; channel < channels.size(); ++channel) {
            bytes[pixel + channel] = static_cast<std::uint8_t>(std::lround(std::clamp(channels[channel], 0.0F, 1.0F) * 255.0F));
        }
    }

    return bytes;
}

std::vector<std::uint16_t> TextureLevels::toHalves(std::size_t level, float lowest) const {
    const std::vector<float>& values = levels[level].values;
    std::vector<std::uint16_t> halves(values.size());
    for (std::size_t index = 0; index < values.size(); ++index) {
        halves[index] = math::HalfFloat::fromFloat(std::clamp(values[index], lowest, math::HalfFloat::kLargest));
    }

    return halves;
}

TextureLevels::Level TextureLevels::halve(const Level& level, bool normalMap) {
    Level smaller{.width = std::max(1, level.width / 2), .height = std::max(1, level.height / 2), .values = graphics::HdrImage::halve(level.values, level.width, level.height)};
    if (normalMap) {
        normalize(smaller.values);
    }

    return smaller;
}

// A normal map keeps each direction in its red, green and blue from 0 to 1 for -1 to 1, which an average shortens, so each one takes a length of 1 again, and a direction that averaged to nothing points out of the surface.
void TextureLevels::normalize(std::span<float> values) noexcept {
    for (std::size_t pixel = 0; pixel + 3 < values.size(); pixel += 4) {
        const float x = values[pixel] * 2.0F - 1.0F;
        const float y = values[pixel + 1] * 2.0F - 1.0F;
        const float z = values[pixel + 2] * 2.0F - 1.0F;
        const float length = std::sqrt(x * x + y * y + z * z);
        if (length < 1.0e-6F) {
            values[pixel] = 0.5F;
            values[pixel + 1] = 0.5F;
            values[pixel + 2] = 1.0F;
            continue;
        }

        values[pixel] = x / length * 0.5F + 0.5F;
        values[pixel + 1] = y / length * 0.5F + 0.5F;
        values[pixel + 2] = z / length * 0.5F + 0.5F;
    }
}

} // namespace haylen::tools::model
