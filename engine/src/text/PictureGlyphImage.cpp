#include "text/PictureGlyphImage.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/VectorImage.hpp"

namespace haylen::text {

PictureGlyphImage::PictureGlyphImage(Blob picture, math::Vec2 boxSize) : png(std::move(picture)), size(boxSize) {}

// A picture much larger than its raster halves first, so every pixel of it counts.
graphics::Image PictureGlyphImage::rasterize(float scale) const {
    const auto [width, height] = graphics::VectorImage::getRasterSize(getSize(), scale);
    unsigned int length = 0;
    const char* bytes = hb_blob_get_data(png.get(), &length);
    graphics::Image picture = graphics::Image::decode(std::span(reinterpret_cast<const std::uint8_t*>(bytes), length), kMaxSide);
    while (picture.getWidth() >= width * 2 && picture.getHeight() >= height * 2) {
        picture = picture.halved();
    }

    graphics::Image raster = resample(picture, width, height);
    raster.bleed();
    return raster;
}

graphics::Image PictureGlyphImage::resample(const graphics::Image& picture, int width, int height) {
    const std::span<const std::uint8_t> from = picture.getPixels();
    const float stepX = static_cast<float>(picture.getWidth()) / static_cast<float>(width);
    const float stepY = static_cast<float>(picture.getHeight()) / static_cast<float>(height);
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4U);
    std::size_t target = 0;
    for (int y = 0; y < height; ++y) {
        const float across = std::clamp((static_cast<float>(y) + 0.5F) * stepY - 0.5F, 0.0F, static_cast<float>(picture.getHeight() - 1));
        const int top = static_cast<int>(across);
        const int bottom = std::min(top + 1, picture.getHeight() - 1);
        const float down = across - static_cast<float>(top);
        for (int x = 0; x < width; ++x, target += 4) {
            const float along = std::clamp((static_cast<float>(x) + 0.5F) * stepX - 0.5F, 0.0F, static_cast<float>(picture.getWidth() - 1));
            const int left = static_cast<int>(along);
            const int right = std::min(left + 1, picture.getWidth() - 1);
            const float side = along - static_cast<float>(left);

            struct Corner {
                int x;
                int y;
                float share;
            };

            const std::array<Corner, 4> corners{{{left, top, (1.0F - side) * (1.0F - down)}, {right, top, side * (1.0F - down)}, {left, bottom, (1.0F - side) * down}, {right, bottom, side * down}}};
            std::array<float, 3> color{};
            float alpha = 0.0F;
            for (const Corner& corner : corners) {
                const std::size_t source = (static_cast<std::size_t>(corner.y) * static_cast<std::size_t>(picture.getWidth()) + static_cast<std::size_t>(corner.x)) * 4U;
                const float weight = corner.share * static_cast<float>(from[source + 3]);
                alpha += weight;
                for (std::size_t channel = 0; channel < color.size(); ++channel) {
                    color[channel] += weight * static_cast<float>(from[source + channel]);
                }
            }

            if (alpha <= 0.0F) {
                continue;
            }

            for (std::size_t channel = 0; channel < color.size(); ++channel) {
                pixels[target + channel] = static_cast<std::uint8_t>(std::lround(color[channel] / alpha));
            }

            pixels[target + 3] = static_cast<std::uint8_t>(std::lround(alpha));
        }
    }

    return {width, height, std::move(pixels)};
}

// A picture paints pixels alone.
std::vector<graphics::VectorImage::Area> PictureGlyphImage::getAreas(float) const {
    return {};
}

} // namespace haylen::text
