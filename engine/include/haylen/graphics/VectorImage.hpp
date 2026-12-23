#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include "haylen/graphics/Image.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics {

class VectorImageResource;

// Shared handle to a vector image: an SVG document with its paths and basic shapes, their fills and strokes, line joins, caps and dashes, linear and radial gradients, transforms, groups, opacity and the view box, or the color glyph of a font that `text::Font::Glyph` holds. The color `currentColor` of a document paints white, so the color of a draw tints the parts that use it. It rasterizes at any scale on any thread.
class VectorImage final {
  public:
    // The part of the image that one color shows, as outlines and holes in the units of the image with y pointing down.
    struct Area {
        math::Color color = math::Color::white();
        std::vector<std::vector<math::Vec2>> outlines{};
    };

    VectorImage() = default;
    explicit VectorImage(std::shared_ptr<VectorImageResource> value) noexcept : resource(std::move(value)) {}

    // Reads an SVG document, whose size is its view box, its width and height, or the extent of what it draws. Throws `std::invalid_argument` when the bytes are not an SVG document or it has no size.
    [[nodiscard]] static VectorImage parse(std::span<const std::uint8_t> bytes);

    [[nodiscard]] bool isValid() const noexcept {
        return resource != nullptr;
    }

    // The size the document gives itself in its units, which a draw without a size of its own takes.
    [[nodiscard]] math::Vec2 getSize() const;

    // Identifies the image for as long as it lives, which keys its rasters.
    [[nodiscard]] std::uint32_t getId() const;

    // Returns the size in pixels of the raster at a scale, which covers the whole image.
    [[nodiscard]] static std::pair<int, int> getRasterSize(math::Vec2 size, float scale) noexcept;

    // Rasterizes the whole image at a scale into straight RGBA pixels of the size `getRasterSize` gives, with the colors of the edges spread into the transparent pixels around them so filtering never darkens them. Safe on any thread. Throws `std::invalid_argument` when a side of the raster would be longer than `Image::kMaxSide`.
    [[nodiscard]] Image rasterize(float scale) const;

    // Returns what each color of an SVG document shows, such as for a 3D mesh that raises a logo or a body of physics in its shape: the fills and the strokes with their joins, caps and dashes, inside the size of the image, each cut where a later one lies over it, so no two areas overlap. A gradient takes its mean color. The curves stray from the document by at most the tolerance in its units, or by a thousandth of its longer side for 0. The color glyph of a font has no areas. Safe on any thread. Throws `std::invalid_argument` for a tolerance that is negative or not finite.
    [[nodiscard]] std::vector<Area> getAreas(float tolerance = 0.0F) const;

    [[nodiscard]] const std::shared_ptr<VectorImageResource>& getResource() const noexcept {
        return resource;
    }
    [[nodiscard]] bool operator==(const VectorImage& other) const noexcept {
        return resource == other.resource;
    }

  private:
    std::shared_ptr<VectorImageResource> resource;
};

} // namespace haylen::graphics
