#include "haylen/math/PolygonSampler2D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::math {

// Sampling picks a triangle by its share of the area, so the shape is split into triangles once.
PolygonSampler2D::PolygonSampler2D(std::span<const std::vector<Vec2>> outlines) : shape(Polygon2D::unite(outlines)) {
    for (const std::vector<Vec2>& triangle : Polygon2D::decompose(shape, 3)) {
        area += std::fabs(Geometry2D::signedArea(triangle));
        triangles.push_back({triangle[0], triangle[1], triangle[2]});
        cumulativeAreas.push_back(area);
    }

    if (triangles.empty()) {
        throw std::invalid_argument("A polygon needs an outline with an area.");
    }

    std::vector<Vec2> corners;
    for (const std::vector<Vec2>& outline : shape) {
        corners.insert(corners.end(), outline.begin(), outline.end());
    }

    bounds = Geometry2D::bounds(corners);
}

// Normalized outlines never cross, so a point inside an odd number of them is inside the shape.
bool PolygonSampler2D::contains(Vec2 point) const noexcept {
    bool inside = false;
    for (const std::vector<Vec2>& outline : shape) {
        if (Geometry2D::contains(outline, point)) {
            inside = !inside;
        }
    }

    return inside;
}

Vec2 PolygonSampler2D::getRandomPoint(Random& random) const noexcept {
    const float target = random.range(0.0F, area);
    const auto found = std::upper_bound(cumulativeAreas.begin(), cumulativeAreas.end(), target);
    const auto index = std::min(static_cast<std::size_t>(found - cumulativeAreas.begin()), triangles.size() - 1);
    const std::array<Vec2, 3>& triangle = triangles[index];

    // The square root spreads points evenly over the triangle instead of crowding its first corner.
    const float spread = std::sqrt(random.nextFloat());
    const float along = random.nextFloat();
    return triangle[0] * (1.0F - spread) + triangle[1] * (spread * (1.0F - along)) + triangle[2] * (spread * along);
}

} // namespace haylen::math
