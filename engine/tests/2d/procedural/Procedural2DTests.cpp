#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/2d/procedural/CellularAutomaton2D.hpp"
#include "haylen/2d/procedural/DrunkardWalk2D.hpp"
#include "haylen/2d/procedural/Dungeon2D.hpp"
#include "haylen/2d/procedural/Maze2D.hpp"
#include "haylen/2d/procedural/Region2D.hpp"
#include "haylen/2d/procedural/Scatter2D.hpp"
#include "haylen/2d/spatial/ConnectedComponents2D.hpp"
#include "haylen/2d/tiled/Object2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Noise2D.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural2d {

class Procedural2DTest : public ::testing::Test {
  protected:
    // Counts the regions of cells holding zero, joined through their sides.
    static std::size_t countFloorRegions(const spatial2d::CellGrid2D& grid) {
        spatial2d::CellGrid2D floors(grid.getWidth(), grid.getHeight());
        for (int y = 0; y < grid.getHeight(); ++y) {
            for (int x = 0; x < grid.getWidth(); ++x) {
                floors.set({x, y}, grid[{x, y}] == 0 ? 1 : 0);
            }
        }

        spatial2d::CellGrid2D labels(grid.getWidth(), grid.getHeight());
        return spatial2d::ConnectedComponents2D::label(floors, {.background = 0}, labels);
    }

    static std::size_t countValue(const spatial2d::CellGrid2D& grid, std::int32_t value) {
        return static_cast<std::size_t>(std::count(grid.getValues().begin(), grid.getValues().end(), value));
    }
};

TEST_F(Procedural2DTest, ScatterCountsMatchTheAreaTimesTheDensity) {
    const std::vector<Region2D> regions{
        Region2D::rect({0.0F, 0.0F, 1000.0F, 500.0F}),
        Region2D::circle({0.0F, 0.0F}, 300.0F),
        Region2D::ring({0.0F, 0.0F}, 200.0F, 400.0F),
        Region2D::polygon(std::vector<std::vector<math::Vec2>>{{{0.0F, 0.0F}, {800.0F, 0.0F}, {400.0F, 600.0F}}}),
    };

    for (const Region2D& region : regions) {
        math::Random random(4);
        const std::vector<Scatter2D::Point> points = Scatter2D::generate(region, {.density = 0.002F}, random);
        const float expected = region.getArea() * 0.002F;
        EXPECT_NEAR(static_cast<float>(points.size()), expected, 1.0F);

        for (const Scatter2D::Point& point : points) {
            EXPECT_TRUE(region.contains(point.position));
        }
    }

    EXPECT_NEAR(Region2D::ring({0.0F, 0.0F}, 200.0F, 400.0F).getArea(), math::Math::kPi * (160000.0F - 40000.0F), 1.0F);
    EXPECT_NEAR(regions[3].getArea(), 240000.0F, 1.0F);
}

TEST_F(Procedural2DTest, ScatterMethodsExclusionsAndWeights) {
    const Region2D area = Region2D::rect({0.0F, 0.0F, 400.0F, 400.0F});
    math::Random random(12);

    const std::vector<Scatter2D::Point> grid = Scatter2D::generate(area, {.method = Scatter2D::Method::Grid, .spacing = 40.0F, .jitter = 0.0F}, random);
    EXPECT_EQ(grid.size(), 100U);
    EXPECT_EQ(grid.front().position, math::Vec2(20.0F, 20.0F));

    const std::vector<Scatter2D::Point> poisson = Scatter2D::generate(area, {.method = Scatter2D::Method::Poisson, .spacing = 30.0F, .exclusions = {Region2D::circle({200.0F, 200.0F}, 80.0F)}}, random);
    EXPECT_GT(poisson.size(), 50U);

    for (std::size_t first = 0; first < poisson.size(); ++first) {
        EXPECT_GE(math::Vec2::distance(poisson[first].position, {200.0F, 200.0F}), 80.0F);

        for (std::size_t second = first + 1; second < poisson.size(); ++second) {
            EXPECT_GE(math::Vec2::distance(poisson[first].position, poisson[second].position), 30.0F - 1e-3F);
        }
    }

    const std::vector<Scatter2D::Point> typed = Scatter2D::generate(area, {.density = 0.05F, .weights = {3.0F, 1.0F}}, random);
    const auto rocks = std::count_if(typed.begin(), typed.end(), [](const Scatter2D::Point& point) { return point.type == 1; });
    EXPECT_NEAR(static_cast<float>(rocks) / static_cast<float>(typed.size()), 0.25F, 0.03F);

    EXPECT_THROW(static_cast<void>(Scatter2D::generate(area, {.spacing = 0.0F}, random)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Scatter2D::generate(area, {.layers = {{}}}, random)), std::invalid_argument);
}

