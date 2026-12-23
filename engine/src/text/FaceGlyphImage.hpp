#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "graphics/VectorImageResource.hpp"
#include "haylen/text/FontFace.hpp"

namespace haylen::text {

// The colors of one glyph of a font format with faces of its own as a vector image, which the face paints at each size that the glyph draws at. The image is the box of the glyph at the native size of the font, and the face it holds stays after the font while rasterizers on any thread paint with it.
class FaceGlyphImage final : public graphics::VectorImageResource {
  public:
    FaceGlyphImage(std::shared_ptr<const FontFace> source, std::uint32_t glyphIndex, math::Vec2 boxSize);

    [[nodiscard]] graphics::Image rasterize(float scale) const override;
    [[nodiscard]] std::vector<graphics::VectorImage::Area> getAreas(float tolerance) const override;

  private:
    std::shared_ptr<const FontFace> face;
    std::uint32_t glyph;
};

} // namespace haylen::text
