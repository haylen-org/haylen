#pragma once

#include <vector>

#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics {

// What a `VectorImage` shows, such as the document of a file that a `VectorFormat` read or the color glyph of a font. It never changes once it is made, so any thread reads it, several at once, and the thread that lets the last handle go destroys it.
class VectorPicture {
  public:
    VectorPicture() = default;
    virtual ~VectorPicture() = default;

    VectorPicture(const VectorPicture&) = delete;
    VectorPicture& operator=(const VectorPicture&) = delete;

    // The size that the picture gives itself in its units.
    [[nodiscard]] virtual math::Vec2 getSize() const noexcept = 0;

    // Rasterizes the whole picture at a scale into straight RGBA pixels of the size that `VectorImage::getRasterSize` gives, which `VectorImage::rasterize` checked against `Image::kMaxSide` first, with the colors of the edges spread into the transparent pixels around them as `Image::bleed` spreads them.
    [[nodiscard]] virtual Image rasterize(float scale) const = 0;

    // Returns what each color of the picture shows, as `VectorImage::getAreas` describes, with curves that stray by at most the tolerance, which is above 0, or nothing for a picture that holds no outlines.
    [[nodiscard]] virtual std::vector<VectorImage::Area> getAreas(float tolerance) const = 0;
};

} // namespace haylen::graphics