TEST_F(Procedural2DTest, ScatterRefusesSettingsThatNeverFinish) {
    const Region2D area = Region2D::rect({0.0F, 0.0F, 400.0F, 400.0F});
    const float nan = std::numeric_limits<float>::quiet_NaN();
    math::Random random(3);

    // Values that are not numbers slip past plain comparisons, and counts beyond 16777216 points would run for ages.
    EXPECT_THROW(static_cast<void>(Scatter2D::generate(area, {.density = nan}, random)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Scatter2D::generate(area, {.method = Scatter2D::Method::Grid, .spacing = nan}, random)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Scatter2D::generate(area, {.density = 1000.0F}, random)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Scatter2D::generate(area, {.method = Scatter2D::Method::Grid, .spacing = 1e-4F}, random)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Scatter2D::generate(Region2D::rect({0.0F, 0.0F, 3e38F, 3e38F}), {.method = Scatter2D::Method::Grid}, random)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Scatter2D::generate(Region2D::circle({nan, 0.0F}, 50.0F), {}, random)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Region2D::circle({}, nan)), std::invalid_argument);
    EXPECT_TRUE(Scatter2D::generate(Region2D::rect({0.0F, 0.0F, 0.0F, 3e38F}), {.method = Scatter2D::Method::Grid}, random).empty());

    // Poisson spacing that follows a density map needs the far end of its range.
    Scatter2D::Options poisson{.method = Scatter2D::Method::Poisson, .spacing = 10.0F};
    poisson.densityMap = [](math::Vec2) { return 0.5F; };
    try {
        static_cast<void>(Scatter2D::generate(area, poisson, random));
        FAIL() << "A density map without \"maximumSpacing\" was accepted.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "Poisson scattering with a density map needs a finite \"maximumSpacing\" of at least the spacing.");
    }

    poisson.maximumSpacing = 20.0F;
    EXPECT_FALSE(Scatter2D::generate(area, poisson, random).empty());
}

TEST_F(Procedural2DTest, BiomeLayersAndDensityMapsShapeTheScatter) {
    const Region2D area = Region2D::rect({0.0F, 0.0F, 400.0F, 400.0F});
    const math::Noise2D noise(3);
    math::Random random(5);

    Scatter2D::Options options{.density = 0.01F};
    options.biome = [&noise](math::Vec2 point) { return noise.fractal(point.x * 0.01F, point.y * 0.01F); };
    options.layers = {{.minimum = -1.0F, .maximum = 0.0F, .weights = {1.0F, 0.0F}}, {.minimum = 0.2F, .maximum = 1.0F, .weights = {0.0F, 1.0F}}};
    for (const Scatter2D::Point& point : Scatter2D::generate(area, options, random)) {
        const float value = options.biome(point.position);
        EXPECT_TRUE(value <= 0.0F || value >= 0.2F);
        EXPECT_EQ(point.type, value <= 0.0F ? 0U : 1U);
    }

    // The density map keeps points only on the left half, and Poisson spacing grows where the map drops.
    Scatter2D::Options dense{.density = 0.01F};
    dense.densityMap = [](math::Vec2 point) { return point.x < 200.0F ? 1.0F : 0.0F; };
    for (const Scatter2D::Point& point : Scatter2D::generate(area, dense, random)) {
        EXPECT_LT(point.position.x, 200.0F);
    }

    dense.method = Scatter2D::Method::Poisson;
    dense.spacing = 10.0F;
    dense.maximumSpacing = 40.0F;
    const std::vector<Scatter2D::Point> spaced = Scatter2D::generate(area, dense, random);
    const auto crowded = std::count_if(spaced.begin(), spaced.end(), [](const Scatter2D::Point& point) { return point.position.x < 200.0F; });
    EXPECT_GT(crowded, static_cast<std::ptrdiff_t>(spaced.size()) - crowded);
}

