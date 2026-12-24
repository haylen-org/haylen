#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>

#include "haylen/2d/spatial/Bresenham2D.hpp"
#include "haylen/2d/spatial/CellGrid2D.hpp"
#include "haylen/2d/spatial/ConnectedComponents2D.hpp"
#include "haylen/2d/spatial/FieldOfView2D.hpp"
#include "haylen/2d/spatial/FloodFill2D.hpp"
#include "haylen/2d/spatial/GridRay2D.hpp"
#include "haylen/2d/spatial/UnionFind2D.hpp"
#include "haylen/2d/spatial/VisibilityPolygon2D.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::spatial2d {

using Cells = std::vector<Cell2D>;

TEST(GridRay2DTest, WalksCrossedCellsInOrder) {
    Cells visited;
    std::vector<haylen::math::Vec2> normals;
    // clang-format off
    GridRay2D::traverse(haylen::math::Ray2D::between({5.0F, 5.0F}, {35.0F, 17.0F}), {10.0F, 10.0F}, [&](Cell2D cell, float, haylen::math::Vec2 normal) {
        visited.push_back(cell);
        normals.push_back(normal);
        return true;
    });
    // clang-format on
    EXPECT_EQ(visited, (Cells{{0, 0}, {1, 0}, {1, 1}, {2, 1}, {3, 1}}));
    EXPECT_TRUE(normals[0].isZero());
    EXPECT_EQ(normals[1], (haylen::math::Vec2{-1.0F, 0.0F}));
    EXPECT_EQ(normals[2], (haylen::math::Vec2{0.0F, -1.0F}));

    const auto blocked = [](Cell2D cell) { return cell.x == 2; };
    const std::optional<GridRay2D::Hit> hit = GridRay2D::cast(haylen::math::Ray2D::between({5.0F, 5.0F}, {35.0F, 5.0F}), {10.0F, 10.0F}, blocked);
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->cell, (Cell2D{2, 0}));
    EXPECT_FLOAT_EQ(hit->distance, 15.0F);
    EXPECT_EQ(hit->point, (haylen::math::Vec2{20.0F, 5.0F}));
    EXPECT_EQ(hit->normal, (haylen::math::Vec2{-1.0F, 0.0F}));
    EXPECT_FALSE(GridRay2D::cast(haylen::math::Ray2D::between({5.0F, 5.0F}, {15.0F, 5.0F}), {10.0F, 10.0F}, blocked).has_value());

    const std::optional<GridRay2D::Hit> inside = GridRay2D::cast(haylen::math::Ray2D::between({25.0F, 5.0F}, {5.0F, 5.0F}), {10.0F, 10.0F}, blocked);
    ASSERT_TRUE(inside.has_value());
    EXPECT_EQ(inside->distance, 0.0F);
    EXPECT_TRUE(inside->normal.isZero());

    EXPECT_THROW(static_cast<void>(GridRay2D::cast(haylen::math::Ray2D{{0.0F, 0.0F}, {1.0F, 0.0F}}, {10.0F, 10.0F}, blocked)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(GridRay2D::cast(haylen::math::Ray2D::between({0.0F, 0.0F}, {1.0F, 0.0F}), {0.0F, 10.0F}, blocked)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(GridRay2D::cast(haylen::math::Ray2D::between({0.0F, 0.0F}, {1e30F, 0.0F}), {10.0F, 10.0F}, blocked)), std::invalid_argument);
}

// The distances to the next cell sides add up in double precision, so a ray across more than 2^24 cells, where a float sum stops growing, still walks to its end.
TEST(GridRay2DTest, WalksRaysLongerThanAFloatSumCanCount) {
    std::int64_t visits = 0;
    Cell2D last{};
    float lastDistance = 0.0F;
    // clang-format off
    GridRay2D::traverse(haylen::math::Ray2D{{0.5F, 0.5F}, {1.0F, 0.0F}, 16800000.0F}, {1.0F, 1.0F}, [&](Cell2D cell, float distance, haylen::math::Vec2) {
        ++visits;
        last = cell;
        lastDistance = distance;
        return true;
    });
    // clang-format on
    EXPECT_EQ(visits, 16800001);
    EXPECT_EQ(last, (Cell2D{16800000, 0}));
    EXPECT_FLOAT_EQ(lastDistance, 16799999.5F);
}

TEST(GridRay2DTest, CastsOverCellGridsFromInsideAndOutside) {
    CellGrid2D grid(8, 8);
    grid.set({5, 3}, 1);
    const haylen::math::Vec2 cellSize{16.0F, 16.0F};

    const std::optional<GridRay2D::Hit> hit = GridRay2D::cast(haylen::math::Ray2D{{8.0F, 56.0F}, {1.0F, 0.0F}}, cellSize, grid);
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->cell, (Cell2D{5, 3}));
    EXPECT_FLOAT_EQ(hit->distance, 72.0F);

    // A ray from outside enters through the side of the grid and keeps its full distance.
    const std::optional<GridRay2D::Hit> fromOutside = GridRay2D::cast(haylen::math::Ray2D{{-100.0F, 56.0F}, {1.0F, 0.0F}}, cellSize, grid);
    ASSERT_TRUE(fromOutside.has_value());
    EXPECT_FLOAT_EQ(fromOutside->distance, 180.0F);
    EXPECT_EQ(fromOutside->normal, (haylen::math::Vec2{-1.0F, 0.0F}));

    grid.set({0, 3}, 2);
    const std::optional<GridRay2D::Hit> edge = GridRay2D::cast(haylen::math::Ray2D{{-100.0F, 56.0F}, {1.0F, 0.0F}}, cellSize, grid);
    ASSERT_TRUE(edge.has_value());
    EXPECT_EQ(edge->cell, (Cell2D{0, 3}));
    EXPECT_EQ(edge->normal, (haylen::math::Vec2{-1.0F, 0.0F}));
    EXPECT_FALSE(GridRay2D::cast(haylen::math::Ray2D{{-100.0F, 200.0F}, {1.0F, 0.0F}}, cellSize, grid).has_value());
    EXPECT_FALSE(GridRay2D::cast(haylen::math::Ray2D{{24.0F, 8.0F}, {0.0F, 1.0F}}, cellSize, grid).has_value());

    // An invalid cell size raises even when the ray misses the grid it would describe.
    EXPECT_THROW(static_cast<void>(GridRay2D::cast(haylen::math::Ray2D{{8.0F, 56.0F}, {1.0F, 0.0F}}, {-16.0F, 16.0F}, grid)), std::invalid_argument);
}

