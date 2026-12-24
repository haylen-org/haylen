#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/math/PolygonSampler2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::math {
class Random;
}

namespace haylen::tiled {
struct Object2D;
}

namespace haylen::procedural2d {

// An area to place things in: a rectangle, a circle, a ring or a polygon with optional holes. Random points are uniform over the area.
class Region2D final {
  public:
    enum class Kind : std::uint8_t {
        Rect,
        Circle,
        Ring,
        Polygon,
    };

    [[nodiscard]] static Region2D rect(const math::Rect2D& value);
    [[nodiscard]] static Region2D circle(math::Vec2 middle, float radius);
    // Throws `std::invalid_argument` when the inner radius is negative or larger than the outer one.
    [[nodiscard]] static Region2D ring(math::Vec2 middle, float inner, float outer);
    // Takes outlines as `math::Polygon2D` does, where an outline wound opposite to the one around it is a hole. Throws `std::invalid_argument` when the outlines enclose no area.
    [[nodiscard]] static Region2D polygon(std::span<const std::vector<math::Vec2>> outlines);
    // Turns a rectangle, ellipse or polygon object of a Tiled map into its area in map pixels, rotation included. Throws `std::invalid_argument` for other shapes.
    [[nodiscard]] static Region2D fromObject(const tiled::Object2D& object);

    [[nodiscard]] Kind getKind() const noexcept {
        return kind;
    }
    [[nodiscard]] float getArea() const noexcept {
        return area;
    }
    [[nodiscard]] math::Rect2D getBounds() const noexcept {
        return bounds;
    }

    [[nodiscard]] bool contains(math::Vec2 point) const noexcept;
    [[nodiscard]] math::Vec2 getRandomPoint(math::Random& random) const noexcept;

  private:
    static constexpr int kEllipseSegments = 48;

    Region2D() = default;

    Kind kind = Kind::Rect;
    math::Rect2D bounds{};
    float area = 0.0F;
    math::Vec2 center{};
    float innerRadius = 0.0F;
    float outerRadius = 0.0F;
    std::optional<math::PolygonSampler2D> polygonSampler;
};

} // namespace haylen::procedural2d
