#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <set>
#include <stdexcept>
#include <vector>

#include "haylen/2d/procedural/Autotile2D.hpp"
#include "haylen/2d/procedural/WaveFunctionCollapse2D.hpp"
#include "haylen/2d/tiled/WangSet2D.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural2d {

TEST(Tiling2DTest, WaveFunctionCollapseFollowsTheRules) {
    // Land (0), coast (1) and sea (2): land never touches sea.
    WaveFunctionCollapse2D::Rules rules(3);
    for (const auto direction : {WaveFunctionCollapse2D::Direction::Right, WaveFunctionCollapse2D::Direction::Down}) {
        rules.allow(0, 0, direction);
        rules.allow(1, 1, direction);
        rules.allow(2, 2, direction);
        rules.allow(0, 1, direction);
        rules.allow(1, 0, direction);
        rules.allow(1, 2, direction);
        rules.allow(2, 1, direction);
    }

    EXPECT_TRUE(rules.isAllowed(1, 0, WaveFunctionCollapse2D::Direction::Left));
    EXPECT_FALSE(rules.isAllowed(0, 2, WaveFunctionCollapse2D::Direction::Up));

    math::Random random(14);
    const std::optional<spatial2d::CellGrid2D> map = WaveFunctionCollapse2D::generate(rules, {.width = 40, .height = 30}, random);
    ASSERT_TRUE(map.has_value());
    EXPECT_TRUE(WaveFunctionCollapse2D::isValid(*map, rules));
    const std::set<std::int32_t> used(map->getValues().begin(), map->getValues().end());
    EXPECT_EQ(used.size(), 3U);

    // Fixed cells keep their tile, and weights of zero keep a tile out.
    spatial2d::CellGrid2D fixed(10, 10, -1);
    fixed.set({0, 0}, 2);
    fixed.set({9, 9}, 0);
    rules.setWeight(1, 5.0F);
    const std::optional<spatial2d::CellGrid2D> constrained = WaveFunctionCollapse2D::generate(rules, {.width = 10, .height = 10, .periodic = true, .fixed = fixed}, random);
    ASSERT_TRUE(constrained.has_value());
    const spatial2d::CellGrid2D& island = *constrained;
    EXPECT_EQ((island[{0, 0}]), 2);
    EXPECT_EQ((island[{9, 9}]), 0);
    EXPECT_TRUE(WaveFunctionCollapse2D::isValid(*constrained, rules, {.periodic = true}));

    // Land fixed right next to sea can never work.
    fixed.set({1, 0}, 0);
    EXPECT_FALSE(WaveFunctionCollapse2D::generate(rules, {.width = 10, .height = 10, .fixed = fixed}, random).has_value());
    EXPECT_THROW(static_cast<void>(WaveFunctionCollapse2D::generate(rules, {.width = 5, .height = 10, .fixed = fixed}, random)), std::invalid_argument);
    EXPECT_THROW(rules.allow(0, 3, WaveFunctionCollapse2D::Direction::Right), std::out_of_range);
}

TEST(Tiling2DTest, WaveFunctionCollapseKeepsATileThatNothingFollowsAtTheEdge) {
    // A path (0) between its left end (1), which nothing sits left of, and its right end (2), which nothing sits right of.
    WaveFunctionCollapse2D::Rules rules(3);
    rules.allow(1, 0, WaveFunctionCollapse2D::Direction::Right);
    rules.allow(0, 0, WaveFunctionCollapse2D::Direction::Right);
    rules.allow(0, 2, WaveFunctionCollapse2D::Direction::Right);
    for (std::uint64_t seed = 0; seed < 20; ++seed) {
        math::Random random(seed);
        const std::optional<spatial2d::CellGrid2D> path = WaveFunctionCollapse2D::generate(rules, {.width = 12, .height = 1}, random);
        ASSERT_TRUE(path.has_value());
        EXPECT_TRUE(WaveFunctionCollapse2D::isValid(*path, rules));
    }
}

TEST(Tiling2DTest, WaveFunctionCollapseLearnsFromASample) {
    // Stripes of 0 1 2 across, repeating down: 0 only sits left of 1, 1 left of 2, 2 left of 0 in a periodic sample.
    spatial2d::CellGrid2D sample(6, 4);
    for (int y = 0; y < 4; ++y) {
        for (int x = 0; x < 6; ++x) {
            sample.set({x, y}, x % 3);
        }
    }

    const WaveFunctionCollapse2D::Rules rules = WaveFunctionCollapse2D::Rules::fromSample(sample, {.periodic = true});
    EXPECT_EQ(rules.getTileCount(), 3U);
    EXPECT_TRUE(rules.isAllowed(2, 0, WaveFunctionCollapse2D::Direction::Right));
    EXPECT_FALSE(rules.isAllowed(0, 2, WaveFunctionCollapse2D::Direction::Right));
    EXPECT_FLOAT_EQ(rules.getWeight(1), 8.0F);

    math::Random random(2);
    const std::optional<spatial2d::CellGrid2D> output = WaveFunctionCollapse2D::generate(rules, {.width = 12, .height = 5, .periodic = true}, random);
    ASSERT_TRUE(output.has_value());
    EXPECT_TRUE(WaveFunctionCollapse2D::isValid(*output, rules, {.periodic = true}));
    const spatial2d::CellGrid2D& stripes = *output;
    for (int x = 1; x < 12; ++x) {
        EXPECT_EQ((stripes[{x, 0}]), (stripes[{x - 1, 0}] + 1) % 3);
    }

    EXPECT_FALSE(WaveFunctionCollapse2D::isValid(sample, WaveFunctionCollapse2D::Rules(2)));

    spatial2d::CellGrid2D negative(1, 1, -1);
    EXPECT_THROW(static_cast<void>(WaveFunctionCollapse2D::Rules::fromSample(negative, {})), std::invalid_argument);
}

