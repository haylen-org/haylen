#include <gtest/gtest.h>

#include <cstddef>
#include <optional>
#include <vector>

#include "haylen/3d/procedural/TileGrid3D.hpp"
#include "haylen/3d/procedural/WaveFunctionCollapse3D.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural3d {

// Builds small towers of rooms and stairs.
class WaveFunctionCollapse3DTest : public ::testing::Test {
  protected:
    using Direction = WaveFunctionCollapse3D::Direction;

    static constexpr int kAir = 0;
    static constexpr int kRoom = 1;
    static constexpr int kStairs = 2;

    // Rooms stand on the ground or on rooms, and stairs climb from the front to the room behind their upper end, so they need air above them.
    [[nodiscard]] static WaveFunctionCollapse3D::SidedSet makeTower() {
        return {
            .tiles =
                {
                    {.sides = {"air", "air", "air", "air", "air", "air"}, .weight = 2.0F},
                    {.sides = {"wall", "floor", "wall", "wall", "floor", "wall"}, .weight = 2.0F},
                    {.sides = {"air", "air", "air", "air", "floor", "landing"}, .turns = 4},
                },
            .connections = {{"wall", "air"}, {"wall", "landing"}, {"floor", "air"}, {"floor", "ground"}},
            .oneSided = {"landing"},
        };
    }

    [[nodiscard]] static std::optional<TileGrid3D> generate(const WaveFunctionCollapse3D::Rules& rules, const WaveFunctionCollapse3D::Options& options, std::uint64_t seed) {
        math::Random random(seed);
        return WaveFunctionCollapse3D::generate(rules, options, random);
    }
};

// Every stair leads to the wall of a room whichever way it turns, the borders hold, and the cells that the app set stay.
TEST_F(WaveFunctionCollapse3DTest, TurnsTilesUntilEverySideFits) {
    const WaveFunctionCollapse3D::Rules rules = WaveFunctionCollapse3D::Rules::fromSides(makeTower());
    TileGrid3D fixed(8, 4, 8);
    fixed.setTile({3, 0, 3}, {kRoom, 0});
    fixed.setTile({4, 0, 3}, {kStairs, 1});
    const WaveFunctionCollapse3D::Options options{.width = 8, .height = 4, .depth = 8, .fixed = fixed, .border = {"air", "air", "air", "air", "ground", "air"}};
    const std::optional<TileGrid3D> tower = generate(rules, options, 5);
    ASSERT_TRUE(tower);
    EXPECT_TRUE(WaveFunctionCollapse3D::isValid(*tower, rules));
    EXPECT_EQ(tower->getTile({3, 0, 3}), (TileGrid3D::Tile{kRoom, 0}));
    EXPECT_EQ(tower->getTile({4, 0, 3}), (TileGrid3D::Tile{kStairs, 1}));

    // The upper end of a stair looks forward, along negative `z`, and one quarter turn takes it to the left.
    const std::vector<spatial3d::Cell3D> ahead{{0, 0, -1}, {-1, 0, 0}, {0, 0, 1}, {1, 0, 0}};
    int stairs = 0;
    for (int z = 0; z < 8; ++z) {
        for (int y = 0; y < 4; ++y) {
            for (int x = 0; x < 8; ++x) {
                const TileGrid3D::Tile tile = tower->getTile({x, y, z});
                if (tile.tile == kStairs) {
                    const spatial3d::Cell3D& step = ahead[static_cast<std::size_t>(tile.turns)];
                    EXPECT_EQ(tower->getTile({x + step.x, y + step.y, z + step.z}).tile, kRoom);
                    ++stairs;
                }
            }
        }
    }
    EXPECT_GT(stairs, 1);

    // A stair against the edge of the box, whose border is air, leads nowhere.
    fixed.setTile({0, 0, 0}, {kStairs, 0});
    WaveFunctionCollapse3D::Options blocked = options;
    blocked.fixed = fixed;
    EXPECT_FALSE(generate(rules, blocked, 5));
}

// The tile of a sample keeps its way to its neighbors when the sample is turned, and the models stand on the floor of their cells turned the same way.
TEST_F(WaveFunctionCollapse3DTest, LearnsATurnedSampleAndPlacesItsModels) {
    TileGrid3D sample(3, 1, 1);
    sample.setTile({0, 0, 0}, {0, 0});
    sample.setTile({1, 0, 0}, {1, 0});
    sample.setTile({2, 0, 0}, {0, 0});
    const std::vector<int> turns{1, 2};
    const WaveFunctionCollapse3D::Rules rules = WaveFunctionCollapse3D::Rules::fromSample(sample, {.isTurned = true, .turns = turns});
    EXPECT_TRUE(rules.isAllowed({0, 0}, {1, 0}, Direction::Right));
    EXPECT_TRUE(rules.isAllowed({0, 0}, {1, 1}, Direction::Back));
    EXPECT_FALSE(rules.isAllowed({0, 0}, {1, 0}, Direction::Back));
    EXPECT_FALSE(rules.isAllowed({1, 0}, {1, 0}, Direction::Right));

    TileGrid3D placed(2, 1, 2);
    placed.setTile({1, 0, 0}, {4, -3});
    const std::vector<math::Mat4> models = placed.getTransforms(4, {.cellSize = {4.0F, 3.0F, 2.0F}, .origin = {10.0F, 0.0F, 0.0F}});
    ASSERT_EQ(models.size(), 1U);
    EXPECT_EQ(models[0].apply({0.0F, 0.0F, -1.0F}), (math::Vec3{15.0F, 0.0F, 1.0F}));
}

} // namespace haylen::procedural3d
