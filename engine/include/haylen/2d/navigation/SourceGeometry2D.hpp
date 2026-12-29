#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/navigation/NavLink2D.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d {

// The world that a navigation mesh of 2D builds from: polygons that each name their area, such as the floor of a level as `ground`, a road or water, with links across gaps, in the units of the world. Polygons paint their areas in the order they are added, so a later polygon wins where two overlap, and the area `none` cuts a hole, such as a wall or a pillar. The area `ground` is the default, and the other names take the next free area as they first appear, so a mesh holds up to 63 areas besides `none`.
class SourceGeometry2D final {
  public:
    // An outline in either winding, which may cross itself or the outlines of other polygons, with the area it paints.
    struct Polygon {
        std::vector<math::Vec2> points;
        std::uint8_t area = 1;

        friend bool operator==(const Polygon&, const Polygon&) = default;
    };

    static constexpr std::string_view kGround = "ground";
    static constexpr std::string_view kNone = "none";
    static constexpr std::uint8_t kNoneArea = 0;
    static constexpr std::uint8_t kGroundArea = 1;
    static constexpr std::size_t kMaxAreas = 63;
    static constexpr std::size_t kMaxPoints = std::size_t{1} << 24U;
    static constexpr std::size_t kShapeSegments = 16;

    // The farthest a point lies from the origin on each axis, so the squares of the distances of a mesh stay within floats.
    static constexpr float kMaxCoordinate = 1.0e12F;

    // How a box turns around its center, in radians, and the area of its ground.
    struct BoxOptions {
        float rotation = 0.0F;
        std::string_view area = kGround;
    };

    SourceGeometry2D();

    // Throws `std::invalid_argument` for an outline of fewer than three points or with a point that is not finite or lies too far away.
    void addPolygon(std::span<const math::Vec2> outline, std::string_view area = kGround);

    // These add a box around its center with its half extents, and a circle as a polygon of 16 sides around it.
    void addBox(math::Vec2 center, math::Vec2 halfExtents, const BoxOptions& options = kDefaultBoxOptions);
    void addCircle(const math::Circle2D& circle, std::string_view area = kGround);

    void addLink(const NavLink2D& link);

    // Throws `std::invalid_argument` for a link whose ends are not finite or lie too far away, or whose radius is not a finite number above zero, which a mesh checks for its links too.
    static void requireLink(const NavLink2D& link);

    // Returns the area of a name, adding the name when it is new. Throws `std::invalid_argument` past the areas a mesh holds.
    std::uint8_t requireArea(std::string_view name);

    // The names of the areas from area 1 on, where `ground` comes first.
    [[nodiscard]] const std::vector<std::string>& getAreas() const noexcept {
        return areas;
    }
    [[nodiscard]] const math::Rect2D& getBounds() const noexcept {
        return bounds;
    }
    [[nodiscard]] bool isEmpty() const noexcept {
        return polygons.empty();
    }
    [[nodiscard]] const std::vector<Polygon>& getPolygons() const noexcept {
        return polygons;
    }
    [[nodiscard]] const std::vector<NavLink2D>& getLinks() const noexcept {
        return links;
    }

    // The geometry as its getters list it, with the points of the polygons one after the other, two numbers each, such as the geometry that a backend of a plugin receives.
    struct Lists {
        std::span<const std::string> areas;
        std::span<const float> points;
        std::span<const std::uint32_t> polygons;
        std::span<const std::uint32_t> polygonAreas;
        std::span<const NavLink2D> links;
    };

    // Throws `std::invalid_argument` for lists that do not fit together, such as a polygon that names more points or another area than the lists hold.
    [[nodiscard]] static SourceGeometry2D fromLists(const Lists& lists);

  private:
    static const BoxOptions kDefaultBoxOptions;

    static void requirePoint(math::Vec2 point);

    // Throws `std::invalid_argument` for an outline that the geometry cannot add, before anything of it is kept.
    void requireOutline(std::span<const math::Vec2> points) const;
    void add(std::vector<math::Vec2> points, std::uint8_t area);

    std::vector<std::string> areas;
    std::vector<Polygon> polygons;
    std::vector<NavLink2D> links;
    std::size_t pointCount = 0;
    math::Rect2D bounds;
};

} // namespace haylen::navigation2d
