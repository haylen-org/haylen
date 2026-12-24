#include "haylen/2d/procedural/Region2D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "haylen/2d/tiled/Object2D.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural2d {

Region2D Region2D::rect(const math::Rect2D& value) {
    Region2D region;
    region.kind = Kind::Rect;
    region.bounds = value;
    region.area = std::max(0.0F, value.getArea());
    return region;
}

Region2D Region2D::circle(math::Vec2 middle, float radius) {
    return ring(middle, 0.0F, radius);
}

Region2D Region2D::ring(math::Vec2 middle, float inner, float outer) {
    if (!(inner >= 0.0F && inner <= outer)) {
        throw std::invalid_argument("A ring needs an inner radius between zero and its outer radius.");
    }

    Region2D region;
    region.kind = inner > 0.0F ? Kind::Ring : Kind::Circle;
    region.center = middle;
    region.innerRadius = inner;
    region.outerRadius = outer;
    region.bounds = math::Circle2D{middle, outer}.getBounds();
    region.area = math::Math::kPi * (outer * outer - inner * inner);
    return region;
}

Region2D Region2D::polygon(std::span<const std::vector<math::Vec2>> outlines) {
    Region2D region;
    region.kind = Kind::Polygon;
    region.polygonSampler.emplace(outlines);
    region.area = region.polygonSampler->getArea();
    region.bounds = region.polygonSampler->getBounds();
    return region;
}

Region2D Region2D::fromObject(const tiled::Object2D& object) {
    const float width = object.size.x;
    const float height = object.size.y;
    std::vector<math::Vec2> outline;

    switch (object.shape) {
    case tiled::Object2D::Shape::Rectangle:
        if (object.rotation == 0.0F) {
            return rect({object.position.x, object.position.y, width, height});
        }

        outline = {{0.0F, 0.0F}, {width, 0.0F}, {width, height}, {0.0F, height}};
        break;
    case tiled::Object2D::Shape::Ellipse:
        if (object.rotation == 0.0F && width == height) {
            return circle(object.position + math::Vec2{width, height} * 0.5F, width * 0.5F);
        }

        for (int segment = 0; segment < kEllipseSegments; ++segment) {
            const float angle = math::Math::kTau * static_cast<float>(segment) / static_cast<float>(kEllipseSegments);
            outline.push_back({width * 0.5F * (1.0F + math::Math::cos(angle)), height * 0.5F * (1.0F + math::Math::sin(angle))});
        }

        break;
    case tiled::Object2D::Shape::Polygon:
        outline = object.points;
        break;
    default:
        throw std::invalid_argument("Only rectangle, ellipse and polygon objects have an area.");
    }

    // Tiled rotates objects around their position.
    for (math::Vec2& point : outline) {
        point = object.position + point.rotated(object.rotation);
    }

    const std::vector<std::vector<math::Vec2>> outlines{std::move(outline)};
    return polygon(outlines);
}

bool Region2D::contains(math::Vec2 point) const noexcept {
    switch (kind) {
    case Kind::Rect:
        return bounds.contains(point);
    case Kind::Circle:
    case Kind::Ring: {
        const float distanceSquared = math::Vec2::distanceSquared(point, center);
        return distanceSquared <= outerRadius * outerRadius && distanceSquared >= innerRadius * innerRadius;
    }
    case Kind::Polygon:
        break;
    }

    return polygonSampler->contains(point);
}

math::Vec2 Region2D::getRandomPoint(math::Random& random) const noexcept {
    switch (kind) {
    case Kind::Rect:
        return {random.range(bounds.getLeft(), bounds.getRight()), random.range(bounds.getTop(), bounds.getBottom())};
    case Kind::Circle:
    case Kind::Ring: {
        // The square root spreads points evenly over the area instead of crowding the center.
        const float inner = innerRadius * innerRadius;
        const float radius = std::sqrt(random.range(inner, outerRadius * outerRadius));
        return center + math::Vec2::fromAngle(random.range(0.0F, math::Math::kTau), radius);
    }
    case Kind::Polygon:
        break;
    }

    return polygonSampler->getRandomPoint(random);
}

} // namespace haylen::procedural2d