TEST_F(Procedural2DTest, RegionsComeFromTiledObjects) {
    tiled::Object2D box{.position = {10.0F, 20.0F}, .size = {30.0F, 40.0F}};
    EXPECT_EQ(Region2D::fromObject(box).getKind(), Region2D::Kind::Rect);
    EXPECT_FLOAT_EQ(Region2D::fromObject(box).getArea(), 1200.0F);

    box.rotation = math::Math::kHalfPi;
    const Region2D turned = Region2D::fromObject(box);
    EXPECT_EQ(turned.getKind(), Region2D::Kind::Polygon);
    EXPECT_NEAR(turned.getArea(), 1200.0F, 0.1F);
    EXPECT_TRUE(turned.contains({0.0F, 30.0F}));
    EXPECT_FALSE(turned.contains({20.0F, 30.0F}));

    const tiled::Object2D round{.position = {0.0F, 0.0F}, .size = {20.0F, 20.0F}, .shape = tiled::Object2D::Shape::Ellipse};
    EXPECT_EQ(Region2D::fromObject(round).getKind(), Region2D::Kind::Circle);
    const tiled::Object2D oval{.position = {0.0F, 0.0F}, .size = {40.0F, 20.0F}, .shape = tiled::Object2D::Shape::Ellipse};
    EXPECT_NEAR(Region2D::fromObject(oval).getArea(), math::Math::kPi * 200.0F, 3.0F);

    const tiled::Object2D triangle{.position = {100.0F, 100.0F}, .shape = tiled::Object2D::Shape::Polygon, .points = {{0.0F, 0.0F}, {10.0F, 0.0F}, {0.0F, 10.0F}}};
    EXPECT_NEAR(Region2D::fromObject(triangle).getArea(), 50.0F, 1e-3F);
    EXPECT_TRUE(Region2D::fromObject(triangle).contains({102.0F, 102.0F}));

    const tiled::Object2D point{.shape = tiled::Object2D::Shape::Point};
    EXPECT_THROW(static_cast<void>(Region2D::fromObject(point)), std::invalid_argument);
}

TEST_F(Procedural2DTest, CavesAreDeterministicWithSolidBorders) {
    math::Random first(77);
    math::Random second(77);
    const spatial2d::CellGrid2D cave = CellularAutomaton2D::generate({.width = 48, .height = 32}, first);
    EXPECT_TRUE(std::ranges::equal(cave.getValues(), CellularAutomaton2D::generate({.width = 48, .height = 32}, second).getValues()));

    for (int x = 0; x < 48; ++x) {
        EXPECT_EQ((cave[{x, 0}]), CellularAutomaton2D::kWall);
        EXPECT_EQ((cave[{x, 31}]), CellularAutomaton2D::kWall);
    }

    const std::size_t floors = countValue(cave, CellularAutomaton2D::kFloor);
    EXPECT_GT(floors, 48U * 32U / 4U);
    EXPECT_LT(floors, 48U * 32U * 3U / 4U);

    // A lone wall with no wall neighbors disappears in one step.
    spatial2d::CellGrid2D lone(5, 5, CellularAutomaton2D::kFloor);
    lone.set({2, 2}, CellularAutomaton2D::kWall);
    const spatial2d::CellGrid2D smoothed = CellularAutomaton2D::step(lone, {.solidBorder = false});
    EXPECT_EQ(countValue(smoothed, CellularAutomaton2D::kWall), 0U);
}

TEST_F(Procedural2DTest, DrunkardWalkOpensTheRequestedShare) {
    math::Random random(9);
    const spatial2d::CellGrid2D map = DrunkardWalk2D::generate({.width = 40, .height = 30, .coverage = 0.35F, .walkers = 3}, random);
    EXPECT_EQ(countValue(map, DrunkardWalk2D::kFloor), static_cast<std::size_t>(std::ceil(38.0F * 28.0F * 0.35F)));
    EXPECT_EQ(countFloorRegions(map), 1U);

    for (int y = 0; y < 30; ++y) {
        EXPECT_EQ((map[{0, y}]), DrunkardWalk2D::kWall);
        EXPECT_EQ((map[{39, y}]), DrunkardWalk2D::kWall);
    }

    EXPECT_THROW(static_cast<void>(DrunkardWalk2D::generate({.width = 2}, random)), std::invalid_argument);
}