TEST(Bresenham2DTest, DrawsLinesAndCircles) {
    Cells cells;
    Bresenham2D::line({0, 0}, {5, 2}, cells);
    EXPECT_EQ(cells, (Cells{{0, 0}, {1, 0}, {2, 1}, {3, 1}, {4, 2}, {5, 2}}));
    Bresenham2D::line({3, 3}, {3, -1}, cells);
    EXPECT_EQ(cells.size(), 5U);
    EXPECT_EQ(cells.back(), (Cell2D{3, -1}));
    Bresenham2D::line({2, 2}, {2, 2}, cells);
    EXPECT_EQ(cells, (Cells{{2, 2}}));

    Bresenham2D::circle({10, 10}, 0, cells);
    EXPECT_EQ(cells, (Cells{{10, 10}}));
    Bresenham2D::circle({0, 0}, 6, cells);
    EXPECT_EQ(cells.front(), (Cell2D{-2, -6}));

    for (const Cell2D cell : cells) {
        EXPECT_NEAR(std::hypot(static_cast<float>(cell.x), static_cast<float>(cell.y)), 6.0F, 0.75F);
    }

    Cells unique = cells;
    unique.erase(std::ranges::unique(unique).begin(), unique.end());
    EXPECT_EQ(unique.size(), cells.size());
    EXPECT_THROW(Bresenham2D::circle({0, 0}, -1, cells), std::invalid_argument);
}

TEST(FieldOfView2DTest, SeesOpenRoomsAndHidesCellsBehindWalls) {
    CellGrid2D grid(21, 21);
    for (int y = 0; y < 21; ++y) {
        grid.set({14, y}, y == 10 ? 0 : 1);
    }

    std::vector<std::uint8_t> seen(21 * 21, 0);
    // clang-format off
    FieldOfView2D::compute({10, 10}, 6, [&grid](Cell2D cell) { return grid.isSolid(cell); }, [&](Cell2D cell) {
        if (grid.contains(cell)) {
            seen[grid.indexOf(cell)] = 1;
        }
    });
    // clang-format on
    EXPECT_EQ(seen[grid.indexOf({10, 10})], 1);
    EXPECT_EQ(seen[grid.indexOf({4, 10})], 1);
    EXPECT_EQ(seen[grid.indexOf({14, 7})], 1);
    EXPECT_EQ(seen[grid.indexOf({16, 10})], 1);
    EXPECT_EQ(seen[grid.indexOf({15, 13})], 0);
    EXPECT_EQ(seen[grid.indexOf({4, 4})], 0);
    EXPECT_THROW(FieldOfView2D::compute({0, 0}, -1, [](Cell2D) { return false; }, [](Cell2D) {}), std::invalid_argument);
}

