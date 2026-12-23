#include "text/FaceGlyphImage.hpp"

#include <cstddef>
#include <utility>
#include <vector>

#include "haylen/graphics/VectorImage.hpp"

namespace haylen::text {

FaceGlyphImage::FaceGlyphImage(std::shared_ptr<const FontFace> source, std::uint32_t glyphIndex, math::Vec2 boxSize) : VectorImageResource(boxSize), face(std::move(source)), glyph(glyphIndex) {}

graphics::Image FaceGlyphImage::rasterize(float scale) const {
    const auto [width, height] = graphics::VectorImage::getRasterSize(getSize(), scale);
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4U);
    face->paint(glyph, width, height, pixels);

    graphics::Image image(width, height, std::move(pixels));
    image.bleed();
    return image;
}

std::vector<graphics::VectorImage::Area> FaceGlyphImage::getAreas(float) const {
    return {};
}

} // namespace haylen::text
