#include "haylen/2d/navigation/SourceGeometry2D.hpp"

#include <cmath>
#include <numbers>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/math/Geometry2D.hpp"

namespace haylen::navigation2d {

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
    requirePoint(link.start);
    requirePoint(link.end);
    if (!std::isfinite(link.radius) || link.radius <= 0.0F) {
        throw std::invalid_argument("The radius of a link of a navigation mesh must be a finite number above zero.");
    }
}

void SourceGeometry2D::add(std::vector<math::Vec2> points, std::uint8_t area) {
    if (points.size() < 3) {
        throw std::invalid_argument("A polygon of the geometry of a navigation mesh needs at least three points.");
    }
    if (points.size() > kMaxPoints - pointCount) {
        throw std::invalid_argument("The geometry of a navigation mesh holds at most 16777216 points.");
    }

    for (const math::Vec2 point : points) {
        requirePoint(point);
    }

    const math::Rect2D outline = math::Geometry2D::bounds(points);
    bounds = polygons.empty() ? outline : bounds.merged(outline);
    pointCount += points.size();
    polygons.push_back({.points = std::move(points), .area = area});
}

void SourceGeometry2D::addPolygon(std::span<const math::Vec2> outline, std::string_view area) {
    const std::uint8_t areaId = requireArea(area);
    add(std::vector<math::Vec2>(outline.begin(), outline.end()), areaId);
}

void SourceGeometry2D::addBox(math::Vec2 center, math::Vec2 halfExtents, float rotation, std::string_view area) {
    if (!halfExtents.isFinite() || !(halfExtents.x > 0.0F) || !(halfExtents.y > 0.0F) || !std::isfinite(rotation)) {
        throw std::invalid_argument("A box of the geometry of a navigation mesh needs half extents of finite numbers above zero and a finite rotation.");
    }

    const std::uint8_t areaId = requireArea(area);
    std::vector<math::Vec2> corners;
    for (const math::Vec2 corner : {math::Vec2{-1.0F, -1.0F}, math::Vec2{1.0F, -1.0F}, math::Vec2{1.0F, 1.0F}, math::Vec2{-1.0F, 1.0F}}) {
        corners.push_back(center + (corner * halfExtents).rotated(rotation));
    }

    add(std::move(corners), areaId);
}

void SourceGeometry2D::addCircle(const math::Circle2D& circle, std::string_view area) {
    if (!std::isfinite(circle.radius) || circle.radius <= 0.0F) {
        throw std::invalid_argument("A circle of the geometry of a navigation mesh needs a radius that is a finite number above zero.");
    }

    const std::uint8_t areaId = requireArea(area);
    std::vector<math::Vec2> points;
    const float step = std::numbers::pi_v<float> * 2.0F / static_cast<float>(kShapeSegments);
    for (std::size_t index = 0; index < kShapeSegments; ++index) {
        points.push_back(circle.center + math::Vec2::fromAngle(step * static_cast<float>(index), circle.radius));
    }

    add(std::move(points), areaId);
}

void SourceGeometry2D::addLink(const NavLink2D& link) {
    requireLink(link);
    requireArea(link.area);
    links.push_back(link);
}

} // namespace haylen::navigation2d