TEST(FieldOfView2DTest, SeesToTheEndOfACorridorOfAnyLength) {
    constexpr int kLength = 1000000;
    const CellGrid2D corridor(kLength, 1);
    int farthest = 0;
    FieldOfView2D::compute({0, 0}, kLength, [&corridor](Cell2D cell) { return corridor.isSolid(cell); }, [&farthest](Cell2D cell) { farthest = std::max(farthest, cell.x); });
    EXPECT_EQ(farthest, kLength);
}

TEST(FieldOfView2DTest, IsSymmetricBetweenOpenCells) {
    constexpr int kSize = 24;
    constexpr int kRadius = 9;
    CellGrid2D grid(kSize, kSize);
    haylen::math::Random random(11);
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            grid.set({x, y}, random.chance(0.3F) ? 1 : 0);
        }
    }

    const auto cells = static_cast<std::size_t>(kSize * kSize);
    std::vector<std::uint8_t> sees(cells * cells, 0);
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            if (grid[{x, y}] != 0) {
                continue;
            }

            const std::size_t viewer = grid.indexOf({x, y});
            // clang-format off
            FieldOfView2D::compute({x, y}, kRadius, [&grid](Cell2D cell) { return grid.isSolid(cell); }, [&](Cell2D cell) {
                if (grid.contains(cell)) {
                    sees[viewer * cells + grid.indexOf(cell)] = 1;
                }
            });
            // clang-format on
        }
    }

    int pairs = 0;
    for (std::size_t first = 0; first < cells; ++first) {
        for (std::size_t second = first + 1; second < cells; ++second) {
            if (grid.getValues()[first] != 0 || grid.getValues()[second] != 0) {
                continue;
            }

            EXPECT_EQ(sees[first * cells + second], sees[second * cells + first]) << first << " and " << second;
            pairs += sees[first * cells + second];
        }
    }

    EXPECT_GT(pairs, 1000);
}