TEST(Tiling2DTest, AutotileMasksFollowTheNeighbors) {
    // A plus sign of 1 in a field of 0.
    spatial2d::CellGrid2D terrain(3, 3, 0);
    for (const spatial2d::Cell2D cell : {spatial2d::Cell2D{1, 0}, spatial2d::Cell2D{0, 1}, spatial2d::Cell2D{1, 1}, spatial2d::Cell2D{2, 1}, spatial2d::Cell2D{1, 2}}) {
        terrain.set(cell, 1);
    }

    EXPECT_EQ(Autotile2D::getMask4(terrain, {1, 1}), 15);
    EXPECT_EQ(Autotile2D::getMask4(terrain, {1, 0}), 1 | 4);
    EXPECT_EQ(Autotile2D::getMask4(terrain, {1, 0}, {.edgesMatch = false}), 4);
    // Diagonal neighbors of the center are 0, so only the four sides count.
    EXPECT_EQ(Autotile2D::getMask8(terrain, {1, 1}), 1 | 4 | 16 | 64);
    EXPECT_EQ(Autotile2D::getMask8(spatial2d::CellGrid2D(3, 3, 1), {1, 1}), 255);
    EXPECT_EQ(Autotile2D::getMask8(terrain, {0, 0}, {.edgesMatch = false}), 0);

    const spatial2d::CellGrid2D masks = Autotile2D::apply4(terrain, 1, {.edgesMatch = false});
    EXPECT_EQ((masks[{0, 0}]), -1);
    EXPECT_EQ((masks[{0, 1}]), 2);

    std::set<int> indices;
    for (unsigned mask = 0; mask < 256; ++mask) {
        const int index = Autotile2D::getBlobIndex(static_cast<std::uint8_t>(mask));
        if (index >= 0) {
            indices.insert(index);
        }
    }

    EXPECT_EQ(indices.size(), 47U);
    EXPECT_EQ(Autotile2D::getBlobIndex(0), 0);
    EXPECT_EQ(Autotile2D::getBlobIndex(255), 46);
    EXPECT_EQ(Autotile2D::getBlobIndex(2), -1);
    EXPECT_EQ((Autotile2D::apply8(terrain, 1)[{1, 1}]), Autotile2D::getBlobIndex(1 | 4 | 16 | 64));
}

TEST(Tiling2DTest, WangSetsPickTilesByCornersAndEdges) {
    // A corner set with grass (1) and water (2): tile 0 is all grass, tile 1 all water and tile 2 has water in the bottom right corner.
    tiled::WangSet2D corners{.kind = "corner"};
    corners.tiles = {{0, {0, 1, 0, 1, 0, 1, 0, 1}}, {1, {0, 2, 0, 2, 0, 2, 0, 2}}, {2, {0, 1, 0, 2, 0, 1, 0, 1}}, {7, {0, 1, 0, 2, 0, 1, 0, 1}}};
    spatial2d::CellGrid2D colors(3, 3, 1);
    colors.set({2, 2}, 2);
    const spatial2d::CellGrid2D tiles = Autotile2D::applyWang(colors, corners, {.seed = 4});
    EXPECT_EQ(tiles.getWidth(), 2);
    EXPECT_EQ((tiles[{0, 0}]), 0);
    EXPECT_TRUE((tiles[{1, 1}]) == 2 || (tiles[{1, 1}]) == 7);
    EXPECT_EQ((tiles[{1, 1}]), (Autotile2D::applyWang(colors, corners, {.seed = 4})[{1, 1}]));

    colors.set({0, 0}, 2);
    EXPECT_EQ((Autotile2D::applyWang(colors, corners)[{0, 0}]), -1);

    // An edge set of roads (1): a straight road east to west and a dead end.
    tiled::WangSet2D roads{.kind = "edge"};
    roads.tiles = {{10, {0, 0, 1, 0, 0, 0, 1, 0}}, {11, {0, 0, 1, 0, 0, 0, 0, 0}}};
    spatial2d::CellGrid2D map(3, 1, 1);
    map.set({2, 0}, 0);
    const spatial2d::CellGrid2D roadTiles = Autotile2D::applyWang(map, roads);
    EXPECT_EQ((roadTiles[{0, 0}]), 11);
    EXPECT_EQ((roadTiles[{1, 0}]), -1);
    EXPECT_EQ((roadTiles[{2, 0}]), -1);

    const tiled::WangSet2D unknown{.kind = "diagonal"};
    EXPECT_THROW(static_cast<void>(Autotile2D::applyWang(map, unknown)), std::invalid_argument);
}

} // namespace haylen::procedural2d
