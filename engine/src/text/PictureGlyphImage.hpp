#pragma once

#include <memory>
#include <vector>

#include <hb.h>

#include "haylen/graphics/VectorPicture.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::text {

// One glyph that a font keeps as a PNG picture, such as the emoji of the systems, as a vector image. The image is the box of the glyph at the native size of the font, and the bytes of the picture it holds keep the font file alive while rasterizers on any thread decode them.
class PictureGlyphImage final : public graphics::VectorPicture {
  public:
    using Blob = std::unique_ptr<hb_blob_t, decltype(&hb_blob_destroy)>;

    PictureGlyphImage(Blob picture, math::Vec2 boxSize);

    [[nodiscard]] math::Vec2 getSize() const noexcept override {
        return size;
    }

    // Decodes the picture and scales it to the raster. Throws `std::runtime_error` for a picture that does not decode.
    [[nodiscard]] graphics::Image rasterize(float scale) const override;
    [[nodiscard]] std::vector<graphics::VectorImage::Area> getAreas(float tolerance) const override;

  private:
    // The longest side of a picture that a glyph decodes, well beyond the largest strike of the fonts of the systems, so a font from anywhere never asks for the memory of a poster.
    static constexpr int kMaxSide = 1024;

    // Blends the four pixels around each point of the raster by their alpha.
    [[nodiscard]] static graphics::Image resample(const graphics::Image& picture, int width, int height);

    Blob png;
    math::Vec2 size;
};

} // namespace haylen::text