TEST(VisibilityPolygon2DTest, OutlinesWhatAPointSeesAmongWalls) {
    VisibilityPolygon2D visibility;
    const haylen::math::Rect2D room{0.0F, 0.0F, 100.0F, 100.0F};
    const std::vector<haylen::math::Vec2>& open = visibility.compute({50.0F, 50.0F}, {}, room);
    EXPECT_GE(open.size(), 4U);
    EXPECT_NEAR(std::fabs(haylen::math::Geometry2D::signedArea(open)), 10000.0F, 1.0F);

    // A pillar between the origin and the right wall hides a wedge behind it.
    const std::vector<haylen::math::Segment2D> pillar{{{70.0F, 40.0F}, {70.0F, 60.0F}}, {{70.0F, 60.0F}, {80.0F, 60.0F}}, {{80.0F, 60.0F}, {80.0F, 40.0F}}, {{80.0F, 40.0F}, {70.0F, 40.0F}}};
    const std::vector<haylen::math::Vec2> shadowed = visibility.compute({50.0F, 50.0F}, pillar, room);
    EXPECT_TRUE(haylen::math::Geometry2D::contains(shadowed, {60.0F, 50.0F}));
    EXPECT_TRUE(haylen::math::Geometry2D::contains(shadowed, {90.0F, 10.0F}));
    EXPECT_FALSE(haylen::math::Geometry2D::contains(shadowed, {95.0F, 50.0F}));

    for (std::size_t index = 1; index < shadowed.size(); ++index) {
        EXPECT_LE((shadowed[index - 1] - haylen::math::Vec2{50.0F, 50.0F}).getAngle(), (shadowed[index] - haylen::math::Vec2{50.0F, 50.0F}).getAngle() + 1e-5F);
    }

    EXPECT_THROW(static_cast<void>(visibility.compute({150.0F, 50.0F}, pillar, room)), std::invalid_argument);

    // Points that are not finite would leave the angles without an order, so they raise.
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const std::vector<haylen::math::Segment2D> broken{{{nan, 40.0F}, {70.0F, 60.0F}}};
    EXPECT_THROW(static_cast<void>(visibility.compute({nan, 50.0F}, pillar, room)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(visibility.compute({50.0F, 50.0F}, broken, room)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(visibility.compute({50.0F, 50.0F}, pillar, {0.0F, 0.0F, std::numeric_limits<float>::infinity(), 100.0F})), std::invalid_argument);
}

TEST(VisibilityPolygon2DTest, SeesBothSidesOfAWallThatHoldsTheOrigin) {
    VisibilityPolygon2D visibility;
    const haylen::math::Rect2D room{0.0F, 0.0F, 100.0F, 100.0F};
    const std::vector<haylen::math::Segment2D> walls{{{50.0F, 20.0F}, {50.0F, 80.0F}}, {{70.0F, 40.0F}, {70.0F, 60.0F}}};
    for (const haylen::math::Vec2 origin : {haylen::math::Vec2{50.0F, 50.0F}, haylen::math::Vec2{50.0F, 20.0F}}) {
        const std::vector<haylen::math::Vec2>& seen = visibility.compute(origin, walls, room);
        EXPECT_TRUE(haylen::math::Geometry2D::contains(seen, {10.0F, 50.0F}));
        EXPECT_TRUE(haylen::math::Geometry2D::contains(seen, {60.0F, 50.0F}));
    }

    EXPECT_FALSE(haylen::math::Geometry2D::contains(visibility.compute({50.0F, 50.0F}, walls, room), {90.0F, 50.0F}));
}

TEST(FloodFill2DTest, FillsConnectedCellsOfTheSameValue) {
    CellGrid2D grid(5, 5);
    for (int x = 0; x < 5; ++x) {
        grid.set({x, 2}, 1);
    }

    grid.set({2, 2}, 0);
    grid.set({4, 4}, 1);
    grid.set({3, 3}, 1);

    FloodFill2D fill;
    Cells cells;
    fill.fill(grid, {0, 0}, false, cells);
    EXPECT_EQ(cells.front(), (Cell2D{0, 0}));
    // The water cell at 4,3 is walled in by land on every side, so it stays out of the fill.
    EXPECT_EQ(cells.size(), 18U);
    fill.fill(grid, {0, 2}, false, cells);
    EXPECT_EQ(cells.size(), 2U);
    fill.fill(grid, {3, 3}, false, cells);
    EXPECT_EQ(cells.size(), 3U);
    fill.fill(grid, {3, 3}, true, cells);
    EXPECT_EQ(cells.size(), 4U);
    fill.fill(grid, {9, 9}, false, cells);
    EXPECT_TRUE(cells.empty());

    // clang-format off
    fill.fill({0, 0}, 3, 3, false, [](Cell2D cell) { return cell.x + cell.y < 3; }, cells);
    // clang-format on
    EXPECT_EQ(cells.size(), 6U);
}

TEST(ConnectedComponents2DTest, NumbersIslandsAndRegions) {
    CellGrid2D grid(6, 4);
    for (const Cell2D land : {Cell2D{0, 0}, {1, 0}, {1, 1}, {3, 1}, {4, 2}, {5, 3}, {0, 3}}) {
        grid.set(land, 1);
    }

    CellGrid2D labels(6, 4);
    EXPECT_EQ(ConnectedComponents2D::label(grid, {.background = 0}, labels), 5U);
    EXPECT_EQ((labels[{0, 0}]), 1);
    EXPECT_EQ((labels[{1, 1}]), 1);
    EXPECT_EQ((labels[{3, 1}]), 2);
    EXPECT_EQ((labels[{0, 3}]), 4);
    EXPECT_EQ((labels[{2, 2}]), 0);
    EXPECT_EQ(ConnectedComponents2D::label(grid, {.diagonal = true, .background = 0}, labels), 3U);
    EXPECT_EQ((labels[{5, 3}]), (labels[{3, 1}]));

    // Without a background every value forms regions, water included.
    EXPECT_EQ(ConnectedComponents2D::label(grid, {}, labels), 6U);
    CellGrid2D wrong(2, 2);
    EXPECT_THROW(ConnectedComponents2D::label(grid, {}, wrong), std::invalid_argument);
}

TEST(UnionFind2DTest, MergesSetsAndTracksTheirSizes) {
    UnionFind2D sets(5);
    EXPECT_EQ(sets.getSetCount(), 5U);
    EXPECT_TRUE(sets.unite(0, 1));
    EXPECT_TRUE(sets.unite(3, 4));
    EXPECT_FALSE(sets.unite(1, 0));
    EXPECT_TRUE(sets.unite(1, 4));
    EXPECT_TRUE(sets.isConnected(0, 3));
    EXPECT_FALSE(sets.isConnected(0, 2));
    EXPECT_EQ(sets.getSetSize(3), 4U);
    EXPECT_EQ(sets.getSetCount(), 2U);
    EXPECT_EQ(sets.add(), 5U);
    EXPECT_EQ(sets.size(), 6U);
    EXPECT_EQ(sets.getSetCount(), 3U);
    EXPECT_THROW(static_cast<void>(sets.find(6)), std::out_of_range);
    sets.reset(2);
    EXPECT_EQ(sets.getSetCount(), 2U);
}

} // namespace haylen::spatial2d
