#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

#include "haylen/math/Delaunay2D.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Voronoi2D.hpp"

namespace haylen::math {

class Voronoi2DTest : public ::testing::Test {
  protected:
    static std::vector<Vec2> randomPoints(std::size_t count, std::uint64_t seed) {
        Random random(seed);
        std::vector<Vec2> points;
        for (std::size_t index = 0; index < count; ++index) {
            points.push_back({random.range(0.0F, 1000.0F), random.range(0.0F, 1000.0F)});
        }

        return points;
    }

    static float closestPair(const std::vector<Vec2>& sites) {
        float best = 1e9F;
        for (std::size_t first = 0; first < sites.size(); ++first) {
            for (std::size_t second = first + 1; second < sites.size(); ++second) {
                best = std::min(best, Vec2::distance(sites[first], sites[second]));
            }
        }

        return best;
    }
};

TEST_F(Voronoi2DTest, DelaunayTrianglesHaveEmptyCircumcircles) {
    std::vector<Vec2> points = randomPoints(300, 2);
    points.push_back(points[10]);
    const Delaunay2D delaunay(points);

    // A planar triangulation of n points with h on the hull has 2n - 2 - h triangles.
    EXPECT_EQ(delaunay.getTriangleCount(), 2 * 300 - 2 - delaunay.getHull().size());
    const std::vector<std::uint32_t>& triangles = delaunay.getTriangles();
    for (std::size_t triangle = 0; triangle < delaunay.getTriangleCount(); ++triangle) {
        const std::vector<Vec2> corners{points[triangles[triangle * 3]], points[triangles[triangle * 3 + 1]], points[triangles[triangle * 3 + 2]]};
        EXPECT_GT(Geometry2D::signedArea(corners), 0.0F);

        const Vec2 center = delaunay.getCircumcenter(triangle);
        const float radius = Vec2::distance(center, corners[0]);
        for (const Vec2 point : points) {
            EXPECT_GE(Vec2::distance(center, point), radius * (1.0F - 1e-4F));
        }
    }

    // Every inner edge pairs with the same edge running the other way in its neighbor.
    const std::vector<std::int32_t>& halfedges = delaunay.getHalfedges();
    for (std::size_t edge = 0; edge < halfedges.size(); ++edge) {
        if (halfedges[edge] < 0) {
            continue;
        }

        const auto twin = static_cast<std::size_t>(halfedges[edge]);
        EXPECT_EQ(static_cast<std::size_t>(halfedges[twin]), edge);
        EXPECT_EQ(triangles[edge], triangles[twin - twin % 3 + (twin + 1) % 3]);
    }

    // The duplicate point stays out, and walking the edges finds the nearest point.
    EXPECT_TRUE(delaunay.getNeighbors().back().empty());
    const Vec2 probe{500.0F, 500.0F};
    const auto nearest = std::min_element(points.begin(), points.end() - 1, [probe](Vec2 lhs, Vec2 rhs) { return Vec2::distanceSquared(lhs, probe) < Vec2::distanceSquared(rhs, probe); });
    EXPECT_EQ(delaunay.findNearest(probe), static_cast<std::uint32_t>(nearest - points.begin()));
}

TEST_F(Voronoi2DTest, DelaunayHandlesCollinearAndTinyInputs) {
    const Delaunay2D line({{0.0F, 0.0F}, {2.0F, 0.0F}, {1.0F, 0.0F}, {3.0F, 0.0F}});
    EXPECT_EQ(line.getTriangleCount(), 0U);
    EXPECT_EQ(line.getHull(), (std::vector<std::uint32_t>{0, 2, 1, 3}));
    EXPECT_EQ(line.getNeighbors()[2], (std::vector<std::uint32_t>{0, 1}));

    EXPECT_EQ(Delaunay2D({{1.0F, 1.0F}}).getHull().size(), 1U);
    EXPECT_EQ(Delaunay2D({}).getTriangleCount(), 0U);
    EXPECT_EQ(Delaunay2D({{0.0F, 0.0F}, {1.0F, 0.0F}, {0.0F, 1.0F}}).getTriangleCount(), 1U);

    // Points that are not finite have no place in the sweep order, so they raise.
    EXPECT_THROW(Delaunay2D({{0.0F, 0.0F}, {std::nanf(""), 1.0F}, {1.0F, 0.0F}}), std::invalid_argument);
    EXPECT_THROW(Delaunay2D({{0.0F, 0.0F}, {std::numeric_limits<float>::infinity(), 1.0F}}), std::invalid_argument);
}

TEST_F(Voronoi2DTest, VoronoiCellsTileTheBoundsAroundTheirSites) {
    const std::vector<Vec2> points = randomPoints(120, 5);
    const Rect2D bounds{0.0F, 0.0F, 1000.0F, 1000.0F};
    const Voronoi2D voronoi(points, bounds);

    float total = 0.0F;
    for (std::size_t index = 0; index < points.size(); ++index) {
        const std::vector<Vec2>& cell = voronoi.getCells()[index];
        ASSERT_GE(cell.size(), 3U);
        EXPECT_TRUE(Geometry2D::isConvex(cell));
        EXPECT_GT(Geometry2D::signedArea(cell), 0.0F);
        EXPECT_TRUE(Geometry2D::contains(cell, points[index]));
        total += Geometry2D::signedArea(cell);
    }

    EXPECT_NEAR(total, bounds.getArea(), 10.0F);

    // Lloyd relaxation spreads the points out, so the closest pair moves apart.
    EXPECT_GT(closestPair(Voronoi2D::relax(points, bounds, 5)), closestPair(points) * 2.0F);

    const Voronoi2D single({{10.0F, 10.0F}, {10.0F, 10.0F}}, bounds);
    EXPECT_NEAR(Geometry2D::signedArea(single.getCells()[0]), bounds.getArea(), 1e-3F);
    EXPECT_TRUE(single.getCells()[1].empty());
    EXPECT_THROW(Voronoi2D(points, {0.0F, 0.0F, std::numeric_limits<float>::infinity(), 10.0F}), std::invalid_argument);
    EXPECT_THROW(Voronoi2D({{std::nanf(""), 0.0F}}, bounds), std::invalid_argument);
}

} // namespace haylen::math