TEST_F(Procedural2DTest, DungeonsJoinEveryRoom) {
    for (const DungeonMethod2D method : {DungeonMethod2D::Bsp, DungeonMethod2D::Placement}) {
        math::Random random(31);
        const Dungeon2D::Result dungeon = Dungeon2D::generate({.method = method, .width = 80, .height = 50}, random);
        ASSERT_GE(dungeon.rooms.size(), 4U);
        EXPECT_EQ(dungeon.connections.size(), dungeon.rooms.size() - 1);
        EXPECT_EQ(countFloorRegions(dungeon.grid), 1U);

        for (const Dungeon2D::Room& room : dungeon.rooms) {
            EXPECT_GE(room.x, 1);
            EXPECT_GE(room.y, 1);
            EXPECT_LE(room.x + room.width, 79);
            EXPECT_LE(room.y + room.height, 49);
            EXPECT_GE(room.width, 4);
            EXPECT_LE(room.width, 10);
            EXPECT_EQ((dungeon.grid[{room.getCenterX(), room.getCenterY()}]), Dungeon2D::kFloor);
        }
    }

    math::Random random(1);
    EXPECT_THROW(static_cast<void>(Dungeon2D::generate({.minimumRoomSize = 6, .maximumRoomSize = 4}, random)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Dungeon2D::generate({.minimumRoomSize = 9, .minimumLeafSize = 10}, random)), std::invalid_argument);
}

// The most rooms that a dungeon takes join in a moment, although each one looks for the closest room of the others.
TEST_F(Procedural2DTest, JoinsThousandsOfRooms) {
    math::Random random(9);
    const Dungeon2D::Result dungeon = Dungeon2D::generate({.method = DungeonMethod2D::Placement, .width = 1024, .height = 1024, .maximumRooms = Dungeon2D::kMaxRooms, .roomAttempts = 100000}, random);
    EXPECT_EQ(dungeon.rooms.size(), static_cast<std::size_t>(Dungeon2D::kMaxRooms));
    EXPECT_EQ(dungeon.connections.size(), dungeon.rooms.size() - 1);
    EXPECT_EQ(countFloorRegions(dungeon.grid), 1U);
}

TEST_F(Procedural2DTest, MazesArePerfect) {
    for (const MazeAlgorithm2D algorithm : {MazeAlgorithm2D::Backtracker, MazeAlgorithm2D::Prim, MazeAlgorithm2D::Kruskal}) {
        math::Random random(6);
        const Maze2D maze = Maze2D::generate(21, 13, algorithm, random);
        // A perfect maze is a spanning tree of its cells: one passage fewer than cells, and every cell reachable.
        EXPECT_EQ(maze.getPassageCount(), 21U * 13U - 1U);
        const spatial2d::CellGrid2D tiles = maze.toGrid();
        EXPECT_EQ(tiles.getWidth(), 43);
        EXPECT_EQ(tiles.getHeight(), 27);
        EXPECT_EQ(countFloorRegions(tiles), 1U);
        EXPECT_EQ(countValue(tiles, 0), 21U * 13U * 2U - 1U);
    }

    Maze2D maze(2, 1);
    maze.open(0, 0, Maze2D::kEast);
    EXPECT_EQ(maze.getOpenings(1, 0), Maze2D::kWest);
    EXPECT_THROW(maze.open(0, 0, Maze2D::kNorth), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(maze.getOpenings(2, 0)), std::out_of_range);
    EXPECT_EQ(core::EnumNames<MazeAlgorithm2D>::fromName("kruskal"), MazeAlgorithm2D::Kruskal);

    // The tile grid of a maze is a `CellGrid`, so the maze refuses a size whose grid would hold more cells than one does.
    EXPECT_NO_THROW(static_cast<void>(Maze2D(2047, 2047).toGrid()));
    try {
        static_cast<void>(Maze2D(2048, 2048));
        FAIL() << "A maze whose tile grid holds more cells than a cell grid was accepted.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string(error.what()), "A maze needs at least one cell on each side and a tile grid of at most 16777216 cells.");
    }

    EXPECT_THROW(Maze2D(std::numeric_limits<int>::max(), 1), std::invalid_argument);
}

} // namespace haylen::procedural2d
