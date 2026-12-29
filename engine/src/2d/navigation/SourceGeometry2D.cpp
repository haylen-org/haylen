#include "haylen/2d/navigation/SourceGeometry2D.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/math/Geometry2D.hpp"

namespace haylen::navigation2d {

const SourceGeometry2D::BoxOptions SourceGeometry2D::kDefaultBoxOptions{};

SourceGeometry2D::SourceGeometry2D() : areas{std::string(kGround)} {}

std::uint8_t SourceGeometry2D::requireArea(std::string_view name) {
    if (name == kNone) {
        return kNoneArea;
    }

    for (std::size_t index = 0; index < areas.size(); ++index) {
        if (areas[index] == name) {
            return static_cast<std::uint8_t>(index + 1);
        }
    }

    if (name.empty()) {
        throw std::invalid_argument("The name of an area of a navigation mesh cannot be empty.");
    }
    if (areas.size() == kMaxAreas) {
        throw std::invalid_argument("A navigation mesh holds at most 63 areas besides \"none\", so the area \"" + std::string(name) + "\" does not fit.");
    }

    areas.emplace_back(name);
    return static_cast<std::uint8_t>(areas.size());
}

void SourceGeometry2D::requirePoint(math::Vec2 point) {
    if (!point.isFinite() || std::fabs(point.x) > kMaxCoordinate || std::fabs(point.y) > kMaxCoordinate) {
        throw std::invalid_argument("A point of the geometry of a navigation mesh must be finite and lie within 1e12 units of the origin.");
    }
}

void SourceGeometry2D::requireLink(const NavLink2D& link) {
    requirePoint(link.from);
    requirePoint(link.to);
    if (!std::isfinite(link.radius) || link.radius <= 0.0F) {
        throw std::invalid_argument("The radius of a link of a navigation mesh must be a finite number above zero.");
    }
}

void SourceGeometry2D::requireOutline(std::span<const math::Vec2> points) const {
    if (points.size() < 3) {
        throw std::invalid_argument("A polygon of the geometry of a navigation mesh needs at least three points.");
    }
    if (points.size() > kMaxPoints - pointCount) {
        throw std::invalid_argument("The geometry of a navigation mesh holds at most 16777216 points.");
    }

    for (const math::Vec2 point : points) {
        requirePoint(point);
    }
}

void SourceGeometry2D::add(std::vector<math::Vec2> points, std::uint8_t area) {
    const math::Rect2D outline = math::Geometry2D::bounds(points);
    bounds = polygons.empty() ? outline : bounds.merged(outline);
    pointCount += points.size();
    polygons.push_back({.points = std::move(points), .area = area});
}

void SourceGeometry2D::addPolygon(std::span<const math::Vec2> outline, std::string_view area) {
    requireOutline(outline);
    add(std::vector<math::Vec2>(outline.begin(), outline.end()), requireArea(area));
}

void SourceGeometry2D::addBox(math::Vec2 center, math::Vec2 halfExtents, const BoxOptions& options) {
    if (!halfExtents.isFinite() || !(halfExtents.x > 0.0F) || !(halfExtents.y > 0.0F) || !std::isfinite(options.rotation)) {
        throw std::invalid_argument("A box of the geometry of a navigation mesh needs half extents of finite numbers above zero and a finite rotation.");
    }

    std::vector<math::Vec2> corners;
    for (const math::Vec2 corner : {math::Vec2{-1.0F, -1.0F}, math::Vec2{1.0F, -1.0F}, math::Vec2{1.0F, 1.0F}, math::Vec2{-1.0F, 1.0F}}) {
        corners.push_back(center + (corner * halfExtents).rotated(options.rotation));
    }

    requireOutline(corners);
    add(std::move(corners), requireArea(options.area));
}

void SourceGeometry2D::addCircle(const math::Circle2D& circle, std::string_view area) {
    if (!std::isfinite(circle.radius) || circle.radius <= 0.0F) {
        throw std::invalid_argument("A circle of the geometry of a navigation mesh needs a radius that is a finite number above zero.");
    }

    std::vector<math::Vec2> points;
    const float step = std::numbers::pi_v<float> * 2.0F / static_cast<float>(kShapeSegments);
    for (std::size_t index = 0; index < kShapeSegments; ++index) {
        points.push_back(circle.center + math::Vec2::fromAngle(step * static_cast<float>(index), circle.radius));
    }

    requireOutline(points);
    add(std::move(points), requireArea(area));
}

void SourceGeometry2D::addLink(const NavLink2D& link) {
    requireLink(link);
    requireArea(link.area);
    links.push_back(link);
}

SourceGeometry2D SourceGeometry2D::fromLists(const Lists& lists) {
    SourceGeometry2D geometry;
    for (const std::string& area : lists.areas) {
        geometry.requireArea(area);
    }
    if (!std::ranges::equal(geometry.areas, lists.areas)) {
        throw std::invalid_argument("The areas of the geometry of a navigation mesh list each name once, with \"ground\" first and without \"none\".");
    }

    if (lists.points.size() % 2 != 0) {
        throw std::invalid_argument("The points of the geometry of a navigation mesh need two numbers each.");
    }
    if (lists.polygonAreas.size() != lists.polygons.size()) {
        throw std::invalid_argument("The geometry of a navigation mesh needs one area for each polygon.");
    }

    const std::size_t pointTotal = lists.points.size() / 2;
    std::size_t first = 0;
    for (std::size_t polygon = 0; polygon < lists.polygons.size(); ++polygon) {
        const std::size_t count = lists.polygons[polygon];
        if (count > pointTotal - first) {
            throw std::invalid_argument("Polygon " + std::to_string(polygon + 1) + " of the geometry of a navigation mesh names " + std::to_string(count) + " points, but only " + std::to_string(pointTotal - first) + " points follow the polygons before it.");
        }

        const std::uint32_t area = lists.polygonAreas[polygon];
        if (area > geometry.areas.size()) {
            throw std::invalid_argument("Polygon " + std::to_string(polygon + 1) + " of the geometry of a navigation mesh names area " + std::to_string(area) + ", but the geometry holds " + std::to_string(geometry.areas.size()) + " areas besides \"none\".");
        }

        std::vector<math::Vec2> outline;
        outline.reserve(count);
        for (std::size_t point = first; point < first + count; ++point) {
            outline.push_back({lists.points[point * 2], lists.points[point * 2 + 1]});
        }

        first += count;
        geometry.requireOutline(outline);
        geometry.add(std::move(outline), static_cast<std::uint8_t>(area));
    }
    if (first != pointTotal) {
        throw std::invalid_argument("The polygons of the geometry of a navigation mesh use " + std::to_string(first) + " of its " + std::to_string(pointTotal) + " points.");
    }

    // A link that names an area that the lists lack would add it, so the areas must stay as they came.
    for (const NavLink2D& link : lists.links) {
        geometry.addLink(link);
    }
    if (geometry.areas.size() != lists.areas.size()) {
        throw std::invalid_argument("A link of the geometry of a navigation mesh names an area that the areas of the geometry do not list.");
    }

    return geometry;
}

} // namespace haylen::navigation2d
