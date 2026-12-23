#include "3d/procedural/TexturePicture3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>

#include "haylen/graphics/Image.hpp"
#include "haylen/math/ColorSpace.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::procedural3d {

TexturePicture3D::TexturePicture3D(graphics::Image pixels) : image(std::move(pixels)) {
    image.buildMipmaps();
}

void TexturePicture3D::sample(std::span<const Texel> coordinates, const Sampling& sampling, std::span<const Texel> outside, std::span<Texel> result) const noexcept {
    const graphics::Image& level = sampling.filter == Filter::Closest ? image : pickLevel(coordinates);
    for (std::size_t texel = 0; texel < result.size(); ++texel) {
        const Texel& place = coordinates[coordinates.size() == 1 ? 0 : texel];
        result[texel] = sampleLevel(level, {place[0], place[1]}, sampling, outside[outside.size() == 1 ? 0 : texel]);
    }
}

// The smallest step between two neighbors tells how much smaller the image shows, since a graph that repeats an image jumps back where it starts again.
const graphics::Image& TexturePicture3D::pickLevel(std::span<const Texel> coordinates) const noexcept {
    const auto width = static_cast<float>(image.getWidth());
    const auto height = static_cast<float>(image.getHeight());
    float smallest = std::numeric_limits<float>::max();
    for (std::size_t texel = 1; texel < coordinates.size(); ++texel) {
        const Texel& from = coordinates[texel - 1];
        const Texel& to = coordinates[texel];
        const float step = std::max(std::abs(to[0] - from[0]) * width, std::abs(to[1] - from[1]) * height);
        smallest = step > 0.0F ? std::min(smallest, step) : smallest;
    }

    const std::span<const graphics::Image> smaller = image.getMipmaps();
    const graphics::Image* level = &image;
    for (std::size_t next = 0; next < smaller.size() && smallest >= 2.0F && smallest < std::numeric_limits<float>::max(); ++next) {
        level = &smaller[next];
        smallest *= 0.5F;
    }

    return *level;
}

TexturePicture3D::Texel TexturePicture3D::sampleLevel(const graphics::Image& level, math::Vec2 place, const Sampling& sampling, const Texel& outside) noexcept {
    const float across = place.x * static_cast<float>(level.getWidth());
    const float down = place.y * static_cast<float>(level.getHeight());

    // Coordinates that no pixel of any repeat answers, such as the result of a division by zero, show what lies past the edge.
    constexpr float kFarthest = 1e9F;
    if (!(std::abs(across) < kFarthest && std::abs(down) < kFarthest)) {
        return outside;
    }

    if (sampling.filter == Filter::Closest) {
        return readPixel(level, static_cast<int>(std::floor(across)), static_cast<int>(std::floor(down)), sampling, outside);
    }

    const float left = std::floor(across - 0.5F);
    const float top = std::floor(down - 0.5F);
    const int x = static_cast<int>(left);
    const int y = static_cast<int>(top);
    const float shareAcross = across - 0.5F - left;
    const float shareDown = down - 0.5F - top;
    const Texel topLeft = readPixel(level, x, y, sampling, outside);
    const Texel topRight = readPixel(level, x + 1, y, sampling, outside);
    const Texel bottomLeft = readPixel(level, x, y + 1, sampling, outside);
    const Texel bottomRight = readPixel(level, x + 1, y + 1, sampling, outside);
    Texel mixed{};
    for (std::size_t lane = 0; lane < mixed.size(); ++lane) {
        const float upper = topLeft[lane] + (topRight[lane] - topLeft[lane]) * shareAcross;
        const float lower = bottomLeft[lane] + (bottomRight[lane] - bottomLeft[lane]) * shareAcross;
        mixed[lane] = upper + (lower - upper) * shareDown;
    }

    return mixed;
}

TexturePicture3D::Texel TexturePicture3D::readPixel(const graphics::Image& level, int x, int y, const Sampling& sampling, const Texel& outside) noexcept {
    const int column = wrap(x, level.getWidth(), sampling.edgeU);
    const int row = wrap(y, level.getHeight(), sampling.edgeV);
    if (column < 0 || row < 0) {
        return outside;
    }

    const std::size_t first = (static_cast<std::size_t>(row) * static_cast<std::size_t>(level.getWidth()) + static_cast<std::size_t>(column)) * 4;
    const std::span<const std::uint8_t> pixel = level.getPixels().subspan(first, 4);
    const float alpha = static_cast<float>(pixel[3]) / 255.0F;
    if (sampling.isColor) {
        const std::array<float, 256>& lights = getLights();
        return {lights[pixel[0]], lights[pixel[1]], lights[pixel[2]], alpha};
    }

    return {static_cast<float>(pixel[0]) / 255.0F, static_cast<float>(pixel[1]) / 255.0F, static_cast<float>(pixel[2]) / 255.0F, alpha};
}

int TexturePicture3D::wrap(int pixel, int size, Edge edge) noexcept {
    switch (edge) {
    case Edge::Constant:
        return pixel >= 0 && pixel < size ? pixel : -1;
    case Edge::Clamp:
        return std::clamp(pixel, 0, size - 1);
    case Edge::Periodic:
        return (pixel % size + size) % size;
    case Edge::Mirror: {
        const int turn = size * 2;
        const int place = (pixel % turn + turn) % turn;
        return place < size ? place : turn - 1 - place;
    }
    }

    return -1;
}

const std::array<float, 256>& TexturePicture3D::getLights() noexcept {
    // clang-format off
    static const std::array<float, 256> kLights = [] {
        std::array<float, 256> lights{};
        for (std::size_t value = 0; value < lights.size(); ++value) {
            lights[value] = math::ColorSpace::decodeSrgb(static_cast<float>(value) / 255.0F);
        }

        return lights;
    }();
    // clang-format on
    return kLights;
}

} // namespace haylen::procedural3d
