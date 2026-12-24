#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "haylen/graphics/VectorImage.hpp"
#include "haylen/graphics/VectorPicture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Vec2.hpp"

struct NSVGimage;
struct NSVGpaint;
struct NSVGpath;
struct NSVGshape;

namespace haylen::graphics {

// An SVG document read into the curves of nanosvg, whose size is its view box, its width and height, or the extent of what it draws.
class SvgDocument final : public VectorPicture {
  public:
    SvgDocument(std::unique_ptr<NSVGimage, void (*)(NSVGimage*)> parsed, math::Vec2 documentSize) noexcept;

    [[nodiscard]] math::Vec2 getSize() const noexcept override {
        return size;
    }
    [[nodiscard]] Image rasterize(float scale) const override;
    [[nodiscard]] std::vector<VectorImage::Area> getAreas(float tolerance) const override;

  private:
    // The units of the longer side of the document while its areas are cut, which keeps the grid of the cuts far finer than what an eye sees.
    static constexpr float kCuttingSize = 4096.0F;

    [[nodiscard]] static math::Color readPaint(const NSVGpaint& paint, float opacity) noexcept;
    [[nodiscard]] static math::Color readColor(std::uint32_t packed) noexcept;
    [[nodiscard]] static std::vector<math::Vec2> readPath(const NSVGpath& path, float zoom, float tolerance);
    [[nodiscard]] static std::vector<math::Polygon2D::Outline> fill(const NSVGshape& shape, float zoom, float tolerance);
    [[nodiscard]] static std::vector<math::Polygon2D::Outline> stroke(const NSVGshape& shape, float zoom, float tolerance);

    // Appends the dashes of a line, whose lengths and offset the shape holds in the units of the document.
    static void appendDashes(const std::vector<math::Vec2>& line, const NSVGshape& shape, float zoom, std::vector<math::Polygon2D::Outline>& dashes);

    std::unique_ptr<NSVGimage, void (*)(NSVGimage*)> document;
    math::Vec2 size;
};

} // namespace haylen::graphics
