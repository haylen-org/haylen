#include "haylen/math/Voronoi2D.hpp"

#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/math/Delaunay2D.hpp"
#include "haylen/math/Geometry2D.hpp"

namespace haylen::math {

// Each cell is the rectangle cut by the bisector with every Delaunay neighbor, because only neighbors in the triangulation share an edge of the diagram.
Voronoi2D::Voronoi2D(std::vector<Vec2> sites, const Rect2D& area) {
    if (!std::isfinite(area.getLeft()) || !std::isfinite(area.getTop()) || !std::isfinite(area.getRight()) || !std::isfinite(area.getBottom())) {
        throw std::invalid_argument("A Voronoi diagram needs a finite area.");
    }

    const Delaunay2D delaunay(std::move(sites));
    const std::vector<Vec2>& points = delaunay.getPoints();
    const std::vector<Vec2> corners{area.getMin(), {area.getRight(), area.getTop()}, area.getMax(), {area.getLeft(), area.getBottom()}};
    const bool single = delaunay.getHull().size() == 1;

    cells.resize(points.size());
    for (std::size_t index = 0; index < points.size(); ++index) {
        const std::vector<std::uint32_t>& neighbors = delaunay.getNeighbors()[index];
        if (neighbors.empty() && !(single && delaunay.getHull().front() == index)) {
            continue;
        }

        std::vector<Vec2> cell = corners;
        for (const std::uint32_t neighbor : neighbors) {
            cell = clip(cell, points[index], points[neighbor]);
            if (cell.empty()) {
                break;
            }
        }

        cells[index] = std::move(cell);
    }
}

std::vector<Vec2> Voronoi2D::clip(const std::vector<Vec2>& outline, Vec2 site, Vec2 other) {
    const Vec2 middle = (site + other) * 0.5F;
    const Vec2 normal = other - site;
    std::vector<Vec2> result;
    result.reserve(outline.size() + 1);

    for (std::size_t index = 0; index < outline.size(); ++index) {
        const Vec2 from = outline[index];
        const Vec2 to = outline[(index + 1) % outline.size()];
        const float fromSide = Vec2::dot(from - middle, normal);
        const float toSide = Vec2::dot(to - middle, normal);

        if (fromSide <= 0.0F) {
            result.push_back(from);
        }

        if ((fromSide <= 0.0F) != (toSide <= 0.0F)) {
            result.push_back(from + (to - from) * (fromSide / (fromSide - toSide)));
        }
    }

    return result.size() >= 3 ? result : std::vector<Vec2>{};
}

void Voronoi2D::requireIterations(int iterations) {
    if (iterations < 0 || iterations > kMaxRelaxIterations) {
        throw std::invalid_argument("A relaxation takes from 0 to " + std::to_string(kMaxRelaxIterations) + " iterations.");
    }
}

std::vector<Vec2> Voronoi2D::relax(std::vector<Vec2> sites, const Rect2D& area, int iterations) {
    requireIterations(iterations);
    for (int iteration = 0; iteration < iterations; ++iteration) {
        const Voronoi2D diagram(sites, area);
        for (std::size_t index = 0; index < sites.size(); ++index) {
            const std::vector<Vec2>& cell = diagram.getCells()[index];
            if (!cell.empty()) {
                sites[index] = Geometry2D::centroid(cell);
            }
        }
    }

    return sites;
}

} // namespace haylen::math
